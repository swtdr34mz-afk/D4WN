/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* Space is PLAY even when a plugin's panel has the keyboard. On Windows a plugin's editor is a native window of the
 * plugin's own DLL: the key goes straight to it and D4WN never hears it. A message hook on D4WN's own thread sees
 * every key first: a Space meant for a plugin window (made by another module, not a text box) becomes PLAY. */
#include <functional>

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
