/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* Windows: does this PC have a real graphics card for drawing, or only Microsoft's software stand-in (WARP, the
 * "Basic Render Driver" - no or a broken driver, or a remote desktop)? JUCE draws with Direct2D, and Direct2D on WARP
 * crashed D4WN (0xc000000d in d3d10warp.dll). With no real card D4WN draws with JUCE's own software renderer. */
#if defined(_WIN32)
 #include <windows.h>
 #include <dxgi.h>
 #pragma comment(lib, "dxgi.lib")

bool d4wnOnlySoftwareGpu()
{
    IDXGIFactory1* factory = nullptr;
    if (FAILED (CreateDXGIFactory1 (__uuidof (IDXGIFactory1), (void**) &factory)) || factory == nullptr)
        return false;
    bool hardware = false, any = false;
    IDXGIAdapter1* a = nullptr;
    for (UINT i = 0; factory->EnumAdapters1 (i, &a) != DXGI_ERROR_NOT_FOUND; ++i)
    {
        DXGI_ADAPTER_DESC1 d {};
        if (SUCCEEDED (a->GetDesc1 (&d)))
        {
            any = true;
            if ((d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0 && d.VendorId != 0x1414)   /* (0x1414: Microsoft = WARP) */
                hardware = true;
        }
        a->Release();
    }
    factory->Release();
    return any && ! hardware;
}

/* for the self-tests: the colour in the middle of this window as it stands on the screen (0xRRGGBB; -1: could not look).
 * What JUCE says it has drawn and what arrives there are two things: the panel pictures were right in every snapshot and
 * empty on the screen */
int d4wnColourOnScreen (void* window)
{
    RECT r {};
    if (! GetWindowRect ((HWND) window, &r)) return -1;
    HDC dc = GetDC (nullptr);
    if (dc == nullptr) return -1;
    const COLORREF c = GetPixel (dc, (r.left + r.right) / 2, (r.top + r.bottom) / 2);
    ReleaseDC (nullptr, dc);
    return c == CLR_INVALID ? -1 : (int) ((GetRValue (c) << 16) | (GetGValue (c) << 8) | GetBValue (c));
}

/* a plugin's message with a buffer that is not there (tools/engine_patch.cmake, setBinary): refused instead of a crash */
#include <cstring>
bool d4wnCopyGuarded (char* to, const void* from, unsigned int n)
{
   #if defined (_MSC_VER)
    __try { std::memcpy (to, from, n); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
   #else
    std::memcpy (to, from, n); return true;
   #endif
}
#else
#include <cstring>
bool d4wnOnlySoftwareGpu() { return false; }
int d4wnColourOnScreen (void*) { return -1; }
bool d4wnCopyGuarded (char* to, const void* from, unsigned int n) { std::memcpy (to, from, n); return true; }
#endif
