#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Command IDs returned by blody_media_poll */
#define BL_MEDIA_NONE 0
#define BL_MEDIA_PLAY 1
#define BL_MEDIA_PAUSE 2
#define BL_MEDIA_PLAYPAUSE 3
#define BL_MEDIA_NEXT 4
#define BL_MEDIA_PREV 5
#define BL_MEDIA_STOP 6
#define BL_MEDIA_SEEK_REL 7
#define BL_MEDIA_SEEK_ABS 8

#define BL_CMD_CAP 32

typedef struct BlMediaCmd {
    int32_t kind;
    int64_t arg_ms;
} BlMediaCmd;

static void copy_str_safe(char *dst, size_t cap, const char *src, size_t len) {
    if (cap == 0) return;
    if (!src || len == 0) {
        dst[0] = '\0';
        return;
    }
    size_t n = (len < cap - 1) ? len : (cap - 1);
    memcpy(dst, src, n);
    dst[n] = '\0';
}

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static CRITICAL_SECTION g_lock;
static int g_lock_init = 0;
static BlMediaCmd g_cmds[BL_CMD_CAP];
static size_t g_cmd_r = 0, g_cmd_w = 0, g_cmd_n = 0;

static HANDLE g_thread = NULL;
static DWORD g_thread_id = 0;
static volatile LONG g_running = 0;
static HWND g_hwnd = NULL;

static void push_cmd(int32_t kind, int64_t arg_ms) {
    if (!g_lock_init) return;
    EnterCriticalSection(&g_lock);
    if (g_cmd_n < BL_CMD_CAP) {
        g_cmds[g_cmd_w].kind = kind;
        g_cmds[g_cmd_w].arg_ms = arg_ms;
        g_cmd_w = (g_cmd_w + 1) % BL_CMD_CAP;
        g_cmd_n++;
    }
    LeaveCriticalSection(&g_lock);
}

#define HK_PLAYPAUSE 1001
#define HK_NEXT 1002
#define HK_PREV 1003
#define HK_STOP 1004
#define WM_BLODY_UPDATE (WM_USER + 42)
#define WM_BLODY_QUIT (WM_USER + 43)

static char g_title[256];
static char g_artist[256];
static char g_album[256];
static char g_art_url[512];
static char g_last_art_url[512];
static uint64_t g_duration_ms = 0;
static uint64_t g_position_ms = 0;
static uint32_t g_playing = 0;

/* Minimal WinRT SMTC vtable definitions for pure-C compilation without C++/WinRT */
typedef void *BlHSTRING;
typedef struct BlEventRegistrationToken { int64_t value; } BlEventRegistrationToken;
typedef struct BlTimeSpan { int64_t Duration; } BlTimeSpan; /* 100-ns units */

typedef struct BlGUID {
    uint32_t Data1;
    uint16_t Data2;
    uint16_t Data3;
    uint8_t Data4[8];
} BlGUID;

static const BlGUID IID_IUnknown_Bl = {
    0x00000000, 0x0000, 0x0000, {0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}
};
static const BlGUID IID_IAgileObject_Bl = {
    0x94ea2b94, 0xe9cc, 0x49e0, {0xc0, 0xff, 0xee, 0x64, 0xca, 0x8f, 0x5b, 0x90}
};
static const BlGUID IID_ISystemMediaTransportControlsInterop = {
    0xddb0472d, 0xc911, 0x4a1f, {0x86, 0xd9, 0xdc, 0x3d, 0x71, 0xa9, 0x5f, 0x5a}
};
static const BlGUID IID_ISystemMediaTransportControls = {
    0x99fa3ff4, 0x1742, 0x42a6, {0x90, 0x2e, 0x08, 0x7d, 0x41, 0xf9, 0x65, 0xec}
};
static const BlGUID IID_ISystemMediaTransportControls2 = {
    0xea98d2f6, 0x7f3c, 0x4af2, {0xa5, 0x86, 0x72, 0x88, 0x98, 0x08, 0xef, 0xb1}
};
static const BlGUID IID_ISystemMediaTransportControlsTimelineProperties = {
    0x5125316a, 0xc3a2, 0x475b, {0x85, 0x07, 0x93, 0x53, 0x4d, 0xc8, 0x8f, 0x15}
};
static const BlGUID IID_IMusicDisplayProperties2 = {
    0x00368462, 0x97d3, 0x44b9, {0xb0, 0x0f, 0x00, 0x8a, 0xfc, 0xef, 0xaf, 0x18}
};
static const BlGUID IID_IUriRuntimeClassFactory = {
    0x44a9796f, 0x723e, 0x4fdf, {0xa2, 0x18, 0x03, 0x3e, 0x75, 0xb0, 0xc0, 0x84}
};
static const BlGUID IID_IRandomAccessStreamReferenceStatics = {
    0x857309dc, 0x3fbf, 0x4e7d, {0x98, 0x6f, 0xef, 0x3b, 0x1a, 0x07, 0xa9, 0x64}
};
/* TypedEventHandler<SystemMediaTransportControls, SystemMediaTransportControlsButtonPressedEventArgs> */
static const BlGUID IID_SmtcButtonPressedHandler = {
    0x0557e996, 0x7b23, 0x5bae, {0xaa, 0x81, 0xea, 0x0d, 0x67, 0x11, 0x43, 0xa4}
};
/* TypedEventHandler<SystemMediaTransportControls, PlaybackPositionChangeRequestedEventArgs> */
static const BlGUID IID_SmtcPositionChangeHandler = {
    0x44e34f15, 0xbdc0, 0x50a7, {0xac, 0xe4, 0x39, 0xe9, 0x1f, 0xb7, 0x53, 0xf1}
};

typedef int32_t (STDMETHODCALLTYPE *FnRoInit)(int);
typedef int32_t (STDMETHODCALLTYPE *FnRoGetActFactory)(BlHSTRING, const BlGUID *, void **);
typedef int32_t (STDMETHODCALLTYPE *FnRoActivateInstance)(BlHSTRING, void **);
typedef int32_t (STDMETHODCALLTYPE *FnWinCreateStr)(const wchar_t *, uint32_t, BlHSTRING *);
typedef int32_t (STDMETHODCALLTYPE *FnWinDeleteStr)(BlHSTRING);

typedef struct BlIUnknownVtbl {
    int32_t (STDMETHODCALLTYPE *QueryInterface)(void *This, const BlGUID *riid, void **ppv);
    uint32_t (STDMETHODCALLTYPE *AddRef)(void *This);
    uint32_t (STDMETHODCALLTYPE *Release)(void *This);
} BlIUnknownVtbl;
typedef struct BlIUnknown { BlIUnknownVtbl *lpVtbl; } BlIUnknown;

typedef struct BlSmtcInteropVtbl {
    int32_t (STDMETHODCALLTYPE *QueryInterface)(void *, const BlGUID *, void **);
    uint32_t (STDMETHODCALLTYPE *AddRef)(void *);
    uint32_t (STDMETHODCALLTYPE *Release)(void *);
    int32_t (STDMETHODCALLTYPE *GetIids)(void *, uint32_t *, void **);
    int32_t (STDMETHODCALLTYPE *GetRuntimeClassName)(void *, BlHSTRING *);
    int32_t (STDMETHODCALLTYPE *GetTrustLevel)(void *, int32_t *);
    int32_t (STDMETHODCALLTYPE *GetForWindow)(void *, HWND appWindow, const BlGUID *riid, void **mediaTransportControl);
} BlSmtcInteropVtbl;
typedef struct BlSmtcInterop { BlSmtcInteropVtbl *lpVtbl; } BlSmtcInterop;

typedef struct BlSmtcVtbl {
    int32_t (STDMETHODCALLTYPE *QueryInterface)(void *, const BlGUID *, void **);
    uint32_t (STDMETHODCALLTYPE *AddRef)(void *);
    uint32_t (STDMETHODCALLTYPE *Release)(void *);
    int32_t (STDMETHODCALLTYPE *GetIids)(void *, uint32_t *, void **);
    int32_t (STDMETHODCALLTYPE *GetRuntimeClassName)(void *, BlHSTRING *);
    int32_t (STDMETHODCALLTYPE *GetTrustLevel)(void *, int32_t *);
    int32_t (STDMETHODCALLTYPE *get_PlaybackStatus)(void *, int32_t *);
    int32_t (STDMETHODCALLTYPE *put_PlaybackStatus)(void *, int32_t);
    int32_t (STDMETHODCALLTYPE *get_DisplayUpdater)(void *, void **);
    int32_t (STDMETHODCALLTYPE *get_SoundLevel)(void *, int32_t *);
    int32_t (STDMETHODCALLTYPE *get_IsEnabled)(void *, uint8_t *);
    int32_t (STDMETHODCALLTYPE *put_IsEnabled)(void *, uint8_t);
    int32_t (STDMETHODCALLTYPE *get_IsPlayEnabled)(void *, uint8_t *);
    int32_t (STDMETHODCALLTYPE *put_IsPlayEnabled)(void *, uint8_t);
    int32_t (STDMETHODCALLTYPE *get_IsStopEnabled)(void *, uint8_t *);
    int32_t (STDMETHODCALLTYPE *put_IsStopEnabled)(void *, uint8_t);
    int32_t (STDMETHODCALLTYPE *get_IsPauseEnabled)(void *, uint8_t *);
    int32_t (STDMETHODCALLTYPE *put_IsPauseEnabled)(void *, uint8_t);
    int32_t (STDMETHODCALLTYPE *get_IsRecordEnabled)(void *, uint8_t *);
    int32_t (STDMETHODCALLTYPE *put_IsRecordEnabled)(void *, uint8_t);
    int32_t (STDMETHODCALLTYPE *get_IsFastForwardEnabled)(void *, uint8_t *);
    int32_t (STDMETHODCALLTYPE *put_IsFastForwardEnabled)(void *, uint8_t);
    int32_t (STDMETHODCALLTYPE *get_IsRewindEnabled)(void *, uint8_t *);
    int32_t (STDMETHODCALLTYPE *put_IsRewindEnabled)(void *, uint8_t);
    int32_t (STDMETHODCALLTYPE *get_IsPreviousEnabled)(void *, uint8_t *);
    int32_t (STDMETHODCALLTYPE *put_IsPreviousEnabled)(void *, uint8_t);
    int32_t (STDMETHODCALLTYPE *get_IsNextEnabled)(void *, uint8_t *);
    int32_t (STDMETHODCALLTYPE *put_IsNextEnabled)(void *, uint8_t);
    int32_t (STDMETHODCALLTYPE *get_IsChannelUpEnabled)(void *, uint8_t *);
    int32_t (STDMETHODCALLTYPE *put_IsChannelUpEnabled)(void *, uint8_t);
    int32_t (STDMETHODCALLTYPE *get_IsChannelDownEnabled)(void *, uint8_t *);
    int32_t (STDMETHODCALLTYPE *put_IsChannelDownEnabled)(void *, uint8_t);
    int32_t (STDMETHODCALLTYPE *add_ButtonPressed)(void *, void *handler, BlEventRegistrationToken *token);
    int32_t (STDMETHODCALLTYPE *remove_ButtonPressed)(void *, BlEventRegistrationToken token);
} BlSmtcVtbl;
typedef struct BlSmtc { BlSmtcVtbl *lpVtbl; } BlSmtc;

typedef struct BlSmtc2Vtbl {
    int32_t (STDMETHODCALLTYPE *QueryInterface)(void *, const BlGUID *, void **);
    uint32_t (STDMETHODCALLTYPE *AddRef)(void *);
    uint32_t (STDMETHODCALLTYPE *Release)(void *);
    int32_t (STDMETHODCALLTYPE *GetIids)(void *, uint32_t *, void **);
    int32_t (STDMETHODCALLTYPE *GetRuntimeClassName)(void *, BlHSTRING *);
    int32_t (STDMETHODCALLTYPE *GetTrustLevel)(void *, int32_t *);
    int32_t (STDMETHODCALLTYPE *get_PlaybackRate)(void *, double *);
    int32_t (STDMETHODCALLTYPE *put_PlaybackRate)(void *, double);
    int32_t (STDMETHODCALLTYPE *get_IsShuffleEnabled)(void *, uint8_t *);
    int32_t (STDMETHODCALLTYPE *put_IsShuffleEnabled)(void *, uint8_t);
    int32_t (STDMETHODCALLTYPE *get_AutoRepeatMode)(void *, int32_t *);
    int32_t (STDMETHODCALLTYPE *put_AutoRepeatMode)(void *, int32_t);
    int32_t (STDMETHODCALLTYPE *UpdateTimelineProperties)(void *, void *timelineProperties);
    int32_t (STDMETHODCALLTYPE *add_PlaybackPositionChangeRequested)(void *, void *handler, BlEventRegistrationToken *token);
    int32_t (STDMETHODCALLTYPE *remove_PlaybackPositionChangeRequested)(void *, BlEventRegistrationToken token);
} BlSmtc2Vtbl;
typedef struct BlSmtc2 { BlSmtc2Vtbl *lpVtbl; } BlSmtc2;

typedef struct BlTimelinePropsVtbl {
    int32_t (STDMETHODCALLTYPE *QueryInterface)(void *, const BlGUID *, void **);
    uint32_t (STDMETHODCALLTYPE *AddRef)(void *);
    uint32_t (STDMETHODCALLTYPE *Release)(void *);
    int32_t (STDMETHODCALLTYPE *GetIids)(void *, uint32_t *, void **);
    int32_t (STDMETHODCALLTYPE *GetRuntimeClassName)(void *, BlHSTRING *);
    int32_t (STDMETHODCALLTYPE *GetTrustLevel)(void *, int32_t *);
    int32_t (STDMETHODCALLTYPE *get_StartTime)(void *, BlTimeSpan *);
    int32_t (STDMETHODCALLTYPE *put_StartTime)(void *, BlTimeSpan);
    int32_t (STDMETHODCALLTYPE *get_EndTime)(void *, BlTimeSpan *);
    int32_t (STDMETHODCALLTYPE *put_EndTime)(void *, BlTimeSpan);
    int32_t (STDMETHODCALLTYPE *get_MinSeekTime)(void *, BlTimeSpan *);
    int32_t (STDMETHODCALLTYPE *put_MinSeekTime)(void *, BlTimeSpan);
    int32_t (STDMETHODCALLTYPE *get_MaxSeekTime)(void *, BlTimeSpan *);
    int32_t (STDMETHODCALLTYPE *put_MaxSeekTime)(void *, BlTimeSpan);
    int32_t (STDMETHODCALLTYPE *get_Position)(void *, BlTimeSpan *);
    int32_t (STDMETHODCALLTYPE *put_Position)(void *, BlTimeSpan);
} BlTimelinePropsVtbl;
typedef struct BlTimelineProps { BlTimelinePropsVtbl *lpVtbl; } BlTimelineProps;

typedef struct BlUpdaterVtbl {
    int32_t (STDMETHODCALLTYPE *QueryInterface)(void *, const BlGUID *, void **);
    uint32_t (STDMETHODCALLTYPE *AddRef)(void *);
    uint32_t (STDMETHODCALLTYPE *Release)(void *);
    int32_t (STDMETHODCALLTYPE *GetIids)(void *, uint32_t *, void **);
    int32_t (STDMETHODCALLTYPE *GetRuntimeClassName)(void *, BlHSTRING *);
    int32_t (STDMETHODCALLTYPE *GetTrustLevel)(void *, int32_t *);
    int32_t (STDMETHODCALLTYPE *get_Type)(void *, int32_t *);
    int32_t (STDMETHODCALLTYPE *put_Type)(void *, int32_t);
    int32_t (STDMETHODCALLTYPE *get_AppMediaId)(void *, BlHSTRING *);
    int32_t (STDMETHODCALLTYPE *put_AppMediaId)(void *, BlHSTRING);
    int32_t (STDMETHODCALLTYPE *get_Thumbnail)(void *, void **);
    int32_t (STDMETHODCALLTYPE *put_Thumbnail)(void *, void *);
    int32_t (STDMETHODCALLTYPE *get_MusicProperties)(void *, void **);
    int32_t (STDMETHODCALLTYPE *get_VideoProperties)(void *, void **);
    int32_t (STDMETHODCALLTYPE *get_ImageProperties)(void *, void **);
    int32_t (STDMETHODCALLTYPE *CopyFromFileAsync)(void *, int32_t, void *, void **);
    int32_t (STDMETHODCALLTYPE *ClearAll)(void *);
    int32_t (STDMETHODCALLTYPE *Update)(void *);
} BlUpdaterVtbl;
typedef struct BlUpdater { BlUpdaterVtbl *lpVtbl; } BlUpdater;

typedef struct BlMusicPropsVtbl {
    int32_t (STDMETHODCALLTYPE *QueryInterface)(void *, const BlGUID *, void **);
    uint32_t (STDMETHODCALLTYPE *AddRef)(void *);
    uint32_t (STDMETHODCALLTYPE *Release)(void *);
    int32_t (STDMETHODCALLTYPE *GetIids)(void *, uint32_t *, void **);
    int32_t (STDMETHODCALLTYPE *GetRuntimeClassName)(void *, BlHSTRING *);
    int32_t (STDMETHODCALLTYPE *GetTrustLevel)(void *, int32_t *);
    int32_t (STDMETHODCALLTYPE *get_Title)(void *, BlHSTRING *);
    int32_t (STDMETHODCALLTYPE *put_Title)(void *, BlHSTRING);
    int32_t (STDMETHODCALLTYPE *get_AlbumArtist)(void *, BlHSTRING *);
    int32_t (STDMETHODCALLTYPE *put_AlbumArtist)(void *, BlHSTRING);
    int32_t (STDMETHODCALLTYPE *get_Artist)(void *, BlHSTRING *);
    int32_t (STDMETHODCALLTYPE *put_Artist)(void *, BlHSTRING);
} BlMusicPropsVtbl;
typedef struct BlMusicProps { BlMusicPropsVtbl *lpVtbl; } BlMusicProps;

typedef struct BlMusicProps2Vtbl {
    int32_t (STDMETHODCALLTYPE *QueryInterface)(void *, const BlGUID *, void **);
    uint32_t (STDMETHODCALLTYPE *AddRef)(void *);
    uint32_t (STDMETHODCALLTYPE *Release)(void *);
    int32_t (STDMETHODCALLTYPE *GetIids)(void *, uint32_t *, void **);
    int32_t (STDMETHODCALLTYPE *GetRuntimeClassName)(void *, BlHSTRING *);
    int32_t (STDMETHODCALLTYPE *GetTrustLevel)(void *, int32_t *);
    int32_t (STDMETHODCALLTYPE *get_AlbumTitle)(void *, BlHSTRING *);
    int32_t (STDMETHODCALLTYPE *put_AlbumTitle)(void *, BlHSTRING);
} BlMusicProps2Vtbl;
typedef struct BlMusicProps2 { BlMusicProps2Vtbl *lpVtbl; } BlMusicProps2;

typedef struct BlUriFactoryVtbl {
    int32_t (STDMETHODCALLTYPE *QueryInterface)(void *, const BlGUID *, void **);
    uint32_t (STDMETHODCALLTYPE *AddRef)(void *);
    uint32_t (STDMETHODCALLTYPE *Release)(void *);
    int32_t (STDMETHODCALLTYPE *GetIids)(void *, uint32_t *, void **);
    int32_t (STDMETHODCALLTYPE *GetRuntimeClassName)(void *, BlHSTRING *);
    int32_t (STDMETHODCALLTYPE *GetTrustLevel)(void *, int32_t *);
    int32_t (STDMETHODCALLTYPE *CreateUri)(void *, BlHSTRING uri, void **instance);
} BlUriFactoryVtbl;
typedef struct BlUriFactory { BlUriFactoryVtbl *lpVtbl; } BlUriFactory;

typedef struct BlStreamRefStaticsVtbl {
    int32_t (STDMETHODCALLTYPE *QueryInterface)(void *, const BlGUID *, void **);
    uint32_t (STDMETHODCALLTYPE *AddRef)(void *);
    uint32_t (STDMETHODCALLTYPE *Release)(void *);
    int32_t (STDMETHODCALLTYPE *GetIids)(void *, uint32_t *, void **);
    int32_t (STDMETHODCALLTYPE *GetRuntimeClassName)(void *, BlHSTRING *);
    int32_t (STDMETHODCALLTYPE *GetTrustLevel)(void *, int32_t *);
    int32_t (STDMETHODCALLTYPE *CreateFromStream)(void *, void *stream, void **result);
    int32_t (STDMETHODCALLTYPE *CreateFromFile)(void *, void *file, void **result);
    int32_t (STDMETHODCALLTYPE *CreateFromUri)(void *, void *uri, void **result);
} BlStreamRefStaticsVtbl;
typedef struct BlStreamRefStatics { BlStreamRefStaticsVtbl *lpVtbl; } BlStreamRefStatics;

typedef struct BlBtnArgsVtbl {
    int32_t (STDMETHODCALLTYPE *QueryInterface)(void *, const BlGUID *, void **);
    uint32_t (STDMETHODCALLTYPE *AddRef)(void *);
    uint32_t (STDMETHODCALLTYPE *Release)(void *);
    int32_t (STDMETHODCALLTYPE *GetIids)(void *, uint32_t *, void **);
    int32_t (STDMETHODCALLTYPE *GetRuntimeClassName)(void *, BlHSTRING *);
    int32_t (STDMETHODCALLTYPE *GetTrustLevel)(void *, int32_t *);
    int32_t (STDMETHODCALLTYPE *get_Button)(void *, int32_t *);
} BlBtnArgsVtbl;
typedef struct BlBtnArgs { BlBtnArgsVtbl *lpVtbl; } BlBtnArgs;

typedef struct BlPosArgsVtbl {
    int32_t (STDMETHODCALLTYPE *QueryInterface)(void *, const BlGUID *, void **);
    uint32_t (STDMETHODCALLTYPE *AddRef)(void *);
    uint32_t (STDMETHODCALLTYPE *Release)(void *);
    int32_t (STDMETHODCALLTYPE *GetIids)(void *, uint32_t *, void **);
    int32_t (STDMETHODCALLTYPE *GetRuntimeClassName)(void *, BlHSTRING *);
    int32_t (STDMETHODCALLTYPE *GetTrustLevel)(void *, int32_t *);
    int32_t (STDMETHODCALLTYPE *get_RequestedPlaybackPosition)(void *, BlTimeSpan *);
} BlPosArgsVtbl;
typedef struct BlPosArgs { BlPosArgsVtbl *lpVtbl; } BlPosArgs;

static int guid_eq(const BlGUID *a, const BlGUID *b) {
    return memcmp(a, b, sizeof(BlGUID)) == 0;
}

typedef struct BlBtnHandler {
    void *lpVtbl;
    volatile LONG refs;
} BlBtnHandler;

static int32_t STDMETHODCALLTYPE bh_qi(void *This, const BlGUID *riid, void **ppv) {
    if (guid_eq(riid, &IID_IUnknown_Bl) ||
        guid_eq(riid, &IID_IAgileObject_Bl) ||
        guid_eq(riid, &IID_SmtcButtonPressedHandler)) {
        *ppv = This;
        InterlockedIncrement(&((BlBtnHandler *)This)->refs);
        return 0;
    }
    *ppv = NULL;
    return (int32_t)0x80004002u; /* E_NOINTERFACE */
}
static uint32_t STDMETHODCALLTYPE bh_addref(void *This) {
    return (uint32_t)InterlockedIncrement(&((BlBtnHandler *)This)->refs);
}
static uint32_t STDMETHODCALLTYPE bh_release(void *This) {
    return (uint32_t)InterlockedDecrement(&((BlBtnHandler *)This)->refs);
}
static int32_t STDMETHODCALLTYPE bh_invoke(void *This, void *sender, void *args) {
    (void)This;
    (void)sender;
    if (!args) return 0;
    int32_t btn = -1;
    ((BlBtnArgs *)args)->lpVtbl->get_Button(args, &btn);
    /* SystemMediaTransportControlsButton: Play=0, Pause=1, Stop=2, Record=3, FastForward=4, Rewind=5, Next=6, Previous=7 */
    if (btn == 0) push_cmd(BL_MEDIA_PLAY, 0);
    else if (btn == 1) push_cmd(BL_MEDIA_PAUSE, 0);
    else if (btn == 2) push_cmd(BL_MEDIA_STOP, 0);
    else if (btn == 4) push_cmd(BL_MEDIA_SEEK_REL, 10000);
    else if (btn == 5) push_cmd(BL_MEDIA_SEEK_REL, -10000);
    else if (btn == 6) push_cmd(BL_MEDIA_NEXT, 0);
    else if (btn == 7) push_cmd(BL_MEDIA_PREV, 0);
    return 0;
}

static int32_t STDMETHODCALLTYPE ph_qi(void *This, const BlGUID *riid, void **ppv) {
    if (guid_eq(riid, &IID_IUnknown_Bl) ||
        guid_eq(riid, &IID_IAgileObject_Bl) ||
        guid_eq(riid, &IID_SmtcPositionChangeHandler)) {
        *ppv = This;
        InterlockedIncrement(&((BlBtnHandler *)This)->refs);
        return 0;
    }
    *ppv = NULL;
    return (int32_t)0x80004002u;
}
static int32_t STDMETHODCALLTYPE ph_invoke(void *This, void *sender, void *args) {
    (void)This;
    (void)sender;
    if (!args) return 0;
    BlTimeSpan ts = {0};
    if (((BlPosArgs *)args)->lpVtbl->get_RequestedPlaybackPosition(args, &ts) == 0 && ts.Duration >= 0) {
        push_cmd(BL_MEDIA_SEEK_ABS, ts.Duration / 10000LL);
    }
    return 0;
}

typedef struct BlBtnHandlerVtbl {
    int32_t (STDMETHODCALLTYPE *QueryInterface)(void *, const BlGUID *, void **);
    uint32_t (STDMETHODCALLTYPE *AddRef)(void *);
    uint32_t (STDMETHODCALLTYPE *Release)(void *);
    int32_t (STDMETHODCALLTYPE *Invoke)(void *, void *, void *);
} BlBtnHandlerVtbl;

static BlBtnHandlerVtbl g_bh_vtbl = { bh_qi, bh_addref, bh_release, bh_invoke };
static BlBtnHandler g_bh = { &g_bh_vtbl, 1 };
static BlBtnHandlerVtbl g_ph_vtbl = { ph_qi, bh_addref, bh_release, ph_invoke };
static BlBtnHandler g_ph = { &g_ph_vtbl, 1 };

static BlSmtc *g_smtc = NULL;
static BlSmtc2 *g_smtc2 = NULL;
static BlUpdater *g_updater = NULL;
static BlUriFactory *g_uri_factory = NULL;
static BlStreamRefStatics *g_stream_statics = NULL;
static HMODULE g_combase = NULL;
static void (STDMETHODCALLTYPE *g_ro_uninit)(void) = NULL;
static FnRoActivateInstance g_ro_activate = NULL;
static FnWinCreateStr g_win_create_str = NULL;
static FnWinDeleteStr g_win_delete_str = NULL;
static BlEventRegistrationToken g_btn_tok = {0};
static BlEventRegistrationToken g_pos_tok = {0};

static BlHSTRING make_hstr_utf8(const char *s) {
    if (!g_win_create_str || !s) return NULL;
    wchar_t wbuf[512];
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, wbuf, 512);
    if (n <= 0) return NULL;
    BlHSTRING hs = NULL;
    if (g_win_create_str(wbuf, (uint32_t)(n - 1), &hs) != 0) return NULL;
    return hs;
}

static void update_smtc_thumbnail(const char *art_url) {
    if (!g_updater || !g_uri_factory || !g_stream_statics || !art_url || !art_url[0]) return;
    if (strncmp(art_url, "http://", 7) != 0 && strncmp(art_url, "https://", 8) != 0) return;
    BlHSTRING hurl = make_hstr_utf8(art_url);
    if (!hurl) return;
    void *uri_obj = NULL;
    if (g_uri_factory->lpVtbl->CreateUri(g_uri_factory, hurl, &uri_obj) == 0 && uri_obj) {
        void *stream_ref = NULL;
        if (g_stream_statics->lpVtbl->CreateFromUri(g_stream_statics, uri_obj, &stream_ref) == 0 && stream_ref) {
            g_updater->lpVtbl->put_Thumbnail(g_updater, stream_ref);
            ((BlIUnknown *)stream_ref)->lpVtbl->Release(stream_ref);
        }
        ((BlIUnknown *)uri_obj)->lpVtbl->Release(uri_obj);
    }
    g_win_delete_str(hurl);
}

static void update_smtc_timeline(uint64_t duration_ms, uint64_t position_ms) {
    if (!g_smtc2 || !g_ro_activate || !g_win_create_str || !g_win_delete_str || duration_ms == 0) return;
    const wchar_t *cls_name = L"Windows.Media.SystemMediaTransportControlsTimelineProperties";
    BlHSTRING cls = NULL;
    if (g_win_create_str(cls_name, (uint32_t)wcslen(cls_name), &cls) != 0) return;
    void *inst = NULL;
    int32_t hr = g_ro_activate(cls, &inst);
    g_win_delete_str(cls);
    if (hr != 0 || !inst) return;
    void *tl_raw = NULL;
    if (((BlIUnknown *)inst)->lpVtbl->QueryInterface(inst, &IID_ISystemMediaTransportControlsTimelineProperties, &tl_raw) == 0 && tl_raw) {
        BlTimelineProps *tl = (BlTimelineProps *)tl_raw;
        BlTimeSpan zero = { 0 };
        BlTimeSpan end = { (int64_t)(duration_ms * 10000ULL) };
        BlTimeSpan pos = { (int64_t)((position_ms <= duration_ms ? position_ms : duration_ms) * 10000ULL) };
        tl->lpVtbl->put_StartTime(tl, zero);
        tl->lpVtbl->put_MinSeekTime(tl, zero);
        tl->lpVtbl->put_EndTime(tl, end);
        tl->lpVtbl->put_MaxSeekTime(tl, end);
        tl->lpVtbl->put_Position(tl, pos);
        g_smtc2->lpVtbl->UpdateTimelineProperties(g_smtc2, tl_raw);
        tl->lpVtbl->Release(tl);
    }
    ((BlIUnknown *)inst)->lpVtbl->Release(inst);
}

static void apply_smtc_update(void) {
    if (!g_smtc || !g_updater) return;
    EnterCriticalSection(&g_lock);
    char t[256], a[256], al[256], art[512];
    uint64_t dur = g_duration_ms;
    uint64_t pos = g_position_ms;
    uint32_t pl = g_playing;
    memcpy(t, g_title, sizeof(t));
    memcpy(a, g_artist, sizeof(a));
    memcpy(al, g_album, sizeof(al));
    memcpy(art, g_art_url, sizeof(art));
    int art_changed = (strcmp(art, g_last_art_url) != 0);
    if (art_changed) memcpy(g_last_art_url, art, sizeof(art));
    LeaveCriticalSection(&g_lock);

    /* MediaPlaybackStatus: Stopped=2, Playing=3, Paused=4 */
    g_smtc->lpVtbl->put_PlaybackStatus(g_smtc, pl ? 3 : (t[0] ? 4 : 2));
    /* MediaPlaybackType.Music = 1 */
    g_updater->lpVtbl->put_Type(g_updater, 1);
    void *mp_raw = NULL;
    if (g_updater->lpVtbl->get_MusicProperties(g_updater, &mp_raw) == 0 && mp_raw) {
        BlMusicProps *mp = (BlMusicProps *)mp_raw;
        BlHSTRING ht = make_hstr_utf8(t);
        BlHSTRING ha = make_hstr_utf8(a);
        BlHSTRING hal = make_hstr_utf8(al);
        if (ht) { mp->lpVtbl->put_Title(mp, ht); g_win_delete_str(ht); }
        if (ha) { mp->lpVtbl->put_Artist(mp, ha); g_win_delete_str(ha); }
        if (hal) {
            void *mp2_raw = NULL;
            if (mp->lpVtbl->QueryInterface(mp, &IID_IMusicDisplayProperties2, &mp2_raw) == 0 && mp2_raw) {
                ((BlMusicProps2 *)mp2_raw)->lpVtbl->put_AlbumTitle(mp2_raw, hal);
                ((BlMusicProps2 *)mp2_raw)->lpVtbl->Release(mp2_raw);
            } else {
                mp->lpVtbl->put_AlbumArtist(mp, hal);
            }
            g_win_delete_str(hal);
        }
        mp->lpVtbl->Release(mp);
    }
    if (art_changed && art[0]) {
        update_smtc_thumbnail(art);
    }
    g_updater->lpVtbl->Update(g_updater);
    update_smtc_timeline(dur, pos);
}

static void init_smtc_for_hwnd(HWND hwnd) {
    HMODULE combase = LoadLibraryA("combase.dll");
    if (!combase) return;
    g_combase = combase;
    FnRoInit ro_init = (FnRoInit)GetProcAddress(combase, "RoInitialize");
    g_ro_uninit = (void (STDMETHODCALLTYPE *)(void))GetProcAddress(combase, "RoUninitialize");
    FnRoGetActFactory ro_factory = (FnRoGetActFactory)GetProcAddress(combase, "RoGetActivationFactory");
    g_ro_activate = (FnRoActivateInstance)GetProcAddress(combase, "RoActivateInstance");
    g_win_create_str = (FnWinCreateStr)GetProcAddress(combase, "WindowsCreateString");
    g_win_delete_str = (FnWinDeleteStr)GetProcAddress(combase, "WindowsDeleteString");
    if (!ro_init || !ro_factory || !g_win_create_str || !g_win_delete_str) {
        g_ro_uninit = NULL;
        FreeLibrary(g_combase);
        g_combase = NULL;
        return;
    }
    ro_init(1); /* RO_INIT_MULTITHREADED */

    BlHSTRING cls = NULL;
    const wchar_t *name = L"Windows.Media.SystemMediaTransportControls";
    if (g_win_create_str(name, (uint32_t)wcslen(name), &cls) != 0) return;

    void *interop_raw = NULL;
    int32_t hr = ro_factory(cls, &IID_ISystemMediaTransportControlsInterop, &interop_raw);
    g_win_delete_str(cls);
    if (hr != 0 || !interop_raw) return;

    BlSmtcInterop *interop = (BlSmtcInterop *)interop_raw;
    void *smtc_raw = NULL;
    hr = interop->lpVtbl->GetForWindow(interop, hwnd, &IID_ISystemMediaTransportControls, &smtc_raw);
    interop->lpVtbl->Release(interop);
    if (hr != 0 || !smtc_raw) return;

    g_smtc = (BlSmtc *)smtc_raw;
    g_smtc->lpVtbl->put_IsEnabled(g_smtc, 1);
    g_smtc->lpVtbl->put_IsPlayEnabled(g_smtc, 1);
    g_smtc->lpVtbl->put_IsPauseEnabled(g_smtc, 1);
    g_smtc->lpVtbl->put_IsNextEnabled(g_smtc, 1);
    g_smtc->lpVtbl->put_IsPreviousEnabled(g_smtc, 1);
    g_smtc->lpVtbl->put_IsFastForwardEnabled(g_smtc, 1);
    g_smtc->lpVtbl->put_IsRewindEnabled(g_smtc, 1);
    g_smtc->lpVtbl->put_IsStopEnabled(g_smtc, 1);
    g_smtc->lpVtbl->add_ButtonPressed(g_smtc, &g_bh, &g_btn_tok);

    void *smtc2_raw = NULL;
    if (g_smtc->lpVtbl->QueryInterface(g_smtc, &IID_ISystemMediaTransportControls2, &smtc2_raw) == 0 && smtc2_raw) {
        g_smtc2 = (BlSmtc2 *)smtc2_raw;
        g_smtc2->lpVtbl->add_PlaybackPositionChangeRequested(g_smtc2, &g_ph, &g_pos_tok);
    }

    void *upd_raw = NULL;
    if (g_smtc->lpVtbl->get_DisplayUpdater(g_smtc, &upd_raw) == 0 && upd_raw) {
        g_updater = (BlUpdater *)upd_raw;
    }

    /* Optional WinRT factories for cover thumbnails */
    const wchar_t *uri_cls_name = L"Windows.Foundation.Uri";
    BlHSTRING uri_cls = NULL;
    if (g_win_create_str(uri_cls_name, (uint32_t)wcslen(uri_cls_name), &uri_cls) == 0) {
        void *uf = NULL;
        if (ro_factory(uri_cls, &IID_IUriRuntimeClassFactory, &uf) == 0 && uf) {
            g_uri_factory = (BlUriFactory *)uf;
        }
        g_win_delete_str(uri_cls);
    }
    const wchar_t *sr_cls_name = L"Windows.Storage.Streams.RandomAccessStreamReference";
    BlHSTRING sr_cls = NULL;
    if (g_win_create_str(sr_cls_name, (uint32_t)wcslen(sr_cls_name), &sr_cls) == 0) {
        void *sf = NULL;
        if (ro_factory(sr_cls, &IID_IRandomAccessStreamReferenceStatics, &sf) == 0 && sf) {
            g_stream_statics = (BlStreamRefStatics *)sf;
        }
        g_win_delete_str(sr_cls);
    }
}

static LRESULT CALLBACK media_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_HOTKEY) {
        if (wp == HK_PLAYPAUSE) push_cmd(BL_MEDIA_PLAYPAUSE, 0);
        else if (wp == HK_NEXT) push_cmd(BL_MEDIA_NEXT, 0);
        else if (wp == HK_PREV) push_cmd(BL_MEDIA_PREV, 0);
        else if (wp == HK_STOP) push_cmd(BL_MEDIA_STOP, 0);
        return 0;
    }
    if (msg == WM_BLODY_UPDATE) {
        apply_smtc_update();
        return 0;
    }
    if (msg == WM_BLODY_QUIT) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static DWORD WINAPI media_thread_fn(LPVOID arg) {
    (void)arg;
    WNDCLASSA wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = media_wndproc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "BlodyMediaMsgWin";
    RegisterClassA(&wc);
    g_hwnd = CreateWindowExA(0, wc.lpszClassName, "BlodyMedia", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, wc.hInstance, NULL);
    if (g_hwnd) {
        RegisterHotKey(g_hwnd, HK_PLAYPAUSE, 0, VK_MEDIA_PLAY_PAUSE);
        RegisterHotKey(g_hwnd, HK_NEXT, 0, VK_MEDIA_NEXT_TRACK);
        RegisterHotKey(g_hwnd, HK_PREV, 0, VK_MEDIA_PREV_TRACK);
        RegisterHotKey(g_hwnd, HK_STOP, 0, VK_MEDIA_STOP);
        init_smtc_for_hwnd(g_hwnd);
    }

    MSG m;
    while (GetMessageA(&m, NULL, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageA(&m);
    }

    if (g_stream_statics) { g_stream_statics->lpVtbl->Release(g_stream_statics); g_stream_statics = NULL; }
    if (g_uri_factory) { g_uri_factory->lpVtbl->Release(g_uri_factory); g_uri_factory = NULL; }
    if (g_updater) { g_updater->lpVtbl->Release(g_updater); g_updater = NULL; }
    if (g_smtc2) {
        g_smtc2->lpVtbl->remove_PlaybackPositionChangeRequested(g_smtc2, g_pos_tok);
        g_smtc2->lpVtbl->Release(g_smtc2);
        g_smtc2 = NULL;
    }
    if (g_smtc) {
        g_smtc->lpVtbl->remove_ButtonPressed(g_smtc, g_btn_tok);
        g_smtc->lpVtbl->Release(g_smtc);
        g_smtc = NULL;
    }
    if (g_ro_uninit) {
        g_ro_uninit();
        g_ro_uninit = NULL;
    }
    if (g_combase) {
        FreeLibrary(g_combase);
        g_combase = NULL;
    }
    if (g_hwnd) {
        UnregisterHotKey(g_hwnd, HK_PLAYPAUSE);
        UnregisterHotKey(g_hwnd, HK_NEXT);
        UnregisterHotKey(g_hwnd, HK_PREV);
        UnregisterHotKey(g_hwnd, HK_STOP);
        DestroyWindow(g_hwnd);
        g_hwnd = NULL;
    }
    return 0;
}

uint64_t blody_media_init(void) {
    if (g_running) return 1u;
    if (!g_lock_init) {
        InitializeCriticalSection(&g_lock);
        g_lock_init = 1;
    }
    g_running = 1;
    g_thread = CreateThread(NULL, 0, media_thread_fn, NULL, 0, &g_thread_id);
    return g_thread ? 1u : 0u;
}

void blody_media_shutdown(void) {
    if (!g_running) return;
    g_running = 0;
    if (g_hwnd) PostMessageA(g_hwnd, WM_BLODY_QUIT, 0, 0);
    if (g_thread) {
        WaitForSingleObject(g_thread, 1500);
        CloseHandle(g_thread);
        g_thread = NULL;
    }
    if (g_lock_init) {
        DeleteCriticalSection(&g_lock);
        g_lock_init = 0;
    }
}

void blody_media_update(
    const char *title, size_t tlen,
    const char *artist, size_t alen,
    const char *album, size_t blen,
    const char *art_url, size_t ulen,
    uint64_t duration_ms, uint64_t position_ms, uint32_t playing
) {
    if (!g_lock_init) return;
    EnterCriticalSection(&g_lock);
    copy_str_safe(g_title, sizeof(g_title), title, tlen);
    copy_str_safe(g_artist, sizeof(g_artist), artist, alen);
    copy_str_safe(g_album, sizeof(g_album), album, blen);
    copy_str_safe(g_art_url, sizeof(g_art_url), art_url, ulen);
    g_duration_ms = duration_ms;
    g_position_ms = position_ms;
    g_playing = playing ? 1u : 0u;
    LeaveCriticalSection(&g_lock);
    if (g_hwnd) PostMessageA(g_hwnd, WM_BLODY_UPDATE, 0, 0);
}

int32_t blody_media_poll(int64_t *arg_out) {
    if (!g_lock_init) return BL_MEDIA_NONE;
    int32_t kind = BL_MEDIA_NONE;
    int64_t arg = 0;
    EnterCriticalSection(&g_lock);
    if (g_cmd_n > 0) {
        kind = g_cmds[g_cmd_r].kind;
        arg = g_cmds[g_cmd_r].arg_ms;
        g_cmd_r = (g_cmd_r + 1) % BL_CMD_CAP;
        g_cmd_n--;
    }
    LeaveCriticalSection(&g_lock);
    if (arg_out) *arg_out = arg;
    return kind;
}

#else /* Linux: runtime dlopen("libdbus-1.so.3") MPRIS2 implementation */

#include <dlfcn.h>
#include <pthread.h>
#include <time.h>

typedef int dbus_bool_t;
typedef struct DBusConnection DBusConnection;
typedef struct DBusMessage DBusMessage;
typedef struct DBusError {
    const char *name;
    const char *message;
    unsigned int dummy1 : 1;
    unsigned int dummy2 : 1;
    unsigned int dummy3 : 1;
    unsigned int dummy4 : 1;
    unsigned int dummy5 : 1;
    void *padding1;
} DBusError;
typedef struct DBusMessageIter {
    void *dummy1, *dummy2;
    uint32_t dummy3;
    int dummy4, dummy5, dummy6, dummy7, dummy8, dummy9, dummy10, dummy11;
    int pad1;
    void *pad2, *pad3;
} DBusMessageIter;

typedef int (*DBusHandleMessageFunction)(DBusConnection *, DBusMessage *, void *);
typedef void (*DBusUnregisterFunction)(DBusConnection *, void *);
typedef struct DBusObjectPathVTable {
    DBusUnregisterFunction unregister_function;
    DBusHandleMessageFunction message_function;
    void (*dbus_internal_pad1)(void *);
    void (*dbus_internal_pad2)(void *);
    void (*dbus_internal_pad3)(void *);
    void (*dbus_internal_pad4)(void *);
} DBusObjectPathVTable;

#define DBUS_BUS_SESSION 0
#define DBUS_HANDLER_RESULT_HANDLED 0
#define DBUS_HANDLER_RESULT_NOT_YET_HANDLED 1
#define DBUS_TYPE_BOOLEAN 'b'
#define DBUS_TYPE_INT64 'x'
#define DBUS_TYPE_DOUBLE 'd'
#define DBUS_TYPE_STRING 's'
#define DBUS_TYPE_OBJECT_PATH 'o'
#define DBUS_TYPE_ARRAY 'a'
#define DBUS_TYPE_VARIANT 'v'
#define DBUS_TYPE_DICT_ENTRY 'e'

static const char *MPRIS_INTROSPECT_XML =
    "<!DOCTYPE node PUBLIC \"-//freedesktop//DTD D-BUS Object Introspection 1.0//EN\" "
    "\"http://www.freedesktop.org/standards/dbus/1.0/introspect.dtd\">"
    "<node>"
    "  <interface name=\"org.mpris.MediaPlayer2\">"
    "    <method name=\"Raise\"/>"
    "    <method name=\"Quit\"/>"
    "    <property name=\"CanQuit\" type=\"b\" access=\"read\"/>"
    "    <property name=\"CanRaise\" type=\"b\" access=\"read\"/>"
    "    <property name=\"Identity\" type=\"s\" access=\"read\"/>"
    "    <property name=\"DesktopEntry\" type=\"s\" access=\"read\"/>"
    "  </interface>"
    "  <interface name=\"org.mpris.MediaPlayer2.Player\">"
    "    <method name=\"Next\"/>"
    "    <method name=\"Previous\"/>"
    "    <method name=\"Pause\"/>"
    "    <method name=\"PlayPause\"/>"
    "    <method name=\"Stop\"/>"
    "    <method name=\"Play\"/>"
    "    <method name=\"Seek\"><arg direction=\"in\" name=\"Offset\" type=\"x\"/></method>"
    "    <method name=\"SetPosition\"><arg direction=\"in\" name=\"TrackId\" type=\"o\"/><arg direction=\"in\" name=\"Position\" type=\"x\"/></method>"
    "    <signal name=\"Seeked\"><arg name=\"Position\" type=\"x\"/></signal>"
    "    <property name=\"PlaybackStatus\" type=\"s\" access=\"read\"/>"
    "    <property name=\"Rate\" type=\"d\" access=\"read\"/>"
    "    <property name=\"Metadata\" type=\"a{sv}\" access=\"read\"/>"
    "    <property name=\"Volume\" type=\"d\" access=\"read\"/>"
    "    <property name=\"Position\" type=\"x\" access=\"read\"/>"
    "    <property name=\"MinimumRate\" type=\"d\" access=\"read\"/>"
    "    <property name=\"MaximumRate\" type=\"d\" access=\"read\"/>"
    "    <property name=\"CanGoNext\" type=\"b\" access=\"read\"/>"
    "    <property name=\"CanGoPrevious\" type=\"b\" access=\"read\"/>"
    "    <property name=\"CanPlay\" type=\"b\" access=\"read\"/>"
    "    <property name=\"CanPause\" type=\"b\" access=\"read\"/>"
    "    <property name=\"CanSeek\" type=\"b\" access=\"read\"/>"
    "    <property name=\"CanControl\" type=\"b\" access=\"read\"/>"
    "  </interface>"
    "  <interface name=\"org.freedesktop.DBus.Properties\">"
    "    <method name=\"Get\"><arg direction=\"in\" type=\"s\"/><arg direction=\"in\" type=\"s\"/><arg direction=\"out\" type=\"v\"/></method>"
    "    <method name=\"GetAll\"><arg direction=\"in\" type=\"s\"/><arg direction=\"out\" type=\"a{sv}\"/></method>"
    "    <signal name=\"PropertiesChanged\"><arg type=\"s\"/><arg type=\"a{sv}\"/><arg type=\"as\"/></signal>"
    "  </interface>"
    "  <interface name=\"org.freedesktop.DBus.Introspectable\">"
    "    <method name=\"Introspect\"><arg direction=\"out\" type=\"s\"/></method>"
    "  </interface>"
    "</node>";

typedef struct DbusApi {
    void *lib;
    void (*error_init)(DBusError *);
    dbus_bool_t (*error_is_set)(const DBusError *);
    void (*error_free)(DBusError *);
    DBusConnection *(*bus_get)(int, DBusError *);
    int (*bus_request_name)(DBusConnection *, const char *, unsigned int, DBusError *);
    dbus_bool_t (*register_object_path)(DBusConnection *, const char *, const DBusObjectPathVTable *, void *);
    dbus_bool_t (*unregister_object_path)(DBusConnection *, const char *);
    void (*conn_unref)(DBusConnection *);
    dbus_bool_t (*read_write_dispatch)(DBusConnection *, int);
    dbus_bool_t (*send)(DBusConnection *, DBusMessage *, uint32_t *);
    void (*flush)(DBusConnection *);
    DBusMessage *(*new_method_return)(DBusMessage *);
    DBusMessage *(*new_signal)(const char *, const char *, const char *);
    void (*message_unref)(DBusMessage *);
    dbus_bool_t (*is_method_call)(DBusMessage *, const char *, const char *);
    dbus_bool_t (*get_args)(DBusMessage *, DBusError *, int, ...);
    void (*iter_init_append)(DBusMessage *, DBusMessageIter *);
    dbus_bool_t (*iter_append_basic)(DBusMessageIter *, int, const void *);
    dbus_bool_t (*iter_open_container)(DBusMessageIter *, int, const char *, DBusMessageIter *);
    dbus_bool_t (*iter_close_container)(DBusMessageIter *, DBusMessageIter *);
    dbus_bool_t (*iter_init)(DBusMessage *, DBusMessageIter *);
    int (*iter_get_arg_type)(DBusMessageIter *);
    void (*iter_get_basic)(DBusMessageIter *, void *);
    dbus_bool_t (*iter_next)(DBusMessageIter *);
    void (*set_exit_on_disconnect)(DBusConnection *, dbus_bool_t);
} DbusApi;

static DbusApi g_db;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_t g_thread;
static int g_running = 0;
static int g_dirty_props = 0;
static int g_dirty_seek = 0;
static int64_t g_seeked_us = 0;

static BlMediaCmd g_cmds[BL_CMD_CAP];
static size_t g_cmd_r = 0, g_cmd_w = 0, g_cmd_n = 0;

static char g_title[256];
static char g_artist[256];
static char g_album[256];
static char g_art_url[512];
static uint64_t g_duration_ms = 0;
static uint64_t g_position_ms = 0;
static uint64_t g_pos_stamp_ms = 0;
static uint32_t g_playing = 0;

static uint64_t now_mono_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000L);
}

/* Caller must hold g_lock */
static uint64_t current_position_ms_locked(void) {
    uint64_t pos = g_position_ms;
    if (g_playing && g_pos_stamp_ms > 0) {
        uint64_t now = now_mono_ms();
        if (now > g_pos_stamp_ms) {
            pos += (now - g_pos_stamp_ms);
        }
    }
    if (g_duration_ms > 0 && pos > g_duration_ms) {
        pos = g_duration_ms;
    }
    return pos;
}

static void push_cmd(int32_t kind, int64_t arg_ms) {
    pthread_mutex_lock(&g_lock);
    if (g_cmd_n < BL_CMD_CAP) {
        g_cmds[g_cmd_w].kind = kind;
        g_cmds[g_cmd_w].arg_ms = arg_ms;
        g_cmd_w = (g_cmd_w + 1) % BL_CMD_CAP;
        g_cmd_n++;
    }
    pthread_mutex_unlock(&g_lock);
}

static int load_dbus(void) {
    memset(&g_db, 0, sizeof(g_db));
    g_db.lib = dlopen("libdbus-1.so.3", RTLD_LAZY);
    if (!g_db.lib) return 0;
#define LOAD_SYM(field, sym) \
    g_db.field = dlsym(g_db.lib, sym); \
    if (!g_db.field) { dlclose(g_db.lib); g_db.lib = NULL; return 0; }
    LOAD_SYM(error_init, "dbus_error_init");
    LOAD_SYM(error_is_set, "dbus_error_is_set");
    LOAD_SYM(error_free, "dbus_error_free");
    LOAD_SYM(bus_get, "dbus_bus_get");
    LOAD_SYM(bus_request_name, "dbus_bus_request_name");
    LOAD_SYM(register_object_path, "dbus_connection_register_object_path");
    g_db.unregister_object_path = dlsym(g_db.lib, "dbus_connection_unregister_object_path");
    g_db.conn_unref = dlsym(g_db.lib, "dbus_connection_unref");
    LOAD_SYM(read_write_dispatch, "dbus_connection_read_write_dispatch");
    LOAD_SYM(send, "dbus_connection_send");
    LOAD_SYM(flush, "dbus_connection_flush");
    LOAD_SYM(new_method_return, "dbus_message_new_method_return");
    LOAD_SYM(new_signal, "dbus_message_new_signal");
    LOAD_SYM(message_unref, "dbus_message_unref");
    LOAD_SYM(is_method_call, "dbus_message_is_method_call");
    LOAD_SYM(get_args, "dbus_message_get_args");
    LOAD_SYM(iter_init_append, "dbus_message_iter_init_append");
    LOAD_SYM(iter_append_basic, "dbus_message_iter_append_basic");
    LOAD_SYM(iter_open_container, "dbus_message_iter_open_container");
    LOAD_SYM(iter_close_container, "dbus_message_iter_close_container");
    LOAD_SYM(iter_init, "dbus_message_iter_init");
    LOAD_SYM(iter_get_arg_type, "dbus_message_iter_get_arg_type");
    LOAD_SYM(iter_get_basic, "dbus_message_iter_get_basic");
    LOAD_SYM(iter_next, "dbus_message_iter_next");
    LOAD_SYM(set_exit_on_disconnect, "dbus_connection_set_exit_on_disconnect");
#undef LOAD_SYM
    return 1;
}

static void append_dict_str(DBusMessageIter *dict, const char *key, const char *val) {
    DBusMessageIter entry, var;
    g_db.iter_open_container(dict, DBUS_TYPE_DICT_ENTRY, NULL, &entry);
    g_db.iter_append_basic(&entry, DBUS_TYPE_STRING, &key);
    g_db.iter_open_container(&entry, DBUS_TYPE_VARIANT, "s", &var);
    g_db.iter_append_basic(&var, DBUS_TYPE_STRING, &val);
    g_db.iter_close_container(&entry, &var);
    g_db.iter_close_container(dict, &entry);
}

static void append_dict_bool(DBusMessageIter *dict, const char *key, dbus_bool_t val) {
    DBusMessageIter entry, var;
    g_db.iter_open_container(dict, DBUS_TYPE_DICT_ENTRY, NULL, &entry);
    g_db.iter_append_basic(&entry, DBUS_TYPE_STRING, &key);
    g_db.iter_open_container(&entry, DBUS_TYPE_VARIANT, "b", &var);
    g_db.iter_append_basic(&var, DBUS_TYPE_BOOLEAN, &val);
    g_db.iter_close_container(&entry, &var);
    g_db.iter_close_container(dict, &entry);
}

static void append_dict_i64(DBusMessageIter *dict, const char *key, int64_t val) {
    DBusMessageIter entry, var;
    g_db.iter_open_container(dict, DBUS_TYPE_DICT_ENTRY, NULL, &entry);
    g_db.iter_append_basic(&entry, DBUS_TYPE_STRING, &key);
    g_db.iter_open_container(&entry, DBUS_TYPE_VARIANT, "x", &var);
    g_db.iter_append_basic(&var, DBUS_TYPE_INT64, &val);
    g_db.iter_close_container(&entry, &var);
    g_db.iter_close_container(dict, &entry);
}

static void append_dict_double(DBusMessageIter *dict, const char *key, double val) {
    DBusMessageIter entry, var;
    g_db.iter_open_container(dict, DBUS_TYPE_DICT_ENTRY, NULL, &entry);
    g_db.iter_append_basic(&entry, DBUS_TYPE_STRING, &key);
    g_db.iter_open_container(&entry, DBUS_TYPE_VARIANT, "d", &var);
    g_db.iter_append_basic(&var, DBUS_TYPE_DOUBLE, &val);
    g_db.iter_close_container(&entry, &var);
    g_db.iter_close_container(dict, &entry);
}

static void append_metadata(DBusMessageIter *var_holder, int wrap_dict) {
    pthread_mutex_lock(&g_lock);
    char t[256], a[256], al[256], art[512];
    uint64_t dur = g_duration_ms;
    memcpy(t, g_title, sizeof(t));
    memcpy(a, g_artist, sizeof(a));
    memcpy(al, g_album, sizeof(al));
    memcpy(art, g_art_url, sizeof(art));
    pthread_mutex_unlock(&g_lock);

    DBusMessageIter dict, v;
    if (wrap_dict) {
        g_db.iter_open_container(var_holder, DBUS_TYPE_VARIANT, "a{sv}", &v);
        g_db.iter_open_container(&v, DBUS_TYPE_ARRAY, "{sv}", &dict);
    } else {
        g_db.iter_open_container(var_holder, DBUS_TYPE_ARRAY, "{sv}", &dict);
    }

    const char *trackid = "/org/mpris/MediaPlayer2/Track/current";
    DBusMessageIter e, ev;
    const char *k_id = "mpris:trackid";
    g_db.iter_open_container(&dict, DBUS_TYPE_DICT_ENTRY, NULL, &e);
    g_db.iter_append_basic(&e, DBUS_TYPE_STRING, &k_id);
    g_db.iter_open_container(&e, DBUS_TYPE_VARIANT, "o", &ev);
    g_db.iter_append_basic(&ev, DBUS_TYPE_OBJECT_PATH, &trackid);
    g_db.iter_close_container(&e, &ev);
    g_db.iter_close_container(&dict, &e);

    if (dur > 0) append_dict_i64(&dict, "mpris:length", (int64_t)(dur * 1000ULL));
    if (t[0]) append_dict_str(&dict, "xesam:title", t);
    if (al[0]) append_dict_str(&dict, "xesam:album", al);
    if (art[0]) append_dict_str(&dict, "mpris:artUrl", art);
    if (a[0]) {
        const char *k_ar = "xesam:artist";
        const char *ap = a;
        DBusMessageIter ae, av, arr;
        g_db.iter_open_container(&dict, DBUS_TYPE_DICT_ENTRY, NULL, &ae);
        g_db.iter_append_basic(&ae, DBUS_TYPE_STRING, &k_ar);
        g_db.iter_open_container(&ae, DBUS_TYPE_VARIANT, "as", &av);
        g_db.iter_open_container(&av, DBUS_TYPE_ARRAY, "s", &arr);
        g_db.iter_append_basic(&arr, DBUS_TYPE_STRING, &ap);
        g_db.iter_close_container(&av, &arr);
        g_db.iter_close_container(&ae, &av);
        g_db.iter_close_container(&dict, &ae);
    }

    if (wrap_dict) {
        g_db.iter_close_container(&v, &dict);
        g_db.iter_close_container(var_holder, &v);
    } else {
        g_db.iter_close_container(var_holder, &dict);
    }
}

static void emit_props_changed(DBusConnection *conn) {
    DBusMessage *sig = g_db.new_signal("/org/mpris/MediaPlayer2", "org.freedesktop.DBus.Properties", "PropertiesChanged");
    if (!sig) return;

    pthread_mutex_lock(&g_lock);
    uint32_t pl = g_playing;
    int has_track = g_title[0] != '\0';
    int64_t pos_us = (int64_t)(current_position_ms_locked() * 1000ULL);
    pthread_mutex_unlock(&g_lock);

    const char *iface = "org.mpris.MediaPlayer2.Player";
    const char *status = pl ? "Playing" : (has_track ? "Paused" : "Stopped");
    DBusMessageIter args, changed, inval, meta_entry;
    g_db.iter_init_append(sig, &args);
    g_db.iter_append_basic(&args, DBUS_TYPE_STRING, &iface);
    g_db.iter_open_container(&args, DBUS_TYPE_ARRAY, "{sv}", &changed);
    append_dict_str(&changed, "PlaybackStatus", status);
    append_dict_i64(&changed, "Position", pos_us);
    const char *mk = "Metadata";
    g_db.iter_open_container(&changed, DBUS_TYPE_DICT_ENTRY, NULL, &meta_entry);
    g_db.iter_append_basic(&meta_entry, DBUS_TYPE_STRING, &mk);
    append_metadata(&meta_entry, 1);
    g_db.iter_close_container(&changed, &meta_entry);
    g_db.iter_close_container(&args, &changed);
    g_db.iter_open_container(&args, DBUS_TYPE_ARRAY, "s", &inval);
    g_db.iter_close_container(&args, &inval);
    g_db.send(conn, sig, NULL);
    g_db.flush(conn);
    g_db.message_unref(sig);
}

static void emit_seeked(DBusConnection *conn, int64_t pos_us) {
    DBusMessage *sig = g_db.new_signal("/org/mpris/MediaPlayer2", "org.mpris.MediaPlayer2.Player", "Seeked");
    if (!sig) return;
    DBusMessageIter args;
    g_db.iter_init_append(sig, &args);
    g_db.iter_append_basic(&args, DBUS_TYPE_INT64, &pos_us);
    g_db.send(conn, sig, NULL);
    g_db.flush(conn);
    g_db.message_unref(sig);
}

static void send_empty_reply(DBusConnection *conn, DBusMessage *msg) {
    DBusMessage *rep = g_db.new_method_return(msg);
    if (rep) {
        g_db.send(conn, rep, NULL);
        g_db.flush(conn);
        g_db.message_unref(rep);
    }
}

static int mpris_handler(DBusConnection *conn, DBusMessage *msg, void *data) {
    (void)data;
    const char *p_iface = "org.mpris.MediaPlayer2.Player";
    const char *r_iface = "org.mpris.MediaPlayer2";
    const char *props_iface = "org.freedesktop.DBus.Properties";
    const char *intro_iface = "org.freedesktop.DBus.Introspectable";

    if (g_db.is_method_call(msg, intro_iface, "Introspect")) {
        DBusMessage *rep = g_db.new_method_return(msg);
        if (rep) {
            DBusMessageIter args;
            g_db.iter_init_append(rep, &args);
            g_db.iter_append_basic(&args, DBUS_TYPE_STRING, &MPRIS_INTROSPECT_XML);
            g_db.send(conn, rep, NULL);
            g_db.flush(conn);
            g_db.message_unref(rep);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    if (g_db.is_method_call(msg, p_iface, "Play")) { push_cmd(BL_MEDIA_PLAY, 0); send_empty_reply(conn, msg); return DBUS_HANDLER_RESULT_HANDLED; }
    if (g_db.is_method_call(msg, p_iface, "Pause")) { push_cmd(BL_MEDIA_PAUSE, 0); send_empty_reply(conn, msg); return DBUS_HANDLER_RESULT_HANDLED; }
    if (g_db.is_method_call(msg, p_iface, "PlayPause")) { push_cmd(BL_MEDIA_PLAYPAUSE, 0); send_empty_reply(conn, msg); return DBUS_HANDLER_RESULT_HANDLED; }
    if (g_db.is_method_call(msg, p_iface, "Next")) { push_cmd(BL_MEDIA_NEXT, 0); send_empty_reply(conn, msg); return DBUS_HANDLER_RESULT_HANDLED; }
    if (g_db.is_method_call(msg, p_iface, "Previous")) { push_cmd(BL_MEDIA_PREV, 0); send_empty_reply(conn, msg); return DBUS_HANDLER_RESULT_HANDLED; }
    if (g_db.is_method_call(msg, p_iface, "Stop")) { push_cmd(BL_MEDIA_STOP, 0); send_empty_reply(conn, msg); return DBUS_HANDLER_RESULT_HANDLED; }
    if (g_db.is_method_call(msg, p_iface, "Seek")) {
        DBusError err; g_db.error_init(&err);
        int64_t offset_us = 0;
        if (g_db.get_args(msg, &err, DBUS_TYPE_INT64, &offset_us, 0)) {
            push_cmd(BL_MEDIA_SEEK_REL, offset_us / 1000);
        }
        g_db.error_free(&err);
        send_empty_reply(conn, msg);
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    if (g_db.is_method_call(msg, p_iface, "SetPosition")) {
        DBusMessageIter it;
        if (g_db.iter_init(msg, &it) && g_db.iter_next(&it) && g_db.iter_get_arg_type(&it) == DBUS_TYPE_INT64) {
            int64_t pos_us = 0;
            g_db.iter_get_basic(&it, &pos_us);
            if (pos_us >= 0) push_cmd(BL_MEDIA_SEEK_ABS, pos_us / 1000);
        }
        send_empty_reply(conn, msg);
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    if (g_db.is_method_call(msg, r_iface, "Raise") || g_db.is_method_call(msg, r_iface, "Quit")) {
        send_empty_reply(conn, msg);
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    if (g_db.is_method_call(msg, props_iface, "GetAll")) {
        DBusError err; g_db.error_init(&err);
        const char *iface = "";
        g_db.get_args(msg, &err, DBUS_TYPE_STRING, &iface, 0);
        g_db.error_free(&err);
        DBusMessage *rep = g_db.new_method_return(msg);
        if (rep) {
            DBusMessageIter args, dict;
            g_db.iter_init_append(rep, &args);
            g_db.iter_open_container(&args, DBUS_TYPE_ARRAY, "{sv}", &dict);
            if (strcmp(iface, p_iface) == 0) {
                pthread_mutex_lock(&g_lock);
                uint32_t pl = g_playing;
                int has_track = g_title[0] != '\0';
                int64_t pos_us = (int64_t)(current_position_ms_locked() * 1000ULL);
                pthread_mutex_unlock(&g_lock);
                const char *status = pl ? "Playing" : (has_track ? "Paused" : "Stopped");
                append_dict_str(&dict, "PlaybackStatus", status);
                append_dict_double(&dict, "Rate", 1.0);
                append_dict_double(&dict, "MinimumRate", 1.0);
                append_dict_double(&dict, "MaximumRate", 1.0);
                append_dict_double(&dict, "Volume", 1.0);
                append_dict_bool(&dict, "CanGoNext", 1);
                append_dict_bool(&dict, "CanGoPrevious", 1);
                append_dict_bool(&dict, "CanPlay", 1);
                append_dict_bool(&dict, "CanPause", 1);
                append_dict_bool(&dict, "CanSeek", 1);
                append_dict_bool(&dict, "CanControl", 1);
                append_dict_i64(&dict, "Position", pos_us);
                DBusMessageIter me;
                const char *mk = "Metadata";
                g_db.iter_open_container(&dict, DBUS_TYPE_DICT_ENTRY, NULL, &me);
                g_db.iter_append_basic(&me, DBUS_TYPE_STRING, &mk);
                append_metadata(&me, 1);
                g_db.iter_close_container(&dict, &me);
            } else if (strcmp(iface, r_iface) == 0) {
                append_dict_bool(&dict, "CanQuit", 0);
                append_dict_bool(&dict, "CanRaise", 0);
                append_dict_str(&dict, "Identity", "Blody");
                append_dict_str(&dict, "DesktopEntry", "blody");
            }
            g_db.iter_close_container(&args, &dict);
            g_db.send(conn, rep, NULL);
            g_db.flush(conn);
            g_db.message_unref(rep);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    if (g_db.is_method_call(msg, props_iface, "Get")) {
        DBusError err; g_db.error_init(&err);
        const char *iface = ""; const char *prop = "";
        g_db.get_args(msg, &err, DBUS_TYPE_STRING, &iface, DBUS_TYPE_STRING, &prop, 0);
        g_db.error_free(&err);
        DBusMessage *rep = g_db.new_method_return(msg);
        if (rep) {
            DBusMessageIter args, var;
            g_db.iter_init_append(rep, &args);
            if (strcmp(prop, "PlaybackStatus") == 0) {
                pthread_mutex_lock(&g_lock);
                uint32_t pl = g_playing;
                int has_track = g_title[0] != '\0';
                pthread_mutex_unlock(&g_lock);
                const char *status = pl ? "Playing" : (has_track ? "Paused" : "Stopped");
                g_db.iter_open_container(&args, DBUS_TYPE_VARIANT, "s", &var);
                g_db.iter_append_basic(&var, DBUS_TYPE_STRING, &status);
                g_db.iter_close_container(&args, &var);
            } else if (strcmp(prop, "Position") == 0) {
                pthread_mutex_lock(&g_lock);
                int64_t pos_us = (int64_t)(current_position_ms_locked() * 1000ULL);
                pthread_mutex_unlock(&g_lock);
                g_db.iter_open_container(&args, DBUS_TYPE_VARIANT, "x", &var);
                g_db.iter_append_basic(&var, DBUS_TYPE_INT64, &pos_us);
                g_db.iter_close_container(&args, &var);
            } else if (strcmp(prop, "Rate") == 0 || strcmp(prop, "MinimumRate") == 0 ||
                       strcmp(prop, "MaximumRate") == 0 || strcmp(prop, "Volume") == 0) {
                double d = 1.0;
                g_db.iter_open_container(&args, DBUS_TYPE_VARIANT, "d", &var);
                g_db.iter_append_basic(&var, DBUS_TYPE_DOUBLE, &d);
                g_db.iter_close_container(&args, &var);
            } else if (strcmp(prop, "Metadata") == 0) {
                append_metadata(&args, 1);
            } else if (strcmp(prop, "Identity") == 0) {
                const char *s = "Blody";
                g_db.iter_open_container(&args, DBUS_TYPE_VARIANT, "s", &var);
                g_db.iter_append_basic(&var, DBUS_TYPE_STRING, &s);
                g_db.iter_close_container(&args, &var);
            } else if (strcmp(prop, "DesktopEntry") == 0) {
                const char *s = "blody";
                g_db.iter_open_container(&args, DBUS_TYPE_VARIANT, "s", &var);
                g_db.iter_append_basic(&var, DBUS_TYPE_STRING, &s);
                g_db.iter_close_container(&args, &var);
            } else {
                dbus_bool_t b = 1;
                if (strcmp(prop, "CanQuit") == 0 || strcmp(prop, "CanRaise") == 0) b = 0;
                g_db.iter_open_container(&args, DBUS_TYPE_VARIANT, "b", &var);
                g_db.iter_append_basic(&var, DBUS_TYPE_BOOLEAN, &b);
                g_db.iter_close_container(&args, &var);
            }
            g_db.send(conn, rep, NULL);
            g_db.flush(conn);
            g_db.message_unref(rep);
        }
        return DBUS_HANDLER_RESULT_HANDLED;
    }
    return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
}

static void *mpris_thread_fn(void *arg) {
    (void)arg;
    DBusError err;
    g_db.error_init(&err);
    DBusConnection *conn = g_db.bus_get(DBUS_BUS_SESSION, &err);
    if (!conn || g_db.error_is_set(&err)) {
        g_db.error_free(&err);
        return NULL;
    }
    g_db.set_exit_on_disconnect(conn, 0);
    g_db.bus_request_name(conn, "org.mpris.MediaPlayer2.blody", 0, &err);
    g_db.error_free(&err);

    DBusObjectPathVTable vt;
    memset(&vt, 0, sizeof(vt));
    vt.message_function = mpris_handler;
    g_db.register_object_path(conn, "/org/mpris/MediaPlayer2", &vt, NULL);

    while (1) {
        int running = 0;
        int dirty = 0;
        int seeked = 0;
        int64_t seek_us = 0;
        pthread_mutex_lock(&g_lock);
        running = g_running;
        if (g_dirty_props) { dirty = 1; g_dirty_props = 0; }
        if (g_dirty_seek) { seeked = 1; seek_us = g_seeked_us; g_dirty_seek = 0; }
        pthread_mutex_unlock(&g_lock);
        if (!running) break;
        if (dirty) emit_props_changed(conn);
        if (seeked) emit_seeked(conn, seek_us);
        g_db.read_write_dispatch(conn, 400);
    }
    if (g_db.unregister_object_path) {
        g_db.unregister_object_path(conn, "/org/mpris/MediaPlayer2");
    }
    if (g_db.conn_unref) {
        g_db.conn_unref(conn);
    }
    return NULL;
}

uint64_t blody_media_init(void) {
    pthread_mutex_lock(&g_lock);
    if (g_running) { pthread_mutex_unlock(&g_lock); return 1u; }
    if (!load_dbus()) { pthread_mutex_unlock(&g_lock); return 0u; }
    g_running = 1;
    pthread_mutex_unlock(&g_lock);
    if (pthread_create(&g_thread, NULL, mpris_thread_fn, NULL) != 0) {
        pthread_mutex_lock(&g_lock);
        g_running = 0;
        if (g_db.lib) {
            dlclose(g_db.lib);
            g_db.lib = NULL;
        }
        pthread_mutex_unlock(&g_lock);
        return 0u;
    }
    return 1u;
}

void blody_media_shutdown(void) {
    pthread_mutex_lock(&g_lock);
    int was_running = g_running;
    g_running = 0;
    pthread_mutex_unlock(&g_lock);
    if (was_running) {
        pthread_join(g_thread, NULL);
    }
    pthread_mutex_lock(&g_lock);
    if (g_db.lib) {
        dlclose(g_db.lib);
        g_db.lib = NULL;
    }
    pthread_mutex_unlock(&g_lock);
}

void blody_media_update(
    const char *title, size_t tlen,
    const char *artist, size_t alen,
    const char *album, size_t blen,
    const char *art_url, size_t ulen,
    uint64_t duration_ms, uint64_t position_ms, uint32_t playing
) {
    pthread_mutex_lock(&g_lock);
    uint64_t prev_pos = current_position_ms_locked();
    char nt[256], na[256], nal[256], nart[512];
    copy_str_safe(nt, sizeof(nt), title, tlen);
    copy_str_safe(na, sizeof(na), artist, alen);
    copy_str_safe(nal, sizeof(nal), album, blen);
    copy_str_safe(nart, sizeof(nart), art_url, ulen);
    int same_track = (strcmp(nt, g_title) == 0 && strcmp(na, g_artist) == 0 && strcmp(nal, g_album) == 0);
    int changed = (g_playing != (playing ? 1u : 0u)) || (g_duration_ms != duration_ms) || !same_track || (strcmp(nart, g_art_url) != 0);
    int64_t diff_ms = (int64_t)position_ms - (int64_t)prev_pos;
    if (diff_ms < 0) diff_ms = -diff_ms;
    int did_seek = same_track && (diff_ms > 1500);
    memcpy(g_title, nt, sizeof(nt));
    memcpy(g_artist, na, sizeof(na));
    memcpy(g_album, nal, sizeof(nal));
    memcpy(g_art_url, nart, sizeof(nart));
    g_duration_ms = duration_ms;
    g_position_ms = position_ms;
    g_pos_stamp_ms = now_mono_ms();
    g_playing = playing ? 1u : 0u;
    if (changed) g_dirty_props = 1;
    if (did_seek) {
        g_dirty_seek = 1;
        g_seeked_us = (int64_t)(position_ms * 1000ULL);
    }
    pthread_mutex_unlock(&g_lock);
}

int32_t blody_media_poll(int64_t *arg_out) {
    int32_t kind = BL_MEDIA_NONE;
    int64_t arg = 0;
    pthread_mutex_lock(&g_lock);
    if (g_cmd_n > 0) {
        kind = g_cmds[g_cmd_r].kind;
        arg = g_cmds[g_cmd_r].arg_ms;
        g_cmd_r = (g_cmd_r + 1) % BL_CMD_CAP;
        g_cmd_n--;
    }
    pthread_mutex_unlock(&g_lock);
    if (arg_out) *arg_out = arg;
    return kind;
}

#endif
