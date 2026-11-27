// Reading and checking a mod's manifest. See manifest.h and docs/manifest.md.
//
// The manifest is Luau, run as data: a fresh Luau state with no libraries and no globals, a short time limit,
// and nothing to do but return a table. The checks come from the field table generated from
// types/ribosome.d.luau (manifest_fields.inc) plus the formats the type can't express (ids, versions).
// Line numbers come from Luau's parser: each field's line in the returned table.
#include "manifest.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Luau/Ast.h"
#include "Luau/Parser.h"
#include "lua.h"
#include "luacode.h"
#include "lualib.h"

namespace ribosome {

namespace {

enum Kind { kString, kStringList, kStringMap, kOptionList };
struct Field {
    const char* name;
    Kind kind;
    bool required;
};
const Field kFields[] = {
#include "manifest_fields.inc"
};

const char* KindText(Kind k)
{
    switch (k) {
    case kString: return "a string";
    case kStringList: return "a list of strings, like { \"a\", \"b\" }";
    case kStringMap: return "a table of strings by name, like { [\"someone.mod\"] = \"1.0\" }";
    case kOptionList: return "a list of options, like { { kind = \"toggle\", id = \"show_hits\", label = \"Show hits\", default = true } }";
    }
    return "?";
}

const char* LuaTypeText(int t)
{
    switch (t) {
    case LUA_TNIL: return "nil";
    case LUA_TBOOLEAN: return "a boolean";
    case LUA_TNUMBER: return "a number";
    case LUA_TSTRING: return "a string";
    case LUA_TTABLE: return "a table";
    case LUA_TFUNCTION: return "a function";
    default: return "something else";
    }
}

size_t EditDistance(const std::string& a, const std::string& b)
{
    std::vector<size_t> row(b.size() + 1);
    for (size_t j = 0; j <= b.size(); ++j)
        row[j] = j;
    for (size_t i = 1; i <= a.size(); ++i) {
        size_t prev = row[0];
        row[0] = i;
        for (size_t j = 1; j <= b.size(); ++j) {
            size_t cur = row[j];
            row[j] = std::min({row[j] + 1, row[j - 1] + 1, prev + (a[i - 1] == b[j - 1] ? 0 : 1)});
            prev = cur;
        }
    }
    return row[b.size()];
}

// "yourname.mod-name": two or more parts separated by dots, each of lowercase letters, digits and hyphens,
// starting with a letter or digit.
bool ValidId(const std::string& id)
{
    int parts = 0;
    size_t start = 0;
    for (;;) {
        size_t dot = id.find('.', start);
        std::string part = id.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
        if (part.empty() || part[0] == '-')
            return false;
        for (char c : part)
            if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'))
                return false;
        ++parts;
        if (dot == std::string::npos)
            break;
        start = dot + 1;
    }
    return parts >= 2;
}

// Lines of the returned table's entries, from the parser, by path: "id", "options[2]", "options[2].label".
struct Lines {
    std::map<std::string, int> path;  // path -> line (1-based)
    int table = 0;                    // the table's first line
};

Luau::AstExprTable* FindTable(Luau::AstStatBlock* root, Luau::AstExpr* e)
{
    while (e) {
        if (auto* t = e->as<Luau::AstExprTable>())
            return t;
        if (auto* a = e->as<Luau::AstExprTypeAssertion>()) {
            e = a->expr;
            continue;
        }
        if (auto* g = e->as<Luau::AstExprGroup>()) {
            e = g->expr;
            continue;
        }
        if (auto* l = e->as<Luau::AstExprLocal>()) {  // return mod: find `local mod ... = {...}`
            Luau::AstExpr* init = nullptr;
            for (Luau::AstStat* s : root->body)
                if (auto* decl = s->as<Luau::AstStatLocal>())
                    for (size_t i = 0; i < decl->vars.size && i < decl->values.size; ++i)
                        if (decl->vars.data[i] == l->local)
                            init = decl->values.data[i];
            e = init;
            continue;
        }
        return nullptr;
    }
    return nullptr;
}

void CollectLines(Luau::AstExprTable* t, const std::string& prefix, std::map<std::string, int>& out)
{
    int index = 0;
    for (const Luau::AstExprTable::Item& item : t->items) {
        std::string path;
        if (item.kind == Luau::AstExprTable::Item::Kind::List) {
            path = prefix + "[" + std::to_string(++index) + "]";
        } else if (auto* k = item.key ? item.key->as<Luau::AstExprConstantString>() : nullptr) {
            std::string name(k->value.data, k->value.size);
            path = prefix.empty() ? name : prefix + "." + name;
        } else {
            continue;
        }
        out[path] = (item.key ? item.key : item.value)->location.begin.line + 1;
        if (auto* sub = item.value->as<Luau::AstExprTable>())
            CollectLines(sub, path, out);
    }
}

bool Parse(const std::string& file, const std::string& source, Lines& lines, std::vector<std::string>& errors)
{
    Luau::Allocator allocator;
    Luau::AstNameTable names(allocator);
    Luau::ParseResult r = Luau::Parser::parse(source.data(), source.size(), names, allocator, Luau::ParseOptions());
    for (const Luau::ParseError& e : r.errors)
        errors.push_back(file + ":" + std::to_string(e.getLocation().begin.line + 1) + ": " + e.getMessage());
    if (!r.errors.empty() || !r.root)
        return false;
    Luau::AstExprTable* table = nullptr;
    for (Luau::AstStat* s : r.root->body)
        if (auto* ret = s->as<Luau::AstStatReturn>())
            if (ret->list.size >= 1)
                table = FindTable(r.root, ret->list.data[0]);
    if (!table)
        return true;  // the evaluation reports what was returned instead
    lines.table = table->location.begin.line + 1;
    CollectLines(table, "", lines.path);
    return true;
}

// "file:line: " for a path, or for the nearest enclosing entry the parser found.
std::string At(const std::string& file, const Lines& lines, std::string path)
{
    for (;;) {
        auto it = lines.path.find(path);
        if (it != lines.path.end())
            return file + ":" + std::to_string(it->second) + ": ";
        size_t cut = path.find_last_of(".[");
        if (cut == std::string::npos || path.empty())
            break;
        path.resize(cut);
    }
    return lines.table ? file + ":" + std::to_string(lines.table) + ": " : file + ": ";
}

void SortByLine(const std::string& file, std::vector<std::string>& errors, size_t from)
{
    auto line = [&](const std::string& e) {  // "<file>:<line>: ..." -> line; 0 without one
        size_t p = e.find(':', file.size());
        return p == file.size() ? atoi(e.c_str() + p + 1) : 0;
    };
    std::stable_sort(errors.begin() + from, errors.end(),
                     [&](const std::string& a, const std::string& b) { return line(a) < line(b); });
}

// The nearest of `names` to `word`, when it is close enough to be a misspelling; else "".
std::string Nearest(const std::string& word, const std::vector<std::string>& names)
{
    std::string best;
    size_t bestDistance = 4;
    for (const std::string& n : names) {
        size_t d = EditDistance(word, n);
        if (d < bestDistance) {
            bestDistance = d;
            best = n;
        }
    }
    return best;
}

// An option id: a lowercase letter, then lowercase letters, digits and underscores (a Luau name, so settings.luau
// can write it plainly).
bool ValidOptionId(const std::string& id)
{
    if (id.empty() || id[0] < 'a' || id[0] > 'z')
        return false;
    for (char c : id)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'))
            return false;
    return true;
}

using Clock = std::chrono::steady_clock;
Clock::time_point g_deadline;

void Interrupt(lua_State* L, int gc)
{
    if (gc < 0 && Clock::now() > g_deadline)
        luaL_error(L, "the manifest took too long; it should only return a table");
}

// Runs a data file (a manifest, settings.luau) in an empty Luau state: no libraries, no globals, 100 ms. Returns
// the state with the returned table on top, or null after reporting why not. `hint` says how the file should end.
lua_State* EvalData(const std::string& file, const std::string& source, const char* what, const char* hint,
                    std::vector<std::string>& errors)
{
    size_t size = 0;
    char* bytecode = luau_compile(source.data(), source.size(), nullptr, &size);
    lua_State* L = luaL_newstate();
    lua_callbacks(L)->interrupt = Interrupt;
    g_deadline = Clock::now() + std::chrono::milliseconds(100);
    int rc = luau_load(L, file.c_str(), bytecode, size, 0);
    free(bytecode);
    if (rc == 0)
        rc = lua_pcall(L, 0, 1, 0);
    if (rc != 0) {
        errors.push_back(file + ": " + (lua_tostring(L, -1) ? lua_tostring(L, -1) : "error"));
        lua_close(L);
        return nullptr;
    }
    if (!lua_istable(L, -1)) {
        errors.push_back(file + ": must return " + what + " (" + hint + "), but returns " + LuaTypeText(lua_type(L, -1)));
        lua_close(L);
        return nullptr;
    }
    return L;
}

// The manifest's `options` list, at the top of L's stack. Adds what it reads to `out`.
void ReadOptions(lua_State* L, const std::string& file, const Lines& lines, std::vector<Option>& out,
                 std::vector<std::string>& errors)
{
    int n = (int)lua_objlen(L, -1);
    lua_pushnil(L);
    while (lua_next(L, -2)) {  // only list entries
        bool listEntry = lua_type(L, -2) == LUA_TNUMBER && lua_tonumber(L, -2) >= 1 && lua_tonumber(L, -2) <= n &&
                         lua_tonumber(L, -2) == (int)lua_tonumber(L, -2);
        if (!listEntry) {
            errors.push_back(At(file, lines, "options") + "`options` must be a list, { {...}, {...} }; it has an entry `" +
                             (lua_type(L, -2) == LUA_TSTRING ? lua_tostring(L, -2) : "?") + " = ...`");
        }
        lua_pop(L, 1);
    }
    std::vector<std::string> ids;
    for (int i = 1; i <= n; ++i) {
        std::string path = "options[" + std::to_string(i) + "]";
        auto at = [&](const std::string& field) { return At(file, lines, field.empty() ? path : path + "." + field); };
        lua_rawgeti(L, -1, i);
        if (!lua_istable(L, -1)) {
            errors.push_back(at("") + "option " + std::to_string(i) + " must be a table like { kind = \"toggle\", id = "
                             "\"show_hits\", label = \"Show hits\", default = true }; got " + LuaTypeText(lua_type(L, -1)));
            lua_pop(L, 1);
            continue;
        }
        Option o;
        lua_getfield(L, -1, "id");
        if (lua_type(L, -1) == LUA_TSTRING)
            o.id = lua_tostring(L, -1);
        lua_pop(L, 1);
        std::string name = o.id.empty() ? "option " + std::to_string(i) : "option `" + o.id + "`";

        lua_getfield(L, -1, "kind");
        bool kindOk = false;
        if (lua_isnil(L, -1)) {
            errors.push_back(at("") + name + " has no `kind`; it must be \"toggle\" (on or off) or \"choice\" "
                             "(one of a few values)");
        } else if (lua_type(L, -1) != LUA_TSTRING) {
            errors.push_back(at("kind") + "`kind` must be \"toggle\" or \"choice\"; got " + LuaTypeText(lua_type(L, -1)));
        } else {
            o.kind = lua_tostring(L, -1);
            kindOk = o.kind == "toggle" || o.kind == "choice";
            if (!kindOk) {
                std::string near = Nearest(o.kind, {"toggle", "choice"});
                errors.push_back(at("kind") + "`kind` must be \"toggle\" or \"choice\"; got \"" + o.kind + "\"" +
                                 (near.empty() ? "" : " (did you mean \"" + near + "\"?)"));
            }
        }
        lua_pop(L, 1);

        // the fields: only those of this kind
        std::vector<std::string> fields = {"kind", "id", "label", "description", "default"};
        if (o.kind == "choice")
            fields.push_back("choices");
        lua_pushnil(L);
        while (lua_next(L, -2)) {
            std::string key = lua_type(L, -2) == LUA_TSTRING ? lua_tostring(L, -2) : "";
            lua_pop(L, 1);
            if (key.empty()) {
                errors.push_back(at("") + name + " has an entry without a name; every entry is `name = value`");
            } else if (std::find(fields.begin(), fields.end(), key) == fields.end()) {
                if (key == "choices" && kindOk)
                    errors.push_back(at(key) + "`choices` is only for \"choice\" options; " + name + " is a toggle");
                else {
                    std::vector<std::string> all = fields;
                    if (!kindOk)
                        all.push_back("choices");
                    std::string near = Nearest(key, all);
                    errors.push_back(at(key) + "`" + key + "` is not an option field" +
                                     (near.empty() ? "" : "; did you mean `" + near + "`?") +
                                     " (the fields are in docs/manifest.md)");
                }
            }
        }

        if (o.id.empty()) {
            lua_getfield(L, -1, "id");
            errors.push_back(at(lua_isnil(L, -1) ? "" : "id") + name + (lua_isnil(L, -1) ? " has no `id`" : ": `id` must be a string") +
                             "; it is the name scripts read the option by, like \"show_hits\"");
            lua_pop(L, 1);
        } else if (!ValidOptionId(o.id)) {
            errors.push_back(at("id") + "an option's `id` must be lowercase letters, digits and underscores, starting with a "
                             "letter, like \"show_hits\"; got \"" + o.id + "\"");
        } else if (std::find(ids.begin(), ids.end(), o.id) != ids.end()) {
            errors.push_back(at("id") + "two options have the id \"" + o.id + "\"; each needs its own");
        }
        ids.push_back(o.id);

        lua_getfield(L, -1, "label");
        if (lua_type(L, -1) == LUA_TSTRING && *lua_tostring(L, -1))
            o.label = lua_tostring(L, -1);
        else
            errors.push_back(at(lua_isnil(L, -1) ? "" : "label") + name +
                             (lua_isnil(L, -1) ? " has no `label`" : ": `label` must be a string that isn't empty") +
                             "; it is what players see in the Mods tab, like \"Show hits\"");
        lua_pop(L, 1);

        lua_getfield(L, -1, "description");
        if (lua_type(L, -1) == LUA_TSTRING)
            o.description = lua_tostring(L, -1);
        else if (!lua_isnil(L, -1))
            errors.push_back(at("description") + "`description` must be a string");
        lua_pop(L, 1);

        if (o.kind == "choice") {
            lua_getfield(L, -1, "choices");
            bool ok = lua_istable(L, -1);
            if (ok) {
                int m = (int)lua_objlen(L, -1);
                for (int j = 1; j <= m; ++j) {
                    lua_rawgeti(L, -1, j);
                    if (lua_type(L, -1) != LUA_TSTRING || !*lua_tostring(L, -1))
                        ok = false;
                    else if (std::find(o.choices.begin(), o.choices.end(), lua_tostring(L, -1)) != o.choices.end())
                        errors.push_back(at("choices") + "\"" + lua_tostring(L, -1) + "\" is in `choices` twice");
                    else
                        o.choices.push_back(lua_tostring(L, -1));
                    lua_pop(L, 1);
                }
                if (ok && o.choices.size() < 2)
                    errors.push_back(at("choices") + name + " needs at least two `choices` (for on or off, use a toggle)");
            }
            if (!ok)
                errors.push_back(at(lua_isnil(L, -1) ? "" : "choices") + name +
                                 (lua_isnil(L, -1) ? " has no `choices`" : ": `choices` must be a list of strings that aren't empty") +
                                 ", like { \"Low\", \"High\" }");
            lua_pop(L, 1);
        }

        lua_getfield(L, -1, "default");
        if (o.kind == "toggle") {
            if (lua_type(L, -1) == LUA_TBOOLEAN)
                o.defaultOn = lua_toboolean(L, -1);
            else
                errors.push_back(at(lua_isnil(L, -1) ? "" : "default") + name +
                                 (lua_isnil(L, -1) ? " has no `default`" : ": `default` must be true or false, not " +
                                                                               std::string(LuaTypeText(lua_type(L, -1)))) +
                                 "; it is the toggle's setting until the player changes it");
        } else if (o.kind == "choice") {
            if (lua_type(L, -1) != LUA_TSTRING)
                errors.push_back(at(lua_isnil(L, -1) ? "" : "default") + name +
                                 (lua_isnil(L, -1) ? " has no `default`" : ": `default` must be one of its `choices`, as a string") +
                                 "; it is the setting until the player changes it");
            else {
                o.defaultChoice = lua_tostring(L, -1);
                if (!o.choices.empty() &&
                    std::find(o.choices.begin(), o.choices.end(), o.defaultChoice) == o.choices.end())
                    errors.push_back(at("default") + "`default` must be one of `choices`; \"" + o.defaultChoice +
                                     "\" isn't");
            }
        }
        lua_pop(L, 1);
        lua_pop(L, 1);  // the option
        out.push_back(o);
    }
}

}  // namespace

OptionValue DefaultValue(const Option& o)
{
    OptionValue v;
    v.isToggle = o.kind == "toggle";
    v.on = o.defaultOn;
    v.choice = o.defaultChoice;
    return v;
}

bool ParseVersion(const std::string& text, int parts, int out[3])
{
    out[0] = out[1] = out[2] = 0;
    int n = 0;
    size_t start = 0;
    for (;;) {
        size_t dot = text.find('.', start);
        std::string part = text.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
        if (part.empty() || part.size() > 6 || n == 3)
            return false;
        for (char c : part)
            if (c < '0' || c > '9')
                return false;
        out[n++] = atoi(part.c_str());
        if (dot == std::string::npos)
            break;
        start = dot + 1;
    }
    return parts == 3 ? n == 3 : n >= 2;
}

bool VersionAtLeast(const std::string& have, const std::string& need)
{
    int h[3], w[3];
    if (!ParseVersion(have, 0, h) || !ParseVersion(need, 0, w))
        return false;
    for (int i = 0; i < 3; ++i)
        if (h[i] != w[i])
            return h[i] > w[i];
    return true;
}

bool ReadManifest(const std::string& file, const std::string& source, const char* ribosomeVersion, Manifest& out,
                  std::vector<std::string>& errors)
{
    size_t before = errors.size();
    Lines lines;
    if (!Parse(file, source, lines, errors))
        return false;
    auto at = [&](const std::string& field) { return At(file, lines, field); };
    lua_State* L = EvalData(file, source, "the manifest table", "end with `return mod`", errors);
    if (!L)
        return false;

    std::map<std::string, bool> seen, typeOk;  // present; present with the right type
    lua_pushnil(L);
    while (lua_next(L, -2)) {
        if (lua_type(L, -2) != LUA_TSTRING) {
            errors.push_back(file + ": the manifest table has an entry without a name; every entry is `name = value`");
            lua_pop(L, 1);
            continue;
        }
        std::string key = lua_tostring(L, -2);
        const Field* field = nullptr;
        for (const Field& f : kFields)
            if (key == f.name)
                field = &f;
        if (!field) {
            std::vector<std::string> names;
            for (const Field& f : kFields)
                names.push_back(f.name);
            std::string best = Nearest(key, names);
            errors.push_back(at(key) + "`" + key + "` is not a manifest field" +
                             (best.empty() ? "" : "; did you mean `" + best + "`?") + " (the fields are in docs/manifest.md)");
            lua_pop(L, 1);
            continue;
        }
        bool ok = true;
        if (field->kind == kString) {
            ok = lua_type(L, -1) == LUA_TSTRING;
            if (ok) {
                std::string v = lua_tostring(L, -1);
                if (key == "id")
                    out.id = v;
                else if (key == "name")
                    out.name = v;
                else if (key == "version")
                    out.version = v;
                else if (key == "description")
                    out.description = v;
                else if (key == "ribosome")
                    out.ribosome = v;
            }
        } else if (lua_type(L, -1) != LUA_TTABLE) {
            ok = false;
        } else if (field->kind == kOptionList) {
            ReadOptions(L, file, lines, out.options, errors);
        } else {
            std::vector<std::string>* list = key == "authors" ? &out.authors : key == "permissions" ? &out.permissions : nullptr;
            lua_pushnil(L);
            while (lua_next(L, -2)) {
                bool entryOk = lua_type(L, -1) == LUA_TSTRING &&
                               (field->kind == kStringList ? lua_type(L, -2) == LUA_TNUMBER : lua_type(L, -2) == LUA_TSTRING);
                if (!entryOk)
                    ok = false;
                else if (field->kind == kStringList && list)
                    list->push_back(lua_tostring(L, -1));
                else if (field->kind == kStringMap && key == "dependencies")
                    out.dependencies[lua_tostring(L, -2)] = lua_tostring(L, -1);
                lua_pop(L, 1);
            }
        }
        if (!ok)
            errors.push_back(at(key) + "`" + key + "` must be " + KindText(field->kind));
        seen[key] = true;
        typeOk[key] = ok;
        lua_pop(L, 1);
    }
    lua_close(L);

    for (const Field& f : kFields)
        if (f.required && !seen[f.name])
            errors.push_back(at("") + "the required field `" + f.name + "` is missing");

    int v[3];
    seen = typeOk;  // the format checks below only for fields of the right type
    if (seen["id"] && !ValidId(out.id))
        errors.push_back(at("id") + "`id` must be your name and the mod's, joined by a dot, in lowercase letters, digits and "
                                    "hyphens, like \"noah.better-combat\"; got \"" + out.id + "\"");
    if (seen["name"] && out.name.empty())
        errors.push_back(at("name") + "`name` must not be empty");
    if (seen["version"] && !ParseVersion(out.version, 3, v))
        errors.push_back(at("version") + "`version` must be three whole numbers, like \"1.2.0\"; got \"" + out.version + "\"");
    if (seen["ribosome"]) {
        if (!ParseVersion(out.ribosome, 0, v))
            errors.push_back(at("ribosome") + "`ribosome` must be a version like \"0.2\" or \"0.2.1\"; got \"" + out.ribosome + "\"");
        else if (!VersionAtLeast(ribosomeVersion, out.ribosome))
            errors.push_back(at("ribosome") + "this mod needs Ribosome " + out.ribosome + " or newer; this is Ribosome " +
                             ribosomeVersion);
    }
    for (const std::string& p : out.permissions)
        errors.push_back(at("permissions") + "Ribosome " + ribosomeVersion + " has no permission \"" + p +
                         "\" (it has no permissions yet, so `permissions` must be empty)");
    for (const auto& [dep, version] : out.dependencies) {
        if (!ValidId(dep))
            errors.push_back(at("dependencies") + "\"" + dep + "\" in `dependencies` is not a mod id (like \"someone.mod-name\")");
        if (!ParseVersion(version, 0, v))
            errors.push_back(at("dependencies") + "the version for \"" + dep + "\" must look like \"1.0\" or \"1.0.2\"; got \"" +
                             version + "\"");
    }
    SortByLine(file, errors, before);
    return errors.size() == before;
}

namespace {

std::string Quote(const std::string& text)
{
    std::string q = "\"";
    for (char c : text) {
        if (c == '"' || c == '\\')
            q += '\\';
        if (c == '\n')
            q += "\\n";
        else
            q += c;
    }
    return q + "\"";
}

std::string ValueText(const OptionValue& v) { return v.isToggle ? (v.on ? "true" : "false") : Quote(v.choice); }

}  // namespace

bool ReadSettings(const std::string& file, const std::string& source,
                  const std::map<std::string, const Manifest*>& installed, std::map<std::string, ModSettings>& out,
                  std::vector<std::string>& errors)
{
    size_t before = errors.size();
    Lines lines;
    if (!Parse(file, source, lines, errors))
        return false;
    lua_State* L = EvalData(file, source, "the settings table", "end with `return settings`", errors);
    if (!L)
        return false;
    lua_pushnil(L);
    while (lua_next(L, -2)) {
        if (lua_type(L, -2) != LUA_TSTRING) {
            errors.push_back(At(file, lines, "") + "an entry has no mod id; each is [\"someone.mod-name\"] = { ... }");
            lua_pop(L, 1);
            continue;
        }
        std::string id = lua_tostring(L, -2);
        auto at = [&](const std::string& sub) { return At(file, lines, sub.empty() ? id : id + "." + sub); };
        if (!lua_istable(L, -1)) {
            errors.push_back(at("") + "the entry for " + id + " must be a table, like { enabled = true }; got " +
                             LuaTypeText(lua_type(L, -1)));
            lua_pop(L, 1);
            continue;
        }
        auto inst = installed.find(id);
        const Manifest* m = inst != installed.end() ? inst->second : nullptr;
        ModSettings ms;
        lua_pushnil(L);
        while (lua_next(L, -2)) {
            std::string key = lua_type(L, -2) == LUA_TSTRING ? lua_tostring(L, -2) : "";
            if (key == "enabled") {
                if (lua_type(L, -1) == LUA_TBOOLEAN)
                    ms.enabled = lua_toboolean(L, -1);
                else
                    errors.push_back(at(key) + "`enabled` must be true or false; got " + LuaTypeText(lua_type(L, -1)));
            } else if (key == "options") {
                if (!lua_istable(L, -1)) {
                    errors.push_back(at(key) + "`options` must be a table of option values by id, like { show_hits = true }");
                } else {
                    lua_pushnil(L);
                    while (lua_next(L, -2)) {
                        std::string oid = lua_type(L, -2) == LUA_TSTRING ? lua_tostring(L, -2) : "";
                        auto oat = [&]() { return at("options." + oid); };
                        int t = lua_type(L, -1);
                        OptionValue v;
                        v.isToggle = t == LUA_TBOOLEAN;
                        v.on = v.isToggle && lua_toboolean(L, -1);
                        if (t == LUA_TSTRING)
                            v.choice = lua_tostring(L, -1);
                        const Option* o = nullptr;
                        if (m)
                            for (const Option& x : m->options)
                                if (x.id == oid)
                                    o = &x;
                        if (oid.empty()) {
                            errors.push_back(at("options") + "an option value has no name; each is `option_id = value`");
                        } else if (m && !o) {
                            std::vector<std::string> ids;
                            for (const Option& x : m->options)
                                ids.push_back(x.id);
                            std::string near = Nearest(oid, ids);
                            std::string list;
                            for (const std::string& x : ids)
                                list += (list.empty() ? "" : ", ") + x;
                            errors.push_back(oat() + id + " has no option `" + oid + "`" +
                                             (near.empty() ? "" : "; did you mean `" + near + "`?") +
                                             (ids.empty() ? " (it has no options)" : " (its options: " + list + ")"));
                        } else if (o && o->kind == "toggle" && t != LUA_TBOOLEAN) {
                            errors.push_back(oat() + "`" + oid + "` is on or off: true or false; got " + LuaTypeText(t));
                        } else if (o && o->kind == "choice" &&
                                   (t != LUA_TSTRING ||
                                    std::find(o->choices.begin(), o->choices.end(), v.choice) == o->choices.end())) {
                            std::string list;
                            for (size_t j = 0; j < o->choices.size(); ++j)
                                list += (j ? (j + 1 == o->choices.size() ? " or " : ", ") : "") + Quote(o->choices[j]);
                            errors.push_back(oat() + "`" + oid + "` must be " + list + "; got " +
                                             (t == LUA_TSTRING ? Quote(v.choice) : LuaTypeText(t)));
                        } else if (!m && t != LUA_TBOOLEAN && t != LUA_TSTRING) {
                            errors.push_back(oat() + "`" + oid + "` must be true, false or a string; got " + LuaTypeText(t));
                        } else {
                            ms.values[oid] = v;
                        }
                        lua_pop(L, 1);
                    }
                }
            } else {
                std::string near = key.empty() ? "" : Nearest(key, {"enabled", "options"});
                errors.push_back(at(key) + (key.empty() ? std::string("an entry without a name") : "`" + key + "`") +
                                 " is not a settings field" + (near.empty() ? "" : "; did you mean `" + near + "`?") +
                                 " (a mod's entry has `enabled` and `options`)");
            }
            lua_pop(L, 1);
        }
        out[id] = ms;
        lua_pop(L, 1);
    }
    lua_close(L);
    SortByLine(file, errors, before);
    return errors.size() == before;
}

std::string WriteSettings(const std::map<std::string, ModSettings>& settings,
                          const std::map<std::string, const Manifest*>& installed)
{
    std::string t =
        "-- Ribosome's settings: which mods are on, and each mod's options. Ribosome writes this file when the game\n"
        "-- starts and when you change something in the Mods tab of the options screen. You can also edit it while\n"
        "-- the game is closed: it is checked when the game starts, a mistake is written to ribosome.log with its\n"
        "-- line, and that entry keeps its default. The format is RibosomeSettings in types/ribosome.d.luau.\n"
        "local settings: RibosomeSettings = {\n";
    auto entry = [&](const std::string& id, const ModSettings* s, const Manifest* m) {
        t += "    [" + Quote(id) + "] = {" + (m ? "  -- " + m->name + " " + m->version : std::string("  -- not installed")) + "\n";
        t += std::string("        enabled = ") + (!s || s->enabled ? "true" : "false") + ",\n";
        std::vector<std::pair<std::string, std::string>> rows;  // value line, comment
        if (m) {
            for (const Option& o : m->options) {
                OptionValue v = DefaultValue(o);
                if (s) {
                    auto it = s->values.find(o.id);
                    if (it != s->values.end())
                        v = it->second;
                }
                std::string note = o.label;
                if (o.kind == "choice") {
                    note += ": ";
                    for (size_t j = 0; j < o.choices.size(); ++j)
                        note += (j ? (j + 1 == o.choices.size() ? " or " : ", ") : "") + Quote(o.choices[j]);
                } else {
                    note += ": true or false";
                }
                rows.push_back({o.id + " = " + ValueText(v) + ",", note});
            }
        } else if (s) {
            for (const auto& [oid, v] : s->values)
                rows.push_back({oid + " = " + ValueText(v) + ",", ""});
        }
        if (!rows.empty()) {
            t += "        options = {\n";
            for (const auto& [line, note] : rows)
                t += "            " + line + (note.empty() ? "" : "  -- " + note) + "\n";
            t += "        },\n";
        }
        t += "    },\n";
    };
    for (const auto& [id, m] : installed) {
        auto it = settings.find(id);
        entry(id, it != settings.end() ? &it->second : nullptr, m);
    }
    for (const auto& [id, s] : settings)
        if (!installed.count(id))
            entry(id, &s, nullptr);
    t += "}\nreturn settings\n";
    return t;
}

}  // namespace ribosome
