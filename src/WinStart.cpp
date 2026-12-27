/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* Windows: the window of the start screen (ui/StartScreen.h). A layered window: every point has its own transparency, so torn lines
 * can hang in the air. It belongs to the thread that calls winStartOpen, and all of these must be called from there: while D4WN
 * loads on the message thread, this one goes on drawing. */
#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <cstring>

struct WinStart { HWND window; HDC dc; HBITMAP bitmap; HGDIOBJ before; char* bits; int x, y, w, h; bool touched, shown; };

static LRESULT CALLBACK startProc (HWND h, UINT m, WPARAM a, LPARAM b)
{
    if (m == WM_LBUTTONDOWN || m == WM_RBUTTONDOWN || m == WM_KEYDOWN || m == WM_CLOSE)
    {
        if (auto* s = reinterpret_cast<WinStart*> (GetWindowLongPtrW (h, GWLP_USERDATA))) s->touched = true;
        return 0;
    }
    return DefWindowProcW (h, m, a, b);
}

void winStartClose (WinStart* s)
{
    if (s == nullptr) return;
    if (s->window != nullptr) { SetWindowLongPtrW (s->window, GWLP_USERDATA, 0); DestroyWindow (s->window); }
    if (s->dc != nullptr) { if (s->before != nullptr) SelectObject (s->dc, s->before); DeleteDC (s->dc); }
    if (s->bitmap != nullptr) DeleteObject (s->bitmap);
    delete s;
    UnregisterClassW (L"D4WNStart", GetModuleHandleW (nullptr));
}

WinStart* winStartOpen (int x, int y, int w, int h)
{
    /* the places are real points of the screen, whatever Windows' own size for things is (Windows 10 1607 and newer) */
    using SetContext = HANDLE (WINAPI*) (HANDLE);
    if (auto* user = GetModuleHandleW (L"user32.dll"))
        if (auto f = reinterpret_cast<SetContext> (reinterpret_cast<void*> (GetProcAddress (user, "SetThreadDpiAwarenessContext"))))
            if (f (reinterpret_cast<HANDLE> (static_cast<LONG_PTR> (-4))) == nullptr) f (reinterpret_cast<HANDLE> (static_cast<LONG_PTR> (-3)));

    WNDCLASSEXW c {}; c.cbSize = sizeof (c); c.lpfnWndProc = startProc; c.hInstance = GetModuleHandleW (nullptr); c.lpszClassName = L"D4WNStart"; c.hCursor = LoadCursorW (nullptr, MAKEINTRESOURCEW (32512));
    RegisterClassExW (&c);
    auto* s = new WinStart {}; s->x = x; s->y = y; s->w = w; s->h = h;
    BITMAPINFO i {}; i.bmiHeader.biSize = sizeof (BITMAPINFOHEADER); i.bmiHeader.biWidth = w; i.bmiHeader.biHeight = -h; i.bmiHeader.biPlanes = 1; i.bmiHeader.biBitCount = 32; i.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    s->window = CreateWindowExW (WS_EX_LAYERED | WS_EX_TOOLWINDOW, c.lpszClassName, L"D4WN", WS_POPUP, x, y, w, h, nullptr, nullptr, c.hInstance, nullptr);
    s->dc = CreateCompatibleDC (nullptr);
    s->bitmap = CreateDIBSection (s->dc, &i, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (s->window == nullptr || s->dc == nullptr || s->bitmap == nullptr || bits == nullptr) { winStartClose (s); return nullptr; }
    s->bits = static_cast<char*> (bits); s->before = SelectObject (s->dc, s->bitmap);
    SetWindowLongPtrW (s->window, GWLP_USERDATA, reinterpret_cast<LONG_PTR> (s));
    return s;
}

void winStartShow (WinStart* s, const void* pixels, int bytesPerLine)
{
    for (int y = 0; y < s->h; ++y) std::memcpy (s->bits + (size_t) y * (size_t) s->w * 4, static_cast<const char*> (pixels) + (ptrdiff_t) y * bytesPerLine, (size_t) s->w * 4);
    POINT to { s->x, s->y }, from { 0, 0 }; SIZE size { s->w, s->h }; BLENDFUNCTION how { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow (s->window, nullptr, &to, &size, s->dc, &from, 0, &how, ULW_ALPHA);
    if (! s->shown) { s->shown = true; ShowWindow (s->window, SW_SHOWNORMAL); SetForegroundWindow (s->window); }
}

bool winStartTouched (WinStart* s)
{
    MSG m;
    while (PeekMessageW (&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&m); DispatchMessageW (&m); }
    return s->touched;
}

void winStartOnTop (WinStart* s) { SetWindowPos (s->window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }
#endif
