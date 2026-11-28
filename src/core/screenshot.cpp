// Saving a render target as a PNG, for the high-resolution screenshot (d3dhooks.cpp decides what to save).
//
// The surface is copied to system memory and written with Windows Imaging Component, a few rows at a time, so
// a 4x scene (6880x3868 for a 1720x967 window, about 100 MB of pixels) needs no second full-size copy inside
// the game's 32-bit address space. The game stops for the second or two this takes.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <shlobj.h>
#include <wincodec.h>

#include <cstdio>
#include <string>
#include <vector>

#include "core.h"

namespace ribosome {

namespace {

template <class T> void SafeRelease(T*& p)
{
    if (p) {
        p->Release();
        p = nullptr;
    }
}

CRITICAL_SECTION* ShotLock()
{
    static CRITICAL_SECTION cs;
    static bool ready = [] { InitializeCriticalSection(&cs); return true; }();
    (void)ready;
    return &cs;
}
std::wstring g_nextPath;  // RequestScreenshot's, for the next shot only
volatile LONG g_saved = 0;

// <Pictures>\Spore\Spore <date> <time> <w>x<h>.png, or the path RequestScreenshot gave
std::wstring ShotPath(UINT w, UINT h)
{
    EnterCriticalSection(ShotLock());
    std::wstring chosen;
    chosen.swap(g_nextPath);
    LeaveCriticalSection(ShotLock());
    if (!chosen.empty())
        return chosen;
    std::wstring dir;
    PWSTR pictures = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Pictures, 0, nullptr, &pictures)) && pictures) {
        dir = std::wstring(pictures) + L"\\Spore";
        CoTaskMemFree(pictures);
        CreateDirectoryW(dir.c_str(), nullptr);
    } else {
        dir = HomeDir() + L"screenshots";
        CreateDirectoryW(dir.c_str(), nullptr);
    }
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t name[96];
    swprintf(name, 96, L"\\Spore %04u-%02u-%02u %02u%02u%02u %ux%u.png", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
             t.wSecond, w, h);
    return dir + name;
}

// 32-bit BGRX rows (alpha ignored) to a 24-bit PNG.
HRESULT WritePng(const std::wstring& path, const BYTE* bits, UINT pitch, UINT w, UINT h)
{
    IWICImagingFactory* factory = nullptr;
    IWICStream* stream = nullptr;
    IWICBitmapEncoder* encoder = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    IPropertyBag2* props = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
    if (SUCCEEDED(hr))
        hr = factory->CreateStream(&stream);
    if (SUCCEEDED(hr))
        hr = stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE);
    if (SUCCEEDED(hr))
        hr = factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder);
    if (SUCCEEDED(hr))
        hr = encoder->Initialize(stream, WICBitmapEncoderNoCache);
    if (SUCCEEDED(hr))
        hr = encoder->CreateNewFrame(&frame, &props);
    if (SUCCEEDED(hr))
        hr = frame->Initialize(props);
    if (SUCCEEDED(hr))
        hr = frame->SetSize(w, h);
    WICPixelFormatGUID fmt = GUID_WICPixelFormat24bppBGR;
    if (SUCCEEDED(hr))
        hr = frame->SetPixelFormat(&fmt);
    if (SUCCEEDED(hr) && fmt != GUID_WICPixelFormat24bppBGR)
        hr = E_FAIL;
    const UINT kRows = 64;
    const UINT stride = w * 3;
    std::vector<BYTE> rows;
    if (SUCCEEDED(hr))
        rows.resize(size_t(stride) * kRows);
    for (UINT y = 0; SUCCEEDED(hr) && y < h; y += kRows) {
        UINT n = h - y < kRows ? h - y : kRows;
        for (UINT r = 0; r < n; ++r) {
            const BYTE* src = bits + size_t(y + r) * pitch;
            BYTE* dst = rows.data() + size_t(r) * stride;
            for (UINT x = 0; x < w; ++x, src += 4, dst += 3) {
                dst[0] = src[0];
                dst[1] = src[1];
                dst[2] = src[2];
            }
        }
        hr = frame->WritePixels(n, stride, stride * n, rows.data());
    }
    if (SUCCEEDED(hr))
        hr = frame->Commit();
    if (SUCCEEDED(hr))
        hr = encoder->Commit();
    SafeRelease(props);
    SafeRelease(frame);
    SafeRelease(encoder);
    SafeRelease(stream);
    SafeRelease(factory);
    if (FAILED(hr))
        DeleteFileW(path.c_str());
    return hr;
}

}  // namespace

void SetNextShotPath(const std::wstring& path)
{
    EnterCriticalSection(ShotLock());
    g_nextPath = path;
    LeaveCriticalSection(ShotLock());
}

int ShotsSaved()
{
    return (int)InterlockedCompareExchange(&g_saved, 0, 0);
}

bool HotkeyPressed(int key, bool& wasDown)
{
    bool down = (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_SHIFT) & 0x8000) &&
                (GetAsyncKeyState(key) & 0x8000);
    bool edge = down && !wasDown;
    wasDown = down;
    if (!edge || HotkeysPaused())  // the Mods tab is waiting for a mod's new key: the press is for it
        return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}

bool SaveRenderTarget(IDirect3DDevice9* dev, IDirect3DSurface9* rt, const char* what)
{
    DWORD start = GetTickCount();
    D3DSURFACE_DESC d;
    HRESULT hr = rt->GetDesc(&d);
    if (FAILED(hr)) {
        Log("screenshot: GetDesc failed (%#lx)", hr);
        return false;
    }
    if (d.Format != D3DFMT_A8R8G8B8 && d.Format != D3DFMT_X8R8G8B8) {
        Log("screenshot: %s has pixel format %d, which Ribosome can't save", what, (int)d.Format);
        return false;
    }
    IDirect3DSurface9* sys = nullptr;
    hr = dev->CreateOffscreenPlainSurface(d.Width, d.Height, d.Format, D3DPOOL_SYSTEMMEM, &sys, nullptr);
    if (FAILED(hr)) {
        Log("screenshot: no memory for a %ux%u copy (%#lx)", d.Width, d.Height, hr);
        return false;
    }
    hr = dev->GetRenderTargetData(rt, sys);
    D3DLOCKED_RECT lr;
    if (SUCCEEDED(hr))
        hr = sys->LockRect(&lr, nullptr, D3DLOCK_READONLY);
    if (FAILED(hr)) {
        Log("screenshot: copying %s from the GPU failed (%#lx)", what, hr);
        SafeRelease(sys);
        return false;
    }
    HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    std::wstring path = ShotPath(d.Width, d.Height);
    hr = WritePng(path, static_cast<const BYTE*>(lr.pBits), lr.Pitch, d.Width, d.Height);
    if (SUCCEEDED(com))
        CoUninitialize();
    sys->UnlockRect();
    SafeRelease(sys);
    if (FAILED(hr)) {
        Log("screenshot: writing the PNG failed (%#lx)", hr);
        return false;
    }
    InterlockedIncrement(&g_saved);
    Log("screenshot: saved %s, %ux%u, in %lu ms: %s", what, d.Width, d.Height, GetTickCount() - start, Utf8(path).c_str());
    return true;
}

}  // namespace ribosome
