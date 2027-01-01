#include <stdint.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static BOOL CALLBACK find_main_hwnd_cb(HWND hwnd, LPARAM lparam) {
    if (IsWindowVisible(hwnd) && GetWindow(hwnd, GW_OWNER) == NULL) {
        *(HWND *)lparam = hwnd;
        return FALSE;
    }
    return TRUE;
}

static HWND blody_find_hwnd(void) {
    HWND active = GetActiveWindow();
    if (active != NULL) {
        return active;
    }
    HWND found = NULL;
    EnumThreadWindows(GetCurrentThreadId(), find_main_hwnd_cb, (LPARAM)&found);
    return found;
}

uint64_t blody_win_has_native(void) {
    return 1u;
}

uint64_t blody_win_minimize(void) {
    HWND hwnd = blody_find_hwnd();
    if (hwnd == NULL) {
        return 0u;
    }
    ShowWindow(hwnd, SW_MINIMIZE);
    return 1u;
}

uint64_t blody_win_toggle_maximize(void) {
    HWND hwnd = blody_find_hwnd();
    if (hwnd == NULL) {
        return 0u;
    }
    ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE);
    return 1u;
}

#else

uint64_t blody_win_has_native(void) {
    return 0u;
}

uint64_t blody_win_minimize(void) {
    return 0u;
}

uint64_t blody_win_toggle_maximize(void) {
    return 0u;
}

#endif
