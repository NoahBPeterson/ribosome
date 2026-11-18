// The game's options screen: hooks the Graphics tab so Ribosome can add its own settings to it.
// Step 1 (this file, for now): when the tab is built, log its window tree (IDs, classes, areas, text) to
// ribosome.log, to find the row to clone and where the next one goes. See docs/options-menu.md.
//
// Facts from the decompilation (base Spore addresses; Galactic Adventures' are in kGA below: its code and its
// data both moved, by different amounts, found in GA's executable by matching code and vtable contents):
//   SP::cGraphicsTab vtable 0x013fa3ec, slot 0 Init(const Key&, IWinProc*, uint32 tabWindowId)
//   cSettingsTab: cSPUILayout mLayout +0x8, uint32 mTabID +0x20
//   cSPUILayout::FindWindowByID(uint32 id, bool recursive) const: 0x008105b0
//   EA::UTFWin::IWindow vtable: GetId 7, GetCommandId 8, GetFlags 10, GetArea 13 (returns const RectT<float>&),
//     GetText 15, ChildBegin 51 / ChildEnd 52 (WindowIterator returned through a hidden pointer; a node
//     list, mpNext at +0, the window at node + the offset stored at 0x01440aec), DebugGetClassName 70
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdint>
#include <cstring>
#include <string>

#include "core.h"

namespace ribosome {

namespace {

struct Addresses {
    uintptr_t graphicsTabVtbl, graphicsTabInit, findWindowById, windowNodeOffset;
};
const Addresses kSpore = {0x013fa3ec, 0x00604260, 0x008105b0, 0x01440aec};
const Addresses kGA = {0x013fa40c, 0x00604300, 0x00810650, 0x01440cb4};
Addresses g_at;

using InitFn = void(__fastcall*)(void* self, void*, const void* key, void* winProc, uint32_t id);
InitFn g_realInit = nullptr;

template <class R, class... A> R Virtual(void* obj, int slot, A... args)
{
    void** vtbl = *static_cast<void***>(obj);
    return reinterpret_cast<R(__fastcall*)(void*, void*, A...)>(vtbl[slot])(obj, nullptr, args...);
}

struct Node {
    Node* next;
};
struct Rect {
    float left, top, right, bottom;
};

void Dump(void* w, int depth, int& budget, uintptr_t nodeOffset)
{
    if (!w || budget-- <= 0 || depth > 10)
        return;
    uint32_t id = Virtual<uint32_t>(w, 7);
    uint32_t cmd = Virtual<uint32_t>(w, 8);
    uint32_t flags = Virtual<uint32_t>(w, 10);
    const Rect* r = Virtual<const Rect*>(w, 13);
    const wchar_t* text = Virtual<const wchar_t*>(w, 15);
    const char* cls = Virtual<const char*>(w, 70);
    std::string t = text ? Utf8(std::wstring(text).substr(0, 60)) : "";
    Log("options: %*s%s id %#x cmd %#x flags %#x area (%.0f,%.0f)-(%.0f,%.0f) \"%s\"", depth * 2, "", cls ? cls : "?", id,
        cmd, flags, r ? r->left : 0.f, r ? r->top : 0.f, r ? r->right : 0.f, r ? r->bottom : 0.f, t.c_str());
    Node* cur = nullptr;
    Node* end = nullptr;
    Virtual<void*>(w, 51, &cur);
    Virtual<void*>(w, 52, &end);
    for (int guard = 0; cur && cur != end && guard < 200; cur = cur->next, ++guard)
        Dump(reinterpret_cast<char*>(cur) + nodeOffset, depth + 1, budget, nodeOffset);
}

void __fastcall HookedInit(void* self, void*, const void* key, void* winProc, uint32_t id)
{
    g_realInit(self, nullptr, key, winProc, id);
    uint32_t tabId = *reinterpret_cast<uint32_t*>(static_cast<char*>(self) + 0x20);
    using FindFn = void*(__fastcall*)(const void* layout, void*, uint32_t id, bool recursive);
    void* root = reinterpret_cast<FindFn>(Live(g_at.findWindowById))(static_cast<char*>(self) + 0x8, nullptr, tabId, true);
    int32_t nodeOffset = 0;
    ReadMem(Live(g_at.windowNodeOffset), &nodeOffset, 4);
    Log("options: Graphics tab built (tab window %#x -> %p, node offset %d); its windows:", tabId, root, nodeOffset);
    if (!root || nodeOffset < -64 || nodeOffset > 64)
        return;
    int budget = 400;
    Dump(root, 0, budget, nodeOffset);
}

}  // namespace

void StartOptionsMenu(const GameBuild& build)
{
    if (strcmp(build.id, "spore-2024") == 0)
        g_at = kSpore;
    else if (strcmp(build.id, "ga-2024") == 0)
        g_at = kGA;
    else
        return;
    void** slot = reinterpret_cast<void**>(Live(g_at.graphicsTabVtbl));
    void* expected = reinterpret_cast<void*>(Live(g_at.graphicsTabInit));
    void* now = nullptr;
    if (!ReadMem(reinterpret_cast<uintptr_t>(slot), &now, 4) || now != expected) {
        Log("options: cGraphicsTab::Init is not where expected (%p, expected %p); options menu not hooked", now, expected);
        return;
    }
    DWORD old;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old)) {
        Log("options: cannot hook cGraphicsTab::Init (VirtualProtect failed)");
        return;
    }
    g_realInit = reinterpret_cast<InitFn>(now);
    *slot = reinterpret_cast<void*>(&HookedInit);
    VirtualProtect(slot, sizeof(void*), old, &old);
    Log("options: Graphics tab hooked");
}

}  // namespace ribosome
