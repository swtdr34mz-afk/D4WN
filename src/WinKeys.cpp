/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* Space is PLAY even when a plugin's panel has the keyboard. On Windows a plugin's editor is a native window of the
 * plugin's own DLL: the key goes straight to it and D4WN never hears it. A message hook on D4WN's own thread sees
 * every key first: a Space meant for a plugin window (made by another module, not a text box) becomes PLAY. */
#include <functional>
#include "PhotoJudge.h"
#include <cstdio>

#ifdef _WIN32
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>

static std::function<void()> spaceAction;
static bool keysToD4wn = false;   /* KEYS on: the note letters never reach a plugin's own shortcuts */

static bool isKeysLetter (WPARAM vk)
{
    switch (vk)
    {
        case 'A': case 'W': case 'S': case 'E': case 'D': case 'F': case 'T': case 'G': case 'Y': case 'H': case 'U':
        case 'J': case 'K': case 'O': case 'L': case 'P': case 'Z': case 'X': case 'C': case 'V':
        case VK_OEM_1: case VK_OEM_7: return true;   /* ; and ' */
        default: return false;
    }
}
static HHOOK hook = nullptr;
static ULONGLONG lastHookSpace = 0;

static bool isTextBox (HWND w)
{
    wchar_t cls[64] {};
    GetClassNameW (w, cls, 63);
    return _wcsicmp (cls, L"Edit") == 0 || _wcsnicmp (cls, L"RichEdit", 8) == 0 || _wcsnicmp (cls, L"RICHEDIT", 8) == 0;
}

static LRESULT CALLBACK getMsg (int code, WPARAM wp, LPARAM lp)
{
    if (code >= 0 && wp == PM_REMOVE)
    {
        auto* m = reinterpret_cast<MSG*> (lp);
        if (m != nullptr && m->message == WM_KEYDOWN && m->wParam == VK_SPACE && (m->lParam & (1 << 30)) == 0
            && m->hwnd != nullptr && ! isTextBox (m->hwnd)
            && (HINSTANCE) GetWindowLongPtrW (m->hwnd, GWLP_HINSTANCE) != GetModuleHandleW (nullptr)
            && (GetKeyState (VK_CONTROL) & 0x8000) == 0 && (GetKeyState (VK_MENU) & 0x8000) == 0)
        {
            m->message = WM_NULL;   /* the plugin does not get it ... */
            lastHookSpace = GetTickCount64();
            if (spaceAction) spaceAction();   /* ... D4WN plays */
        }
        else if (keysToD4wn && m != nullptr && (m->message == WM_KEYDOWN || m->message == WM_KEYUP) && isKeysLetter (m->wParam)
                 && m->hwnd != nullptr && ! isTextBox (m->hwnd)
                 && (HINSTANCE) GetWindowLongPtrW (m->hwnd, GWLP_HINSTANCE) != GetModuleHandleW (nullptr)
                 && (GetKeyState (VK_CONTROL) & 0x8000) == 0 && (GetKeyState (VK_MENU) & 0x8000) == 0)
            m->message = WM_NULL;   /* D4WN plays the note itself (it reads the keys), the plugin's shortcut stays quiet */
        else if (m != nullptr && m->message == WM_KEYUP && m->wParam == VK_SPACE && m->hwnd != nullptr && ! isTextBox (m->hwnd)
                 && (HINSTANCE) GetWindowLongPtrW (m->hwnd, GWLP_HINSTANCE) != GetModuleHandleW (nullptr))
            m->message = WM_NULL;
    }
    return CallNextHookEx (hook, code, wp, lp);
}

/* the second way, for plugins whose window never lets the key through the message queue (a docked HERZRASEN that
   holds the focus): D4WN looks at the key itself, 60 times a second. While D4WN is in front and the focus sits in a
   window of another module (a plugin, not a text box), a fresh press of SPACE that the hook did not see plays. */
void pollPluginSpace()
{
    const SHORT st = GetAsyncKeyState (VK_SPACE);
    static bool wasDown = false;
    const bool down = (st & 0x8000) != 0;
    const bool fresh = down && ! wasDown;
    wasDown = down;
    if (! fresh || ! spaceAction) return;
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    GetWindowThreadProcessId (fg, &pid);
    if (pid != GetCurrentProcessId()) return;
    GUITHREADINFO gi { sizeof (GUITHREADINFO) };
    HWND focus = GetGUIThreadInfo (0, &gi) ? gi.hwndFocus : GetFocus();
    if (focus == nullptr || isTextBox (focus)) return;
    if ((HINSTANCE) GetWindowLongPtrW (focus, GWLP_HINSTANCE) == GetModuleHandleW (nullptr)) return;   /* D4WN's own: JUCE has it */
    if ((GetKeyState (VK_CONTROL) & 0x8000) != 0 || (GetKeyState (VK_MENU) & 0x8000) != 0) return;
    if (GetTickCount64() - lastHookSpace < 250) return;   /* the hook had it already */
    lastHookSpace = GetTickCount64();
    spaceAction();
}

void keysToD4wnOnly (bool on) { keysToD4wn = on; }

void installPluginSpaceHook (std::function<void()> action)
{
    spaceAction = std::move (action);
    if (hook == nullptr) hook = SetWindowsHookExW (WH_GETMESSAGE, getMsg, nullptr, GetCurrentThreadId());
}
void removePluginSpaceHook()
{
    if (hook != nullptr) UnhookWindowsHookEx (hook);
    hook = nullptr;
    spaceAction = nullptr;
}
#else
/* macOS / Linux: the plugin's view lives in D4WN's own window, the keys come through JUCE (PluginWindow, focus) */
void installPluginSpaceHook (std::function<void()>) {}
void keysToD4wnOnly (bool) {}   /* Mac / Linux: a plugin's panel still gets the letters */
void pollPluginSpace() {}
void removePluginSpaceHook() {}
#endif

#ifdef _WIN32
#include <cstring>
/* where it crashed, as offsets into the modules - readable later with the PDB the build keeps */
#include <string>
#include <cstdio>

/* A plugin with a copy protection runs code that lies in no file: "at 0x1b84787ff6e" and a stack that ends there say nothing. So also:
   what it wanted to do and where, what kind of memory it ran in, on which thread, and every address on its stack that lies in a module. */
static const DWORD mainThread = GetCurrentThreadId();      /* (set before main) */

template <typename Where>
static std::string crashDetails (EXCEPTION_POINTERS* ep, Where& where)
{
    std::string r; char b[300];
    auto kind = [] (DWORD64 a) -> std::string
    {
        MEMORY_BASIC_INFORMATION m {}; if (VirtualQuery ((LPCVOID) a, &m, sizeof (m)) == 0) return "no memory";
        char t[120]; std::snprintf (t, sizeof (t), "%s %s protect 0x%lx", m.State == MEM_COMMIT ? "in use," : m.State == MEM_FREE ? "free," : "reserved,",
                                    m.Type == MEM_IMAGE ? "a module," : m.Type == MEM_MAPPED ? "mapped," : m.Type == MEM_PRIVATE ? "private," : "", (unsigned long) m.Protect);
        return t;
    };
    if (auto* e = ep->ExceptionRecord; e != nullptr && e->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && e->NumberParameters > 1)
    {
        const auto what = e->ExceptionInformation[0];
        std::snprintf (b, sizeof (b), "it wanted to %s 0x%llx (%s)\n", what == 0 ? "read" : what == 1 ? "write" : "run", (unsigned long long) e->ExceptionInformation[1], kind (e->ExceptionInformation[1]).c_str());
        r += b;
    }
    r += std::string ("thread: ") + (GetCurrentThreadId() == mainThread ? "the window's" : "another");
    using Describe = HRESULT (WINAPI*) (HANDLE, PWSTR*);
    if (auto* k = GetModuleHandleW (L"kernel32.dll"))
        if (auto describe = (Describe) (void*) GetProcAddress (k, "GetThreadDescription"))
        {
            PWSTR name = nullptr;
            if (SUCCEEDED (describe (GetCurrentThread(), &name)) && name != nullptr) { r += " \""; for (auto* c = name; *c != 0 && c - name < 60; ++c) r += *c < 127 ? (char) *c : '?'; r += "\""; LocalFree (name); }
        }
    r += "\n";
   #if defined (_M_X64) || defined (__x86_64__)
    if (auto* c = ep->ContextRecord)
    {
        r += "code: " + kind (c->Rip) + "\n";
        std::snprintf (b, sizeof (b), "rax %llx rbx %llx rcx %llx rdx %llx rsi %llx rdi %llx r8 %llx r9 %llx r10 %llx r11 %llx rsp %llx\n", c->Rax, c->Rbx, c->Rcx, c->Rdx, c->Rsi, c->Rdi, c->R8, c->R9, c->R10, c->R11, c->Rsp);
        r += b;
        MEMORY_BASIC_INFORMATION m {};
        if (VirtualQuery ((LPCVOID) c->Rsp, &m, sizeof (m)) != 0 && m.State == MEM_COMMIT)
        {
            r += "on its stack:\n";
            const auto end = (DWORD64) m.BaseAddress + m.RegionSize; int found = 0;
            for (DWORD64 a = c->Rsp & ~7ull; a + 8 <= end && a < c->Rsp + 65536 && found < 48; a += 8)
            {
                const auto v = *(const DWORD64*) a; MEMORY_BASIC_INFORMATION at {};
                if (v < 0x10000 || VirtualQuery ((LPCVOID) v, &at, sizeof (at)) == 0 || at.State != MEM_COMMIT || (at.Protect & 0xf0) == 0) continue;     /* (only what can be run) */
                std::snprintf (b, sizeof (b), "  +0x%llx: ", (unsigned long long) (a - c->Rsp)); r += b; r += where ((void*) v) + "\n"; ++found;
            }
        }
    }
   #endif
    return r;
}

/* Documents/D4WN/crash.dmp: what a debugger needs to see the moment itself. It stays on this computer, no report takes it along.
   Written on a thread of its own: the one that crashed may hold a lock, then D4WN goes without it after ten seconds. */
void windowsCrashDump (void* info, const wchar_t* file)
{
    struct Job { EXCEPTION_POINTERS* ep; DWORD thread; std::wstring file; };
    static Job job; job = { (EXCEPTION_POINTERS*) info, GetCurrentThreadId(), file };
    if (job.ep == nullptr) return;
    HANDLE t = CreateThread (nullptr, 0, [] (LPVOID) -> DWORD
    {
        using Write = BOOL (WINAPI*) (HANDLE, DWORD, HANDLE, int, void*, void*, void*);
        #pragma pack (push, 4)
        struct Packed { DWORD ThreadId; PEXCEPTION_POINTERS ExceptionPointers; BOOL ClientPointers; };      /* (as in minidumpapiset.h) */
        #pragma pack (pop)
        auto* lib = LoadLibraryW (L"dbghelp.dll"); if (lib == nullptr) return 1;
        auto write = (Write) (void*) GetProcAddress (lib, "MiniDumpWriteDump"); if (write == nullptr) return 1;
        HANDLE f = CreateFileW (job.file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr); if (f == INVALID_HANDLE_VALUE) return 1;
        Packed p { job.thread, job.ep, FALSE };
        write (GetCurrentProcess(), GetCurrentProcessId(), f, 0x40 | 0x20 | 0x1000, &p, nullptr, nullptr);      /* memory the stacks point to, unloaded modules, threads */
        CloseHandle (f); return 0;
    }, nullptr, 0, nullptr);
    if (t != nullptr) { WaitForSingleObject (t, 10000); CloseHandle (t); }
}

/* D4WN --crashtest (the Windows build): dies as a protected plugin does, in code that lies in no file */
void windowsCrashTest()
{
    static const unsigned char code[] = { 0xc6, 0x04, 0x25, 0x10, 0, 0, 0, 0x01, 0xc3 };      /* mov byte ptr [0x10], 1; ret */
    if (auto* m = VirtualAlloc (nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)) { std::memcpy (m, code, sizeof (code)); ((void (*)()) m)(); }
}

std::string windowsCrashReport (void* info)
{
    std::string r;
    char line[600];
    auto where = [&line] (void* addr) -> std::string {
        HMODULE mod = nullptr;
        char name[MAX_PATH] = {};
        if (GetModuleHandleExA (GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR) addr, &mod) && mod != nullptr)
        {
            GetModuleFileNameA (mod, name, MAX_PATH);
            const char* base = std::strrchr (name, '\\');
            std::snprintf (line, sizeof (line), "%s+0x%llx", base != nullptr ? base + 1 : name, (unsigned long long) ((char*) addr - (char*) mod));
            return line;
        }
        std::snprintf (line, sizeof (line), "0x%llx", (unsigned long long) addr);
        return line;
    };
    auto* ep = (EXCEPTION_POINTERS*) info;
    if (ep != nullptr && ep->ExceptionRecord != nullptr)
        r += "EXCEPTION 0x" + [&] { char b[32]; std::snprintf (b, sizeof (b), "%lx", (unsigned long) ep->ExceptionRecord->ExceptionCode); return std::string (b); }()
           + " at " + where (ep->ExceptionRecord->ExceptionAddress) + "\n";
    if (ep != nullptr) r += crashDetails (ep, where);
    void* frames[64] = {};
    const int n = (int) CaptureStackBackTrace (0, 64, frames, nullptr);
    for (int i = 0; i < n; ++i) r += "  " + std::to_string (i) + ": " + where (frames[i]) + "\n";
    return r;
}
#endif

#ifdef _WIN32
/* the plugin-scan helper: a plugin that crashes there must not pop up Windows' error box */
void quietCrashDialogs() { SetErrorMode (SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX); }
#endif

#ifdef _WIN32
/* the plugin's own window inside the frame it was given, in true pixels: D4WN's numbers are rounded on a screen at 150 or 200 % */
bool pluginPixels (void* window, int& w, int& h)
{
    HWND child = window != nullptr ? GetWindow ((HWND) window, GW_CHILD) : nullptr;
    RECT r {};
    if (child == nullptr || ! GetClientRect (child, &r)) return false;
    w = (int) (r.right - r.left); h = (int) (r.bottom - r.top);
    return w > 0 && h > 0;
}

/* a photo of the plugin's window (PhotoJudge.h), from the screen: there a panel drawn by the graphics card is seen too, and the plugin
   is not asked for anything. So all of it has to be on a screen (beyond the edge is black) and nothing
   may lie over it: the points of a grid have to belong to this window */
static void dumpPpm (const char* name, HDC dc, int cw, int ch, HBITMAP bmp, const uint32_t* bits)
{
    (void) dc; (void) bmp; GdiFlush();
    if (FILE* f = std::fopen (name, "wb")) { std::fprintf (f, "P6 %d %d 255\n", cw, ch); for (int i = 0; i < cw * ch; ++i) { const auto p = bits[i]; std::fputc ((int) (p >> 16) & 255, f); std::fputc ((int) (p >> 8) & 255, f); std::fputc ((int) p & 255, f); } std::fclose (f); }
}
static BOOL CALLBACK tell (HWND h, LPARAM)
{
    wchar_t c[100] {}; GetClassNameW (h, c, 99); RECT r {}; GetWindowRect (h, &r);
    std::printf ("diag:   %p parent %p class %ls  %ld %ld %ld %ld  visible %d style %lx ex %lx\n", (void*) h, (void*) GetParent (h), c, r.left, r.top, r.right, r.bottom, (int) IsWindowVisible (h), (long) GetWindowLongW (h, GWL_STYLE), (long) GetWindowLongW (h, GWL_EXSTYLE));
    return TRUE;
}
void grabDiag (void* window, int nr)
{
    auto w = (HWND) window; auto root = GetAncestor (w, GA_ROOT);
    std::printf ("diag: panel window %p, root %p\n", (void*) w, (void*) root); tell (root, 0); EnumChildWindows (root, tell, 0);
    if (auto c = GetWindow (w, GW_CHILD)) w = c;
    int k = 0;
    for (HWND h : { w, root })
    {
        RECT r {}; GetWindowRect (h, &r); const int cw = r.right - r.left, ch = r.bottom - r.top; if (cw <= 0 || ch <= 0) continue;
        BITMAPINFO bi {}; bi.bmiHeader.biSize = sizeof (BITMAPINFOHEADER); bi.bmiHeader.biWidth = cw; bi.bmiHeader.biHeight = -ch; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        void* bits = nullptr; auto scr = GetDC (nullptr); auto dc = CreateCompatibleDC (scr); auto bmp = CreateDIBSection (scr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0); SelectObject (dc, bmp);
        char n[100];
        const auto a = BitBlt (dc, 0, 0, cw, ch, scr, r.left, r.top, SRCCOPY); std::snprintf (n, 99, "diag-%d-%d-screen.ppm", nr, k); dumpPpm (n, dc, cw, ch, bmp, (uint32_t*) bits);
        const auto b = PrintWindow (h, dc, 2); std::snprintf (n, 99, "diag-%d-%d-print2.ppm", nr, k); dumpPpm (n, dc, cw, ch, bmp, (uint32_t*) bits);
        const auto c = PrintWindow (h, dc, 0); std::snprintf (n, 99, "diag-%d-%d-print0.ppm", nr, k); dumpPpm (n, dc, cw, ch, bmp, (uint32_t*) bits);
        auto wdc = GetDC (h); const auto d = BitBlt (dc, 0, 0, cw, ch, wdc, 0, 0, SRCCOPY); std::snprintf (n, 99, "diag-%d-%d-window.ppm", nr, k); dumpPpm (n, dc, cw, ch, bmp, (uint32_t*) bits); ReleaseDC (h, wdc);
        std::printf ("diag: %d %d %d %d\n", a, b, c, d); ++k;
        DeleteDC (dc); DeleteObject (bmp); ReleaseDC (nullptr, scr);
    }
}

bool grabPanel (void* window, photo::Shot& s)
{
    auto w = (HWND) window;
    if (w == nullptr) return false;
    if (auto child = GetWindow (w, GW_CHILD)) w = child;
    RECT r {};
    const auto root = GetAncestor (w, GA_ROOT);
    if (! IsWindowVisible (w) || IsIconic (root) || ! GetWindowRect (w, &r)) return false;
    const int cw = (int) (r.right - r.left), ch = (int) (r.bottom - r.top);
    if (cw < 40 || ch < 24 || cw > 8000 || ch > 8000) return false;
    for (int j = 0; j < 7; ++j)
        for (int i = 0; i < 9; ++i)
        {
            const POINT at { r.left + 3 + (cw - 7) * i / 8, r.top + 3 + (ch - 7) * j / 6 };
            const auto there = WindowFromPoint (at);
            if (MonitorFromPoint (at, MONITOR_DEFAULTTONULL) == nullptr || there == nullptr || GetAncestor (there, GA_ROOT) != root) return false;
        }
    BITMAPINFO bi {}; bi.bmiHeader.biSize = sizeof (BITMAPINFOHEADER); bi.bmiHeader.biWidth = cw; bi.bmiHeader.biHeight = -ch; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    bool good = false;
    if (auto screen = GetDC (nullptr))
    {
        void* bits = nullptr;
        auto dc = CreateCompatibleDC (screen);
        auto bmp = CreateDIBSection (screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (dc != nullptr && bmp != nullptr && bits != nullptr)
        {
            auto old = SelectObject (dc, bmp);
            if (BitBlt (dc, 0, 0, cw, ch, screen, r.left, r.top, SRCCOPY))
            {
                GdiFlush();
                s.w = cw; s.h = ch;
                s.px.assign ((const uint32_t*) bits, (const uint32_t*) bits + (size_t) cw * (size_t) ch);
                for (auto& p : s.px) p |= 0xff000000u;
                good = true;
            }
            SelectObject (dc, old);
        }
        if (bmp != nullptr) DeleteObject (bmp);
        if (dc != nullptr) DeleteDC (dc);
        ReleaseDC (nullptr, screen);
    }
    return good;
}
#endif
