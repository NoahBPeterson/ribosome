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

enum Kind { kString, kStringList, kStringMap };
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

// The returned table's fields and their lines, from the parser.
struct Lines {
    std::map<std::string, int> field;  // field name -> line (1-based)
    int table = 0;                     // the table's first line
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
        return true;  // the evaluation below reports what was returned instead
    lines.table = table->location.begin.line + 1;
    for (const Luau::AstExprTable::Item& item : table->items)
        if (item.key)
            if (auto* k = item.key->as<Luau::AstExprConstantString>())
                lines.field[std::string(k->value.data, k->value.size)] = item.key->location.begin.line + 1;
    return true;
}

using Clock = std::chrono::steady_clock;
Clock::time_point g_deadline;

void Interrupt(lua_State* L, int gc)
{
    if (gc < 0 && Clock::now() > g_deadline)
        luaL_error(L, "the manifest took too long; it should only return a table");
}

}  // namespace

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
    auto at = [&](const std::string& field) {
        auto it = lines.field.find(field);
        int line = it != lines.field.end() ? it->second : lines.table;
        return line ? file + ":" + std::to_string(line) + ": " : file + ": ";
    };

    size_t size = 0;
    char* bytecode = luau_compile(source.data(), source.size(), nullptr, &size);
    lua_State* L = luaL_newstate();  // no libraries, no globals: the manifest can only compute its table
    lua_callbacks(L)->interrupt = Interrupt;
    g_deadline = Clock::now() + std::chrono::milliseconds(100);
    int rc = luau_load(L, file.c_str(), bytecode, size, 0);
    free(bytecode);
    if (rc == 0)
        rc = lua_pcall(L, 0, 1, 0);
    if (rc != 0) {
        errors.push_back(file + ": " + (lua_tostring(L, -1) ? lua_tostring(L, -1) : "error"));
        lua_close(L);
        return false;
    }
    if (!lua_istable(L, -1)) {
        errors.push_back(file + ": must return the manifest table (end with `return mod`), but returns " +
                         LuaTypeText(lua_type(L, -1)));
        lua_close(L);
        return false;
    }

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
            std::string best;
            size_t bestDistance = 4;
            for (const Field& f : kFields) {
                size_t d = EditDistance(key, f.name);
                if (d < bestDistance) {
                    bestDistance = d;
                    best = f.name;
                }
            }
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
    auto line = [&](const std::string& e) {  // "<file>:<line>: ..." -> line; 0 without one
        size_t p = e.find(':', file.size());
        return p == file.size() ? atoi(e.c_str() + p + 1) : 0;
    };
    std::stable_sort(errors.begin() + before, errors.end(),
                     [&](const std::string& a, const std::string& b) { return line(a) < line(b); });
    return errors.size() == before;
}

}  // namespace ribosome
