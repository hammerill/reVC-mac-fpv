// libfpv-VC.asi: a thin loader around libfpv-VC.core.dll, the mod itself. It
// owns the log, the game-loop hooks and the game window's message hook, and
// reloads the core when a new build is deployed (the file's timestamp
// changes), so the game needn't restart. The core is loaded from a copy so the
// build can overwrite the original. Vice City runs its game logic, rendering
// and window messages on one thread, so the core is only ever entered from
// here and from the hooks it installs itself (it removes them before
// unloading).
#include <windows.h>

#include <string>

#include "log.h"
#include "patch.h"
#include "paths.h"
#include "vc_win.h"

namespace {

using CoreFn = void (*)();
// A window message for the core: true when the game must not see it.
using CoreWndProc = int (*)(HWND, UINT, WPARAM, LPARAM);

HMODULE g_core = nullptr;
CoreFn g_core_tick = nullptr;
CoreFn g_core_unload = nullptr;
CoreFn g_core_menu_tick = nullptr;
CoreWndProc g_core_wndproc = nullptr;
FILETIME g_core_time{};
uintptr_t g_game_process = 0;  // CGame::Process, or another mod's hook of it
uintptr_t g_update_pads = 0;   // CPad::UpdatePads in the menus
HWND g_window = nullptr;
WNDPROC g_game_wndproc = nullptr;

std::string core_path() { return paths::library_dir() + "\\libfpv-VC.core.dll"; }
std::string live_copy_path() { return paths::library_dir() + "\\libfpv-VC.core.live.dll"; }

bool core_changed() {
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExA(core_path().c_str(), GetFileExInfoStandard, &data)) return false;
    if (CompareFileTime(&data.ftLastWriteTime, &g_core_time) == 0) return false;
    g_core_time = data.ftLastWriteTime;
    return true;
}

void unload_core() {
    if (!g_core) return;
    if (g_core_unload) g_core_unload();
    g_core_wndproc = nullptr;
    FreeLibrary(g_core);
    g_core = nullptr;
    g_core_tick = g_core_unload = g_core_menu_tick = nullptr;
}

void load_core() {
    unload_core();
    if (!CopyFileA(core_path().c_str(), live_copy_path().c_str(), FALSE)) {
        Log("loader: cannot copy the core (error %lu)", GetLastError());
        return;
    }
    g_core = LoadLibraryA(live_copy_path().c_str());
    if (!g_core) {
        Log("loader: cannot load %s (error %lu)", live_copy_path().c_str(), GetLastError());
        return;
    }
    auto get = [](const char *name) { return reinterpret_cast<void *>(GetProcAddress(g_core, name)); };
    g_core_tick = reinterpret_cast<CoreFn>(get("revc_fpv_core_tick"));
    g_core_unload = reinterpret_cast<CoreFn>(get("revc_fpv_core_unload"));
    g_core_menu_tick = reinterpret_cast<CoreFn>(get("revc_fpv_core_menu_tick"));
    g_core_wndproc = reinterpret_cast<CoreWndProc>(get("revc_fpv_core_wndproc"));
    Log("loader: core loaded (tick %p)", reinterpret_cast<void *>(g_core_tick));
}

// Every message of the game's window passes the core first: keys for libfpv
// and the mod, and none for the game while the overlay types. Lives here, not
// in the core, so a core reload never leaves the window pointing at freed code.
LRESULT CALLBACK wndproc_hook(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (g_core_wndproc && g_core_wndproc(hwnd, msg, wp, lp)) return 0;
    return CallWindowProcA(g_game_wndproc, hwnd, msg, wp, lp);
}

void hook_window() {
    if (g_window) return;
    HWND window = static_cast<HWND>(vc::win::game_window());
    if (!window) return;
    g_window = window;
    g_game_wndproc = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrA(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&wndproc_hook)));
    Log("loader: window %p hooked", static_cast<void *>(window));
}

void poll_core() {
    hook_window();
    static int poll = 0;
    if (poll++ % 30 == 0 && core_changed()) load_core();
}

// Replaces Idle's call to CGame::Process: the world has just been updated
// (including TheCamera), nothing of this frame is rendered yet.
void __cdecl game_process_hook() {
    reinterpret_cast<void(__cdecl *)()>(g_game_process)();
    poll_core();
    if (g_core_tick) g_core_tick();
}

// FrontendIdle's CPad::UpdatePads: the menus' frame (before a game is loaded,
// and in the pause menu).
void __cdecl update_pads_hook() {
    reinterpret_cast<void(__cdecl *)()>(g_update_pads)();
    poll_core();
    if (g_core_menu_tick) g_core_menu_tick();
}

}  // namespace

// libfpv's log callback lives here, not in the core, because libfpv keeps
// calling it from its own threads across core reloads.
extern "C" __declspec(dllexport) void revc_fpv_libfpv_log(void *, int level, const char *message) {
    static const char *names[] = {"debug", "info", "warn", "error"};
    Log("libfpv %s: %s", names[level & 3], message);
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        Log("libfpv-VC attached from %s", paths::library_dir().c_str());
        if (!patch::is_vc_10()) {
            Log("loader: this gta-vc.exe is not version 1.0; the mod stays off");
            return TRUE;
        }
        g_game_process = patch::redirect_call(vc::win::kIdleGameProcess.site, vc::win::kIdleGameProcess.fn,
                                              reinterpret_cast<void *>(&game_process_hook));
        g_update_pads = patch::redirect_call(vc::win::kFrontendUpdatePads.site, vc::win::kFrontendUpdatePads.fn,
                                             reinterpret_cast<void *>(&update_pads_hook));
        if (g_game_process && g_update_pads) Log("loader: game loop and menu loop hooked");
    }
    return TRUE;
}
