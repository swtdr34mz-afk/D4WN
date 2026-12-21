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
#else
bool d4wnOnlySoftwareGpu() { return false; }
#endif
