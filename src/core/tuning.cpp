// Names, keys and tuning: the game's numbers in its property lists, by name.
//
//   ribosome.key("CreatureSpeed")           -- the id a name hashes to (FNV-1 of the lowercased name)
//   ribosome.nameOf(0x...)                  -- the name the game has for an id, or nil
//   tuning.get("name")                      -- a value of the game's app properties
//   tuning.get("name", "group!instance")    -- a value of another property list (a .prop resource)
//   tuning.set("name", 2.5)                 -- true, or false and why not
//   tuning.reset("name")                    -- the game's own value again
//   tuning.list("group!instance")           -- { [name or "0x..."] = value } of the list's own entries
//   tuning.names()                          -- every property name the game registered
//
// The property manager (SP::PropertyManager(), the IPropertyManager interface of SPPropertyManager.cpp):
//   slot 6 bool LookupPropertyID(const char* name, uint32_t* id); slot 7 const char* GetPropertyName(uint32_t id);
//   slot 11 bool GetPropertyList(instance, group, AutoRef<cPropertyList>* out); slot 20 const Variant*
//   GetDefaultVariant(id). Its name registry: an eastl hash_map id -> string at +0xb4 (RegisterPropertyName,
//   0x006aa3f0: buckets at +4, bucket count at +8; a node is {id, string begin, end, capacity, allocator, next}).
// The app properties: the cDirectPropertyList at [0x015fd918] (both 2024 builds; read in cPropCheat::Execute, the
//   game's `prop` cheat, which reads and sets these).
// cPropertyList (vtable 0x01408820 in Spore): slot 5 SetProperty(id, const Variant&), slot 6 RemoveProperty(id),
//   slot 9 bool GetProperty(id, const Variant** out) (through the parent chain); the list's own entries are an
//   eastl vector_map at +0x18 (begin) / +0x1c (end) of {id, Variant} pairs, 0x18 bytes each; the parent at +0x30.
// EA::Variant, 0x14 bytes: 16 bytes of data, flags (+0x10), type (+0x12). Flags 0x10 (an array or a big value) or
//   0x20 (a reference): the data is at [+0] and the count at [+8]; otherwise the value is inline (Construct,
//   0x0093dd80; GetPropertyAsFloatArray, 0x006a08b0). Types: 1 bool, 9 int32, 0xa uint32, 0xd float, 0x12 string8,
//   0x13 string16, 0x20 key, 0x22 text, 0x30 vector2, 0x31 vector3, 0x32 colorRGB, 0x33 vector4, 0x34 colorRGBA.
//
// Changes go through the list's own SetProperty, as the `prop` cheat's do. Each change remembers the value before
// the first change, so reset and turning the mod off put it back. A change asked for before the game's properties
// exist (a mod's first lines run as the game starts) is made at the first frame, before the main menu.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "lua.h"
#include "lualib.h"
#include "guard.h"

#include "core.h"

namespace ribosome {

namespace {

constexpr uintptr_t kAppProperties = 0x015fd918;
constexpr uint32_t kNamesMap = 0xb4;

enum : uint16_t {
    kBool = 0x01, kInt = 0x09, kUint = 0x0a, kFloat = 0x0d, kString8 = 0x12, kString16 = 0x13, kKey = 0x20,
    kText = 0x22, kVector2 = 0x30, kVector3 = 0x31, kColorRGB = 0x32, kVector4 = 0x33, kColorRGBA = 0x34,
};

struct Variant {
    uint32_t d[4];
    uint16_t flags, type;
};
static_assert(sizeof(Variant) == 0x14, "EA::Variant is 0x14 bytes");

using SingletonFn = void*(__cdecl*)();
using DebugNameFn = const char*(__cdecl*)(uint32_t);
SingletonFn g_manager = nullptr;
DebugNameFn g_debugName = nullptr;
bool g_found = false;
DWORD g_mainThread = 0;

void Find()
{
    if (g_found)
        return;
    g_found = true;
    uintptr_t a = FindFunction("SP::PropertyManager");
    g_manager = a ? reinterpret_cast<SingletonFn>(Live(a)) : nullptr;
    a = FindFunction("SP::DebugNameFromSPID");
    g_debugName = a ? reinterpret_cast<DebugNameFn>(Live(a)) : nullptr;
    if (!g_manager)
        Log("tuning: SP::PropertyManager wasn't found in this build; tuning is off");
}

void* Manager()
{
    Find();
    return g_manager ? g_manager() : nullptr;
}

template <class F>
F Slot(void* object, int slot)
{
    return reinterpret_cast<F>((*static_cast<void***>(object))[slot]);
}

void* AppList()
{
    void* list = nullptr;
    ReadMem(Live(kAppProperties), &list, 4);
    return list;
}


uint32_t Fnv(const char* s, size_t n)
{
    uint32_t h = 0x811c9dc5;
    for (size_t i = 0; i < n; ++i) {
        h *= 0x01000193;
        h ^= uint8_t(std::tolower(uint8_t(s[i])));
    }
    return h;
}

bool ParseHex(const std::string& s, uint32_t& out)
{
    if (s.size() < 3 || s.size() > 10 || s[0] != '0' || (s[1] != 'x' && s[1] != 'X'))
        return false;
    char* end = nullptr;
    unsigned long v = strtoul(s.c_str() + 2, &end, 16);
    if (*end)
        return false;
    out = uint32_t(v);
    return true;
}

// A name part of a key: "0x..." as written, else the name's hash.
uint32_t KeyPart(const std::string& s)
{
    uint32_t v;
    return ParseHex(s, v) ? v : Fnv(s.data(), s.size());
}

// A property's id: a number, "0x...", or a name the game registered (any case); else the name's hash.
bool PropertyId(lua_State* L, int index, uint32_t& id, std::string& label)
{
    if (lua_type(L, index) == LUA_TNUMBER) {
        id = uint32_t(int64_t(lua_tonumber(L, index)));
        char buf[16];
        snprintf(buf, sizeof buf, "0x%08x", id);
        label = buf;
        return true;
    }
    size_t n = 0;
    const char* s = luaL_checklstring(L, index, &n);
    label.assign(s, n);
    if (ParseHex(label, id))
        return true;
    void* m = Manager();
    uint32_t found = 0;
    if (m && Slot<bool(__fastcall*)(void*, void*, const char*, uint32_t*)>(m, 6)(m, nullptr, label.c_str(), &found) &&
        found) {
        id = found;
        return true;
    }
    id = Fnv(s, n);
    return true;
}

struct ListRef {
    std::string spec;  // "app" or "group!instance" as given
    uint32_t group = 0, instance = 0;
    bool app = true;
};

bool ParseList(lua_State* L, int index, ListRef& out, std::string& error)
{
    if (lua_isnoneornil(L, index))
        return true;
    out.spec = luaL_checkstring(L, index);
    if (out.spec == "app")
        return true;
    size_t bang = out.spec.find('!');
    if (bang == std::string::npos || bang == 0 || bang + 1 == out.spec.size()) {
        error = "a property list is \"app\" or \"group!instance\" (names or 0x numbers): " + out.spec;
        return false;
    }
    out.app = false;
    out.group = KeyPart(out.spec.substr(0, bang));
    out.instance = KeyPart(out.spec.substr(bang + 1));
    return true;
}

// The list itself, or nullptr. Lists other than the app's come from the manager's cache (which loads them the
// first time); the reference the manager hands out is kept, so a changed list stays in memory.
std::map<std::pair<uint32_t, uint32_t>, void*> g_lists;

void* GetList(const ListRef& ref)
{
    if (ref.app)
        return AppList();
    auto key = std::make_pair(ref.group, ref.instance);
    auto it = g_lists.find(key);
    if (it != g_lists.end())
        return it->second;
    void* m = Manager();
    if (!m)
        return nullptr;
    void* list = nullptr;
    if (!Slot<bool(__fastcall*)(void*, void*, uint32_t, uint32_t, void**)>(m, 11)(m, nullptr, ref.instance, ref.group,
                                                                                  &list) ||
        !list)
        return nullptr;
    g_lists[key] = list;  // the manager's reference, kept
    return list;
}

const Variant* GetValue(void* list, uint32_t id)
{
    const Variant* v = nullptr;
    if (!Slot<bool(__fastcall*)(void*, void*, uint32_t, const Variant**)>(list, 9)(list, nullptr, id, &v))
        return nullptr;
    return v;
}

// The list's own entry (not its parent's), for plain lists.
bool OwnEntry(void* list, uint32_t id)
{
    if (list == AppList())
        return true;
    uintptr_t b = 0, e = 0;
    uintptr_t base = reinterpret_cast<uintptr_t>(list);
    if (!ReadMem(base + 0x18, &b, 4) || !ReadMem(base + 0x1c, &e, 4) || e < b || (e - b) % 0x18)
        return false;
    for (uintptr_t p = b; p < e; p += 0x18)
        if (*reinterpret_cast<uint32_t*>(p) == id)
            return true;
    return false;
}

size_t ElementSize(uint16_t type)
{
    switch (type) {
    case kBool: return 1;
    case kInt: case kUint: case kFloat: return 4;
    case kVector2: return 8;
    case kKey: case kVector3: case kColorRGB: return 12;
    case kVector4: case kColorRGBA: return 16;
    case kString8: case kString16: return 16;
    default: return 0;
    }
}

const char* TypeName(uint16_t type)
{
    switch (type) {
    case kBool: return "bool";
    case kInt: return "int";
    case kUint: return "uint";
    case kFloat: return "float";
    case kString8: return "string";
    case kString16: return "string16";
    case kKey: return "key";
    case kText: return "text";
    case kVector2: return "vector2";
    case kVector3: return "vector3";
    case kColorRGB: return "colorRGB";
    case kVector4: return "vector4";
    case kColorRGBA: return "colorRGBA";
    default: return "other";
    }
}

void PushKey(lua_State* L, const uint32_t* k)
{
    char buf[40];  // as editor.open's model: GROUP!INSTANCE.TYPE in hex; a key is {instance, type, group}
    snprintf(buf, sizeof buf, "0x%08x!0x%08x.0x%08x", k[2], k[0], k[1]);
    lua_pushstring(L, buf);
}

void PushFloats(lua_State* L, const float* f, const char* const* names, int n)
{
    lua_createtable(L, 0, n);
    for (int i = 0; i < n; ++i) {
        lua_pushnumber(L, f[i]);
        lua_setfield(L, -2, names[i]);
    }
}

// One element of a value; false (nothing pushed) for a type scripts can't have.
bool PushElement(lua_State* L, uint16_t type, const uint8_t* p)
{
    static const char* const xy[] = {"x", "y", "z", "w"};
    static const char* const rgb[] = {"r", "g", "b", "a"};
    switch (type) {
    case kBool: lua_pushboolean(L, *p != 0); return true;
    case kInt: lua_pushnumber(L, *reinterpret_cast<const int32_t*>(p)); return true;
    case kUint: lua_pushnumber(L, *reinterpret_cast<const uint32_t*>(p)); return true;
    case kFloat: lua_pushnumber(L, *reinterpret_cast<const float*>(p)); return true;
    case kKey: PushKey(L, reinterpret_cast<const uint32_t*>(p)); return true;
    case kVector3: {
        const float* f = reinterpret_cast<const float*>(p);
        lua_pushvector(L, f[0], f[1], f[2]);
        return true;
    }
    case kVector2: PushFloats(L, reinterpret_cast<const float*>(p), xy, 2); return true;
    case kVector4: PushFloats(L, reinterpret_cast<const float*>(p), xy, 4); return true;
    case kColorRGB: PushFloats(L, reinterpret_cast<const float*>(p), rgb, 3); return true;
    case kColorRGBA: PushFloats(L, reinterpret_cast<const float*>(p), rgb, 4); return true;
    case kString8: {  // eastl::string: begin, end, capacity, allocator
        const char* const* s = reinterpret_cast<const char* const*>(p);
        if (!s[0] || s[1] < s[0] || s[1] - s[0] > 65536)
            return false;
        lua_pushlstring(L, s[0], size_t(s[1] - s[0]));
        return true;
    }
    case kString16: {
        const wchar_t* const* s = reinterpret_cast<const wchar_t* const*>(p);
        if (!s[0] || s[1] < s[0] || s[1] - s[0] > 65536)
            return false;
        lua_pushstring(L, Utf8(std::wstring(s[0], s[1])).c_str());
        return true;
    }
    default: return false;
    }
}

// The value (an array becomes a table of its elements); false (nothing pushed) for a type scripts can't have.
bool PushValue(lua_State* L, const Variant* v)
{
    size_t size = ElementSize(v->type);
    if (!size)
        return false;
    const uint8_t* data = reinterpret_cast<const uint8_t*>(v->d);
    uint32_t count = 1;
    if (v->flags & 0x30) {
        data = reinterpret_cast<const uint8_t*>(uintptr_t(v->d[0]));
        count = v->d[2];
    }
    // Values of 16 bytes or less are inline unless they're an array (Construct), or a reference to a game variable
    bool array = (v->flags & 0x10) && size <= 16 && !(v->flags & 0x20);
    if (!data || count > 100000)
        return false;
    if (!array)
        return PushElement(L, v->type, data);
    lua_createtable(L, int(count), 0);
    for (uint32_t i = 0; i < count; ++i) {
        if (!PushElement(L, v->type, data + i * size)) {
            lua_pop(L, 1);
            return false;
        }
        lua_rawseti(L, -2, int(i + 1));
    }
    return true;
}

// Converts a script's value to an inline variant of `type`; false and why when it doesn't fit.
bool ToVariant(lua_State* L, int index, uint16_t type, Variant& out, std::string& error)
{
    memset(&out, 0, sizeof out);
    out.type = type;
    float* f = reinterpret_cast<float*>(out.d);
    auto number = [&](double& n) {
        if (lua_type(L, index) != LUA_TNUMBER) {
            error = std::string("this property is a ") + TypeName(type) + ": give a number";
            return false;
        }
        n = lua_tonumber(L, index);
        return true;
    };
    auto fields = [&](const char* const* names, int n) {
        if (n == 3 && lua_isvector(L, index)) {
            const float* v = lua_tovector(L, index);
            f[0] = v[0], f[1] = v[1], f[2] = v[2];
            return true;
        }
        if (!lua_istable(L, index)) {
            error = std::string("this property is a ") + TypeName(type) + ": give a table {" + names[0] + " = ..., ...}";
            return false;
        }
        for (int i = 0; i < n; ++i) {
            lua_getfield(L, index, names[i]);
            if (lua_type(L, -1) != LUA_TNUMBER) {
                lua_pop(L, 1);
                error = std::string("this property is a ") + TypeName(type) + ": its field " + names[i] + " must be a number";
                return false;
            }
            f[i] = float(lua_tonumber(L, -1));
            lua_pop(L, 1);
        }
        return true;
    };
    static const char* const xy[] = {"x", "y", "z", "w"};
    static const char* const rgb[] = {"r", "g", "b", "a"};
    double n = 0;
    switch (type) {
    case kBool:
        if (!lua_isboolean(L, index)) {
            error = "this property is a bool: give true or false";
            return false;
        }
        out.d[0] = lua_toboolean(L, index) ? 1 : 0;
        return true;
    case kInt:
        if (!number(n))
            return false;
        if (n != double(int64_t(n)) || n < -2147483648.0 || n > 2147483647.0) {
            error = "this property is an int: give a whole number";
            return false;
        }
        out.d[0] = uint32_t(int32_t(n));
        return true;
    case kUint:
        if (!number(n))
            return false;
        if (n != double(int64_t(n)) || n < 0 || n > 4294967295.0) {
            error = "this property is a uint: give a whole number, 0 or more";
            return false;
        }
        out.d[0] = uint32_t(n);
        return true;
    case kFloat:
        if (!number(n))
            return false;
        f[0] = float(n);
        return true;
    case kKey: {
        if (lua_type(L, index) != LUA_TSTRING) {
            error = "this property is a key: give \"GROUP!INSTANCE.TYPE\" (names or 0x numbers)";
            return false;
        }
        std::string s = lua_tostring(L, index);
        size_t bang = s.find('!'), dot = s.rfind('.');
        std::string group = bang == std::string::npos ? "0x0" : s.substr(0, bang);
        std::string rest = bang == std::string::npos ? s : s.substr(bang + 1);
        dot = rest.rfind('.');
        std::string instance = dot == std::string::npos ? rest : rest.substr(0, dot);
        std::string kind = dot == std::string::npos ? "0x0" : rest.substr(dot + 1);
        out.d[0] = KeyPart(instance), out.d[1] = KeyPart(kind), out.d[2] = KeyPart(group);
        return true;
    }
    case kVector2: return fields(xy, 2);
    case kVector3: return fields(xy, 3);
    case kVector4: return fields(xy, 4);
    case kColorRGB: return fields(rgb, 3);
    case kColorRGBA: return fields(rgb, 4);
    default:
        error = std::string("a ") + TypeName(type) + " property can't be set yet";
        return false;
    }
}

// What a change replaced, to put back.
struct Change {
    void* list = nullptr;
    uint32_t id = 0;
    std::string mod;
    bool own = false;   // the list had an entry of its own (else: its parent's value, or none)
    Variant before{};   // inline copy of the value it had (own entries)
};
std::map<std::pair<void*, uint32_t>, Change> g_changes;

bool Restore(const Change& c)
{
    if (c.own)
        Slot<void(__fastcall*)(void*, void*, uint32_t, const Variant*)>(c.list, 5)(c.list, nullptr, c.id, &c.before);
    else
        Slot<void(__fastcall*)(void*, void*, uint32_t)>(c.list, 6)(c.list, nullptr, c.id);
    return true;
}

// On the game's thread: sets the property, remembering what it replaced the first time.
bool Apply(const std::string& mod, void* list, uint32_t id, const Variant& value)
{
    auto key = std::make_pair(list, id);
    if (!g_changes.count(key)) {
        Change c;
        c.list = list, c.id = id, c.mod = mod;
        c.own = OwnEntry(list, id);
        if (c.own) {
            const Variant* v = GetValue(list, id);
            if (!v || v->type != value.type)
                return false;
            c.before.type = v->type;
            const void* src = (v->flags & 0x30) ? reinterpret_cast<const void*>(uintptr_t(v->d[0])) : v->d;
            if (!src)
                return false;
            memcpy(c.before.d, src, ElementSize(v->type));
        }
        g_changes[key] = c;
    } else {
        g_changes[key].mod = mod;
    }
    Slot<void(__fastcall*)(void*, void*, uint32_t, const Variant*)>(list, 5)(list, nullptr, id, &value);
    return true;
}

// A value's type for a set: the list's (or its parents') current value's, else the property's declared one.
uint16_t TypeFor(void* list, uint32_t id)
{
    if (const Variant* v = GetValue(list, id))
        return v->type;
    void* m = Manager();
    if (!m)
        return 0;
    const Variant* d = Slot<const Variant*(__fastcall*)(void*, void*, uint32_t)>(m, 20)(m, nullptr, id);
    return d ? d->type : 0;
}

// Sets asked for before the game's thread could make them, made at the next frame in order.
struct Pending {
    std::string mod;
    ListRef list;
    uint32_t id;
    std::string label;
    int ref;  // the value, in the registry
};
std::vector<Pending> g_pending;
std::vector<std::string> g_forget;  // mods turned off, their changes to undo at the next frame
CRITICAL_SECTION g_lock;
bool g_lockReady = false;

void LockInit()
{
    if (!g_lockReady) {
        InitializeCriticalSection(&g_lock);
        g_lockReady = true;
    }
}

std::string Label(uint32_t id)
{
    void* m = Manager();
    const char* name = m ? Slot<const char*(__fastcall*)(void*, void*, uint32_t)>(m, 7)(m, nullptr, id) : nullptr;
    if (name && *name)
        return name;
    char buf[16];
    snprintf(buf, sizeof buf, "0x%08x", id);
    return buf;
}

// Every name the game registered (the manager's id -> name map).
void RegisteredNames(std::vector<std::pair<uint32_t, std::string>>& out)
{
    uintptr_t m = reinterpret_cast<uintptr_t>(Manager());
    if (!m)
        return;
    uintptr_t buckets = 0;
    uint32_t count = 0;
    if (!ReadMem(m + kNamesMap + 4, &buckets, 4) || !ReadMem(m + kNamesMap + 8, &count, 4) || count > (1u << 24))
        return;
    for (uint32_t i = 0; i < count; ++i) {
        uintptr_t node = 0;
        ReadMem(buckets + i * 4, &node, 4);
        for (int guard = 0; node && guard < 100000; ++guard) {
            uint32_t rec[6];
            if (!ReadMem(node, rec, sizeof rec))
                break;
            const char* b = reinterpret_cast<const char*>(uintptr_t(rec[1]));
            const char* e = reinterpret_cast<const char*>(uintptr_t(rec[2]));
            if (b && e > b && e - b < 512)
                out.emplace_back(rec[0], std::string(b, e));
            node = rec[5];
        }
    }
}

int Key(lua_State* L)
{
    size_t n = 0;
    const char* s = luaL_checklstring(L, 1, &n);
    lua_pushnumber(L, Fnv(s, n));
    return 1;
}

int NameOf(lua_State* L)
{
    uint32_t id = uint32_t(int64_t(luaL_checknumber(L, 1)));
    void* m = Manager();
    const char* name = m ? Slot<const char*(__fastcall*)(void*, void*, uint32_t)>(m, 7)(m, nullptr, id) : nullptr;
    if (!(name && *name) && g_debugName) {
        name = g_debugName(id);
        if (name && name[0] == '<')
            name = nullptr;  // "<unknown key>"
    }
    if (name && *name)
        lua_pushstring(L, name);
    else
        lua_pushnil(L);
    return 1;
}

void NotReady(lua_State* L, const char* fn)
{
    luaL_error(L, "%s: the game's properties aren't loaded yet; call it from a task (after task.wait())", fn);
}

int TuningGet(lua_State* L)
{
    uint32_t id;
    std::string label, error;
    ListRef ref;
    PropertyId(L, 1, id, label);
    if (!ParseList(L, 2, ref, error))
        luaL_error(L, "tuning.get: %s", error.c_str());
    if (!OnGameThread() || !Manager())
        NotReady(L, "tuning.get");
    void* list = GetList(ref);
    const Variant* v = list ? GetValue(list, id) : nullptr;
    if (!v || !PushValue(L, v))
        lua_pushnil(L);
    return 1;
}

int TuningSet(lua_State* L)
{
    uint32_t id;
    std::string label, error;
    ListRef ref;
    PropertyId(L, 1, id, label);
    luaL_checkany(L, 2);
    if (!ParseList(L, 3, ref, error))
        luaL_error(L, "tuning.set: %s", error.c_str());
    std::string mod = ScriptMod(L);
    if (!OnGameThread() || !Manager()) {
        lua_pushvalue(L, 2);
        LockInit();
        EnterCriticalSection(&g_lock);
        g_pending.push_back({mod, ref, id, label, lua_ref(L, -1)});
        LeaveCriticalSection(&g_lock);
        lua_pop(L, 1);
        lua_pushboolean(L, true);
        return 1;
    }
    void* list = GetList(ref);
    if (!list) {
        lua_pushboolean(L, false);
        lua_pushstring(L, ("no such property list: " + ref.spec).c_str());
        return 2;
    }
    uint16_t type = TypeFor(list, id);
    if (!type) {
        lua_pushboolean(L, false);
        lua_pushstring(L, ("the game has no type for " + label + ", so no value can be given to it").c_str());
        return 2;
    }
    Variant v;
    if (!ToVariant(L, 2, type, v, error) || !Apply(mod, list, id, v)) {
        lua_pushboolean(L, false);
        lua_pushstring(L, (label + ": " + (error.empty() ? "its value couldn't be read" : error)).c_str());
        return 2;
    }
    lua_pushboolean(L, true);
    return 1;
}

int TuningReset(lua_State* L)
{
    uint32_t id;
    std::string label, error;
    ListRef ref;
    PropertyId(L, 1, id, label);
    if (!ParseList(L, 2, ref, error))
        luaL_error(L, "tuning.reset: %s", error.c_str());
    if (!OnGameThread() || !Manager())
        NotReady(L, "tuning.reset");
    void* list = GetList(ref);
    auto it = list ? g_changes.find(std::make_pair(list, id)) : g_changes.end();
    if (it != g_changes.end()) {
        Restore(it->second);
        g_changes.erase(it);
    }
    return 0;
}

int TuningList(lua_State* L)
{
    ListRef ref;
    std::string error;
    if (!ParseList(L, 1, ref, error))
        luaL_error(L, "tuning.list: %s", error.c_str());
    if (!OnGameThread() || !Manager())
        NotReady(L, "tuning.list");
    void* list = GetList(ref);
    if (!list) {
        lua_pushnil(L);
        lua_pushstring(L, ("no such property list: " + ref.spec).c_str());
        return 2;
    }
    lua_newtable(L);
    std::vector<uint32_t> ids;
    if (ref.app) {
        std::vector<std::pair<uint32_t, std::string>> names;
        RegisteredNames(names);
        for (auto& [id, name] : names)
            ids.push_back(id);
    } else {
        uintptr_t b = 0, e = 0, base = reinterpret_cast<uintptr_t>(list);
        ReadMem(base + 0x18, &b, 4);
        ReadMem(base + 0x1c, &e, 4);
        if (e >= b && (e - b) % 0x18 == 0 && (e - b) / 0x18 < 100000)
            for (uintptr_t p = b; p < e; p += 0x18)
                ids.push_back(*reinterpret_cast<uint32_t*>(p));
    }
    for (uint32_t id : ids) {
        const Variant* v = GetValue(list, id);
        if (!v || !v->type || !PushValue(L, v))
            continue;
        lua_setfield(L, -2, Label(id).c_str());
    }
    return 1;
}

int TuningNames(lua_State* L)
{
    if (!OnGameThread() || !Manager())
        NotReady(L, "tuning.names");
    std::vector<std::pair<uint32_t, std::string>> names;
    RegisteredNames(names);
    std::sort(names.begin(), names.end(), [](auto& a, auto& b) { return a.second < b.second; });
    lua_createtable(L, int(names.size()), 0);
    int i = 0;
    for (auto& [id, name] : names) {
        lua_pushstring(L, name.c_str());
        lua_rawseti(L, -2, ++i);
    }
    return 1;
}

// <home>\types\ribosome.d.luau's PropertyName line becomes the names this game registered, so editors complete
// them. Written when they differ from the file's.
void WriteNameTypes()
{
    std::wstring path = HomeDir() + L"types\\ribosome.d.luau";
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return;
    std::string text;
    DWORD size = GetFileSize(h, nullptr), got = 0;
    if (size != INVALID_FILE_SIZE && size < (64u << 20)) {
        text.resize(size);
        if (!ReadFile(h, &text[0], size, &got, nullptr))
            got = 0;
        text.resize(got);
    }
    CloseHandle(h);
    const std::string marker = "export type PropertyName = ";
    size_t at = text.find(marker);
    if (at == std::string::npos)
        return;
    size_t end = text.find('\n', at);
    std::vector<std::pair<uint32_t, std::string>> names;
    RegisteredNames(names);
    std::vector<std::string> list;
    for (auto& [id, name] : names) {
        bool plain = !name.empty();
        for (char c : name)
            plain = plain && (std::isalnum(uint8_t(c)) || c == '_' || c == '-' || c == '.' || c == ' ');
        if (plain)
            list.push_back(name);
    }
    std::sort(list.begin(), list.end());
    list.erase(std::unique(list.begin(), list.end()), list.end());
    if (list.empty())
        return;
    std::string line = marker;
    for (size_t i = 0; i < list.size(); ++i)
        line += (i ? " | \"" : "\"") + list[i] + "\"";
    std::string updated = text.substr(0, at) + line + (end == std::string::npos ? "" : text.substr(end));
    if (updated == text)
        return;
    h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return;
    DWORD wrote = 0;
    WriteFile(h, updated.data(), DWORD(updated.size()), &wrote, nullptr);
    CloseHandle(h);
    Log("tuning: wrote the game's %zu property names into types\\ribosome.d.luau", list.size());
}

}  // namespace

bool OnGameThread()
{
    return g_mainThread && GetCurrentThreadId() == g_mainThread;
}

// Each frame, on the game's thread, before the scripts' tasks: makes the changes asked for before now and undoes
// those of mods turned off.
void TuningFrame(lua_State* L)
{
    if (!g_mainThread) {
        g_mainThread = GetCurrentThreadId();
    }
    LockInit();
    EnterCriticalSection(&g_lock);
    std::vector<Pending> pending;
    std::vector<std::string> forget;
    if (Manager()) {
        pending.swap(g_pending);
        forget.swap(g_forget);
    }
    LeaveCriticalSection(&g_lock);
    static bool named = false;
    if (!named && Manager() && AppList()) {
        named = true;
        WriteNameTypes();
    }
    for (Pending& p : pending) {
        void* list = GetList(p.list);
        lua_getref(L, p.ref);
        std::string error;
        uint16_t type = list ? TypeFor(list, p.id) : 0;
        Variant v;
        if (!list)
            error = "no such property list: " + p.list.spec;
        else if (!type)
            error = "the game has no type for it";
        else if (!ToVariant(L, -1, type, v, error) || !Apply(p.mod, list, p.id, v))
            error = error.empty() ? "its value couldn't be read" : error;
        lua_pop(L, 1);
        lua_unref(L, p.ref);
        if (!error.empty())
            Log("tuning: %s: %s wasn't set: %s", p.mod.c_str(), p.label.c_str(), error.c_str());
    }
    for (const std::string& mod : forget) {
        int n = 0;
        for (auto it = g_changes.begin(); it != g_changes.end();)
            if (it->second.mod == mod) {
                Restore(it->second);
                it = g_changes.erase(it);
                ++n;
            } else {
                ++it;
            }
        if (n)
            Log("tuning: %s turned off: %d values are the game's again", mod.c_str(), n);
    }
}

void ForgetTuning(const std::string& folder)
{
    LockInit();
    EnterCriticalSection(&g_lock);
    g_forget.push_back(folder);
    LeaveCriticalSection(&g_lock);
}

void RegisterTuning(lua_State* L)
{
    lua_getglobal(L, "ribosome");
    lua_pushcfunction(L, Key, "key");
    lua_setfield(L, -2, "key");
    lua_pushcfunction(L, NameOf, "nameOf");
    lua_setfield(L, -2, "nameOf");
    lua_pop(L, 1);
    lua_newtable(L);
    lua_pushcfunction(L, TuningGet, "get");
    lua_setfield(L, -2, "get");
    lua_pushcfunction(L, TuningSet, "set");
    lua_setfield(L, -2, "set");
    lua_pushcfunction(L, TuningReset, "reset");
    lua_setfield(L, -2, "reset");
    lua_pushcfunction(L, TuningList, "list");
    lua_setfield(L, -2, "list");
    lua_pushcfunction(L, TuningNames, "names");
    lua_setfield(L, -2, "names");
    lua_setglobal(L, "tuning");
}

}  // namespace ribosome
