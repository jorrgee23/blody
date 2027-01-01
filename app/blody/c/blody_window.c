#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include <stdint.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

extern void *blood_win_hwnd_for_host(uint64_t host);
extern uint64_t blood_ui_toggle_fullscreen(uint64_t host);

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

static HWND blody_resolve_hwnd(uint64_t host) {
    if (host != 0u) {
        HWND h = (HWND)blood_win_hwnd_for_host(host);
        if (h != NULL) {
            return h;
        }
    }
    return blody_find_hwnd();
}

uint64_t blody_win_prepare_platform(void) {
    return 1u;
}

uint64_t blody_win_has_native(void) {
    return 1u;
}

uint64_t blody_win_has_os_chrome(void) {
    return 1u;
}

uint64_t blody_win_minimize(uint64_t host) {
    HWND hwnd = blody_resolve_hwnd(host);
    if (hwnd == NULL) {
        return 0u;
    }
    if (host != 0u && (((DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_OVERLAPPEDWINDOW) == 0u)) {
        (void)blood_ui_toggle_fullscreen(host);
    }
    ShowWindow(hwnd, SW_MINIMIZE);
    return 1u;
}

uint64_t blody_win_toggle_maximize(uint64_t host) {
    HWND hwnd = blody_resolve_hwnd(host);
    if (hwnd == NULL) {
        return 0u;
    }
    if (host != 0u && (((DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_OVERLAPPEDWINDOW) == 0u)) {
        (void)blood_ui_toggle_fullscreen(host);
        return 1u;
    }
    ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE);
    return 1u;
}

#else

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static int str_contains_ci(const char *hay, const char *needle) {
    if (hay == NULL || needle == NULL || needle[0] == '\0') {
        return 0;
    }
    size_t nlen = strlen(needle);
    for (const char *p = hay; *p != '\0'; p++) {
        size_t i = 0;
        while (i < nlen && p[i] != '\0' &&
               tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) {
            i++;
        }
        if (i == nlen) {
            return 1;
        }
    }
    return 0;
}

static int desktop_lacks_wayland_ssd(void) {
    const char *vars[2] = {
        getenv("XDG_CURRENT_DESKTOP"),
        getenv("DESKTOP_SESSION")
    };
    const char *names[6] = {
        "gnome", "ubuntu", "pop", "pantheon", "budgie", "cinnamon"
    };
    for (int v = 0; v < 2; v++) {
        if (vars[v] == NULL || vars[v][0] == '\0') {
            continue;
        }
        for (int n = 0; n < 6; n++) {
            if (str_contains_ci(vars[v], names[n])) {
                return 1;
            }
        }
    }
    return 0;
}

uint64_t blody_win_prepare_platform(void) {
    const char *force_wl = getenv("BLODY_FORCE_WAYLAND");
    if (force_wl != NULL && strcmp(force_wl, "1") == 0) {
        return 0u;
    }
    const char *wl = getenv("WAYLAND_DISPLAY");
    const char *x11 = getenv("DISPLAY");
    if (wl != NULL && wl[0] != '\0' && x11 != NULL && x11[0] != '\0' &&
        desktop_lacks_wayland_ssd()) {
        unsetenv("WAYLAND_DISPLAY");
        return 1u;
    }
    return 0u;
}

uint64_t blody_win_has_native(void) {
    return 0u;
}

uint64_t blody_win_has_os_chrome(void) {
    const char *wl = getenv("WAYLAND_DISPLAY");
    const char *x11 = getenv("DISPLAY");
    if ((wl == NULL || wl[0] == '\0') && x11 != NULL && x11[0] != '\0') {
        return 1u;
    }
    if (wl != NULL && wl[0] != '\0' && !desktop_lacks_wayland_ssd()) {
        return 1u;
    }
    return 0u;
}

uint64_t blody_win_minimize(uint64_t host) {
    (void)host;
    return 0u;
}

uint64_t blody_win_toggle_maximize(uint64_t host) {
    (void)host;
    return 0u;
}

#endif
