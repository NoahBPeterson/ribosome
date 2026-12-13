// creations: the creations the game has baked (creatures, and so on), and their export to glTF.
//
//   creations.list()           -- the ID of every creation with a baked model, as numbers
//   creations.export(id)       -- writes <Documents>\My Spore Creations\Exports\0x<id>.glb; its path, or nil and why not
//   creations.player()         -- the ID of the player's creature's species (its creation), or nil
//   creations.editing()        -- the ID of the creation open in an editor, or nil and why not (unsaved: no ID yet)
//   creations.bake(id)         -- queues a full bake of the creation; true, or false and why not
//   creations.baking(id)       -- true until the bake it queued has written a new model (or 120 s have passed)
//   creations.bakeEditing()    -- bakes what the editor shows now, as a temporary copy: its ID, or nil and why not
//   creations.export(id, name) -- name: the file's name instead of 0x<id> (letters, digits, - and _)
//
// Baking, as the game's "baker -bake -force" cheat does (BakerCommand::ParseLine, 0x00404660): in an editor (the
// active mode SP::App()->slot 14 (+0x38) is 0xdbdba1), the editor (slot 11, +0x2c) gives its model (slot 16,
// +0x40), whose key is at +0xc; an unsaved creation's is all zeroes. SP::Baker()'s slot 19 (+0x4c) is
// QueueBake(const Key&, const BakeRequest&), the request {0x2ea8fb98, flags, priority 4}: flags 0x20 for a full bake
// that ignores what is on disk, 0x10 for a group of category 0x6b. The bake runs over the next frames. The baker
// finishes each one in SP::cEditorBaker::Update (0x00411e50, despite its name; its one caller is 0x00405be2), which
// reads the bake's key from +0x228 of the baker first thing: a hook on it marks the bake done (a rebake of an
// unchanged creation writes the same bytes, so the model alone can't tell).
//
// The player's creature (PlayerCreature, handles.cpp) is an SP::cSPCreatureBase, whose species key
// (mSpeciesKey, a Key) is at +0xb28 in Spore (the development build's +0x558; the retail bases before it are
// larger). Its instance is the creation's ID.
//
// A creation's baked model is a resource (GMDL, type 0x00e6bce5) the game keeps in its packages: the creation's
// property list (type 0x00b1b104) names its four levels of detail, modelMeshLOD0 (0x00f9efbb) the finest, and the
// model's material names its textures (rasters, type 0x2f4e681c): the color and the normal map. The skeleton is estimated from the bones'
// weights (gltf.cpp): the baked model has none. The export reads those resources' bytes
// through the game's resource manager and converts them (gltf.cpp). A creation the game hasn't baked yet (one
// never shown since the cache was last cleared) has no model to export.
//
// Reading a resource's bytes, as SP::cEditorBaker's initialisation does (Spore 0x00403af0):
//   EA::ResourceMan::GetManager(): the manager. Its slot 22 (+0x58), Database* FindDatabase(const Key&), asks each
//     package in turn (Database slot 13 with no record) and returns the first that has the key. Its slot 14 (+0x38) lists the keys a filter accepts, and the
//     database holding each: (vector<Key>*, KeyFilter*, vector<Database*>*). A KeyFilter is an object whose
//     vtable's slot 1 is bool IsValid(const Key*) (thiscall); slot 0 its scalar deleting destructor.
//   Database slot 13 (+0x34): bool OpenRecord(const Key&, Record**, 1, 6, 1, 0); slot 15 (+0x3c): CloseRecord(Record*)
//   Record slot 6 (+0x18): IStream* GetStream(); slot 2 (+8): Release()
//   IStream slot 11 (+0x2c): uint32 GetSize(); slot 12 (+0x30): uint32 Read(void*, uint32)
//   The vectors are eastl's (begin, end, capacity, 8 bytes of allocator); the manager allocates their storage,
//   which is freed as the game frees it: operator delete[] when the word before the storage isn't 0.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "lua.h"
#include "lualib.h"
#include "guard.h"

#include "core.h"
#include "gltf.h"

namespace ribosome {

namespace {

constexpr uint32_t kTypeModel = 0x00e6bce5, kTypePropList = 0x00b1b104, kTypeRaster = 0x2f4e681c;
constexpr uint32_t kGroupModelLod0 = 0x40627100;      // creatures, buildings, vehicles, ...
constexpr uint32_t kGroupPlantModelLod0 = 0x40667100;  // plants (the flora editor's)
constexpr uint32_t kPropModelLod0 = 0x00f9efbb;
// The groups of a creation's property lists that name its models.
constexpr uint32_t kPropGroups[] = {0x40626200, 0x41626200};
constexpr size_t kMaxResource = 64u << 20;

struct Key {
    uint32_t instance, type, group;
};

struct GameVector {  // eastl::vector with the game's allocator: 0x14 bytes
    void* begin = nullptr;
    void* end = nullptr;
    void* capacity = nullptr;
    uint32_t allocator[2] = {0, 0};
};

struct Filter;
using IsValidFn = bool(__fastcall*)(Filter*, void*, const Key*);
using DestroyFn = Filter*(__fastcall*)(Filter*, void*, unsigned);
struct Filter {
    void* const* vtable;
    bool (*accept)(const Key&, const void* user);
    const void* user;
};
bool __fastcall FilterIsValid(Filter* f, void*, const Key* k) { return k && f->accept(*k, f->user); }
Filter* __fastcall FilterDestroy(Filter* f, void*, unsigned) { return f; }  // ours live on the stack
void* const kFilterVtable[] = {reinterpret_cast<void*>(&FilterDestroy), reinterpret_cast<void*>(&FilterIsValid)};

using GetManagerFn = void*(__cdecl*)();
using DeleteFn = void(__cdecl*)(void*);

struct Functions {
    bool tried = false, ok = false;
    GetManagerFn getManager = nullptr;
    DeleteFn deleteArray = nullptr;
} g;

uintptr_t Checked(const char* name)
{
    uintptr_t a = FindFunction(name);
    return a && VerifyFunction(name, a) ? Live(a) : 0;
}

bool Ready()
{
    if (!g.tried) {  // on first use, on the game's thread
        g.tried = true;
        g.getManager = reinterpret_cast<GetManagerFn>(Checked("EA::ResourceMan::GetManager"));
        g.deleteArray = reinterpret_cast<DeleteFn>(Checked("operator delete[]"));
        g.ok = g.getManager && g.deleteArray;
        if (!g.ok)
            Log("creations: the resource manager's functions weren't all found in this build; creations are off");
    }
    return g.ok;
}

// An object whose vtable can be read, and has `slots` entries that can.
bool Callable(void* obj, int slots)
{
    void** vtbl = nullptr;
    void* last = nullptr;
    return obj && ReadMem(reinterpret_cast<uintptr_t>(obj), &vtbl, 4) && vtbl &&
           ReadMem(reinterpret_cast<uintptr_t>(vtbl) + 4u * (slots - 1), &last, 4) && last;
}

template <class R, class... A> R Virtual(void* obj, int slot, A... args)
{
    void** vtbl = *static_cast<void***>(obj);
    return reinterpret_cast<R(__fastcall*)(void*, void*, A...)>(vtbl[slot])(obj, nullptr, args...);
}

void FreeVector(GameVector& v)
{
    uint32_t header = 0;
    if (v.begin && ReadMem(reinterpret_cast<uintptr_t>(v.begin) - 4, &header, 4) && header)
        g.deleteArray(v.begin);
    v = GameVector();
}

// Every key the filter accepts, and the database holding each. Game thread.
bool FindKeys(bool (*accept)(const Key&, const void*), const void* user, std::vector<Key>& keys,
              std::vector<void*>& databases)
{
    keys.clear();
    databases.clear();
    if (!Ready())
        return false;
    void* manager = g.getManager();
    if (!Callable(manager, 15))
        return false;
    Filter filter = {kFilterVtable, accept, user};
    GameVector k, d;
    Virtual<uint32_t>(manager, 14, &k, &filter, &d);
    size_t nk = (static_cast<char*>(k.end) - static_cast<char*>(k.begin)) / sizeof(Key);
    size_t nd = (static_cast<char*>(d.end) - static_cast<char*>(d.begin)) / sizeof(void*);
    if (k.begin && nk && nk == nd) {
        keys.assign(static_cast<Key*>(k.begin), static_cast<Key*>(k.begin) + nk);
        databases.assign(static_cast<void**>(d.begin), static_cast<void**>(d.begin) + nd);
    }
    FreeVector(k);
    FreeVector(d);
    return true;
}

bool SameKey(const Key& a, const void* user)
{
    const Key& b = *static_cast<const Key*>(user);
    return a.instance == b.instance && a.type == b.type && a.group == b.group;
}

// The bytes of one resource, from the first database that has it. Game thread.
bool ReadResource(const Key& key, std::vector<uint8_t>& out, std::string& error)
{
    char name[40];
    snprintf(name, sizeof name, "0x%08x!0x%08x.0x%08x", key.group, key.instance, key.type);
    if (!Ready())
        return error = "the resource manager isn't there", false;
    void* manager = g.getManager();
    if (!Callable(manager, 23))
        return error = "the resource manager isn't there", false;
    Key k = key;
    void* db = Virtual<void*>(manager, 22, &k);
    if (!db)
        return error = std::string("no package has ") + name, false;
    if (!Callable(db, 16))
        return error = std::string("the package holding ") + name + " can't be read", false;
    void* record = nullptr;
    if (!Virtual<bool>(db, 13, &k, &record, 1, 6, 1, 0) || !record)
        return error = std::string("can't open ") + name, false;
    bool ok = false;
    if (Callable(record, 10)) {
        void* stream = Virtual<void*>(record, 6);
        if (Callable(stream, 13)) {
            uint32_t size = Virtual<uint32_t>(stream, 11);
            if (size > kMaxResource) {
                error = std::string(name) + " is " + std::to_string(size) + " bytes";
            } else {
                out.resize(size);
                ok = Virtual<uint32_t>(stream, 12, out.data(), size) == size;
                if (!ok)
                    error = std::string("can't read ") + name;
            }
        }
    }
    Virtual<bool>(db, 15, record);
    Virtual<int>(record, 2);
    return ok;
}

// The key of a creation's finest model, from its property list; LOD 0's usual key when it has none.
Key ModelKey(uint32_t creation)
{
    for (uint32_t group : kPropGroups) {
        std::vector<uint8_t> p;
        std::string ignored;
        if (!ReadResource({creation, kTypePropList, group}, p, ignored) || p.size() < 4)
            continue;
        // count (big-endian), then each property: id, type (u16), flags (u16), value (a key: instance, type,
        // group, 4 bytes more; little-endian)
        auto big = [&](size_t at) { return uint32_t(p[at]) << 24 | p[at + 1] << 16 | p[at + 2] << 8 | p[at + 3]; };
        uint32_t n = big(0);
        size_t at = 4;
        for (uint32_t i = 0; i < n && at + 8 <= p.size(); ++i) {
            uint32_t id = big(at);
            uint16_t type = uint16_t(p[at + 4] << 8 | p[at + 5]);
            uint16_t flags = uint16_t(p[at + 6] << 8 | p[at + 7]);
            at += 8;
            if (flags & 0x30)  // an array: the model keys come before any, so stop at the first
                break;
            static const struct {
                uint16_t type;
                uint8_t size;
            } kSizes[] = {{0x01, 1}, {0x02, 1}, {0x05, 1}, {0x06, 1}, {0x07, 2}, {0x08, 2}, {0x09, 4}, {0x0a, 4},
                          {0x0b, 8}, {0x0c, 8}, {0x0d, 4}, {0x0e, 8}, {0x20, 16}, {0x22, 16}, {0x30, 8},
                          {0x31, 12}, {0x32, 12}, {0x33, 16}, {0x38, 36}, {0x39, 28}};
            size_t size = 0;
            for (const auto& s : kSizes)
                if (s.type == type)
                    size = s.size;
            if (!size || at + size > p.size())
                break;
            if (id == kPropModelLod0 && type == 0x20) {
                Key k;
                memcpy(&k, &p[at], 12);
                if (k.type == kTypeModel)
                    return k;
            }
            at += size;
        }
    }
    // no property list naming it: LOD 0's usual key, a plant's when only a plant model exists
    Key plant = {creation, kTypeModel, kGroupPlantModelLod0};
    std::vector<uint8_t> p;
    std::string ignored;
    Key usual = {creation, kTypeModel, kGroupModelLod0};
    if (!ReadResource(usual, p, ignored) && ReadResource(plant, p, ignored))
        return plant;
    return usual;
}

// [creations] keep_raw=1 in ribosome.ini: each export also writes the resources it read, as the game stores them
// (0x<id>.gmdl, 0x<id>.raster, 0x<id>.normal.raster), for working on the formats.
void KeepRaw(const std::wstring& base, const wchar_t* ext, const std::vector<uint8_t>& data)
{
    if (IniInt(L"creations", L"keep_raw", 0) != 1)
        return;
    HANDLE h = CreateFileW((base + ext).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD written = 0;
    if (h != INVALID_HANDLE_VALUE) {
        WriteFile(h, data.data(), DWORD(data.size()), &written, nullptr);
        CloseHandle(h);
    }
}

bool IsFinestModel(const Key& k, const void*)
{
    return k.type == kTypeModel && (k.group == kGroupModelLod0 || k.group == kGroupPlantModelLod0);
}

int CreationsList(lua_State* L)
{
    NativeWork work;
    std::vector<Key> keys;
    std::vector<void*> databases;
    FindKeys(&IsFinestModel, nullptr, keys, databases);
    std::vector<uint32_t> ids;
    for (const Key& k : keys)
        ids.push_back(k.instance);
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    lua_createtable(L, int(ids.size()), 0);
    for (size_t i = 0; i < ids.size(); ++i) {
        lua_pushnumber(L, ids[i]);
        lua_rawseti(L, -2, int(i + 1));
    }
    return 1;
}

int CreationsExport(lua_State* L)
{
    double v = luaL_checknumber(L, 1);
    if (v < 0 || v > 4294967295.0 || v != double(uint32_t(v)))
        luaL_error(L, "creations.export: the id must be a whole number from 0 to 0xffffffff");
    uint32_t id = uint32_t(v);
    std::wstring fileName;
    if (!lua_isnoneornil(L, 2)) {
        const char* n = luaL_checkstring(L, 2);
        size_t len = strlen(n);
        if (len == 0 || len > 64)
            luaL_error(L, "creations.export: the name must be 1 to 64 characters");
        for (size_t i = 0; i < len; ++i) {
            char c = n[i];
            if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_'))
                luaL_error(L, "creations.export: the name may hold only letters, digits, - and _");
            fileName += wchar_t(c);
        }
    }
    NativeWork work;
    DWORD started = GetTickCount();
    char name[16];
    snprintf(name, sizeof name, "0x%08x", id);
    auto fail = [&](const std::string& why) {
        Log("creations: %s not exported: %s", name, why.c_str());
        lua_pushnil(L);
        lua_pushstring(L, why.c_str());
        return 2;
    };
    std::string error;
    Key mk = ModelKey(id);
    std::vector<uint8_t> model;
    if (!ReadResource(mk, model, error))
        return fail("no baked model (" + error + "): the game bakes a creation when it first shows it");
    // <Documents>\My Spore Creations\Exports, beside the game's own folders of creations; <ribosome>\exports without
    // a Documents folder
    std::wstring dir;
    PWSTR documents = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &documents)) && documents) {
        dir = std::wstring(documents) + L"\\My Spore Creations";
        CoTaskMemFree(documents);
        CreateDirectoryW(dir.c_str(), nullptr);
        dir += L"\\Exports";
    } else {
        dir = HomeDir() + L"exports";
    }
    CreateDirectoryW(dir.c_str(), nullptr);
    wchar_t file[32];
    swprintf(file, 32, L"\\0x%08x", id);
    std::wstring base = dir + (fileName.empty() ? std::wstring(file) : L"\\" + fileName);
    KeepRaw(base, L".gmdl", model);
    ModelInfo info;
    if (!ReadModelInfo(model, info, error))
        return fail(error);
    // The color is the texture of the color's group (else the first the material names); the normal map the
    // normal group's.
    const TextureKey* colorKey = info.textures.empty() ? nullptr : &info.textures[0];
    const TextureKey* normalKey = nullptr;
    for (const TextureKey& t : info.textures) {
        if (t.group == kGroupColorTexture && colorKey->group != kGroupColorTexture)
            colorKey = &t;
        if (t.group == kGroupNormalTexture && !normalKey)
            normalKey = &t;
    }
    if (!colorKey)
        Log("creations: %s: its model names no texture (or a material Ribosome can't read yet)", name);
    // The game's own bakes name only the color; their normal map is kept beside it, under the normal group.
    TextureKey besideColor;
    bool normalNamed = normalKey != nullptr;
    if (!normalKey && colorKey && colorKey->group == kGroupColorTexture) {
        besideColor = {colorKey->instance, kGroupNormalTexture};
        normalKey = &besideColor;
    }
    auto load = [&](const TextureKey* key, const wchar_t* ext, const char* what, bool named, Image& image) {
        if (!key)
            return false;
        std::vector<uint8_t> raster;
        std::string why;
        bool read = ReadResource({key->instance, kTypeRaster, key->group}, raster, why);
        if (read)
            KeepRaw(base, ext, raster);
        if (read && DecodeRaster(raster, image, why))
            return true;
        if (named || read)
            Log("creations: %s: its %s isn't exported: %s", name, what, why.c_str());
        return false;
    };
    Image texture, normal;
    bool textured = load(colorKey, L".raster", "texture", true, texture);
    bool bumped = load(normalKey, L".normal.raster", "normal map", normalNamed, normal);
    // <home>\skeletons\0x<id>.txt: the creature's real skeleton (Skeleton, gltf.h), when one was solved.
    Skeleton skeleton;
    bool skeletal = false;
    {
        wchar_t sk[48];
        swprintf(sk, 48, L"skeletons\\0x%08x.txt", id);
        HANDLE f = CreateFileW((HomeDir() + sk).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (f != INVALID_HANDLE_VALUE) {
            std::string text(GetFileSize(f, nullptr), '\0');
            DWORD got = 0;
            ReadFile(f, text.data(), DWORD(text.size()), &got, nullptr);
            CloseHandle(f);
            std::string why;
            skeletal = ParseSkeleton(text, skeleton, why);
            if (!skeletal)
                Log("creations: %s: its skeleton file isn't used: %s", name, why.c_str());
        }
    }
    std::vector<uint8_t> glb;
    if (!WriteGlb(model, textured ? &texture : nullptr, bumped ? &normal : nullptr, name, glb, error,
                  skeletal ? &skeleton : nullptr))
        return fail(error);
    std::wstring path = base + L".glb";
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD written = 0;
    bool ok = h != INVALID_HANDLE_VALUE && WriteFile(h, glb.data(), DWORD(glb.size()), &written, nullptr) &&
              written == glb.size();
    if (h != INVALID_HANDLE_VALUE)
        CloseHandle(h);
    if (!ok)
        return fail("can't write " + Utf8(path));
    auto size = [](bool has, const Image& i) {
        return has ? std::to_string(i.width) + "x" + std::to_string(i.height) : std::string("none");
    };
    Log("creations: %s exported: %u vertices, %u triangles, %u bones, texture %s, normal map %s, %u bytes, %u ms",
        name, info.vertices, info.triangles, info.bones, size(textured, texture).c_str(), size(bumped, normal).c_str(),
        unsigned(glb.size()), unsigned(GetTickCount() - started));
    std::string out = Utf8(path);
    lua_pushstring(L, out.c_str());
    return 1;
}

constexpr uintptr_t kSpeciesKey = 0xb28;  // SP::cSPCreatureBase::mSpeciesKey
bool g_loggedPlayer = false;

int CreationsPlayer(lua_State* L)
{
    uintptr_t creature = PlayerCreature();
    Key key = {};
    if (!creature || !ReadMem(creature + kSpeciesKey, &key, sizeof key) || !key.instance) {
        lua_pushnil(L);
        return 1;
    }
    if (!g_loggedPlayer) {
        g_loggedPlayer = true;
        Log("creations: the player's creature is species 0x%08x (key 0x%08x!0x%08x.0x%08x)", key.instance, key.group,
            key.instance, key.type);
    }
    lua_pushnumber(L, key.instance);
    return 1;
}

// ---- baking ----

constexpr uint32_t kEditorMode = 0xdbdba1;
constexpr uint32_t kModelKeyOffset = 0xc;  // the editor model's resource key
// Creation types a creation's key can have: creature, building, vehicle, UFO.
constexpr uint32_t kCreationTypes[] = {0x2b978c46, 0x2399be55, 0x24682294, 0x476a98c7};
struct BakeRequest {
    uint32_t id;
    uint16_t flags, priority;
};
constexpr uint32_t kBakeRequestId = 0x2ea8fb98;
constexpr uint16_t kBakeForce = 0x20, kBakeCategory6b = 0x10, kBakePriority = 4;
constexpr DWORD kBakeTimeout = 120000;

struct Bake {
    uint32_t id;
    uint64_t before;
    DWORD started;
    bool finished;
};
std::vector<Bake> g_bakes;

constexpr uintptr_t kBakingKey = 0x228;  // the baker: the key of the bake being finished
using BakeDoneFn = void(__fastcall*)(void* baker, void* edx);
BakeDoneFn g_bakeDone = nullptr;
bool g_bakeDoneHooked = false;
int g_loggedDone = 0;

void __fastcall BakeDone(void* baker, void* edx)
{
    Key key = {};
    ReadMem(reinterpret_cast<uintptr_t>(baker) + kBakingKey, &key, sizeof key);
    g_bakeDone(baker, edx);
    for (Bake& b : g_bakes)
        if (b.id == key.instance)
            b.finished = true;
    if (g_loggedDone < 20) {
        ++g_loggedDone;
        Log("creations: the baker finished 0x%08x!0x%08x.0x%08x", key.group, key.instance, key.type);
    }
}

struct {
    bool tried = false;
    uintptr_t app = 0, baker = 0;
} gb;

bool BakeReady()
{
    if (!gb.tried) {
        gb.tried = true;
        gb.app = Checked("SP::App");
        gb.baker = Checked("SP::Baker");
        if (!gb.app || !gb.baker)
            Log("creations: SP::App or SP::Baker wasn't found in this build; creations.bake and editing are off");
        g_bakeDoneHooked = HookFunction("creations", "SP::cEditorBaker::Update", nullptr,
                                        reinterpret_cast<void*>(&BakeDone), reinterpret_cast<void**>(&g_bakeDone));
        if (!g_bakeDoneHooked)
            Log("creations: SP::cEditorBaker::Update not hooked; a bake is done only when its model changes");
    }
    return gb.app && gb.baker;
}

// The key of the creation open in an editor. False and why not.
bool EditorKey(Key& key, std::string& why, void** editorOut = nullptr, bool needSaved = true)
{
    if (!BakeReady())
        return why = "this build of the game isn't supported", false;
    void* app = reinterpret_cast<void*(__cdecl*)()>(gb.app)();
    if (!Callable(app, 15))
        return why = "the game isn't ready", false;
    if (Virtual<uint32_t>(app, 14) != kEditorMode)
        return why = "not in an editor", false;
    void* editor = Virtual<void*>(app, 11);
    if (!Callable(editor, 17))
        return why = "not in an editor", false;
    void* model = Virtual<void*>(editor, 16);
    if (!model || !ReadMem(reinterpret_cast<uintptr_t>(model) + kModelKeyOffset, &key, sizeof key))
        return why = "the editor has no creation", false;
    if (editorOut)
        *editorOut = editor;
    if (needSaved && !key.instance)
        return why = "it isn't saved yet: save it first", false;
    return true;
}

bool IsCreationKey(const Key& k, const void* user)
{
    if (k.instance != *static_cast<const uint32_t*>(user))
        return false;
    for (uint32_t t : kCreationTypes)
        if (k.type == t)
            return true;
    return false;
}

// The full key of a creation: the editor's, the player's species', or one the packages hold.
bool CreationKey(uint32_t id, Key& key)
{
    std::string why;
    if (EditorKey(key, why) && key.instance == id)
        return true;
    uintptr_t creature = PlayerCreature();
    if (creature && ReadMem(creature + kSpeciesKey, &key, sizeof key) && key.instance == id)
        return true;
    std::vector<Key> keys;
    std::vector<void*> databases;
    FindKeys(&IsCreationKey, &id, keys, databases);
    if (keys.empty())
        return false;
    key = keys[0];
    return true;
}

uint64_t Fnv(const std::vector<uint8_t>& d)
{
    uint64_t h = 1469598103934665603ull;
    for (uint8_t b : d)
        h = (h ^ b) * 1099511628211ull;
    return h;
}

// The baked model's hash, or 0 when there is none.
uint64_t ModelStamp(uint32_t id)
{
    std::vector<uint8_t> model;
    std::string why;
    return ReadResource(ModelKey(id), model, why) ? Fnv(model) | 1 : 0;
}

// ---- the editor's current state, baked as a temporary copy ----
//
// The baker reads a creation from the resource manager by its key, so it bakes the creation as last saved. For what
// is on screen, the editor's model is serialised as SP::cAppModeEditorBase::SaveModel (0x0057f6c0) does: 0xac bytes
// from operator new (0x00f473a0, 42 bytes long), SP::cEditorResource's constructor (0x004b9c70), then
// SP::cSPEditorModel::SaveResource(resource) (0x004af260) on the model being edited, the editor's +0x98 (+0x9c is
// the saved one). The resource gets a temporary key (its own at +8: the creation's type and group, a new instance)
// and goes into the resource manager's caches (its slot 27, CacheResource(resource, true): replace), where the baker finds
// it. Nothing is written to the player's creations; the temporary bake stays in the graphics cache.
constexpr uintptr_t kEditedModel = 0x98, kSavedModel = 0x9c;
constexpr uint32_t kEditorResourceSize = 0xac, kOperatorNewSize = 42;
constexpr uintptr_t kResourceKeyOffset = 8;
constexpr uint32_t kTempInstanceBase = 0x7b000000;  // temporary copies: 0x7b000000 + a counter

struct {
    bool tried = false;
    uintptr_t opNew = 0, ctor = 0, save = 0;
} gt;

bool TempReady()
{
    if (!gt.tried) {
        gt.tried = true;
        uintptr_t n = FindFunctionOfSize("operator new", kOperatorNewSize);
        gt.opNew = n && VerifyFunction("operator new", n) ? Live(n) : 0;
        gt.ctor = Checked("SP::cEditorResource::cEditorResource");
        gt.save = Checked("SP::cSPEditorModel::SaveResource");
        if (!gt.opNew || !gt.ctor || !gt.save)
            Log("creations: the editor's serialiser wasn't found in this build; creations.bakeEditing is off");
    }
    return gt.opNew && gt.ctor && gt.save;
}

struct TempCopy {
    uint32_t instance;
    void* resource;  // our reference, released when its bake is done
};
std::vector<TempCopy> g_temps;
uint32_t g_tempCounter = 0;

void ReleaseTemp(uint32_t instance)
{
    for (size_t i = 0; i < g_temps.size(); ++i)
        if (g_temps[i].instance == instance) {
            Virtual<int>(g_temps[i].resource, 1);
            g_temps.erase(g_temps.begin() + i);
            return;
        }
}

bool QueueBake(const Key& key, uint32_t id, std::string& why);

int CreationsBakeEditing(lua_State* L)
{
    NativeWork work;
    auto fail = [&](const std::string& why) {
        Log("creations: the editor's creation not baked: %s", why.c_str());
        lua_pushnil(L);
        lua_pushstring(L, why.c_str());
        return 2;
    };
    if (!Ready() || !TempReady() || !BakeReady())
        return fail("this build of the game isn't supported");
    Key key;
    std::string why;
    void* editor = nullptr;
    if (!EditorKey(key, why, &editor, false))
        return fail(why);
    if (!key.group || !key.type)
        return fail("it has never been saved, so its kind isn't known yet: save it once");
    void* edited = nullptr;
    void* saved = nullptr;
    ReadMem(reinterpret_cast<uintptr_t>(editor) + kEditedModel, &edited, sizeof edited);
    ReadMem(reinterpret_cast<uintptr_t>(editor) + kSavedModel, &saved, sizeof saved);
    void* model = Virtual<void*>(editor, 16);
    if (!edited || (model != edited && model != saved))
        return fail("the editor isn't laid out as Ribosome expects (another build?)");
    using NewFn = void*(__cdecl*)(uint32_t, const char*, int, int, int, int);
    using CtorFn = void*(__fastcall*)(void*, void*);
    using SaveFn = bool(__fastcall*)(void*, void*, void*);
    static const char kAllocName[] = "Ribosome";
    void* resource = reinterpret_cast<NewFn>(gt.opNew)(kEditorResourceSize, kAllocName, 0, 0, 0, 0);
    if (!resource)
        return fail("out of memory");
    reinterpret_cast<CtorFn>(gt.ctor)(resource, nullptr);
    Virtual<int>(resource, 0);  // our reference
    if (!reinterpret_cast<SaveFn>(gt.save)(edited, nullptr, resource)) {
        Virtual<int>(resource, 1);
        return fail("the editor couldn't serialise its creation");
    }
    Key temp = {kTempInstanceBase + (++g_tempCounter & 0xffffff), key.type, key.group};
    memcpy(static_cast<char*>(resource) + kResourceKeyOffset, &temp, sizeof temp);
    void* manager = g.getManager();
    if (!Callable(manager, 28) || !Virtual<bool>(manager, 27, resource, true)) {
        Virtual<int>(resource, 1);
        return fail("the resource manager didn't take the copy");
    }
    g_temps.push_back({temp.instance, resource});
    if (!QueueBake(temp, temp.instance, why)) {
        ReleaseTemp(temp.instance);
        return fail(why);
    }
    Log("creations: the editor's creation (0x%08x) copied as 0x%08x for a bake", key.instance, temp.instance);
    lua_pushnumber(L, temp.instance);
    return 1;
}

int CreationsEditing(lua_State* L)
{
    NativeWork work;
    Key key;
    std::string why;
    if (!EditorKey(key, why)) {
        lua_pushnil(L);
        lua_pushstring(L, why.c_str());
        return 2;
    }
    lua_pushnumber(L, key.instance);
    return 1;
}

int CreationsBake(lua_State* L)
{
    double v = luaL_checknumber(L, 1);
    if (v < 0 || v > 4294967295.0 || v != double(uint32_t(v)))
        luaL_error(L, "creations.bake: the id must be a whole number from 0 to 0xffffffff");
    uint32_t id = uint32_t(v);
    NativeWork work;
    auto fail = [&](const char* why) {
        Log("creations: 0x%08x not baked: %s", id, why);
        lua_pushboolean(L, 0);
        lua_pushstring(L, why);
        return 2;
    };
    if (!BakeReady())
        return fail("this build of the game isn't supported");
    Key key;
    if (!CreationKey(id, key))
        return fail("no creation has this id");
    std::string why;
    if (!QueueBake(key, id, why))
        return fail(why.c_str());
    lua_pushboolean(L, 1);
    return 1;
}

bool QueueBake(const Key& key, uint32_t id, std::string& why)
{
    void* baker = reinterpret_cast<void*(__cdecl*)()>(gb.baker)();
    if (!Callable(baker, 20))
        return why = "the game's baker isn't running", false;
    BakeRequest request = {kBakeRequestId, kBakeForce, kBakePriority};
    if (((key.group >> 16) & 0xff) == 0x6b)
        request.flags |= kBakeCategory6b;
    uint64_t before = ModelStamp(id);
    Virtual<void>(baker, 19, &key, &request);
    g_bakes.erase(std::remove_if(g_bakes.begin(), g_bakes.end(), [&](const Bake& b) { return b.id == id; }),
                  g_bakes.end());
    g_bakes.push_back({id, before, GetTickCount(), false});
    Log("creations: 0x%08x queued for a bake (key 0x%08x!0x%08x.0x%08x; %s)", id, key.group, key.instance, key.type,
        before ? "it has a baked model already" : "not baked before");
    return true;
}

int CreationsBaking(lua_State* L)
{
    uint32_t id = uint32_t(luaL_checknumber(L, 1));
    NativeWork work;
    for (size_t i = 0; i < g_bakes.size(); ++i) {
        Bake& b = g_bakes[i];
        if (b.id != id)
            continue;
        uint64_t now = ModelStamp(id);
        DWORD took = GetTickCount() - b.started;
        bool done = now && (b.finished || now != b.before);
        if (!done && took < kBakeTimeout) {
            lua_pushboolean(L, 1);
            return 1;
        }
        Log("creations: 0x%08x %s after %u ms", id, done ? "baked" : "no new model", unsigned(took));
        g_bakes.erase(g_bakes.begin() + i);
        ReleaseTemp(id);
        lua_pushboolean(L, 0);
        if (done)
            return 1;
        lua_pushstring(L, now ? "the bake left the model as it was (or hasn't finished)" : "no model was baked");
        return 2;
    }
    lua_pushboolean(L, 0);
    return 1;
}

}  // namespace

void RegisterCreations(lua_State* L)
{
    lua_newtable(L);
    lua_pushcfunction(L, CreationsList, "list");
    lua_setfield(L, -2, "list");
    lua_pushcfunction(L, CreationsExport, "export");
    lua_setfield(L, -2, "export");
    lua_pushcfunction(L, CreationsPlayer, "player");
    lua_setfield(L, -2, "player");
    lua_pushcfunction(L, CreationsEditing, "editing");
    lua_setfield(L, -2, "editing");
    lua_pushcfunction(L, CreationsBake, "bake");
    lua_setfield(L, -2, "bake");
    lua_pushcfunction(L, CreationsBaking, "baking");
    lua_setfield(L, -2, "baking");
    lua_pushcfunction(L, CreationsBakeEditing, "bakeEditing");
    lua_setfield(L, -2, "bakeEditing");
    lua_setglobal(L, "creations");
}

}  // namespace ribosome
