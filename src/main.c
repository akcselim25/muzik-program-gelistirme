#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <dwmapi.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>

#include "d2d_ui.h"
#include "player.h"
#include "playlist.h"
#include "user_playlists.h"
#include "config.h"
#include "search.h"
#include "innertube.h"
#include "updater.h"
#include "network.h"
#include "friends.h"
#include "jam.h"
#include "stream_proxy.h"
#include "device_sync.h"
#include "search_history.h"

#ifndef EM_SETCUEBANNER
#define EM_SETCUEBANNER 0x1501
#endif

// =============================================================================
// EN KOYU GECE MAVİSİ VURGULU KOYU MAT & TEMİZ AÇIK TEMA RENK SİSTEMİ
// =============================================================================
#define SP_BG_SHELL          (g_cfg.lightTheme ? D2D_RGB(239, 241, 244) : D2D_RGB(0, 0, 0))
#define SP_BG_SURFACE        (g_cfg.lightTheme ? D2D_RGB(255, 255, 255) : D2D_RGB(18, 18, 18))
#define SP_BG_CARD           (g_cfg.lightTheme ? D2D_RGB(244, 246, 249) : D2D_RGB(24, 24, 24))
#define SP_BG_HOVER          (g_cfg.lightTheme ? D2D_RGB(232, 235, 240) : D2D_RGB(35, 35, 35))
#define SP_BG_ACTIVE         (g_cfg.lightTheme ? D2D_RGB(220, 225, 232) : D2D_RGB(42, 42, 42))
#define SP_BG_INPUT          (g_cfg.lightTheme ? D2D_RGB(228, 231, 236) : D2D_RGB(31, 31, 31))
#define SP_BG_CARD_INPUT     (g_cfg.lightTheme ? D2D_RGB(235, 238, 243) : D2D_RGB(36, 36, 36))

#define SP_GREEN             D2D_RGB(22, 53, 138)   // #16358A En Koyu Gece Mavisi
#define SP_GREEN_HOVER       D2D_RGB(38, 82, 215)   // #2652D7 Logo Kobalt Mavisi (hover)
#define SP_GREEN_TEXT        (g_cfg.lightTheme ? D2D_RGB(21, 52, 136)   : D2D_RGB(107, 153, 255))
#define SP_ON_GREEN          D2D_RGB(255, 255, 255) // Gece mavisi üzerinde yüksek kontrastlı beyaz
#define SP_GREEN_TINT        (g_cfg.lightTheme ? D2D_RGBA(22, 53, 138, 0.14f) : D2D_RGBA(38, 82, 215, 0.22f))
#define SP_GREEN_TINT_HI     D2D_RGBA(38, 82, 215, 0.34f)
#define SP_GREEN_SOFT_CARD   (g_cfg.lightTheme ? D2D_RGB(230, 237, 254) : D2D_RGB(14, 26, 54))
#define SP_GREEN_SOFT_BTN    (g_cfg.lightTheme ? D2D_RGB(212, 224, 253) : D2D_RGB(19, 34, 74))
#define SP_GREEN_SOFT_BN_HOV (g_cfg.lightTheme ? D2D_RGB(196, 212, 250) : D2D_RGB(28, 48, 102))

#define SP_TEXT_PRI          (g_cfg.lightTheme ? D2D_RGB(17, 17, 20)    : D2D_RGB(255, 255, 255))
#define SP_TEXT_SEC          (g_cfg.lightTheme ? D2D_RGB(82, 86, 94)    : D2D_RGB(179, 179, 179))
#define SP_TEXT_MUTED        (g_cfg.lightTheme ? D2D_RGB(128, 132, 140) : D2D_RGB(114, 114, 114))
#define SP_BORDER_HAIR       (g_cfg.lightTheme ? D2D_RGBA(0, 0, 0, 0.08f) : D2D_RGBA(255, 255, 255, 0.08f))
#define SP_BORDER_FOCUS      (g_cfg.lightTheme ? D2D_RGBA(22, 53, 138, 0.52f) : D2D_RGBA(107, 153, 255, 0.56f))
#define SP_BAR_BG            (g_cfg.lightTheme ? D2D_RGB(210, 214, 220) : D2D_RGB(77, 77, 77))

#define SP_PLAY_BG           (g_cfg.lightTheme ? D2D_RGB(18, 18, 20)    : D2D_RGB(255, 255, 255))
#define SP_PLAY_FG           (g_cfg.lightTheme ? D2D_RGB(255, 255, 255) : D2D_RGB(0, 0, 0))
#define SP_BTN_SEL_BG        (g_cfg.lightTheme ? D2D_RGB(18, 18, 20)    : D2D_RGB(255, 255, 255))
#define SP_BTN_SEL_FG        (g_cfg.lightTheme ? D2D_RGB(255, 255, 255) : D2D_RGB(0, 0, 0))
#define SP_LOGO_BADGE_BG     D2D_RGB(42, 43, 46)

#define SP_AMBER             D2D_RGB(255, 164, 43)
#define SP_DANGER            (g_cfg.lightTheme ? D2D_RGB(210, 40, 56)   : D2D_RGB(241, 94, 108))
#define SP_DANGER_BG         (g_cfg.lightTheme ? D2D_RGB(252, 232, 235) : D2D_RGB(46, 30, 32))
#define SP_DANGER_HOV        (g_cfg.lightTheme ? D2D_RGB(248, 210, 216) : D2D_RGB(90, 34, 38))
#define SP_YT_BADGE_BG       (g_cfg.lightTheme ? D2D_RGB(252, 232, 232) : D2D_RGB(42, 26, 26))
#define SP_YT_BADGE_FG       (g_cfg.lightTheme ? D2D_RGB(210, 42, 36)   : D2D_RGB(255, 96, 88))

#define GDI_COL_SEARCH_BG      (g_cfg.lightTheme ? RGB(228, 231, 236) : RGB(31, 31, 31))
#define GDI_COL_CARD_INPUT_BG  (g_cfg.lightTheme ? RGB(235, 238, 243) : RGB(36, 36, 36))
#define GDI_COL_EDIT_FG        (g_cfg.lightTheme ? RGB(17, 17, 20)    : RGB(255, 255, 255))
#define GDI_COL_PLACEHOLDER    (g_cfg.lightTheme ? RGB(108, 114, 122) : RGB(145, 145, 145))

// Zamanlayıcılar & Kontroller
#define IDT_UPDATE_TIMER       1001
#define IDT_ANIM_TIMER         1002
#define IDT_IDLE_TRIM          1003
#define IDT_SEARCH_DEBOUNCE    1004

#define IDC_HEADER_SEARCH      1010
#define IDC_FRIEND_ADD_EDIT    1020
#define IDC_MY_NAME_EDIT       1025
#define IDC_ROOM_JOIN_EDIT     1026
#define IDC_PL_PROMPT_EDIT     1027

#define IDM_CTX_PLAY           2001
#define IDM_CTX_OPEN_FOLDER    2003
#define IDM_CTX_REMOVE         2004
#define IDM_CTX_DELETE_DISK    2005
#define IDM_CTX_MULTI_SELECT   2006
#define IDM_CTX_PL_REMOVE_ITEM 2007
#define IDM_CTX_PL_ADD_NEW     2008
#define IDM_CTX_DOWNLOAD_ONLINE 2009
#define IDM_CTX_PL_ADD_BASE    2200
#define IDM_CTX_PL_ADD_MAX     2999

#define CMD_ACT_FOLDER         2101
#define CMD_ACT_IMPORT         2102
#define CMD_ACT_EXPORT         2103
#define CMD_ACT_CLEAR          2104
#define CMD_ACT_UPDATE         2105

#define WM_APP_POST_INIT       (WM_APP + 440)
#define WM_APP_JAM_AUTODL_DONE (WM_APP + 450)
#define WM_APP_JAM_AUTODL_PROG (WM_APP + 451)
#define WM_APP_PL_DL_PROGRESS  (WM_APP + 460)
#define WM_APP_PL_DL_TRACK_DONE (WM_APP + 461)
#define WM_APP_PL_DL_ALL_DONE  (WM_APP + 462)
#define WM_APP_STREAM_READY    (WM_APP + 470)
#define WM_APP_SPOTIFY_FETCHED (WM_APP + 471)

#define MAX_IMPORT_MISSING     256
#define MAX_HIDDEN_TRACKS      256

typedef enum {
    VIEW_LIBRARY  = 0,
    VIEW_SEARCH   = 1,
    VIEW_FRIENDS  = 2,
    VIEW_SETTINGS = 3
} MainView;

typedef enum {
    FRIENDS_TAB_LIST = 0,
    FRIENDS_TAB_REQUESTS,
    FRIENDS_TAB_ADD
} FriendsTab;

typedef enum {
    DL_BANNER_NONE = 0,
    DL_BANNER_SINGLE,
    DL_BANNER_PLAYLIST,
    DL_BANNER_UPDATE
} DlBannerMode;

typedef enum {
    ZONE_NONE = 0,
    ZONE_WIN_MIN,
    ZONE_WIN_MAX,
    ZONE_WIN_CLOSE,
    ZONE_HEADER_FRIENDS,
    ZONE_HEADER_MENU,
    ZONE_SEARCH_CAPSULE,
    ZONE_SEARCH_CLEAR,
    ZONE_NAV_LIB,
    ZONE_NAV_SEARCH,
    ZONE_NAV_FRIENDS,
    ZONE_NAV_SETTINGS,
    ZONE_SIDEBAR_TOGGLE,
    ZONE_SETTINGS_BACK,
    ZONE_SETTINGS_THEME_DARK,
    ZONE_SETTINGS_THEME_LIGHT,
    ZONE_SETTINGS_SIDEBAR_WIDE,
    ZONE_SETTINGS_SIDEBAR_RAIL,
    ZONE_SETTINGS_FOLDER,
    ZONE_SETTINGS_IMPORT,
    ZONE_SETTINGS_SPOTIFY_IMPORT,
    ZONE_SETTINGS_EXPORT,
    ZONE_SETTINGS_CLEAR,
    ZONE_SETTINGS_UPDATE,
    ZONE_SETTINGS_SYNC_GEN,
    ZONE_SETTINGS_SYNC_JOIN,
    ZONE_SETTINGS_SYNC_COPY,
    ZONE_SETTINGS_SYNC_UNPAIR,
    ZONE_SETTINGS_SYNC_AUTO_ON,
    ZONE_SETTINGS_SYNC_AUTO_OFF,
    ZONE_LIB_EMPTY_FOLDER,
    ZONE_LIB_EMPTY_SEARCH,
    ZONE_HERO_PLAY,
    ZONE_HERO_SHUFFLE,
    ZONE_SEARCH_CHOOSE_FOLDER,
    ZONE_JAM_LEAVE,
    ZONE_JAM_MISSING_DL,
    ZONE_JAM_COPY_CODE,
    ZONE_DL_CANCEL,
    ZONE_TOAST_ACCEPT,
    ZONE_TOAST_REJECT,
    ZONE_FRIENDS_REFRESH,
    ZONE_COPY_TAG,
    ZONE_EDIT_NAME,
    ZONE_FTAB0,
    ZONE_FTAB1,
    ZONE_FTAB2,
    ZONE_FRIEND_SEND,
    ZONE_JAM_START_ROOM,
    ZONE_JAM_CODE_JOIN,
    ZONE_JAM_CARD_LEAVE,
    ZONE_SHUFFLE,
    ZONE_PREV,
    ZONE_PLAY,
    ZONE_NEXT,
    ZONE_REPEAT,
    ZONE_SPEAKER,
    ZONE_SEEK,
    ZONE_VOL,
    ZONE_PL_CHIP_ALL,
    ZONE_PL_NEW,
    ZONE_PL_RENAME,
    ZONE_PL_DELETE,
    ZONE_SIDE_PL_NEW,
    ZONE_MULTI_ADD_PL,
    ZONE_MULTI_REMOVE,
    ZONE_MULTI_EXIT,
    ZONE_PL_MODAL_SAVE,
    ZONE_PL_MODAL_CANCEL,
    ZONE_GLASS_MODAL_BTN1,
    ZONE_GLASS_MODAL_BTN2,
    ZONE_GLASS_MODAL_BTN3,
    ZONE_GLASS_MODAL_CLOSE,
    ZONE_GLASS_MODAL_ITEM_BASE,
    ZONE_GLASS_MODAL_ITEM_MAX = ZONE_GLASS_MODAL_ITEM_BASE + 24,
    ZONE_DL_PAUSE_RESUME,
    ZONE_HEADER_DOWNLOAD_ALL,
    ZONE_MULTI_DOWNLOAD_SELECTED,
    ZONE_SEARCH_HISTORY_CLEAR,
    ZONE_SEARCH_HIST_ITEM_BASE,
    ZONE_SEARCH_HIST_ITEM_MAX = ZONE_SEARCH_HIST_ITEM_BASE + 16,
    ZONE_SEARCH_HIST_DEL_BASE,
    ZONE_SEARCH_HIST_DEL_MAX = ZONE_SEARCH_HIST_DEL_BASE + 16,
    ZONE_FRIEND_GEAR_BASE,
    ZONE_FRIEND_GEAR_MAX = ZONE_FRIEND_GEAR_BASE + 64,
    ZONE_ROW_DL_BASE,
    ZONE_ROW_DL_MAX = ZONE_ROW_DL_BASE + 64,
    ZONE_SEARCH_ROW_PAUSE,
    ZONE_SEARCH_ROW_CANCEL
} UiZone;

#define MAX_DRAWN_PL_UI 64

// =============================================================================
// GLOBAL DURUM
// =============================================================================
static int g_dpi = 96;
static inline int   S(int px)    { return MulDiv(px, g_dpi, 96); }
static inline float SF(float px) { return px * ((float)g_dpi / 96.0f); }

static HWND    g_hWnd = NULL;
static HWND    g_hSearchEdit = NULL;
static WNDPROC g_oldSearchEditProc = NULL;
static HWND    g_hFriendAddEdit = NULL;
static WNDPROC g_oldFriendAddEditProc = NULL;
static HWND    g_hNameEdit = NULL;
static WNDPROC g_oldNameEditProc = NULL;
static HWND    g_hRoomJoinEdit = NULL;
static WNDPROC g_oldRoomJoinEditProc = NULL;
static HWND    g_hPlPromptEdit = NULL;
static WNDPROC g_oldPlPromptEditProc = NULL;

static HFONT   g_hEditFont = NULL;
static HBRUSH  g_hBrSearchBg = NULL;
static HBRUSH  g_hBrCardInputBg = NULL;

static AppConfig    g_cfg;
static MainView     g_activeView = VIEW_LIBRARY;
static MainView     g_prevNonSettingsView = VIEW_LIBRARY;
static BOOL         g_searchAutoEntered = FALSE;

static int          g_currentTrack = -1;
static int          g_selectedTrack = -1;
static int          g_hoverTrack = -1;
static int          g_pressedTrack = -1;
static int          g_preMuteVol = 80;

// Tekil çalan parça kapağı, logo rozeti ve arama kartı GPU bitmap önbelleği
static D2DUiBitmap *g_pLogoBadgeBmp = NULL;
static BOOL         g_logoLoadTried = FALSE;
static D2DUiBitmap *g_pPlayingThumb = NULL;
static wchar_t      g_playingThumbKey[MAX_PATH] = {0};
static D2DUiBitmap *g_searchThumbs[SEARCH_MAX_RESULTS] = {0};
static LONG         g_searchThumbGen = 0;

// Aktif çalma listesi görünümü & sınırsız liste durumları
static wchar_t g_activePlaylistId[48] = {0}; // "" = Tüm Şarkılar
static int    *g_viewIndices = NULL;
static int     g_viewCount = 0;
static int     g_viewCap = 0;
static int     g_plPromptMode = 0; // 0: yok, 1: Yeni Liste, 2: Yeniden Adlandır, 3: Yeni Liste + Ekle
static int     g_plPromptTargetIdx = -1;
static int     g_plPendingAddTrackGlobal = -1;
static BOOL    g_plPendingAddMulti = FALSE;

// Akıcı kaydırma fiziği
static float g_scrollPosPx = 0.0f;
static float g_scrollTargetPx = 0.0f;
static float g_scrollVelPx = 0.0f;

static BOOL  g_animTimerActive = FALSE;
static DWORD g_lastAnimTick = 0;
static DWORD g_lastInputTick = 0;
static BOOL  g_isWindowActive = TRUE;
static BOOL  g_isMinimized = FALSE;

static UiZone g_hotZone = ZONE_NONE;
static UiZone g_pressedZone = ZONE_NONE;

static BOOL g_isDraggingSeek = FALSE;
static int  g_seekDragSec = 0;
static BOOL g_isDraggingVol = FALSE;
static BOOL g_isDraggingScrollbar = FALSE;
static int  g_scrollbarDragGrabOffsetY = 0;
static BOOL g_scrollbarHover = FALSE;

static BOOL  g_multiSelectMode = FALSE;
static BYTE *g_multiSelected = NULL;
static int   g_multiSelectedCap = 0;

static void EnsureMultiSelectedCap(int needed) {
    if (needed <= g_multiSelectedCap) return;
    int newCap = g_multiSelectedCap > 0 ? g_multiSelectedCap * 2 : 512;
    if (newCap < needed) newCap = needed + 64;
    BYTE *p = (BYTE*)realloc(g_multiSelected, (size_t)newCap);
    if (p) {
        memset(p + g_multiSelectedCap, 0, (size_t)(newCap - g_multiSelectedCap));
        g_multiSelected = p;
        g_multiSelectedCap = newCap;
    }
}

static void ClearMultiSelected(void) {
    if (g_multiSelected && g_multiSelectedCap > 0) {
        memset(g_multiSelected, 0, (size_t)g_multiSelectedCap);
    }
}

static BOOL IsTrackMultiSelected(int idx) {
    return (g_multiSelected && idx >= 0 && idx < g_multiSelectedCap && g_multiSelected[idx]);
}

static void SetTrackMultiSelected(int idx, BYTE val) {
    if (idx < 0) return;
    if (val) EnsureMultiSelectedCap(idx + 1);
    if (g_multiSelected && idx < g_multiSelectedCap) {
        g_multiSelected[idx] = val;
    }
}

// Yerel arama/filtreleme
static int    *g_filterIndices = NULL;
static int     g_filterCap = 0;
static int     g_filterCount = 0;
static BOOL    g_isFiltered = FALSE;
static wchar_t g_searchQuery[128] = {0};

// Liste sürükle-bırak sıralama
static int   g_dragFromIndex = -1;
static int   g_dragTargetIndex = -1;
static BOOL  g_isDraggingList = FALSE;
static POINT g_mouseDownPt = {0};

// Arkadaşlar & Jam durumu
static FriendsTab g_friendsTab = FRIENDS_TAB_LIST;
static BOOL       g_isEditingMyName = FALSE;
static wchar_t    g_friendAddMsg[128] = {0};
static BOOL       g_friendAddIsError = FALSE;
static wchar_t    g_roomJoinMsg[128] = {0};
static DWORD      g_copiedTagTick = 0;
static DWORD      g_copiedRoomTick = 0;
static DWORD      g_lastFriendsRefreshTick = 0;
static BOOL       g_isSyncingFromRemote = FALSE;
static BOOL       g_isCheckingUser = FALSE;
static DWORD      g_checkUserStartTick = 0;
static wchar_t    g_checkTargetTag[64] = {0};
static BOOL       g_networkStarted = FALSE;

// Jam otomatik parça indirici
static volatile LONG g_jamAutoDlBusy = 0;
static volatile LONG g_jamAutoDlCancel = 0;
static volatile int  g_jamAutoDlPct = 0;
typedef wchar_t JamTempPath[MAX_PATH];
static JamTempPath  *g_jamTempDownloaded = NULL;
static int           g_jamTempDownloadedCap = 0;
static int           g_jamTempDownloadedCount = 0;

static void AddJamTempDownloadedPath(const wchar_t *path) {
    if (!path || !path[0]) return;
    if (g_jamTempDownloadedCount >= g_jamTempDownloadedCap) {
        int newCap = g_jamTempDownloadedCap > 0 ? g_jamTempDownloadedCap * 2 : 64;
        JamTempPath *p = (JamTempPath*)realloc(g_jamTempDownloaded, (size_t)newCap * sizeof(JamTempPath));
        if (!p) return;
        g_jamTempDownloaded = p;
        g_jamTempDownloadedCap = newCap;
    }
    wcsncpy(g_jamTempDownloaded[g_jamTempDownloadedCount], path, MAX_PATH - 1);
    g_jamTempDownloaded[g_jamTempDownloadedCount][MAX_PATH - 1] = L'\0';
    g_jamTempDownloadedCount++;
}
static wchar_t       g_jamWantTitle[256] = {0};
static wchar_t       g_jamWantYtId[16]   = {0};
static int           g_jamWantBaseMs     = 0;
static DWORD         g_jamWantBaseTick   = 0;
static BOOL          g_jamWantPlaying    = TRUE;

// Evrensel indirme & güncelleme banner'ı
static DlBannerMode  g_dlMode = DL_BANNER_NONE;
static int           g_dlPercent = 0;
static int           g_dlDoneCount = 0;
static int           g_dlTotalCount = 0;
static DWORD         g_dlFinishHideTick = 0;
static wchar_t       g_dlHeadline[160] = {0};
static wchar_t       g_dlSubline[256] = {0};

static CRITICAL_SECTION     g_plDlCs;
static BOOL                 g_plDlCsReady = FALSE;
static MissingPlaylistTrack g_plDlQueue[MAX_IMPORT_MISSING];
static wchar_t              g_plDlOrigKeys[MAX_IMPORT_MISSING][MAX_PATH];
static int                  g_plDlHead = 0;
static int                  g_plDlTail = 0;
static volatile LONG        g_plDlRunning = 0;
static volatile LONG        g_plDlCancel = 0;
static DlControl            g_plDlCtrl = {0};
static HANDLE               g_plDlThreadHandle = NULL;
static wchar_t              g_plDlTargetPlaylistId[48] = {0};
static wchar_t              g_jamPeerTag[32] = {0};
static int                  g_jamSessionPrefOverride = -1;
static BOOL                 g_jamSessionAskShown = FALSE;
static JamRemoteSync        g_jamPendingSyncAfterAsk = {0};

typedef struct {
    BOOL    ok;
    wchar_t title[256];
    wchar_t ytId[16];
    wchar_t origKey[MAX_PATH];
} PlDlTrackDonePayload;

static wchar_t g_hiddenPaths[MAX_HIDDEN_TRACKS][MAX_PATH];
static int     g_hiddenCount = 0;

// Arama görünümü etkileşim dikdörtgenleri
static int  g_hoverYtIndex = -1;
static int  g_hoverYtBtnKind = 0; // 0=yok, 1=çal, 2=indir, 3=listeye ekle
static RECT rcSearchLocalRows[64];
static int  g_searchLocalShownCount = 0;
static int  g_searchLocalActualIdx[64];
static RECT rcSearchYtRows[SEARCH_MAX_RESULTS];
static RECT rcSearchYtPlayBtns[SEARCH_MAX_RESULTS];
static RECT rcSearchYtDlBtns[SEARCH_MAX_RESULTS];
static RECT rcSearchYtPlBtns[SEARCH_MAX_RESULTS];
static int  g_searchYtShownCount = 0;
static wchar_t g_plPendingOnlineKey[MAX_PATH] = {0};

// İndirmeden doğrudan çevrimiçi akış oynatma durumu
typedef struct {
    BOOL    active;
    BOOL    loading;
    BOOL    retried;
    int     searchIdx;
    int     playlistTrackIdx;
    wchar_t videoId[16];
    wchar_t title[256];
    wchar_t artist[128];
    int     durationSec;
} OnlineStreamState;

typedef struct {
    LONG    gen;
    wchar_t videoId[16];
    wchar_t localUrl[256];
    BOOL    ok;
} OnlineStreamReadyPayload;

typedef struct {
    wchar_t          playlistName[128];
    SpotifyTrackItem tracks[120];
    int              trackCount;
} SpotifyFetchedPayload;

static OnlineStreamState g_onlineStream = {0};
static volatile LONG     g_streamResolveGen = 0;

// Hit-test dikdörtgenleri
static RECT rcTopBar, rcWinMin, rcWinMax, rcWinClose, rcHeaderFriends, rcHeaderMenu;
static RECT rcSearchBox, rcSearchClear;
static RECT rcSidebar, rcSideToggle, rcNavLib, rcNavSearch, rcNavFriends, rcNavSettings;
static RECT rcSidePlNewBtn, rcSidePls[MAX_DRAWN_PL_UI];
static int  g_drawnSidePlIdx[MAX_DRAWN_PL_UI];
static int  g_drawnSidePlCount = 0;
static int  g_hoverSidePl = -1;

static RECT rcPlChipAll, rcPlNewBtn, rcPlRenameBtn, rcPlDeleteBtn;
static RECT rcMultiAddPlBtn, rcMultiRemoveBtn, rcMultiExitBtn;
static RECT rcPlChips[MAX_DRAWN_PL_UI];
static int  g_drawnPlChipIdx[MAX_DRAWN_PL_UI];
static int  g_drawnPlChipCount = 0;
static int  g_hoverPlChip = -2; // -2: yok, -1: Tüm Şarkılar, >=0: özel liste

static RECT rcPlModalBox, rcPlModalSave, rcPlModalCancel;

typedef enum {
    GLASS_MODAL_NONE = 0,
    GLASS_MODAL_CONFIRM,
    GLASS_MODAL_INFO,
    GLASS_MODAL_JAM_PREF,
    GLASS_MODAL_IMPORT_CHOICE,
    GLASS_MODAL_MENU_TRACK,
    GLASS_MODAL_MENU_ADD_PL,
    GLASS_MODAL_MENU_EXPORT
} GlassModalKind;

typedef enum {
    CONFIRM_NONE = 0,
    CONFIRM_INITIAL_SYNC,
    CONFIRM_DELETE_TRACK_DISK,
    CONFIRM_DELETE_PLAYLIST,
    CONFIRM_REMOVE_FRIEND,
    CONFIRM_UNPAIR_DEVICE,
    CONFIRM_UPDATE_AVAILABLE
} GlassConfirmAction;

static GlassModalKind         g_glassModalKind = GLASS_MODAL_NONE;
static GlassConfirmAction     g_glassConfirmAction = CONFIRM_NONE;
static wchar_t                g_glassTitle[128] = {0};
static wchar_t                g_glassMsg[512] = {0};
static wchar_t                g_glassExtraStr[MAX_PATH] = {0};
static int                    g_glassExtraInt = 0;
static BOOL                   g_glassIsAcceptFlow = FALSE;
static SpotifyFetchedPayload *g_glassSpotifyPayload = NULL;

static RECT rcGlassBox;
static RECT rcGlassBtn1;
static RECT rcGlassBtn2;
static RECT rcGlassBtn3;
static RECT rcGlassItems[24];
static wchar_t g_glassItemLabels[24][128];
static int     g_glassItemIds[24] = {0};
static int     g_glassItemCount = 0;
static int     g_glassSelectedPref = -1;
static wchar_t g_glassUpdateUrl[512] = {0};
static POINT   g_glassMenuAnchor = {0};
static BOOL    g_glassIsJamSendFlow = FALSE;
static BOOL    g_glassIsJamRuntimeAsk = FALSE;
static BOOL    g_glassAddPlIsSearchOnline = FALSE;

// İndirme kontrolleri, arama geçmişi ve 3 indirme yöntemi UI rect'leri
static RECT rcDlPauseResume;
static RECT rcHeaderDownloadAll;
static RECT rcMultiDownloadSelected;
static RECT rcSearchHistoryClear;
static RECT rcSearchHistoryItems[16];
static RECT rcSearchHistoryDels[16];
static int  g_drawnSearchHistCount = 0;
static RECT rcFriendGearBtns[MAX_FRIENDS];
static int  g_drawnTrackRowDlViewIdx[64];
static RECT rcTrackRowDlBtns[64];
static RECT rcSearchRowPauseBtn;
static RECT rcSearchRowCancelBtn;
static RECT rcSettingsBack, rcSetThemeDark, rcSetThemeLight, rcSetSideWide, rcSetSideRail;
static RECT rcSetSyncGen, rcSetSyncJoin, rcSetSyncCopy, rcSetSyncUnpair, rcSetSyncAutoOn, rcSetSyncAutoOff;
static RECT rcSetFolder, rcSetImport, rcSetSpotifyImport, rcSetExport, rcSetClear, rcSetUpdate;
static RECT rcContent, rcHeroPlay, rcHeroShuffle, rcLibEmptyFolder, rcLibEmptySearch, rcListArea, rcScrollbarTrack, rcScrollbarThumb;
static RECT rcSearchFolderBtn;
static RECT rcJamStage, rcJamLeave, rcJamMissingBtn, rcJamBannerCodeBtn;
static RECT rcDlStage, rcDlCancel;
static RECT rcToastBox, rcToastAccept, rcToastReject;
static RECT rcDock, rcShuffle, rcPrev, rcPlay, rcNext, rcRepeat, rcSeekBar, rcSeekHit, rcSpeaker, rcVolBar, rcVolHit;
static RECT rcFriendsRefresh, rcCopyTag, rcEditName, rcFriendsTab0, rcFriendsTab1, rcFriendsTab2;
static RECT rcFriendSendBtn, rcJamStartRoomBtn, rcJamCopyCodeBtn, rcJamCodeJoinBtn, rcJamCodeBox, rcFriendAddBox, rcJamCardLeaveBtn;
static RECT rcFriendActionBtns[MAX_FRIENDS], rcFriendRemoveBtns[MAX_FRIENDS];
static RECT rcReqAcceptBtns[MAX_REQUESTS], rcReqRejectBtns[MAX_REQUESTS];
static int  g_hotFriendSub = 0; // 0=none, 1=action, 2=remove, 3=accept, 4=reject
static int  g_hotFriendIdx = -1;

// =============================================================================
// ÖN BİLDİRİMLER & METRİK YARDIMCILARI
// =============================================================================
static void RebuildActivePlaylistView(void);
static void ApplyFilter(const wchar_t *query);
static void UpdateEditLayout(HWND hWnd);
static void StartAnimLoop(HWND hWnd);
static void UpdateTimerSchedule(HWND hWnd);
static void PlayTrack(int index);
static void SelectFolderDialog(void);
static void ImportPlaylistDialog(void);
static void ExportPlaylistDialog(void);
static void HandleSmartPlaylistImport(const wchar_t *m3uPath);
static void EnqueueSharedPlaylistDownloadsWithKeys(const MissingPlaylistTrack *items, const wchar_t (*origKeys)[MAX_PATH], int count, const wchar_t *targetPlaylistId);
static void EnqueueSharedPlaylistDownloads(const MissingPlaylistTrack *items, int count, const wchar_t *targetPlaylistId);
static BOOL PauseSharedPlaylistDownloads(void);
static BOOL ResumeSharedPlaylistDownloads(void);
static void CancelSharedPlaylistDownloads(void);
static void StartOnlineJamTrackStream(HWND hWnd, const wchar_t *trackTitle, const wchar_t *ytId, int remotePosMs, DWORD recvTick, BOOL remotePlaying);
static void ApplyRemoteJamSync(const JamRemoteSync *rs);
static void TriggerPendingFriendRequestSend(HWND hWnd, const wchar_t *targetTag);
static void DoExportChosenPlaylist(HWND hWnd, int chosen);

static inline int GetTopBarH(void)  { return S(54); }
static inline int GetDockH(void)    { return S(84); }
static inline int GetGapPx(void)    { return S(8);  }
static inline BOOL IsSidebarCompact(int clientW) {
    return (clientW < S(840)) || (g_cfg.sidebarCollapsed != 0);
}
static inline int GetSidebarW(int clientW) {
    return IsSidebarCompact(clientW) ? S(68) : S(232);
}

static void EnsureLogoBadgeLoaded(void) {
    if (g_pLogoBadgeBmp || g_logoLoadTried) return;
    g_logoLoadTried = TRUE;
    HMODULE hMod = GetModuleHandleW(NULL);
    HRSRC hRes = FindResourceW(hMod, MAKEINTRESOURCEW(101), RT_RCDATA);
    if (hRes) {
        DWORD sz = SizeofResource(hMod, hRes);
        HGLOBAL hGlob = LoadResource(hMod, hRes);
        if (hGlob && sz > 0) {
            const void *bytes = LockResource(hGlob);
            if (bytes) {
                g_pLogoBadgeBmp = D2D_CreateBitmapFromMemory(bytes, (size_t)sz);
            }
        }
    }
}

static void ApplyThemeResources(HWND hWnd) {
    if (g_hBrSearchBg) { DeleteObject(g_hBrSearchBg); g_hBrSearchBg = NULL; }
    if (g_hBrCardInputBg) { DeleteObject(g_hBrCardInputBg); g_hBrCardInputBg = NULL; }
    g_hBrSearchBg    = CreateSolidBrush(GDI_COL_SEARCH_BG);
    g_hBrCardInputBg = CreateSolidBrush(GDI_COL_CARD_INPUT_BG);
    if (hWnd) {
        BOOL darkMode = g_cfg.lightTheme ? FALSE : TRUE;
        DwmSetWindowAttribute(hWnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &darkMode, sizeof(darkMode));
        if (g_hSearchEdit)    InvalidateRect(g_hSearchEdit, NULL, TRUE);
        if (g_hFriendAddEdit) InvalidateRect(g_hFriendAddEdit, NULL, TRUE);
        if (g_hNameEdit)      InvalidateRect(g_hNameEdit, NULL, TRUE);
        if (g_hRoomJoinEdit)  InvalidateRect(g_hRoomJoinEdit, NULL, TRUE);
        if (g_hPlPromptEdit)  InvalidateRect(g_hPlPromptEdit, NULL, TRUE);
        InvalidateRect(hWnd, NULL, FALSE);
    }
}
static inline int GetTrackRowH(void) { return S(50); }
static inline int GetHeroH(void)     { return S(124); }
static inline int GetColHdrH(void)   { return S(30); }

static int GetContentBannerH(void) {
    int h = 0;
    if (Jam_GetState() != JAM_STATE_NONE) h += S(54);
    if (g_dlMode != DL_BANNER_NONE) h += S(54);
    return h;
}

static void ReleaseSearchBitmaps(void) {
    for (int i = 0; i < SEARCH_MAX_RESULTS; i++) {
        if (g_searchThumbs[i]) {
            D2D_FreeBitmap(g_searchThumbs[i]);
            g_searchThumbs[i] = NULL;
        }
    }
}

static void ReleasePlayingBitmap(void) {
    if (g_pPlayingThumb) {
        D2D_FreeBitmap(g_pPlayingThumb);
        g_pPlayingThumb = NULL;
    }
    g_playingThumbKey[0] = L'\0';
}

static void InitEditFont(int dpi) {
    g_dpi = (dpi > 0) ? dpi : 96;
    if (g_hEditFont) DeleteObject(g_hEditFont);
    g_hEditFont = CreateFontW(
        -MulDiv(11, g_dpi, 96), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
    );
}

static void TriggerImmediateFriendsRefresh(void) {
    g_lastFriendsRefreshTick = GetTickCount();
    Friends_RequestAllStatuses();
}

static void SyncLocalTrackToFriends(void) {
    const wchar_t *curTitle = L"";
    if (g_currentTrack >= 0 && g_currentTrack < Playlist_Count()) {
        curTitle = Playlist_Get(g_currentTrack)->title;
    } else if (g_onlineStream.active && g_onlineStream.title[0]) {
        curTitle = g_onlineStream.title;
    }
    Friends_SetLocalTrackState(Player_IsPlaying(), curTitle);
}

static void EnsureSocialNetworkStarted(void) {
    if (g_networkStarted || !g_hWnd) return;
    g_networkStarted = TRUE;
    wchar_t myInitTag[32] = {0};
    Friends_GetMyTag(myInitTag, 32);
    char myInitKey[64] = {0};
    Network_TagToTopicKeyW(myInitTag, myInitKey, sizeof(myInitKey));
    Network_Init(g_hWnd, myInitKey);
    Friends_SubscribeMyChannels();
}

static void CopyToClipboard(HWND hWnd, const wchar_t *text) {
    if (!text || !OpenClipboard(hWnd)) return;
    EmptyClipboard();
    size_t len = (wcslen(text) + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, len);
    if (hMem) {
        void *ptr = GlobalLock(hMem);
        if (ptr) {
            memcpy(ptr, text, len);
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        }
    }
    CloseClipboard();
}

static void FormatTime(int totalSec, wchar_t *buf) {
    if (totalSec < 0) totalSec = 0;
    int m = totalSec / 60;
    int s = totalSec % 60;
    _snwprintf(buf, 15, L"%d:%02d", m, s);
    buf[15] = L'\0';
}

// =============================================================================
// LİSTE KALICILIĞI & GİZLİ PARÇA YÖNETİMİ
// =============================================================================
static BOOL GetAppDataPlaylistStatePath(wchar_t *outPath, int maxLen) {
    if (!outPath || maxLen < MAX_PATH) return FALSE;
    wchar_t appData[MAX_PATH] = {0};
    if (!GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH - 1) || !appData[0]) return FALSE;
    _snwprintf(outPath, maxLen - 1, L"%s\\Aurns", appData);
    outPath[maxLen - 1] = L'\0';
    CreateDirectoryW(outPath, NULL);
    PathAppendW(outPath, L"playlist_state.dat");
    return TRUE;
}

static void AddHiddenTrackPath(const wchar_t *path) {
    if (!path || !path[0]) return;
    for (int i = 0; i < g_hiddenCount; i++) {
        if (_wcsicmp(g_hiddenPaths[i], path) == 0) return;
    }
    if (g_hiddenCount < MAX_HIDDEN_TRACKS) {
        wcsncpy(g_hiddenPaths[g_hiddenCount], path, MAX_PATH - 1);
        g_hiddenPaths[g_hiddenCount][MAX_PATH - 1] = L'\0';
        g_hiddenCount++;
    }
}

static void RemoveHiddenTrackPath(const wchar_t *path) {
    if (!path || !path[0]) return;
    for (int i = 0; i < g_hiddenCount; i++) {
        if (_wcsicmp(g_hiddenPaths[i], path) == 0) {
            for (int j = i; j < g_hiddenCount - 1; j++) wcscpy(g_hiddenPaths[j], g_hiddenPaths[j + 1]);
            g_hiddenCount--;
            break;
        }
    }
}

static void SavePlaylistPersistence(void) {
    wchar_t statePath[MAX_PATH];
    if (!GetAppDataPlaylistStatePath(statePath, MAX_PATH)) return;
    FILE *f = _wfopen(statePath, L"wb");
    if (!f) return;

    char utf8[MAX_PATH * 3];
    int count = Playlist_Count();
    for (int i = 0; i < count; i++) {
        const PlaylistItem *it = Playlist_Get(i);
        if (it && it->filePath[0]) {
            utf8[0] = '\0';
            WideCharToMultiByte(CP_UTF8, 0, it->filePath, -1, utf8, sizeof(utf8) - 1, NULL, NULL);
            if (utf8[0]) fprintf(f, "ORDER|%s\n", utf8);
        }
    }
    for (int i = 0; i < g_hiddenCount; i++) {
        if (g_hiddenPaths[i][0]) {
            utf8[0] = '\0';
            WideCharToMultiByte(CP_UTF8, 0, g_hiddenPaths[i], -1, utf8, sizeof(utf8) - 1, NULL, NULL);
            if (utf8[0]) fprintf(f, "HIDDEN|%s\n", utf8);
        }
    }
    fclose(f);
}

static void ApplySavedPlaylistPersistence(BOOL loadHiddenFromDisk) {
    wchar_t statePath[MAX_PATH];
    if (!GetAppDataPlaylistStatePath(statePath, MAX_PATH)) return;
    FILE *f = _wfopen(statePath, L"rb");
    if (!f) return;

    if (loadHiddenFromDisk) g_hiddenCount = 0;

    char line[MAX_PATH * 3 + 32];
    if (loadHiddenFromDisk) {
        while (fgets(line, sizeof(line), f)) {
            size_t len = strlen(line);
            while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
            if (strncmp(line, "HIDDEN|", 7) == 0) {
                wchar_t wPath[MAX_PATH] = {0};
                MultiByteToWideChar(CP_UTF8, 0, line + 7, -1, wPath, MAX_PATH - 1);
                AddHiddenTrackPath(wPath);
            }
        }
        fseek(f, 0, SEEK_SET);
    }

    for (int i = Playlist_Count() - 1; i >= 0; i--) {
        const PlaylistItem *it = Playlist_Get(i);
        if (!it) continue;
        for (int h = 0; h < g_hiddenCount; h++) {
            if (_wcsicmp(it->filePath, g_hiddenPaths[h]) == 0) {
                if (g_currentTrack == i) g_currentTrack = -1;
                else if (g_currentTrack > i) g_currentTrack--;
                Playlist_Remove(i);
                break;
            }
        }
    }

    int dst = 0;
    int total = Playlist_Count();
    while (dst < total && fgets(line, sizeof(line), f)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
        if (strncmp(line, "ORDER|", 6) == 0) {
            wchar_t wPath[MAX_PATH] = {0};
            MultiByteToWideChar(CP_UTF8, 0, line + 6, -1, wPath, MAX_PATH - 1);
            if (!wPath[0]) continue;
            for (int k = dst; k < total; k++) {
                const PlaylistItem *it = Playlist_Get(k);
                if (it && _wcsicmp(it->filePath, wPath) == 0) {
                    if (k != dst) {
                        Playlist_Move(k, dst);
                        if (g_currentTrack == k) g_currentTrack = dst;
                        else if (g_currentTrack >= dst && g_currentTrack < k) g_currentTrack++;
                    }
                    dst++;
                    break;
                }
            }
        }
    }
    fclose(f);
}

static int GetEffectiveJamPref(const wchar_t *peerTag) {
    if (g_jamSessionPrefOverride >= FRIEND_JAM_PREF_ASK &&
        g_jamSessionPrefOverride <= FRIEND_JAM_PREF_DOWNLOAD_TEMP) {
        return g_jamSessionPrefOverride;
    }
    const wchar_t *tag = (peerTag && peerTag[0]) ? peerTag : g_jamPeerTag;
    if (tag && tag[0]) return Friends_GetJamPref(tag);
    return g_cfg.jamKeepDownloads ? FRIEND_JAM_PREF_DOWNLOAD_KEEP : FRIEND_JAM_PREF_DOWNLOAD_TEMP;
}

static void CleanupJamSessionTempTracks(void) {
    int effPref = GetEffectiveJamPref(NULL);
    BOOL shouldDelete = (effPref == FRIEND_JAM_PREF_DOWNLOAD_TEMP) || (!g_jamPeerTag[0] && !g_cfg.jamKeepDownloads);
    if (!shouldDelete) {
        for (int ti = 0; ti < g_jamTempDownloadedCount; ti++) g_jamTempDownloaded[ti][0] = L'\0';
        g_jamTempDownloadedCount = 0;
        return;
    }
    BOOL deletedAny = FALSE;
    for (int ti = 0; ti < g_jamTempDownloadedCount; ti++) {
        if (g_jamTempDownloaded[ti][0]) {
            for (int pi = Playlist_Count() - 1; pi >= 0; pi--) {
                const PlaylistItem *item = Playlist_Get(pi);
                if (item && _wcsicmp(item->filePath, g_jamTempDownloaded[ti]) == 0) {
                    if (pi == g_currentTrack) {
                        Player_Stop();
                        ReleasePlayingBitmap();
                        g_currentTrack = -1;
                    } else if (pi < g_currentTrack) {
                        g_currentTrack--;
                    }
                    if (g_selectedTrack == pi) g_selectedTrack = -1;
                    else if (g_selectedTrack > pi) g_selectedTrack--;
                    Playlist_Remove(pi);
                    deletedAny = TRUE;
                    break;
                }
            }
            UserPlaylists_RemovePathEverywhere(g_jamTempDownloaded[ti]);
            DeleteFileW(g_jamTempDownloaded[ti]);
            g_jamTempDownloaded[ti][0] = L'\0';
        }
    }
    g_jamTempDownloadedCount = 0;
    if (deletedAny) {
        UserPlaylists_Save(L"user_playlists.json");
        SavePlaylistPersistence();
        if (g_selectedTrack < 0 && Playlist_Count() > 0) g_selectedTrack = 0;
        ApplyFilter(g_searchQuery);
    }
}

static void EnsureDefaultMusicFolder(wchar_t *outFolder, int maxLen) {
    if (g_cfg.lastFolder[0] && GetFileAttributesW(g_cfg.lastFolder) != INVALID_FILE_ATTRIBUTES) {
        wcsncpy(outFolder, g_cfg.lastFolder, maxLen - 1);
        outFolder[maxLen - 1] = L'\0';
        return;
    }
    wchar_t myMusic[MAX_PATH] = {0};
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_MYMUSIC, NULL, SHGFP_TYPE_CURRENT, myMusic)) && myMusic[0]) {
        _snwprintf(outFolder, maxLen - 1, L"%ls\\Aurns", myMusic);
        outFolder[maxLen - 1] = L'\0';
        SHCreateDirectoryExW(NULL, outFolder, NULL);
    } else {
        GetModuleFileNameW(NULL, outFolder, maxLen);
        PathRemoveFileSpecW(outFolder);
        PathAppendW(outFolder, L"Müzikler");
        CreateDirectoryW(outFolder, NULL);
    }
    wcsncpy(g_cfg.lastFolder, outFolder, MAX_PATH - 1);
    g_cfg.lastFolder[MAX_PATH - 1] = L'\0';
    Config_Save(&g_cfg, L"config.json");
}

// =============================================================================
// SINIRSIZ ÇALMA LİSTESİ GÖRÜNÜM YARDIMCILARI & KAYDIRMA HESAPLARI
// =============================================================================
static int EnsureViewCapacity(int needed) {
    if (needed <= g_viewCap) return 1;
    int newCap = (g_viewCap > 0) ? g_viewCap * 2 : 256;
    while (newCap < needed) newCap *= 2;
    int *grown = (int*)realloc(g_viewIndices, (size_t)newCap * sizeof(int));
    if (!grown) return 0;
    g_viewIndices = grown;
    g_viewCap = newCap;
    return 1;
}

static void RebuildActivePlaylistView(void) {
    g_viewCount = 0;
    int total = Playlist_Count();
    if (!g_activePlaylistId[0]) {
        if (total > 0 && EnsureViewCapacity(total)) {
            for (int i = 0; i < total; i++) {
                const PlaylistItem *it = Playlist_Get(i);
                if (it && !Playlist_IsOnlineKey(it->filePath)) {
                    g_viewIndices[g_viewCount++] = i;
                }
            }
        }
        return;
    }

    int lIdx = UserPlaylists_FindById(g_activePlaylistId);
    if (lIdx < 0) {
        g_activePlaylistId[0] = L'\0';
        if (total > 0 && EnsureViewCapacity(total)) {
            for (int i = 0; i < total; i++) {
                const PlaylistItem *it = Playlist_Get(i);
                if (it && !Playlist_IsOnlineKey(it->filePath)) {
                    g_viewIndices[g_viewCount++] = i;
                }
            }
        }
        return;
    }

    const UserPlaylist *pl = UserPlaylists_Get(lIdx);
    if (!pl || pl->trackCount <= 0) return;

    if (!EnsureViewCapacity(pl->trackCount)) return;
    for (int t = 0; t < pl->trackCount; t++) {
        const wchar_t *key = pl->tracks[t].path;
        if (Playlist_IsOnlineKey(key)) {
            wchar_t ytId[16] = {0}, parsedTitle[256] = {0};
            Playlist_ParseOnlineKey(key, ytId, 16, parsedTitle, 256);
            int localMatch = ytId[0]
                ? Playlist_FindExactForYoutube(parsedTitle, ytId)
                : Playlist_FindBestMatch(parsedTitle, NULL);
            if (localMatch >= 0) {
                g_viewIndices[g_viewCount++] = localMatch;
            } else {
                int onlineIdx = Playlist_EnsureOnlineItem(key);
                if (onlineIdx >= 0) g_viewIndices[g_viewCount++] = onlineIdx;
            }
            continue;
        }
        int curTotal = Playlist_Count();
        for (int gi = 0; gi < curTotal; gi++) {
            const PlaylistItem *it = Playlist_Get(gi);
            if (it && _wcsicmp(it->filePath, key) == 0) {
                g_viewIndices[g_viewCount++] = gi;
                break;
            }
        }
    }
}

static inline int GetViewCount(void) {
    return g_viewCount;
}

static inline int GetViewGlobalIdx(int dispIdx) {
    if (dispIdx < 0 || dispIdx >= g_viewCount || !g_viewIndices) return -1;
    return g_viewIndices[dispIdx];
}

static int FindViewPosForGlobal(int globalIdx) {
    if (globalIdx < 0) return -1;
    for (int i = 0; i < g_viewCount; i++) {
        if (g_viewIndices[i] == globalIdx) return i;
    }
    return -1;
}

static int FindNextInActiveView(int curGlobal, int shuffle, int repeatMode) {
    int n = GetViewCount();
    if (n <= 0) return -1;
    if (repeatMode == 2 && curGlobal >= 0 && curGlobal < Playlist_Count()) return curGlobal;

    int curPos = FindViewPosForGlobal(curGlobal);
    if (shuffle) {
        if (n == 1) return GetViewGlobalIdx(0);
        int pick = rand() % n;
        if (pick == curPos) pick = (curPos + 1) % n;
        return GetViewGlobalIdx(pick);
    }

    if (curPos < 0) return GetViewGlobalIdx(0);
    if (curPos + 1 < n) return GetViewGlobalIdx(curPos + 1);
    return (repeatMode > 0) ? GetViewGlobalIdx(0) : -1;
}

static int FindPrevInActiveView(int curGlobal) {
    int n = GetViewCount();
    if (n <= 0) return -1;
    int curPos = FindViewPosForGlobal(curGlobal);
    if (curPos <= 0) return GetViewGlobalIdx(n - 1);
    return GetViewGlobalIdx(curPos - 1);
}

static void SelectActivePlaylistById(const wchar_t *plId) {
    if (plId && plId[0]) {
        wcsncpy(g_activePlaylistId, plId, 47);
        g_activePlaylistId[47] = L'\0';
    } else {
        g_activePlaylistId[0] = L'\0';
    }
    g_multiSelectMode = FALSE;
    ClearMultiSelected();
    g_scrollPosPx = 0.0f;
    g_scrollTargetPx = 0.0f;
    RebuildActivePlaylistView();
    if (g_viewCount > 0) g_selectedTrack = GetViewGlobalIdx(0);
    else g_selectedTrack = -1;
    if (g_hWnd) {
        UpdateEditLayout(g_hWnd);
        InvalidateRect(g_hWnd, NULL, FALSE);
        UpdateTimerSchedule(g_hWnd);
    }
}

static void AddPendingTracksToPlaylistIndex(int listIdx) {
    if (listIdx < 0 || listIdx >= UserPlaylists_Count()) return;
    if (g_plPendingAddMulti) {
        int vc = GetViewCount();
        for (int di = 0; di < vc; di++) {
            int gi = GetViewGlobalIdx(di);
            if (IsTrackMultiSelected(gi)) {
                const PlaylistItem *it = Playlist_Get(gi);
                if (it && it->filePath[0]) UserPlaylists_AddTrack(listIdx, it->filePath);
            }
        }
        g_multiSelectMode = FALSE;
        ClearMultiSelected();
    } else if (g_plPendingAddTrackGlobal >= 0) {
        const PlaylistItem *it = Playlist_Get(g_plPendingAddTrackGlobal);
        if (it && it->filePath[0]) UserPlaylists_AddTrack(listIdx, it->filePath);
    }
    g_plPendingAddTrackGlobal = -1;
    g_plPendingAddMulti = FALSE;
    UserPlaylists_Save(L"user_playlists.json");
    RebuildActivePlaylistView();
}

static void CloseGlassModal(HWND hWnd) {
    g_glassModalKind = GLASS_MODAL_NONE;
    g_glassConfirmAction = CONFIRM_NONE;
    g_glassTitle[0] = L'\0';
    g_glassMsg[0] = L'\0';
    g_glassExtraStr[0] = L'\0';
    g_glassUpdateUrl[0] = L'\0';
    g_glassExtraInt = 0;
    g_glassItemCount = 0;
    g_glassSelectedPref = -1;
    g_glassIsAcceptFlow = FALSE;
    g_glassIsJamSendFlow = FALSE;
    g_glassIsJamRuntimeAsk = FALSE;
    g_glassAddPlIsSearchOnline = FALSE;
    memset(g_glassItemIds, 0, sizeof(g_glassItemIds));
    if (g_glassSpotifyPayload) {
        free(g_glassSpotifyPayload);
        g_glassSpotifyPayload = NULL;
    }
    if (hWnd) {
        UpdateEditLayout(hWnd);
        InvalidateRect(hWnd, NULL, FALSE);
    }
}

static void OpenGlassConfirm(HWND hWnd, GlassConfirmAction act, const wchar_t *title, const wchar_t *msg, const wchar_t *extraStr, int extraInt) {
    CloseGlassModal(NULL);
    g_glassModalKind = GLASS_MODAL_CONFIRM;
    g_glassConfirmAction = act;
    wcsncpy(g_glassTitle, title ? title : L"Onay", 127);
    g_glassTitle[127] = L'\0';
    wcsncpy(g_glassMsg, msg ? msg : L"", 511);
    g_glassMsg[511] = L'\0';
    if (extraStr) {
        wcsncpy(g_glassExtraStr, extraStr, MAX_PATH - 1);
        g_glassExtraStr[MAX_PATH - 1] = L'\0';
        wcsncpy(g_glassUpdateUrl, extraStr, 511);
        g_glassUpdateUrl[511] = L'\0';
    }
    g_glassExtraInt = extraInt;
    if (hWnd) { UpdateEditLayout(hWnd); InvalidateRect(hWnd, NULL, FALSE); }
}

static void OpenGlassInfo(HWND hWnd, const wchar_t *title, const wchar_t *msg) {
    CloseGlassModal(NULL);
    g_glassModalKind = GLASS_MODAL_INFO;
    wcsncpy(g_glassTitle, title ? title : L"Bilgi", 127);
    g_glassTitle[127] = L'\0';
    wcsncpy(g_glassMsg, msg ? msg : L"", 511);
    g_glassMsg[511] = L'\0';
    if (hWnd) { UpdateEditLayout(hWnd); InvalidateRect(hWnd, NULL, FALSE); }
}

static void OpenGlassJamPrefModal(HWND hWnd, const wchar_t *tag, const wchar_t *name, BOOL isAcceptFlow, BOOL isSendFlow, BOOL isRuntimeAsk) {
    CloseGlassModal(NULL);
    g_glassModalKind = GLASS_MODAL_JAM_PREF;
    g_glassIsAcceptFlow = isAcceptFlow;
    g_glassIsJamSendFlow = isSendFlow;
    g_glassIsJamRuntimeAsk = isRuntimeAsk;
    if (tag) {
        wcsncpy(g_glassExtraStr, tag, MAX_PATH - 1);
        g_glassExtraStr[MAX_PATH - 1] = L'\0';
    }
    _snwprintf(g_glassTitle, 127, L"Arkadaş Jam Tercihi — %ls", (name && name[0]) ? name : ((tag && tag[0]) ? tag : L"Arkadaş"));
    g_glassTitle[127] = L'\0';
    wcscpy(g_glassMsg, isRuntimeAsk
        ? L"Bu Jam oturumunda sende olmayan parçalar nasıl çalınsın?"
        : L"Bu arkadaşınızla ortak Jam yaparken parçaların nasıl işleneceğini seçin:");

    if (isRuntimeAsk) {
        g_glassItemCount = 3;
        wcscpy(g_glassItemLabels[0], L"1: İndirmeden Akıştan Çal");     g_glassItemIds[0] = FRIEND_JAM_PREF_STREAM;
        wcscpy(g_glassItemLabels[1], L"2: İndir ve Kütüphanede Kalsın"); g_glassItemIds[1] = FRIEND_JAM_PREF_DOWNLOAD_KEEP;
        wcscpy(g_glassItemLabels[2], L"3: İndir ama Jam Bitince Sil");  g_glassItemIds[2] = FRIEND_JAM_PREF_DOWNLOAD_TEMP;
        g_glassSelectedPref = FRIEND_JAM_PREF_STREAM;
    } else {
        g_glassItemCount = 4;
        wcscpy(g_glassItemLabels[0], L"0: Her Jam Başladığında Bana Sor"); g_glassItemIds[0] = FRIEND_JAM_PREF_ASK;
        wcscpy(g_glassItemLabels[1], L"1: İndirmeden Akıştan Çal");        g_glassItemIds[1] = FRIEND_JAM_PREF_STREAM;
        wcscpy(g_glassItemLabels[2], L"2: İndir ve Kütüphanede Kalsın");   g_glassItemIds[2] = FRIEND_JAM_PREF_DOWNLOAD_KEEP;
        wcscpy(g_glassItemLabels[3], L"3: İndir ama Jam Bitince Sil");    g_glassItemIds[3] = FRIEND_JAM_PREF_DOWNLOAD_TEMP;
        int curPref = (tag && tag[0]) ? Friends_GetJamPref(tag) : FRIEND_JAM_PREF_ASK;
        g_glassSelectedPref = (curPref >= 0 && curPref <= 3) ? curPref : FRIEND_JAM_PREF_ASK;
    }
    if (hWnd) { UpdateEditLayout(hWnd); InvalidateRect(hWnd, NULL, FALSE); }
}

static void OpenGlassImportChoiceModal(HWND hWnd, SpotifyFetchedPayload *spPayload, const wchar_t *jsonPath) {
    CloseGlassModal(NULL);
    g_glassModalKind = GLASS_MODAL_IMPORT_CHOICE;
    if (spPayload) {
        g_glassSpotifyPayload = spPayload;
        _snwprintf(g_glassTitle, 127, L"Spotify Listesi: %ls", spPayload->playlistName[0] ? spPayload->playlistName : L"Liste");
        g_glassTitle[127] = L'\0';
        int localCnt = 0;
        for (int i = 0; i < spPayload->trackCount; i++) {
            wchar_t full[384];
            if (spPayload->tracks[i].artist[0]) _snwprintf(full, 383, L"%ls - %ls", spPayload->tracks[i].artist, spPayload->tracks[i].title);
            else _snwprintf(full, 383, L"%ls", spPayload->tracks[i].title);
            full[383] = L'\0';
            if (Playlist_FindBestMatch(full, NULL) >= 0) localCnt++;
        }
        _snwprintf(g_glassMsg, 511, L"%d şarkı bulundu (%d yerel). Nasıl aktarmak istersiniz?", spPayload->trackCount, localCnt);
    } else if (jsonPath) {
        wcsncpy(g_glassExtraStr, jsonPath, MAX_PATH - 1);
        g_glassExtraStr[MAX_PATH - 1] = L'\0';
        wcscpy(g_glassTitle, L"Çalma Listesi İçe Aktarma");
        wcscpy(g_glassMsg, L"Listedeki eksik veya akış parçaları bilgisayara indirilsin mi?");
    }
    g_glassMsg[511] = L'\0';
    g_glassItemCount = 2;
    wcscpy(g_glassItemLabels[0], L"İndir ve Listeye Ekle");       g_glassItemIds[0] = 0;
    wcscpy(g_glassItemLabels[1], L"Sadece Ekle (İndirmeden Çal)"); g_glassItemIds[1] = 1;
    if (hWnd) { UpdateEditLayout(hWnd); InvalidateRect(hWnd, NULL, FALSE); }
}

static void OpenGlassAddPlMenu(HWND hWnd, POINT anchor, const wchar_t *checkTrackPath, BOOL isSearchOnline) {
    CloseGlassModal(NULL);
    g_glassModalKind = GLASS_MODAL_MENU_ADD_PL;
    g_glassMenuAnchor = anchor;
    g_glassAddPlIsSearchOnline = isSearchOnline;
    wcscpy(g_glassTitle, L"Çalma Listesine Ekle");
    g_glassItemCount = 0;
    wcscpy(g_glassItemLabels[g_glassItemCount], L"+ Yeni Liste Oluştur ve Ekle...");
    g_glassItemIds[g_glassItemCount] = IDM_CTX_PL_ADD_NEW;
    g_glassItemCount++;
    int n = UserPlaylists_Count();
    for (int i = 0; i < n && g_glassItemCount < 24; i++) {
        const UserPlaylist *pl = UserPlaylists_Get(i);
        if (!pl) continue;
        BOOL has = (checkTrackPath && checkTrackPath[0] && UserPlaylists_ContainsTrack(i, checkTrackPath));
        _snwprintf(g_glassItemLabels[g_glassItemCount], 127, has ? L"✓ %ls (%d)" : L"%ls (%d)", pl->name, pl->trackCount);
        g_glassItemLabels[g_glassItemCount][127] = L'\0';
        g_glassItemIds[g_glassItemCount] = IDM_CTX_PL_ADD_BASE + i;
        g_glassItemCount++;
    }
    if (hWnd) { UpdateEditLayout(hWnd); InvalidateRect(hWnd, NULL, FALSE); }
}

static void OpenGlassExportMenu(HWND hWnd, POINT anchor) {
    CloseGlassModal(NULL);
    g_glassModalKind = GLASS_MODAL_MENU_EXPORT;
    g_glassMenuAnchor = anchor;
    wcscpy(g_glassTitle, L"Dışa Aktarılacak Liste");
    int totalTracks = Playlist_Count();
    int plCount = UserPlaylists_Count();
    g_glassItemCount = 0;
    if (totalTracks > 0) {
        _snwprintf(g_glassItemLabels[g_glassItemCount], 127, L"Tüm Şarkılar (%d parça)", totalTracks);
        g_glassItemLabels[g_glassItemCount][127] = L'\0';
        g_glassItemIds[g_glassItemCount] = 1;
        g_glassItemCount++;
    }
    for (int i = 0; i < plCount && g_glassItemCount < 24; i++) {
        const UserPlaylist *pl = UserPlaylists_Get(i);
        if (!pl || pl->trackCount <= 0) continue;
        _snwprintf(g_glassItemLabels[g_glassItemCount], 127, L"%ls (%d parça)", pl->name, pl->trackCount);
        g_glassItemLabels[g_glassItemCount][127] = L'\0';
        g_glassItemIds[g_glassItemCount] = 100 + i;
        g_glassItemCount++;
    }
    if (g_glassItemCount == 0) {
        OpenGlassInfo(hWnd, L"Oynatma Listesini Dışa Aktar", L"Dışa aktarılacak oynatma listesinde henüz şarkı bulunmuyor.");
        return;
    }
    if (hWnd) { UpdateEditLayout(hWnd); InvalidateRect(hWnd, NULL, FALSE); }
}

static void OpenPlaylistPromptModal(HWND hWnd, int mode, int targetIdx, const wchar_t *initialText) {
    g_plPromptMode = mode;
    g_plPromptTargetIdx = targetIdx;
    if (g_hPlPromptEdit) {
        SetWindowTextW(g_hPlPromptEdit, initialText ? initialText : L"");
        UpdateEditLayout(hWnd);
        ShowWindow(g_hPlPromptEdit, SW_SHOW);
        SetFocus(g_hPlPromptEdit);
        SendMessageW(g_hPlPromptEdit, EM_SETSEL, 0, -1);
    }
    if (hWnd) InvalidateRect(hWnd, NULL, FALSE);
}

static void ClosePlaylistPromptModal(HWND hWnd) {
    g_plPromptMode = 0;
    g_plPromptTargetIdx = -1;
    g_plPendingAddTrackGlobal = -1;
    g_plPendingAddMulti = FALSE;
    g_plPendingOnlineKey[0] = L'\0';
    if (g_hPlPromptEdit && IsWindowVisible(g_hPlPromptEdit)) {
        ShowWindow(g_hPlPromptEdit, SW_HIDE);
    }
    if (hWnd) {
        SetFocus(hWnd);
        InvalidateRect(hWnd, NULL, FALSE);
    }
}

static DWORD WINAPI SpotifyFetchThreadProc(LPVOID param) {
    wchar_t *rawUrl = (wchar_t*)param;
    if (!rawUrl) return 0;
    SpotifyFetchedPayload *res = (SpotifyFetchedPayload*)calloc(1, sizeof(SpotifyFetchedPayload));
    if (res) {
        res->trackCount = Innertube_FetchSpotifyPlaylist(rawUrl, res->playlistName, 128, res->tracks, 120);
        if (g_hWnd && IsWindow(g_hWnd)) {
            PostMessageW(g_hWnd, WM_APP_SPOTIFY_FETCHED, (WPARAM)res, 0);
            res = NULL;
        }
    }
    if (res) free(res);
    free(rawUrl);
    return 0;
}

static void PromptInitialLibrarySyncAfterPair(HWND hWnd) {
    OpenGlassConfirm(
        hWnd, CONFIRM_INITIAL_SYNC,
        L"İlk Eşleştirme — Mevcut Liste Eşitlensin mi?",
        L"Cihaz eşleştirmesi kuruldu!\n\nMevcut şarkı listeniz eşli cihazla eşitlensin mi?\n"
        L"• Evet: Eksik şarkılar iki tarafta da otomatik indirilir.\n"
        L"• Hayır: Yalnızca bundan sonra eklenecek şarkılar eşitlenir.",
        NULL, 0
    );
}

static void SubmitPlaylistPromptModal(HWND hWnd) {
    if (g_plPromptMode == 0 || !g_hPlPromptEdit) return;
    wchar_t nameBuf[512] = {0};
    GetWindowTextW(g_hPlPromptEdit, nameBuf, 511);
    StrTrimW(nameBuf, L" \t\r\n");
    if (!nameBuf[0]) return;

    if (g_plPromptMode == 1 || g_plPromptMode == 3) {
        wchar_t newId[48] = {0};
        int newIdx = UserPlaylists_Create(nameBuf, newId, 48);
        if (newIdx >= 0) {
            if (g_plPromptMode == 3) {
                AddPendingTracksToPlaylistIndex(newIdx);
            } else {
                UserPlaylists_Save(L"user_playlists.json");
                SelectActivePlaylistById(newId);
            }
        }
    } else if (g_plPromptMode == 6) {
        wchar_t newId[48] = {0};
        int newIdx = UserPlaylists_Create(nameBuf, newId, 48);
        if (newIdx >= 0 && g_plPendingOnlineKey[0]) {
            UserPlaylists_AddTrack(newIdx, g_plPendingOnlineKey);
            UserPlaylists_Save(L"user_playlists.json");
            RebuildActivePlaylistView();
            g_dlMode = DL_BANNER_SINGLE;
            g_dlPercent = 100;
            wcscpy(g_dlHeadline, L"ÇALMA LİSTESİNE EKLENDİ (İNDİRMEDEN)");
            _snwprintf(g_dlSubline, 255, L"'%ls' oluşturuldu ve parça eklendi", nameBuf);
            g_dlSubline[255] = L'\0';
            g_dlFinishHideTick = GetTickCount() + 3000;
            UpdateTimerSchedule(hWnd);
        }
    } else if (g_plPromptMode == 5) {
        wchar_t *urlCopy = _wcsdup(nameBuf);
        if (urlCopy) {
            g_dlMode = DL_BANNER_SINGLE;
            g_dlPercent = 30;
            wcscpy(g_dlHeadline, L"SPOTIFY LİSTESİ OKUNUYOR...");
            wcscpy(g_dlSubline, L"Şarkılar alınıyor, lütfen bekleyin");
            g_dlFinishHideTick = 0;
            HANDLE hT = CreateThread(NULL, 0, SpotifyFetchThreadProc, urlCopy, 0, NULL);
            if (hT) CloseHandle(hT);
            else free(urlCopy);
            UpdateTimerSchedule(hWnd);
        }
    } else if (g_plPromptMode == 2 && g_plPromptTargetIdx >= 0) {
        if (UserPlaylists_Rename(g_plPromptTargetIdx, nameBuf)) {
            UserPlaylists_Save(L"user_playlists.json");
        }
    } else if (g_plPromptMode == 4) {
        wchar_t normCode[16] = {0};
        if (!DeviceSync_NormalizeCode(nameBuf, normCode, 16)) {
            ClosePlaylistPromptModal(hWnd);
            OpenGlassInfo(hWnd, L"Cihaz Eşleştirme", L"Lütfen en az 6 harf/rakamdan oluşan geçerli bir eşleştirme kodu girin.");
            return;
        }
        BOOL wasNewCode = (!g_cfg.syncCode[0] || _wcsicmp(g_cfg.syncCode, normCode) != 0);
        EnsureSocialNetworkStarted();
        LONGLONG nowSec = DeviceSync_NowUnixSec();
        wcscpy(g_cfg.syncCode, normCode);
        g_cfg.syncPairedAt = nowSec;
        Config_Save(&g_cfg, L"config.json");
        DeviceSync_Pair(normCode, g_cfg.syncAutoDownload, nowSec);
        ClosePlaylistPromptModal(hWnd);
        if (wasNewCode) PromptInitialLibrarySyncAfterPair(hWnd);
        return;
    }
    ClosePlaylistPromptModal(hWnd);
}

typedef struct {
    int pad;
    int topHeaderH;
    int cardH;
    int colGap;
    int innerW;
    int colW;
    int scrollTop;
    int pY;
    int tabsY;
    int tabBodyY;
} FriendsLayout;

static void ComputeFriendsLayout(int contentW, int topY, int scrollPx, FriendsLayout *out) {
    out->pad        = S(18);
    out->topHeaderH = S(48);
    out->cardH      = S(148);
    out->colGap     = S(12);
    out->innerW     = contentW - out->pad * 2;
    if (out->innerW < S(240)) out->innerW = S(240);
    out->colW       = (out->innerW - out->colGap) / 2;
    out->scrollTop  = topY + out->topHeaderH;
    out->pY         = out->scrollTop + S(4) - scrollPx;
    out->tabsY      = out->pY + out->cardH + S(16);
    out->tabBodyY   = out->tabsY + S(44);
}

static int GetFriendsContentH(void) {
    int rowsH = 0;
    if (g_friendsTab == FRIENDS_TAB_LIST) {
        int fc = Friends_GetFriendCount();
        rowsH = (fc > 0) ? (fc * S(66)) : S(76);
    } else if (g_friendsTab == FRIENDS_TAB_REQUESTS) {
        int pend = Friends_GetPendingCount();
        rowsH = (pend > 0) ? (pend * S(64)) : S(76);
    } else {
        rowsH = g_friendAddMsg[0] ? S(156) : S(124);
    }
    return S(4) + S(148) + S(16) + S(44) + rowsH + S(20);
}

static int GetMaxScrollPx(HWND hWnd) {
    RECT rc;
    GetClientRect(hWnd, &rc);
    int topBarH = GetTopBarH();
    int dockH   = GetDockH();
    int bannerH = GetContentBannerH();
    int cardBot = rc.bottom - dockH;

    if (g_activeView == VIEW_LIBRARY) {
        int listTop = topBarH + bannerH + GetHeroH() + GetColHdrH();
        int viewH = cardBot - listTop;
        if (viewH < 0) viewH = 0;
        int contentH = GetViewCount() * GetTrackRowH() + S(18);
        int maxPx = contentH - viewH;
        return (maxPx > 0) ? maxPx : 0;
    }

    if (g_activeView == VIEW_SEARCH) {
        int viewTop = topBarH + bannerH + S(44);
        int viewH = cardBot - viewTop;
        if (viewH < 0) viewH = 0;
        int histH = 0;
        if (g_searchQuery[0] == 0) {
            int hCnt = SearchHistory_GetCount();
            if (hCnt > 0) histH = S(78) + ((hCnt > 5) ? S(36) : 0);
        }
        int localRows = (g_searchQuery[0] != 0)
            ? (g_filterCount > 8 ? 8 : g_filterCount)
            : (Playlist_Count() > 5 ? 5 : Playlist_Count());
        int ytCount = (g_searchQuery[0] != 0) ? SearchEngine_GetCount() : 0;
        int contentH = histH + S(42) + (localRows > 0 ? localRows * S(48) : S(44)) +
                       S(46) + (ytCount > 0 ? ytCount * S(62) : S(110)) + S(24);
        int maxPx = contentH - viewH;
        return (maxPx > 0) ? maxPx : 0;
    }

    if (g_activeView == VIEW_FRIENDS) {
        int viewTop = topBarH + bannerH + S(48);
        int viewH = cardBot - viewTop;
        if (viewH < 0) viewH = 0;
        int contentH = GetFriendsContentH();
        int maxPx = contentH - viewH;
        return (maxPx > 0) ? maxPx : 0;
    }

    if (g_activeView == VIEW_SETTINGS) {
        int viewTop = topBarH + bannerH + S(56);
        int viewH = cardBot - viewTop;
        if (viewH < 0) viewH = 0;
        int contentH = S(668);
        int maxPx = contentH - viewH;
        return (maxPx > 0) ? maxPx : 0;
    }

    return 0;
}

static void ClampScrollTargets(HWND hWnd) {
    float maxPx = (float)GetMaxScrollPx(hWnd);
    if (g_scrollTargetPx < 0.0f) g_scrollTargetPx = 0.0f;
    if (g_scrollTargetPx > maxPx) g_scrollTargetPx = maxPx;
    if (g_scrollPosPx < 0.0f) g_scrollPosPx = 0.0f;
    if (g_scrollPosPx > maxPx) g_scrollPosPx = maxPx;
}

static void ApplyFilter(const wchar_t *query) {
    RebuildActivePlaylistView();
    if (!query || !query[0]) {
        g_isFiltered = FALSE;
        g_filterCount = 0;
        g_searchQuery[0] = L'\0';
    } else {
        g_isFiltered = TRUE;
        g_filterCount = 0;
        wcsncpy(g_searchQuery, query, 127);
        g_searchQuery[127] = L'\0';

        wchar_t qYtId[64] = {0};
        Innertube_ExtractVideoIdW(query, qYtId, 64);

        wchar_t activeYtIds[SEARCH_MAX_RESULTS][16];
        int activeYtCount = 0;
        int ytTotal = SearchEngine_GetCount();
        for (int k = 0; k < ytTotal && activeYtCount < SEARCH_MAX_RESULTS; k++) {
            SearchEngineItem yit;
            if (SearchEngine_CopyItem(k, &yit) && yit.id[0]) {
                wcsncpy(activeYtIds[activeYtCount], yit.id, 15);
                activeYtIds[activeYtCount][15] = L'\0';
                activeYtCount++;
            }
        }

        int total = Playlist_Count();
        if (total > g_filterCap) {
            int newCap = total + 256;
            int *nb = (int*)realloc(g_filterIndices, newCap * sizeof(int));
            if (nb) {
                g_filterIndices = nb;
                g_filterCap = newCap;
            }
        }
        for (int i = 0; i < total && g_filterCount < g_filterCap; i++) {
            BOOL matched = Playlist_MatchesQuery(i, query);
            if (!matched && (qYtId[0] || activeYtCount > 0)) {
                const PlaylistItem *it = Playlist_Get(i);
                if (it) {
                    wchar_t itemYt[16] = {0};
                    Playlist_ExtractYouTubeId(it->filePath, itemYt, 16);
                    if (itemYt[0]) {
                        if (qYtId[0] && _wcsicmp(itemYt, qYtId) == 0) {
                            matched = TRUE;
                        } else {
                            for (int k = 0; k < activeYtCount; k++) {
                                if (_wcsicmp(itemYt, activeYtIds[k]) == 0) {
                                    matched = TRUE;
                                    break;
                                }
                            }
                        }
                    }
                }
            }
            if (matched) {
                g_filterIndices[g_filterCount++] = i;
            }
        }
    }
    if (g_hWnd) {
        InvalidateRect(g_hWnd, NULL, FALSE);
        UpdateTimerSchedule(g_hWnd);
    }
}

static void RemoveMultiSelectedTracks(HWND hWnd) {
    if (!g_multiSelectMode) return;
    if (g_activePlaylistId[0]) {
        int plIdx = UserPlaylists_FindById(g_activePlaylistId);
        if (plIdx >= 0) {
            int vc = GetViewCount();
            for (int di = vc - 1; di >= 0; --di) {
                int gi = GetViewGlobalIdx(di);
                if (IsTrackMultiSelected(gi)) {
                    const PlaylistItem *rem = Playlist_Get(gi);
                    if (rem && rem->filePath[0]) UserPlaylists_RemoveTrackByPath(plIdx, rem->filePath);
                }
            }
            UserPlaylists_Save(L"user_playlists.json");
            RebuildActivePlaylistView();
        }
    } else {
        for (int i = Playlist_Count() - 1; i >= 0; --i) {
            if (IsTrackMultiSelected(i)) {
                const PlaylistItem *rem = Playlist_Get(i);
                if (rem) {
                    AddHiddenTrackPath(rem->filePath);
                    UserPlaylists_RemovePathEverywhere(rem->filePath);
                }
                if (i == g_currentTrack) { Player_Stop(); ReleasePlayingBitmap(); g_currentTrack = -1; }
                else if (g_currentTrack > i) g_currentTrack--;
                Playlist_Remove(i);
            }
        }
        SavePlaylistPersistence();
        UserPlaylists_Save(L"user_playlists.json");
        if (g_selectedTrack >= Playlist_Count()) g_selectedTrack = Playlist_Count() - 1;
        SyncLocalTrackToFriends();
        ApplyFilter(g_searchQuery);
    }
    g_multiSelectMode = FALSE;
    ClearMultiSelected();
    if (hWnd) InvalidateRect(hWnd, NULL, FALSE);
}

static int FindLocalTrackForSearchYtIndex(int ytIdx) {
    SearchEngineItem it;
    if (!SearchEngine_CopyItem(ytIdx, &it)) return -1;
    const wchar_t *dispTitle = it.cleanTitle[0] ? it.cleanTitle : it.rawTitle;
    return Playlist_FindExactForYoutube(dispTitle, it.id);
}

static void TogglePlayPauseAction(void);

static void ClearOnlineStreamState(void) {
    InterlockedIncrement(&g_streamResolveGen);
    StreamProxy_CancelActive();
    memset(&g_onlineStream, 0, sizeof(g_onlineStream));
    g_onlineStream.searchIdx = -1;
    g_onlineStream.playlistTrackIdx = -1;
}

typedef struct {
    LONG    gen;
    wchar_t videoId[16];
    wchar_t searchQuery[256];
} OnlineStreamResolveJob;

static DWORD WINAPI OnlineStreamResolveThread(LPVOID param) {
    OnlineStreamResolveJob *job = (OnlineStreamResolveJob*)param;
    if (!job) return 0;

    InnertubeStreamInfo *st = (InnertubeStreamInfo*)calloc(1, sizeof(InnertubeStreamInfo));
    OnlineStreamReadyPayload *pl = (OnlineStreamReadyPayload*)calloc(1, sizeof(OnlineStreamReadyPayload));
    if (st && pl) {
        pl->gen = job->gen;
        pl->ok = FALSE;
        wchar_t targetVid[16] = {0};
        wcsncpy(targetVid, job->videoId, 15);
        targetVid[15] = L'\0';

        volatile LONG localCancel = 0;
        BOOL resolved = FALSE;
        if (!targetVid[0] && job->searchQuery[0]) {
            if (InterlockedCompareExchange(&g_streamResolveGen, 0, 0) == job->gen) {
                resolved = Innertube_ResolvePlayableStreamForQuery(job->searchQuery, targetVid, 16, st, &localCancel);
            }
        } else if (targetVid[0] && InterlockedCompareExchange(&g_streamResolveGen, 0, 0) == job->gen) {
            resolved = Innertube_ResolveAudioStream(targetVid, st, &localCancel);
            if (!resolved && InterlockedCompareExchange(&g_streamResolveGen, 0, 0) == job->gen) {
                Innertube_InvalidateCachedStream(targetVid);
                resolved = Innertube_ResolveAudioStream(targetVid, st, &localCancel);
            }
        }

        wcsncpy(pl->videoId, targetVid, 15);
        pl->videoId[15] = L'\0';

        if (resolved && st->url[0] &&
            InterlockedCompareExchange(&g_streamResolveGen, 0, 0) == job->gen) {
            if (StreamProxy_SetTarget(st->url, st->userAgent, st->contentLength, st->ext, pl->localUrl, 256)) {
                pl->ok = TRUE;
            }
        }

        if (g_hWnd && IsWindow(g_hWnd)) {
            PostMessageW(g_hWnd, WM_APP_STREAM_READY, (WPARAM)pl, 0);
            pl = NULL;
        }
    }

    if (pl) free(pl);
    if (st) free(st);
    free(job);
    return 0;
}

static void PrefetchNextTrackInActiveView(int curGlobalIdx) {
    int nextIdx = FindNextInActiveView(curGlobalIdx, g_cfg.shuffle, g_cfg.repeat == 2 ? 1 : g_cfg.repeat);
    if (nextIdx < 0 || nextIdx == curGlobalIdx) return;
    const PlaylistItem *nxt = Playlist_Get(nextIdx);
    if (!nxt || !Playlist_IsOnlineKey(nxt->filePath)) return;
    wchar_t nYt[16] = {0}, nTitle[256] = {0};
    if (Playlist_ParseOnlineKey(nxt->filePath, nYt, 16, nTitle, 256)) {
        if (nYt[0]) Innertube_PrefetchAsync(nYt);
        else if (nTitle[0]) Innertube_PrefetchSearchTitleAsync(nTitle);
    }
}

static void StartOnlinePlaylistTrackStream(HWND hWnd, int playlistTrackIdx, const wchar_t *onlineKey, const wchar_t *displayTitle) {
    // Aynı çevrimiçi liste parçasına tekrar tıklandıysa baştan başlatmak yerine duraklat/devam et!
    if (g_onlineStream.active && g_onlineStream.playlistTrackIdx == playlistTrackIdx) {
        if (!g_onlineStream.loading) TogglePlayPauseAction();
        return;
    }

    wchar_t ytId[16] = {0}, parsedTitle[256] = {0};
    if (!Playlist_ParseOnlineKey(onlineKey, ytId, 16, parsedTitle, 256)) return;

    LONG newGen = InterlockedIncrement(&g_streamResolveGen);
    StreamProxy_CancelActive();
    Player_Stop();

    memset(&g_onlineStream, 0, sizeof(g_onlineStream));
    g_onlineStream.active = TRUE;
    g_onlineStream.loading = TRUE;
    g_onlineStream.searchIdx = -1;
    g_onlineStream.playlistTrackIdx = playlistTrackIdx;
    wcsncpy(g_onlineStream.videoId, ytId, 15);
    g_onlineStream.videoId[15] = L'\0';
    const wchar_t *fullTitle = (displayTitle && displayTitle[0]) ? displayTitle : parsedTitle;
    wchar_t art[128] = {0}, song[256] = {0};
    Playlist_SplitArtistSong(fullTitle, art, 128, song, 256);
    wcsncpy(g_onlineStream.title, song[0] ? song : fullTitle, 255);
    g_onlineStream.title[255] = L'\0';
    wcsncpy(g_onlineStream.artist, art[0] ? art : L"Çevrimiçi Akış", 127);
    g_onlineStream.artist[127] = L'\0';

    g_currentTrack = playlistTrackIdx;
    g_selectedTrack = playlistTrackIdx;

    ReleasePlayingBitmap();
    if (ytId[0]) {
        _snwprintf(g_playingThumbKey, MAX_PATH - 1, L"stream:%ls", ytId);
        g_playingThumbKey[MAX_PATH - 1] = L'\0';
        SearchEngine_FetchSingleThumbAsync(ytId, hWnd);
    }

    OnlineStreamResolveJob *job = (OnlineStreamResolveJob*)calloc(1, sizeof(OnlineStreamResolveJob));
    if (job) {
        job->gen = newGen;
        wcsncpy(job->videoId, ytId, 15);
        job->videoId[15] = L'\0';
        if (!ytId[0]) {
            wcsncpy(job->searchQuery, parsedTitle[0] ? parsedTitle : fullTitle, 255);
            job->searchQuery[255] = L'\0';
        }
        HANDLE hT = CreateThread(NULL, 0, OnlineStreamResolveThread, job, 0, NULL);
        if (hT) CloseHandle(hT);
        else {
            free(job);
            g_onlineStream.loading = FALSE;
            g_onlineStream.active = FALSE;
        }
    }

    PrefetchNextTrackInActiveView(playlistTrackIdx);
    if (hWnd) {
        InvalidateRect(hWnd, NULL, FALSE);
        UpdateTimerSchedule(hWnd);
    }
}

static void StartOnlineJamTrackStream(HWND hWnd, const wchar_t *trackTitle, const wchar_t *ytId, int remotePosMs, DWORD recvTick, BOOL remotePlaying) {
    wchar_t cleanTitle[256] = {0};
    if (trackTitle && trackTitle[0]) {
        wcsncpy(cleanTitle, trackTitle, 255);
        cleanTitle[255] = L'\0';
    }
    if (g_onlineStream.active &&
        ((ytId && ytId[0] && _wcsicmp(g_onlineStream.videoId, ytId) == 0) ||
         (cleanTitle[0] && g_onlineStream.title[0] && _wcsicmp(g_onlineStream.title, cleanTitle) == 0))) {
        g_jamWantBaseMs = remotePosMs < 0 ? 0 : remotePosMs;
        g_jamWantBaseTick = recvTick ? recvTick : GetTickCount();
        g_jamWantPlaying = remotePlaying;
        return;
    }

    LONG newGen = InterlockedIncrement(&g_streamResolveGen);
    StreamProxy_CancelActive();
    Player_Stop();
    memset(&g_onlineStream, 0, sizeof(g_onlineStream));
    g_onlineStream.active = TRUE;
    g_onlineStream.loading = TRUE;
    g_onlineStream.searchIdx = -1;
    g_onlineStream.playlistTrackIdx = -2; // Jam cevirimici akis ozel isareti
    if (ytId && ytId[0]) {
        wcsncpy(g_onlineStream.videoId, ytId, 15);
        g_onlineStream.videoId[15] = L'\0';
    }
    wchar_t art[128] = {0}, song[256] = {0};
    Playlist_SplitArtistSong(cleanTitle, art, 128, song, 256);
    wcsncpy(g_onlineStream.title, song[0] ? song : (cleanTitle[0] ? cleanTitle : L"Jam Akışı"), 255);
    g_onlineStream.title[255] = L'\0';
    wcsncpy(g_onlineStream.artist, art[0] ? art : L"Jam Çevrimiçi Akış", 127);
    g_onlineStream.artist[127] = L'\0';

    g_jamWantBaseMs = remotePosMs < 0 ? 0 : remotePosMs;
    g_jamWantBaseTick = recvTick ? recvTick : GetTickCount();
    g_jamWantPlaying = remotePlaying;
    g_currentTrack = -1;

    ReleasePlayingBitmap();
    if (g_onlineStream.videoId[0] && hWnd) {
        _snwprintf(g_playingThumbKey, MAX_PATH - 1, L"stream:%ls", g_onlineStream.videoId);
        g_playingThumbKey[MAX_PATH - 1] = L'\0';
        SearchEngine_FetchSingleThumbAsync(g_onlineStream.videoId, hWnd);
    }

    OnlineStreamResolveJob *job = (OnlineStreamResolveJob*)calloc(1, sizeof(OnlineStreamResolveJob));
    if (job) {
        job->gen = newGen;
        wcsncpy(job->videoId, g_onlineStream.videoId, 15);
        if (!job->videoId[0]) wcsncpy(job->searchQuery, cleanTitle, 255);
        HANDLE hT = CreateThread(NULL, 0, OnlineStreamResolveThread, job, 0, NULL);
        if (hT) CloseHandle(hT);
        else { free(job); g_onlineStream.loading = FALSE; g_onlineStream.active = FALSE; }
    }
    Jam_SetSyncStatus(L"İndirmeden akıştan çalınıyor...", TRUE, cleanTitle);
    if (hWnd) {
        UpdateTimerSchedule(hWnd);
        InvalidateRect(hWnd, NULL, FALSE);
    }
}

static void HandleSearchYtAddToPlaylist(HWND hWnd, int ytIdx) {
    if (ytIdx < 0) return;
    SearchEngineItem it;
    if (!SearchEngine_CopyItem(ytIdx, &it) || wcslen(it.id) != 11) return;

    const wchar_t *dispTitle = it.cleanTitle[0] ? it.cleanTitle : it.rawTitle;
    wchar_t onlineKey[MAX_PATH] = {0};
    int localIdx = FindLocalTrackForSearchYtIndex(ytIdx);
    if (localIdx >= 0) {
        const PlaylistItem *loc = Playlist_Get(localIdx);
        if (loc && loc->filePath[0]) {
            wcsncpy(onlineKey, loc->filePath, MAX_PATH - 1);
            onlineKey[MAX_PATH - 1] = L'\0';
        }
    }
    if (!onlineKey[0]) {
        Playlist_FormatOnlineYtKey(it.id, dispTitle, onlineKey, MAX_PATH);
    }
    if (!onlineKey[0]) return;

    wcsncpy(g_plPendingOnlineKey, onlineKey, MAX_PATH - 1);
    g_plPendingOnlineKey[MAX_PATH - 1] = L'\0';
    POINT pt = {0};
    GetCursorPos(&pt);
    ScreenToClient(hWnd, &pt);
    OpenGlassAddPlMenu(hWnd, pt, onlineKey, TRUE);
}

static void HandleSearchYtDirectPlay(HWND hWnd, int ytIdx) {
    if (ytIdx < 0) return;

    // 1. Parça cihazda zaten varsa sıfır internet harcayarak doğrudan yerelden çal!
    int localIdx = FindLocalTrackForSearchYtIndex(ytIdx);
    if (localIdx >= 0) {
        if (g_currentTrack == localIdx) {
            TogglePlayPauseAction();
        } else {
            PlayTrack(localIdx);
        }
        return;
    }

    SearchEngineItem it;
    if (!SearchEngine_CopyItem(ytIdx, &it) || wcslen(it.id) != 11) return;

    // 2. Zaten bu çevrimiçi parça yüklüyse çal/duraklat geçişi yap
    if (g_onlineStream.active && _wcsicmp(g_onlineStream.videoId, it.id) == 0) {
        if (!g_onlineStream.loading) {
            TogglePlayPauseAction();
        }
        return;
    }

    // 3. Yeni çevrimiçi akış başlat (diske hiçbir şarkı dosyası yazmadan!)
    LONG newGen = InterlockedIncrement(&g_streamResolveGen);
    StreamProxy_CancelActive();
    Player_Stop();
    g_currentTrack = -1;

    memset(&g_onlineStream, 0, sizeof(g_onlineStream));
    g_onlineStream.active = TRUE;
    g_onlineStream.loading = TRUE;
    g_onlineStream.searchIdx = ytIdx;
    g_onlineStream.playlistTrackIdx = -1;
    wcsncpy(g_onlineStream.videoId, it.id, 15);
    g_onlineStream.videoId[15] = L'\0';
    const wchar_t *dispTitle = it.cleanTitle[0] ? it.cleanTitle : it.rawTitle;
    wcsncpy(g_onlineStream.title, dispTitle, 255);
    g_onlineStream.title[255] = L'\0';
    wcsncpy(g_onlineStream.artist, it.uploader[0] ? it.uploader : L"YouTube", 127);
    g_onlineStream.artist[127] = L'\0';
    g_onlineStream.durationSec = it.duration;

    ReleasePlayingBitmap();
    _snwprintf(g_playingThumbKey, MAX_PATH - 1, L"stream:%ls", it.id);
    g_playingThumbKey[MAX_PATH - 1] = L'\0';
    SearchEngine_FetchSingleThumbAsync(it.id, hWnd);

    OnlineStreamResolveJob *job = (OnlineStreamResolveJob*)calloc(1, sizeof(OnlineStreamResolveJob));
    if (job) {
        job->gen = newGen;
        wcsncpy(job->videoId, it.id, 15);
        job->videoId[15] = L'\0';
        HANDLE hT = CreateThread(NULL, 0, OnlineStreamResolveThread, job, 0, NULL);
        if (hT) CloseHandle(hT);
        else {
            free(job);
            g_onlineStream.loading = FALSE;
            g_onlineStream.active = FALSE;
        }
    }

    InvalidateRect(hWnd, NULL, FALSE);
    UpdateTimerSchedule(hWnd);
}

static void HandleSearchYtActivate(HWND hWnd, int ytIdx) {
    if (ytIdx < 0) return;
    if (SearchEngine_IsDownloading() && SearchEngine_GetDownloadingIndex() == ytIdx) return;
    if (SearchEngine_IsIndexQueued(ytIdx)) return;

    int localIdx = FindLocalTrackForSearchYtIndex(ytIdx);
    if (localIdx >= 0) {
        PlayTrack(localIdx);
        return;
    }

    SearchEngineItem chk;
    if (SearchEngine_CopyItem(ytIdx, &chk) && chk.downloaded) return;

    SearchEngine_StartDownload(ytIdx, g_cfg.lastFolder);
    InvalidateRect(hWnd, &rcContent, FALSE);
}

static void ScrollTrackIntoView(int trackGlobalIdx) {
    if (!g_hWnd || trackGlobalIdx < 0 || g_activeView != VIEW_LIBRARY) return;
    int dispIdx = FindViewPosForGlobal(trackGlobalIdx);
    if (dispIdx < 0) return;
    RECT rc;
    GetClientRect(g_hWnd, &rc);
    int listTop = GetTopBarH() + GetContentBannerH() + GetHeroH() + GetColHdrH();
    int viewH = (rc.bottom - GetDockH()) - listTop;
    int itemH = GetTrackRowH();
    float itemTop = (float)(dispIdx * itemH);
    float itemBot = itemTop + (float)itemH;

    if (itemTop < g_scrollTargetPx) {
        g_scrollTargetPx = itemTop;
        ClampScrollTargets(g_hWnd);
        StartAnimLoop(g_hWnd);
    } else if (itemBot > g_scrollTargetPx + (float)viewH - (float)S(8)) {
        g_scrollTargetPx = itemBot - (float)viewH + (float)S(12);
        ClampScrollTargets(g_hWnd);
        StartAnimLoop(g_hWnd);
    }
}

// =============================================================================
// ANİMASYON FİZİĞİ VE ZAMANLAMA
// =============================================================================
static void UpdateTimerSchedule(HWND hWnd) {
    if (!hWnd) return;
    if (!g_isWindowActive || g_isMinimized) {
        if (g_animTimerActive) {
            KillTimer(hWnd, IDT_ANIM_TIMER);
            g_animTimerActive = FALSE;
            g_scrollPosPx = g_scrollTargetPx;
        }
        if (g_isCheckingUser || Jam_GetState() != JAM_STATE_NONE || g_dlFinishHideTick != 0) {
            SetTimer(hWnd, IDT_UPDATE_TIMER, g_isMinimized ? 1000 : 350, NULL);
        } else {
            KillTimer(hWnd, IDT_UPDATE_TIMER);
        }
        return;
    }

    if (g_isCheckingUser) {
        SetTimer(hWnd, IDT_UPDATE_TIMER, 200, NULL);
    } else if (Player_IsPlaying() || g_dlFinishHideTick != 0) {
        SetTimer(hWnd, IDT_UPDATE_TIMER, 500, NULL);
    } else if (Jam_GetState() != JAM_STATE_NONE) {
        SetTimer(hWnd, IDT_UPDATE_TIMER, 1000, NULL);
    } else {
        KillTimer(hWnd, IDT_UPDATE_TIMER);
    }
}

static void StartAnimLoop(HWND hWnd) {
    if (!g_animTimerActive && hWnd && g_isWindowActive && !g_isMinimized) {
        g_lastAnimTick = GetTickCount();
        SetTimer(hWnd, IDT_ANIM_TIMER, 10, NULL);
        g_animTimerActive = TRUE;
    }
}

static BOOL StepSpring(float *pos, float *vel, float target, float omega, float damping, float dt, float eps) {
    float disp = *pos - target;
    if (fabsf(disp) <= eps && fabsf(*vel) <= eps * 4.0f) {
        *pos = target;
        *vel = 0.0f;
        return FALSE;
    }
    float subDt = dt * 0.25f;
    for (int step = 0; step < 4; step++) {
        disp = *pos - target;
        float accel = -omega * omega * disp - 2.0f * damping * omega * (*vel);
        *vel += accel * subDt;
        *pos += (*vel) * subDt;
    }
    if (fabsf(*pos - target) <= eps && fabsf(*vel) <= eps * 4.0f) {
        *pos = target;
        *vel = 0.0f;
        return FALSE;
    }
    return TRUE;
}

// =============================================================================
// ÇALMA, KAPAK VE JAM SENKRONİZASYONU
// =============================================================================
static void LoadPlayingTrackThumbnail(const wchar_t *filePath) {
    if (!filePath || !filePath[0]) {
        ReleasePlayingBitmap();
        return;
    }
    if (_wcsicmp(g_playingThumbKey, filePath) == 0 && g_pPlayingThumb) return;

    ReleasePlayingBitmap();
    wcsncpy(g_playingThumbKey, filePath, MAX_PATH - 1);
    g_playingThumbKey[MAX_PATH - 1] = L'\0';

    wchar_t base[MAX_PATH];
    wcsncpy(base, filePath, MAX_PATH - 1);
    base[MAX_PATH - 1] = L'\0';
    PathRemoveExtensionW(base);

    static const wchar_t *exts[] = { L".jpg", L".jpeg", L".png", L".webp" };
    for (int i = 0; i < 4; i++) {
        wchar_t candidate[MAX_PATH];
        _snwprintf(candidate, MAX_PATH - 1, L"%ls%ls", base, exts[i]);
        candidate[MAX_PATH - 1] = L'\0';
        if (GetFileAttributesW(candidate) != INVALID_FILE_ATTRIBUTES) {
            g_pPlayingThumb = D2D_CreateBitmapFromFile(candidate);
            if (g_pPlayingThumb) return;
        }
    }

    // Yerel kapak yoksa ve dosya adı [ytId] içeriyorsa YALNIZCA bu tekil çalan parça için hafif kapak getir
    wchar_t ytId[16] = {0};
    Playlist_ExtractYouTubeId(filePath, ytId, 16);
    if (ytId[0] && g_hWnd) {
        SearchEngine_FetchSingleThumbAsync(ytId, g_hWnd);
    }
}

static void SendCurrentJamTrackToPeer(const wchar_t *targetTag) {
    if (Jam_GetState() == JAM_STATE_NONE || !targetTag || !targetTag[0]) return;
    if (g_currentTrack >= 0 && g_currentTrack < Playlist_Count()) {
        const PlaylistItem *it = Playlist_Get(g_currentTrack);
        if (it) {
            wchar_t ytId[16] = {0};
            Playlist_ExtractYouTubeId(it->filePath, ytId, 16);
            Jam_SendStateToPeer(targetTag, Player_IsPlaying(), it->title, ytId, Player_GetPositionMs());
        }
    } else if (g_onlineStream.active && !g_onlineStream.loading && g_onlineStream.title[0]) {
        Jam_SendStateToPeer(targetTag, Player_IsPlaying(), g_onlineStream.title, g_onlineStream.videoId, Player_GetPositionMs());
    }
}

static void PlayTrackAtMs(int index, int startMs, BOOL startPaused, BOOL fromRemote) {
    if (index < 0 || index >= Playlist_Count()) return;
    const PlaylistItem *item = Playlist_Get(index);
    if (!item) return;

    if (Playlist_IsOnlineKey(item->filePath)) {
        StartOnlinePlaylistTrackStream(g_hWnd, index, item->filePath, item->title);
        return;
    }

    ClearOnlineStreamState();

    BOOL prevRemote = g_isSyncingFromRemote;
    if (fromRemote) g_isSyncingFromRemote = TRUE;

    g_currentTrack = index;
    g_selectedTrack = index;
    LoadPlayingTrackThumbnail(item->filePath);
    Player_OpenFileAtMs(item->filePath, startMs < 0 ? 0 : startMs, startPaused);
    PrefetchNextTrackInActiveView(index);
    SyncLocalTrackToFriends();

    if (Jam_GetState() != JAM_STATE_NONE && !g_isSyncingFromRemote && item->title[0] != 0) {
        g_jamWantTitle[0] = L'\0';
        g_jamWantYtId[0]  = L'\0';
        InterlockedExchange(&g_jamAutoDlCancel, 1);
        wchar_t ytId[16] = {0};
        Playlist_ExtractYouTubeId(item->filePath, ytId, 16);
        Jam_SetSyncStatus(L"✓ Canlı milisaniye senkronize", FALSE, NULL);
        Jam_BroadcastState(!startPaused, item->title, ytId, startMs < 0 ? 0 : startMs);
    }

    g_isSyncingFromRemote = prevRemote;
    if (g_hWnd) {
        InvalidateRect(g_hWnd, NULL, FALSE);
        UpdateTimerSchedule(g_hWnd);
    }
}

static void PlayTrack(int index) {
    PlayTrackAtMs(index, 0, FALSE, g_isSyncingFromRemote);
}

static void SwitchView(MainView newView, BOOL autoFromSearch) {
    if (g_activeView == newView) {
        if (newView != VIEW_SEARCH) g_searchAutoEntered = FALSE;
        return;
    }
    if (newView == VIEW_SETTINGS && g_activeView != VIEW_SETTINGS) {
        g_prevNonSettingsView = g_activeView;
    }
    g_activeView = newView;
    g_searchAutoEntered = (newView == VIEW_SEARCH && autoFromSearch);
    g_scrollPosPx = 0.0f;
    g_scrollTargetPx = 0.0f;
    g_scrollVelPx = 0.0f;

    if (newView == VIEW_FRIENDS) {
        EnsureSocialNetworkStarted();
        TriggerImmediateFriendsRefresh();
    }
    if (g_hWnd) {
        UpdateEditLayout(g_hWnd);
        UpdateTimerSchedule(g_hWnd);
        InvalidateRect(g_hWnd, NULL, FALSE);
    }
}

// =============================================================================
// JAM OTOMATİK İNDİRME VE PAYLAŞILAN LİSTE KUYRUĞU
// =============================================================================
typedef struct {
    wchar_t title[256];
    wchar_t ytId[16];
    wchar_t folder[MAX_PATH];
} JamAutoDlTask;

static int GetWantedJamLivePosMs(void) {
    int pos = g_jamWantBaseMs;
    if (g_jamWantPlaying && g_jamWantBaseTick != 0) {
        pos += (int)(GetTickCount() - g_jamWantBaseTick) + 90;
    }
    return (pos < 0) ? 0 : pos;
}

static void OnJamAutoDlProgress(int pct, void *userData) {
    (void)userData;
    g_jamAutoDlPct = pct;
    if (g_hWnd && IsWindow(g_hWnd)) {
        PostMessageW(g_hWnd, WM_APP_JAM_AUTODL_PROG, (WPARAM)pct, 0);
    }
}

static DWORD WINAPI JamAutoDownloadThread(LPVOID param) {
    JamAutoDlTask *task = (JamAutoDlTask*)param;
    wchar_t targetSpec[320];
    if (task->ytId[0] && wcslen(task->ytId) == 11) {
        _snwprintf(targetSpec, 319, L"https://www.youtube.com/watch?v=%s", task->ytId);
    } else {
        _snwprintf(targetSpec, 319, L"ytsearch1:%s", task->title);
    }
    targetSpec[319] = L'\0';

    BOOL success = Search_RunYtDlpDownload(targetSpec, task->folder, &g_jamAutoDlCancel, OnJamAutoDlProgress, NULL);
    if (InterlockedCompareExchange(&g_jamAutoDlCancel, 0, 0) != 0) success = FALSE;

    if (g_hWnd && IsWindow(g_hWnd)) {
        PostMessageW(g_hWnd, WM_APP_JAM_AUTODL_DONE, (WPARAM)success, (LPARAM)task);
    } else {
        free(task);
        InterlockedExchange(&g_jamAutoDlBusy, 0);
    }
    return 0;
}

static void LaunchWantedJamDownloadIfIdle(void) {
    if (!g_jamWantTitle[0] && !g_jamWantYtId[0]) return;
    if (InterlockedCompareExchange(&g_jamAutoDlBusy, 1, 0) != 0) return;

    InterlockedExchange(&g_jamAutoDlCancel, 0);
    JamAutoDlTask *task = (JamAutoDlTask*)calloc(1, sizeof(JamAutoDlTask));
    if (!task) { InterlockedExchange(&g_jamAutoDlBusy, 0); return; }
    wcsncpy(task->title, g_jamWantTitle, 255);
    wcsncpy(task->ytId, g_jamWantYtId, 15);
    EnsureDefaultMusicFolder(task->folder, MAX_PATH);
    g_jamAutoDlPct = 0;

    wchar_t statusMsg[128];
    _snwprintf(statusMsg, 127, L"\"%s\" sende yok • İndiriliyor (%%0)...",
               g_jamWantTitle[0] ? g_jamWantTitle : g_jamWantYtId);
    statusMsg[127] = L'\0';
    Jam_SetSyncStatus(statusMsg, TRUE, NULL);
    if (g_hWnd) StartAnimLoop(g_hWnd);

    HANDLE hThread = CreateThread(NULL, 0, JamAutoDownloadThread, task, 0, NULL);
    if (hThread) CloseHandle(hThread);
    else { free(task); InterlockedExchange(&g_jamAutoDlBusy, 0); }
}

static void StartJamAutoDownload(const wchar_t *trackTitle, const wchar_t *ytId, int remotePosMs, DWORD recvTick, BOOL remotePlaying) {
    if ((!trackTitle || !trackTitle[0]) && (!ytId || !ytId[0])) return;

    BOOL sameWanted = FALSE;
    if (ytId && ytId[0] && g_jamWantYtId[0] && _wcsicmp(ytId, g_jamWantYtId) == 0) sameWanted = TRUE;
    else if (trackTitle && trackTitle[0] && g_jamWantTitle[0] && _wcsicmp(trackTitle, g_jamWantTitle) == 0) sameWanted = TRUE;

    g_jamWantBaseMs   = (remotePosMs < 0) ? 0 : remotePosMs;
    g_jamWantBaseTick = recvTick ? recvTick : GetTickCount();
    g_jamWantPlaying  = remotePlaying;

    if (sameWanted && InterlockedCompareExchange(&g_jamAutoDlBusy, 0, 0) != 0) return;

    wcsncpy(g_jamWantTitle, trackTitle ? trackTitle : L"", 255);
    g_jamWantTitle[255] = L'\0';
    wcsncpy(g_jamWantYtId, ytId ? ytId : L"", 15);
    g_jamWantYtId[15] = L'\0';

    if (InterlockedCompareExchange(&g_jamAutoDlBusy, 0, 0) != 0) {
        InterlockedExchange(&g_jamAutoDlCancel, 1);
        return;
    }
    LaunchWantedJamDownloadIfIdle();
}

static void OnSharedPlaylistProgress(int pct, void *userData) {
    (void)userData;
    if (g_hWnd && IsWindow(g_hWnd)) PostMessageW(g_hWnd, WM_APP_PL_DL_PROGRESS, (WPARAM)pct, 0);
}

static DWORD WINAPI SharedPlaylistDlThread(LPVOID param) {
    (void)param;
    wchar_t destFolder[MAX_PATH];
    EnsureDefaultMusicFolder(destFolder, MAX_PATH);

    int successTotal = 0;
    BOOL pausedExit = FALSE;
    while (InterlockedCompareExchange(&g_plDlCancel, 0, 0) == 0 &&
           DlControl_GetState(&g_plDlCtrl) != DL_STATE_PAUSED) {
        MissingPlaylistTrack cur = {0};
        wchar_t curOrigKey[MAX_PATH] = {0};
        BOOL hasItem = FALSE;

        EnterCriticalSection(&g_plDlCs);
        if (g_plDlHead < g_plDlTail) {
            cur = g_plDlQueue[g_plDlHead];
            wcsncpy(curOrigKey, g_plDlOrigKeys[g_plDlHead], MAX_PATH - 1);
            curOrigKey[MAX_PATH - 1] = L'\0';
            hasItem = TRUE;
        }
        LeaveCriticalSection(&g_plDlCs);

        if (!hasItem) break;

        MissingPlaylistTrack *notifyStart = (MissingPlaylistTrack*)calloc(1, sizeof(MissingPlaylistTrack));
        if (notifyStart) {
            *notifyStart = cur;
            if (g_hWnd && IsWindow(g_hWnd)) PostMessageW(g_hWnd, WM_APP_PL_DL_PROGRESS, (WPARAM)0, (LPARAM)notifyStart);
            else free(notifyStart);
        }

        wchar_t targetSpec[320];
        if (cur.ytId[0] && wcslen(cur.ytId) == 11) {
            _snwprintf(targetSpec, 319, L"https://www.youtube.com/watch?v=%s", cur.ytId);
        } else {
            _snwprintf(targetSpec, 319, L"ytsearch1:%s", cur.title);
        }
        targetSpec[319] = L'\0';

        BOOL ok = Search_RunYtDlpDownloadEx(targetSpec, destFolder, &g_plDlCtrl, OnSharedPlaylistProgress, NULL);
        if (DlControl_GetState(&g_plDlCtrl) == DL_STATE_PAUSED) {
            pausedExit = TRUE;
            break;
        }
        if (InterlockedCompareExchange(&g_plDlCancel, 0, 0) != 0 ||
            DlControl_GetState(&g_plDlCtrl) == DL_STATE_CANCELLED) {
            break;
        }

        EnterCriticalSection(&g_plDlCs);
        if (g_plDlHead < g_plDlTail) g_plDlHead++;
        LeaveCriticalSection(&g_plDlCs);

        if (ok) successTotal++;
        PlDlTrackDonePayload *done = (PlDlTrackDonePayload*)calloc(1, sizeof(PlDlTrackDonePayload));
        if (done) {
            done->ok = ok;
            wcsncpy(done->title, cur.title, 255);
            wcsncpy(done->ytId, cur.ytId, 15);
            wcsncpy(done->origKey, curOrigKey, MAX_PATH - 1);
            if (g_hWnd && IsWindow(g_hWnd)) {
                PostMessageW(g_hWnd, WM_APP_PL_DL_TRACK_DONE, (WPARAM)ok, (LPARAM)done);
            } else {
                free(done);
            }
        }
    }

    InterlockedExchange(&g_plDlRunning, 0);
    if (pausedExit) return 0;

    BOOL wasCancelled = (InterlockedCompareExchange(&g_plDlCancel, 0, 0) != 0) ||
                        (DlControl_GetState(&g_plDlCtrl) == DL_STATE_CANCELLED);
    DlControl_Complete(&g_plDlCtrl);
    if (g_hWnd && IsWindow(g_hWnd)) {
        PostMessageW(g_hWnd, WM_APP_PL_DL_ALL_DONE, (WPARAM)successTotal, (LPARAM)wasCancelled);
    }
    return 0;
}

static void EnqueueSharedPlaylistDownloadsWithKeys(
    const MissingPlaylistTrack *items,
    const wchar_t (*origKeys)[MAX_PATH],
    int count,
    const wchar_t *targetPlaylistId
) {
    if (!items || count <= 0 || !g_plDlCsReady) return;
    EnterCriticalSection(&g_plDlCs);
    if (InterlockedCompareExchange(&g_plDlRunning, 0, 0) == 0 &&
        DlControl_GetState(&g_plDlCtrl) != DL_STATE_PAUSED) {
        g_plDlHead = 0; g_plDlTail = 0;
        g_dlDoneCount = 0; g_dlTotalCount = 0;
        g_plDlTargetPlaylistId[0] = L'\0';
        memset(g_plDlOrigKeys, 0, sizeof(g_plDlOrigKeys));
    }
    if (targetPlaylistId && targetPlaylistId[0]) {
        wcsncpy(g_plDlTargetPlaylistId, targetPlaylistId, 47);
        g_plDlTargetPlaylistId[47] = L'\0';
    }
    for (int i = 0; i < count && g_plDlTail < MAX_IMPORT_MISSING; i++) {
        BOOL dup = FALSE;
        for (int k = g_plDlHead; k < g_plDlTail; k++) {
            if ((items[i].ytId[0] && wcscmp(g_plDlQueue[k].ytId, items[i].ytId) == 0) ||
                (items[i].title[0] && _wcsicmp(g_plDlQueue[k].title, items[i].title) == 0)) {
                dup = TRUE; break;
            }
        }
        if (!dup) {
            g_plDlQueue[g_plDlTail] = items[i];
            if (origKeys && origKeys[i][0]) {
                wcsncpy(g_plDlOrigKeys[g_plDlTail], origKeys[i], MAX_PATH - 1);
                g_plDlOrigKeys[g_plDlTail][MAX_PATH - 1] = L'\0';
            } else {
                g_plDlOrigKeys[g_plDlTail][0] = L'\0';
            }
            g_plDlTail++;
            g_dlTotalCount = g_plDlTail;
        }
    }
    int pendingNow = g_plDlTail - g_plDlHead;
    LeaveCriticalSection(&g_plDlCs);
    if (pendingNow <= 0) return;

    g_dlMode = DL_BANNER_PLAYLIST;
    g_dlFinishHideTick = 0;
    g_dlPercent = 0;
    _snwprintf(g_dlHeadline, 159, L"PAYLAŞILAN LİSTE İNDİRİLİYOR  •  %d / %d Parça", g_dlDoneCount + 1, g_dlTotalCount);
    g_dlHeadline[159] = L'\0';
    wcsncpy(g_dlSubline, items[0].title, 255);
    g_dlSubline[255] = L'\0';

    if (g_hWnd) {
        UpdateTimerSchedule(g_hWnd);
        InvalidateRect(g_hWnd, NULL, FALSE);
    }
    if (InterlockedCompareExchange(&g_plDlRunning, 1, 0) == 0) {
        InterlockedExchange(&g_plDlCancel, 0);
        if (DlControl_GetState(&g_plDlCtrl) == DL_STATE_PAUSED) DlControl_Resume(&g_plDlCtrl);
        else DlControl_Begin(&g_plDlCtrl);
        if (g_plDlThreadHandle) { CloseHandle(g_plDlThreadHandle); g_plDlThreadHandle = NULL; }
        g_plDlThreadHandle = CreateThread(NULL, 0, SharedPlaylistDlThread, NULL, 0, NULL);
        if (!g_plDlThreadHandle) InterlockedExchange(&g_plDlRunning, 0);
    }
}

static void EnqueueSharedPlaylistDownloads(const MissingPlaylistTrack *items, int count, const wchar_t *targetPlaylistId) {
    EnqueueSharedPlaylistDownloadsWithKeys(items, NULL, count, targetPlaylistId);
}

static BOOL PauseSharedPlaylistDownloads(void) {
    if (DlControl_GetState(&g_plDlCtrl) != DL_STATE_DOWNLOADING) return FALSE;
    DlControl_Pause(&g_plDlCtrl);
    HANDLE hWait = g_plDlThreadHandle;
    g_plDlThreadHandle = NULL;
    if (hWait) {
        WaitForSingleObject(hWait, 3000);
        CloseHandle(hWait);
    }
    InterlockedExchange(&g_plDlRunning, 0);
    wcscpy(g_dlHeadline, L"İNDİRME DURAKLATILDI");
    g_dlFinishHideTick = 0;
    return TRUE;
}

static BOOL ResumeSharedPlaylistDownloads(void) {
    if (DlControl_GetState(&g_plDlCtrl) != DL_STATE_PAUSED) return FALSE;
    EnterCriticalSection(&g_plDlCs);
    BOOL hasPending = (g_plDlHead < g_plDlTail);
    LeaveCriticalSection(&g_plDlCs);
    if (!hasPending) {
        DlControl_Complete(&g_plDlCtrl);
        return FALSE;
    }
    InterlockedExchange(&g_plDlCancel, 0);
    DlControl_Resume(&g_plDlCtrl);
    if (InterlockedCompareExchange(&g_plDlRunning, 1, 0) == 0) {
        if (g_plDlThreadHandle) { CloseHandle(g_plDlThreadHandle); g_plDlThreadHandle = NULL; }
        g_plDlThreadHandle = CreateThread(NULL, 0, SharedPlaylistDlThread, NULL, 0, NULL);
        if (!g_plDlThreadHandle) {
            DlControl_Pause(&g_plDlCtrl);
            InterlockedExchange(&g_plDlRunning, 0);
            return FALSE;
        }
    }
    _snwprintf(g_dlHeadline, 159, L"PAYLAŞILAN LİSTE İNDİRİLİYOR  •  %d / %d Parça", g_dlDoneCount + 1, g_dlTotalCount);
    g_dlHeadline[159] = L'\0';
    return TRUE;
}

static void CancelSharedPlaylistDownloads(void) {
    InterlockedExchange(&g_plDlCancel, 1);
    DlControl_Cancel(&g_plDlCtrl);
    HANDLE hWait = g_plDlThreadHandle;
    g_plDlThreadHandle = NULL;
    if (hWait) {
        WaitForSingleObject(hWait, 3000);
        CloseHandle(hWait);
    }
    InterlockedExchange(&g_plDlRunning, 0);
    EnterCriticalSection(&g_plDlCs);
    g_plDlHead = g_plDlTail = 0;
    g_plDlTargetPlaylistId[0] = L'\0';
    LeaveCriticalSection(&g_plDlCs);
    DlControl_Complete(&g_plDlCtrl);
}

static void EnqueuePlaylistAkisTracks(int plIdx, BOOL selectedOnly) {
    const UserPlaylist *pl = UserPlaylists_Get(plIdx);
    if (!pl || pl->trackCount <= 0) return;

    MissingPlaylistTrack *items = (MissingPlaylistTrack*)calloc((size_t)MAX_IMPORT_MISSING, sizeof(MissingPlaylistTrack));
    wchar_t (*origKeys)[MAX_PATH] = (wchar_t (*)[MAX_PATH])calloc((size_t)MAX_IMPORT_MISSING, sizeof(*origKeys));
    if (!items || !origKeys) {
        if (items) free(items);
        if (origKeys) free(origKeys);
        return;
    }

    int cnt = 0;
    for (int t = 0; t < pl->trackCount && cnt < MAX_IMPORT_MISSING; t++) {
        const wchar_t *p = pl->tracks[t].path;
        if (!Playlist_IsOnlineKey(p)) continue;
        if (selectedOnly) {
            int gi = Playlist_FindBestMatch(p, NULL);
            if (gi < 0) gi = Playlist_EnsureOnlineItem(p);
            if (!IsTrackMultiSelected(gi)) continue;
        }
        wchar_t ytId[16] = {0}, title[256] = {0};
        if (Playlist_ParseOnlineKey(p, ytId, 16, title, 256)) {
            wcsncpy(items[cnt].ytId, ytId, 15);
            items[cnt].ytId[15] = L'\0';
            wcsncpy(items[cnt].title, title[0] ? title : L"Parça", 255);
            items[cnt].title[255] = L'\0';
            wcsncpy(origKeys[cnt], p, MAX_PATH - 1);
            origKeys[cnt][MAX_PATH - 1] = L'\0';
            cnt++;
        }
    }
    if (cnt > 0) {
        EnqueueSharedPlaylistDownloadsWithKeys(items, origKeys, cnt, pl->id);
    }
    free(items);
    free(origKeys);
}

static void HandleSmartPlaylistImport(const wchar_t *m3uPath) {
    if (!m3uPath || !m3uPath[0]) return;
    if (Playlist_Count() == 0) {
        wchar_t defFolder[MAX_PATH];
        EnsureDefaultMusicFolder(defFolder, MAX_PATH);
        Playlist_ScanFolder(defFolder);
    }

    const wchar_t *ext = PathFindExtensionW(m3uPath);
    if (ext && _wcsicmp(ext, L".json") == 0) {
        OpenGlassImportChoiceModal(g_hWnd, NULL, m3uPath);
        return;
    }

    MissingPlaylistTrack *missing = (MissingPlaylistTrack*)calloc(MAX_IMPORT_MISSING, sizeof(MissingPlaylistTrack));
    int *matchedIdx = (int*)calloc(4096, sizeof(int));
    int matchedCount = 0;
    int missingCount = 0;
    wchar_t importedName[96] = {0};
    int addedLocal = Playlist_ImportSmartEx(
        m3uPath, importedName, 96,
        matchedIdx, 4096, &matchedCount,
        missing, MAX_IMPORT_MISSING, &missingCount
    );

    if (!importedName[0]) wcscpy(importedName, L"Paylaşılan Liste");
    wchar_t newPlId[48] = {0};
    int newPlIdx = UserPlaylists_Create(importedName, newPlId, 48);
    if (newPlIdx >= 0) {
        if (matchedIdx) {
            for (int i = 0; i < matchedCount; i++) {
                const PlaylistItem *it = Playlist_Get(matchedIdx[i]);
                if (it && it->filePath[0]) {
                    UserPlaylists_AddTrack(newPlIdx, it->filePath);
                }
            }
        }
        UserPlaylists_Save(L"user_playlists.json");
        g_activeView = VIEW_LIBRARY;
        SelectActivePlaylistById(newPlId);
    }

    if (Playlist_Count() > 0 && g_selectedTrack < 0) g_selectedTrack = 0;
    SavePlaylistPersistence();
    ApplyFilter(g_searchQuery);

    if (missing && missingCount > 0) {
        EnqueueSharedPlaylistDownloads(missing, missingCount, newPlId);
        _snwprintf(g_dlHeadline, 159, L"\"%ls\" YÜKLENİYOR  •  1 / %d Eksik Parça", importedName, g_dlTotalCount);
        g_dlHeadline[159] = L'\0';
    } else if (addedLocal > 0 || newPlIdx >= 0) {
        g_dlMode = DL_BANNER_PLAYLIST;
        g_dlPercent = 100;
        _snwprintf(g_dlHeadline, 159, L"\"%ls\" LİSTESİ OLUŞTURULDU", importedName);
        g_dlHeadline[159] = L'\0';
        _snwprintf(g_dlSubline, 255, L"%d parça yerel kitaplığınızdan yeni listeye eklendi", addedLocal);
        g_dlSubline[255] = L'\0';
        g_dlFinishHideTick = GetTickCount() + 3500;
        if (g_hWnd) UpdateTimerSchedule(g_hWnd);
    }
    if (matchedIdx) free(matchedIdx);
    if (missing) free(missing);
    if (g_hWnd) InvalidateRect(g_hWnd, NULL, FALSE);
}

static void ApplyRemoteJamSync(const JamRemoteSync *rs) {
    if (!rs || !rs->valid || !Jam_IsActive()) return;
    if (rs->senderTag[0]) {
        wcsncpy(g_jamPeerTag, rs->senderTag, 31);
        g_jamPeerTag[31] = L'\0';
    }
    g_isSyncingFromRemote = TRUE;

    DWORD nowTick = GetTickCount();
    int elapsedMs = (rs->recvTick != 0 && nowTick >= rs->recvTick) ? (int)(nowTick - rs->recvTick) : 0;
    if (elapsedMs > 5000) elapsedMs = 0;

    if (rs->posOnly) {
        if (InterlockedCompareExchange(&g_jamAutoDlBusy, 0, 0) != 0 && (g_jamWantTitle[0] || g_jamWantYtId[0])) {
            g_jamWantBaseMs = rs->posMs;
            g_jamWantBaseTick = rs->recvTick ? rs->recvTick : nowTick;
            if (rs->playFlag == 0) g_jamWantPlaying = FALSE;
            else if (rs->playFlag == 1) g_jamWantPlaying = TRUE;
            g_isSyncingFromRemote = FALSE;
            return;
        }
        if (g_currentTrack < 0 && !g_onlineStream.active) {
            Jam_RequestPartnerStateNow();
            g_isSyncingFromRemote = FALSE;
            return;
        }
        if (rs->playFlag < 0) {
            int targetMs = rs->posMs + (Player_IsPlaying() ? (elapsedMs + 50) : 0);
            Player_SetPositionMs(targetMs);
        } else if (rs->playFlag == 0) {
            if (Player_IsPlaying()) Player_Pause();
            Player_SetPositionMs(rs->posMs);
            Jam_SetSyncStatus(L"Ortak duraklatıldı", FALSE, NULL);
        } else {
            int targetMs = rs->posMs + elapsedMs + 50;
            Player_SetPositionMs(targetMs);
            if (!Player_IsPlaying()) Player_Play();
            Jam_SetSyncStatus(L"Canlı milisaniye senkronize", FALSE, NULL);
        }
        SyncLocalTrackToFriends();
        g_isSyncingFromRemote = FALSE;
        return;
    }

    if (!rs->trackTitle[0] && !rs->ytId[0]) {
        g_isSyncingFromRemote = FALSE;
        return;
    }

    int liveMs = rs->posMs + (rs->isPlaying ? (elapsedMs + 60) : 0);
    if (g_currentTrack >= 0 && Playlist_IsSameTrack(g_currentTrack, rs->trackTitle, rs->ytId)) {
        int curMs = Player_GetPositionMs();
        int driftLimitMs = rs->isPlaying ? 650 : 250;
        if (abs(curMs - liveMs) > driftLimitMs) Player_SetPositionMs(liveMs);
        if (rs->isPlaying && !Player_IsPlaying()) Player_Play();
        else if (!rs->isPlaying && Player_IsPlaying()) Player_Pause();
        Jam_SetSyncStatus(rs->isPlaying ? L"Canlı milisaniye senkronize" : L"Ortak duraklatıldı", FALSE, NULL);
        SyncLocalTrackToFriends();
        g_isSyncingFromRemote = FALSE;
        return;
    }

    int found = Playlist_FindBestMatch(rs->trackTitle, rs->ytId);
    if (found >= 0) {
        g_jamWantTitle[0] = L'\0';
        g_jamWantYtId[0]  = L'\0';
        InterlockedExchange(&g_jamAutoDlCancel, 1);
        PlayTrackAtMs(found, liveMs, !rs->isPlaying, TRUE);
        ScrollTrackIntoView(found);
        Jam_SetSyncStatus(rs->isPlaying ? L"Canlı milisaniye senkronize" : L"Ortak duraklatıldı", FALSE, NULL);
        SyncLocalTrackToFriends();
    } else {
        int pref = GetEffectiveJamPref(rs->senderTag);
        if (pref == FRIEND_JAM_PREF_ASK && !g_jamSessionAskShown && g_hWnd) {
            g_jamPendingSyncAfterAsk = *rs;
            g_jamSessionAskShown = TRUE;
            g_isSyncingFromRemote = FALSE;
            OpenGlassJamPrefModal(g_hWnd, g_jamPeerTag, NULL, FALSE, FALSE, TRUE);
            return;
        }
        if (pref == FRIEND_JAM_PREF_STREAM) {
            g_jamWantTitle[0] = L'\0';
            g_jamWantYtId[0] = L'\0';
            InterlockedExchange(&g_jamAutoDlCancel, 1);
            StartOnlineJamTrackStream(g_hWnd, rs->trackTitle, rs->ytId, rs->posMs, rs->recvTick, rs->isPlaying);
        } else {
            Player_Stop();
            g_currentTrack = -1;
            SyncLocalTrackToFriends();
            StartJamAutoDownload(rs->trackTitle, rs->ytId, rs->posMs, rs->recvTick, rs->isPlaying);
        }
    }
    g_isSyncingFromRemote = FALSE;
}

// =============================================================================
// DOSYA / ARKADAŞ / ODA EYLEM DİYALOGLARI
// =============================================================================
static void SelectFolderDialog(void) {
    BROWSEINFOW bi = {0};
    bi.hwndOwner = g_hWnd;
    bi.lpszTitle = L"Müzik Klasörünü Seçin";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;

    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (pidl) {
        wchar_t folderPath[MAX_PATH];
        if (SHGetPathFromIDListW(pidl, folderPath)) {
            wcsncpy(g_cfg.lastFolder, folderPath, MAX_PATH - 1);
            g_cfg.lastFolder[MAX_PATH - 1] = L'\0';
            Config_Save(&g_cfg, L"config.json");
            SearchEngine_SetDownloadFolder(folderPath);

            Player_Stop();
            ReleasePlayingBitmap();
            Playlist_Clear();
            g_hiddenCount = 0;
            Playlist_ScanFolder(folderPath);
            ApplySavedPlaylistPersistence(FALSE);
            SavePlaylistPersistence();
            g_currentTrack = -1;
            g_selectedTrack = Playlist_Count() > 0 ? 0 : -1;
            g_scrollPosPx = 0.0f;
            g_scrollTargetPx = 0.0f;
            ApplyFilter(g_searchQuery);
            SyncLocalTrackToFriends();
            InvalidateRect(g_hWnd, NULL, FALSE);
        }
        CoTaskMemFree(pidl);
    }
}

static void ImportPlaylistDialog(void) {
    wchar_t szFile[MAX_PATH] = {0};
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hWnd;
    ofn.lpstrTitle = L"Oynatma Listesini İçe Aktar";
    ofn.lpstrFilter = L"Oynatma Listesi (*.json;*.m3u8;*.m3u;*.aurns)\0*.json;*.m3u8;*.m3u;*.aurns\0Aurns JSON (*.json)\0*.json\0Tüm Dosyalar (*.*)\0*.*\0";
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn)) HandleSmartPlaylistImport(szFile);
}

static void SanitizeExportFilenameW(const wchar_t *rawName, wchar_t *outName, int maxLen) {
    if (!outName || maxLen < 8) return;
    int pos = 0;
    for (int i = 0; rawName && rawName[i] && pos < maxLen - 6; i++) {
        wchar_t c = rawName[i];
        if (c == L'\\' || c == L'/' || c == L':' || c == L'*' || c == L'?' ||
            c == L'\"' || c == L'<' || c == L'>' || c == L'|' || c == L'\r' || c == L'\n') {
            continue;
        }
        outName[pos++] = c;
    }
    outName[pos] = L'\0';
    StrTrimW(outName, L" \t.");
    if (!outName[0]) wcscpy(outName, L"Aurns_Listem");
}

static void DoExportChosenPlaylist(HWND hWnd, int chosen) {
    if (chosen <= 0) return;
    int totalTracks = Playlist_Count();
    int *exportIndices = NULL;
    int exportCount = 0;
    wchar_t exportName[128] = L"Aurns Listem";
    BOOL isCustomList = FALSE;

    if (chosen >= 100) {
        int plIdx = chosen - 100;
        const UserPlaylist *pl = UserPlaylists_Get(plIdx);
        if (!pl || pl->trackCount <= 0) return;
        isCustomList = TRUE;
        wcsncpy(exportName, pl->name, 127);
        exportName[127] = L'\0';
        exportIndices = (int*)calloc((size_t)pl->trackCount, sizeof(int));
        if (!exportIndices) return;
        for (int t = 0; t < pl->trackCount; t++) {
            for (int gi = 0; gi < totalTracks; gi++) {
                const PlaylistItem *it = Playlist_Get(gi);
                if (it && _wcsicmp(it->filePath, pl->tracks[t].path) == 0) {
                    exportIndices[exportCount++] = gi;
                    break;
                }
            }
        }
        if (exportCount == 0) {
            free(exportIndices);
            OpenGlassInfo(hWnd, L"Oynatma Listesini Dışa Aktar", L"Seçilen çalma listesinde dışa aktarılacak parça bulunamadı.");
            return;
        }
    } else if (totalTracks == 0) {
        return;
    }

    wchar_t safeBase[128] = {0};
    SanitizeExportFilenameW(isCustomList ? exportName : L"Aurns_Listem", safeBase, 128);
    wchar_t szFile[MAX_PATH] = {0};
    _snwprintf(szFile, MAX_PATH - 1, L"%ls.m3u8", safeBase);
    szFile[MAX_PATH - 1] = L'\0';

    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hWnd;
    ofn.lpstrTitle = L"Oynatma Listesini Dışa Aktar";
    ofn.lpstrFilter = L"Paylaşılabilir Aurns Listesi (*.m3u8)\0*.m3u8\0Aurns Paket Listesi (*.aurns)\0*.aurns\0Standart Oynatma Listesi (*.m3u)\0*.m3u\0";
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_OVERWRITEPROMPT;
    ofn.lpstrDefExt = L"m3u8";

    if (GetSaveFileNameW(&ofn)) {
        if (!isCustomList) {
            const wchar_t *fn = PathFindFileNameW(szFile);
            if (fn && fn[0]) {
                wcsncpy(exportName, fn, 127);
                exportName[127] = L'\0';
                PathRemoveExtensionW(exportName);
                StrTrimW(exportName, L" \t");
            }
            if (!exportName[0]) wcscpy(exportName, L"Aurns Listem");
        }
        if (Playlist_ExportSmartEx(szFile, exportName, isCustomList ? exportIndices : NULL, exportCount)) {
            g_dlMode = DL_BANNER_PLAYLIST;
            g_dlPercent = 100;
            _snwprintf(g_dlHeadline, 159, L"\"%ls\" DIŞA AKTARILDI", exportName);
            g_dlHeadline[159] = L'\0';
            wcscpy(g_dlSubline, L"Başkası içe aktarınca aynı isimle yeni liste açılır ve eksikler iner");
            g_dlFinishHideTick = GetTickCount() + 4000;
            if (hWnd) {
                UpdateTimerSchedule(hWnd);
                InvalidateRect(hWnd, NULL, FALSE);
            }
        }
    }
    if (exportIndices) free(exportIndices);
}

static void ExportPlaylistDialog(void) {
    POINT pt = {0};
    GetCursorPos(&pt);
    if (g_hWnd) ScreenToClient(g_hWnd, &pt);
    OpenGlassExportMenu(g_hWnd, pt);
}

static void ClearLibraryAction(void) {
    Playlist_Clear();
    g_hiddenCount = 0;
    SavePlaylistPersistence();
    Player_Stop();
    ReleasePlayingBitmap();
    g_currentTrack = -1;
    g_selectedTrack = -1;
    SyncLocalTrackToFriends();
    ApplyFilter(g_searchQuery);
    InvalidateRect(g_hWnd, NULL, FALSE);
}

static LRESULT CALLBACK PlPromptEditSubclassProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN) {
        if (wParam == VK_RETURN) { SubmitPlaylistPromptModal(g_hWnd); return 0; }
        if (wParam == VK_ESCAPE) { ClosePlaylistPromptModal(g_hWnd); return 0; }
    } else if (msg == WM_CHAR && (wParam == VK_RETURN || wParam == VK_ESCAPE)) {
        return 0;
    }
    return CallWindowProcW(g_oldPlPromptEditProc, hWnd, msg, wParam, lParam);
}

static void TriggerPendingFriendRequestSend(HWND hWnd, const wchar_t *inTag) {
    EnsureSocialNetworkStarted();
    g_isCheckingUser = TRUE;
    g_checkUserStartTick = GetTickCount();
    wcsncpy(g_checkTargetTag, inTag, 63);
    g_checkTargetTag[63] = L'\0';
    g_friendAddIsError = FALSE;
    wcscpy(g_friendAddMsg, L"Kullanıcı ağda aranıyor...");
    Friends_ProbeUser(inTag);

    UpdateTimerSchedule(hWnd);
    InvalidateRect(hWnd, NULL, FALSE);
}

static void SubmitFriendRequest(HWND hWnd) {
    if (g_isCheckingUser) return;

    wchar_t inTag[64] = {0};
    GetWindowTextW(g_hFriendAddEdit, inTag, 63);
    StrTrimW(inTag, L" \t\r\n@");
    if (!inTag[0]) {
        g_friendAddIsError = TRUE;
        wcscpy(g_friendAddMsg, L"Lütfen bir kullanıcı etiketi yazın.");
        InvalidateRect(hWnd, NULL, FALSE);
        return;
    }

    char parsedId[16] = {0};
    Network_ExtractTagIdW(inTag, parsedId, sizeof(parsedId));
    if (strlen(parsedId) < 3) {
        g_friendAddIsError = TRUE;
        wcscpy(g_friendAddMsg, L"Etiket '#' ve en az 3 rakam içermelidir (Örn: Selim#8421 veya #8421).");
        InvalidateRect(hWnd, NULL, FALSE);
        return;
    }

    wchar_t myTag[32] = {0};
    Friends_GetMyTag(myTag, 32);
    if (Friends_SameUserTag(inTag, myTag)) {
        g_friendAddIsError = TRUE;
        wcscpy(g_friendAddMsg, L"Kendinize istek gönderemezsiniz.");
        InvalidateRect(hWnd, NULL, FALSE);
        return;
    }

    for (int i = 0; i < Friends_GetFriendCount(); i++) {
        const FriendItem *f = Friends_GetFriend(i);
        if (f && Friends_SameUserTag(f->tag, inTag)) {
            g_friendAddIsError = TRUE;
            wcscpy(g_friendAddMsg, L"Bu kullanıcı zaten arkadaş listenizde.");
            InvalidateRect(hWnd, NULL, FALSE);
            return;
        }
    }

    OpenGlassJamPrefModal(hWnd, inTag, inTag, FALSE, TRUE, FALSE);
}

static void SubmitJoinRoomByCode(HWND hWnd) {
    if (!g_hRoomJoinEdit) return;
    wchar_t rawCode[64] = {0};
    GetWindowTextW(g_hRoomJoinEdit, rawCode, 63);
    StrTrimW(rawCode, L" \t\r\n#");
    if (!rawCode[0]) {
        wcscpy(g_roomJoinMsg, L"Oda kodu veya adı girin (Örn: K7M9P2)");
        InvalidateRect(hWnd, NULL, FALSE);
        return;
    }

    EnsureSocialNetworkStarted();
    if (!Jam_JoinRoomByCode(rawCode)) {
        wcscpy(g_roomJoinMsg, L"En az 2 geçerli harf/rakam içeren bir oda adı girin.");
        InvalidateRect(hWnd, NULL, FALSE);
        return;
    }

    g_roomJoinMsg[0] = L'\0';
    SetWindowTextW(g_hRoomJoinEdit, L"");
    if (GetFocus() == g_hRoomJoinEdit) SetFocus(hWnd);
    UpdateEditLayout(hWnd);
    UpdateTimerSchedule(hWnd);
    InvalidateRect(hWnd, NULL, FALSE);
}

static void CopyActiveJamCodeToClipboard(HWND hWnd) {
    wchar_t codeW[40] = {0};
    Jam_GetRoomDisplayCode(codeW, 40);
    if (codeW[0]) {
        CopyToClipboard(hWnd, codeW);
        g_copiedRoomTick = GetTickCount();
        UpdateTimerSchedule(hWnd);
        InvalidateRect(hWnd, NULL, FALSE);
    }
}

static void SubmitNewName(HWND hWnd) {
    if (!g_hNameEdit) return;
    wchar_t newName[64] = {0};
    GetWindowTextW(g_hNameEdit, newName, 63);
    StrTrimW(newName, L" \t\r\n");
    if (newName[0]) Friends_SetMyName(newName);
    g_isEditingMyName = FALSE;
    ShowWindow(g_hNameEdit, SW_HIDE);
    SetFocus(hWnd);
    InvalidateRect(hWnd, NULL, FALSE);
}

static void CancelEditName(void) {
    g_isEditingMyName = FALSE;
    if (g_hNameEdit) ShowWindow(g_hNameEdit, SW_HIDE);
    if (g_hWnd) { SetFocus(g_hWnd); InvalidateRect(g_hWnd, NULL, FALSE); }
}

// =============================================================================
// GİRİŞ KUTULARI YERLEŞİMİ & ALT SINIFLAMA
// =============================================================================
static void UpdateEditLayout(HWND hWnd) {
    if (!hWnd) return;
    RECT rc;
    GetClientRect(hWnd, &rc);
    int w = rc.right;

    // 1. Üst Arama Kapsülü (Ortalanmış Spotify tarzı kapsül)
    int topH = GetTopBarH();
    int rightControlsW = S(44) * 3 + S(12) + S(32) + S(10) + S(116) + S(12);
    int leftReservedW  = S(148);
    int availW = w - leftReservedW - rightControlsW - S(24);
    int searchW = (availW < S(420)) ? availW : S(420);
    if (searchW < S(180)) searchW = S(180);
    int searchX = (w - searchW) / 2;
    if (searchX < leftReservedW) searchX = leftReservedW;
    if (searchX + searchW > w - rightControlsW) searchX = (w - rightControlsW) - searchW;

    int searchH = S(36);
    int searchY = (topH - searchH) / 2;
    rcSearchBox = (RECT){ searchX, searchY, searchX + searchW, searchY + searchH };
    int clearPad = g_searchQuery[0] ? S(34) : S(14);
    if (g_hSearchEdit) {
        MoveWindow(g_hSearchEdit, searchX + S(36), searchY + S(10), searchW - S(36) - clearPad, searchH - S(19), TRUE);
    }

    // 1b. Çalma Listesi Adı İsteme Modalı
    if (g_hPlPromptEdit) {
        if (g_plPromptMode != 0) {
            int cw = rc.right, ch = rc.bottom;
            int mw = S(340), mh = S(162);
            int mx = (cw - mw) / 2, my = (ch - mh) / 2;
            MoveWindow(g_hPlPromptEdit, mx + S(30), my + S(64), mw - S(60), S(20), TRUE);
            if (!IsWindowVisible(g_hPlPromptEdit)) ShowWindow(g_hPlPromptEdit, SW_SHOW);
        } else if (IsWindowVisible(g_hPlPromptEdit)) {
            ShowWindow(g_hPlPromptEdit, SW_HIDE);
        }
    }

    // 2. Arkadaşlar görünümü metin kutuları (ComputeFriendsLayout + kaydırma ile birebir senkron)
    BOOL modalCoversContent = (g_plPromptMode != 0 || g_glassModalKind != GLASS_MODAL_NONE);
    BOOL inFriends = (g_activeView == VIEW_FRIENDS && !modalCoversContent);
    if (!inFriends) {
        if (g_hNameEdit && IsWindowVisible(g_hNameEdit)) {
            ShowWindow(g_hNameEdit, SW_HIDE);
            g_isEditingMyName = FALSE;
        }
        if (g_hFriendAddEdit && IsWindowVisible(g_hFriendAddEdit)) ShowWindow(g_hFriendAddEdit, SW_HIDE);
        if (g_hRoomJoinEdit && IsWindowVisible(g_hRoomJoinEdit)) ShowWindow(g_hRoomJoinEdit, SW_HIDE);
        return;
    }

    int gap = GetGapPx();
    int sideW = GetSidebarW(w);
    int contentL = gap + sideW + gap;
    int contentR = w - gap;
    int innerW = contentR - contentL;
    int contentTop = topH + GetContentBannerH();
    int scrollBot = rc.bottom - GetDockH();

    FriendsLayout fl;
    ComputeFriendsLayout(innerW, contentTop, (int)roundf(g_scrollPosPx), &fl);

    if (g_hNameEdit) {
        int editW = S(82);
        int nx = contentL + fl.pad + S(14);
        int ny = fl.pY + S(33);
        int nw = fl.colW - editW - S(30);
        int nh = S(22);
        if (g_isEditingMyName && nw > S(30) && ny >= fl.scrollTop && (ny + nh) <= scrollBot) {
            MoveWindow(g_hNameEdit, nx, ny, nw, nh, TRUE);
            if (!IsWindowVisible(g_hNameEdit)) ShowWindow(g_hNameEdit, SW_SHOW);
        } else if (IsWindowVisible(g_hNameEdit)) {
            ShowWindow(g_hNameEdit, SW_HIDE);
        }
    }

    int rightCardX = contentL + fl.pad + fl.colW + fl.colGap;
    if (g_hRoomJoinEdit) {
        BOOL showJoin = (Jam_GetState() == JAM_STATE_NONE);
        int joinW = S(64);
        int boxX = rightCardX + S(14);
        int boxW = fl.colW - S(28) - joinW - S(8);
        int boxY = fl.pY + S(76);
        int ey = boxY + S(7);
        int eh = S(22);
        if (showJoin && boxW > S(40) && ey >= fl.scrollTop && (ey + eh) <= scrollBot) {
            MoveWindow(g_hRoomJoinEdit, boxX + S(10), ey, boxW - S(20), eh, TRUE);
            if (!IsWindowVisible(g_hRoomJoinEdit)) ShowWindow(g_hRoomJoinEdit, SW_SHOW);
        } else if (IsWindowVisible(g_hRoomJoinEdit)) {
            ShowWindow(g_hRoomJoinEdit, SW_HIDE);
        }
    }

    if (g_hFriendAddEdit) {
        BOOL showAdd = (g_friendsTab == FRIENDS_TAB_ADD);
        int cardX = contentL + fl.pad;
        int cardInner = fl.innerW - S(32);
        int sendW = S(124);
        int boxW = (cardInner > S(500)) ? S(360) : (cardInner - sendW - S(10));
        int boxY = fl.tabBodyY + S(62);
        int ey = boxY + S(8);
        int eh = S(22);
        if (showAdd && boxW > S(40) && ey >= fl.scrollTop && (ey + eh) <= scrollBot) {
            MoveWindow(g_hFriendAddEdit, cardX + S(16) + S(12), ey, boxW - S(24), eh, TRUE);
            if (!IsWindowVisible(g_hFriendAddEdit)) ShowWindow(g_hFriendAddEdit, SW_SHOW);
        } else if (IsWindowVisible(g_hFriendAddEdit)) {
            ShowWindow(g_hFriendAddEdit, SW_HIDE);
        }
    }
}

static LRESULT CALLBACK SearchBoxSubclassProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN) {
        if (wParam == VK_ESCAPE) {
            SetWindowTextW(hWnd, L"");
            KillTimer(g_hWnd, IDT_SEARCH_DEBOUNCE);
            ApplyFilter(L"");
            SearchEngine_CancelAndClear();
            ReleaseSearchBitmaps();
            if (g_searchAutoEntered) SwitchView(VIEW_LIBRARY, FALSE);
            SetFocus(g_hWnd);
            return 0;
        } else if (wParam == VK_RETURN) {
            KillTimer(g_hWnd, IDT_SEARCH_DEBOUNCE);
            wchar_t q[128] = {0};
            GetWindowTextW(hWnd, q, 127);
            StrTrimW(q, L" \t\r\n");
            if (q[0]) {
                SearchHistory_Add(q);
                SearchHistory_Save(NULL);
                SwitchView(VIEW_SEARCH, TRUE);
                ReleaseSearchBitmaps();
                g_searchThumbGen = SearchEngine_StartSearch(q);
                InvalidateRect(g_hWnd, NULL, FALSE);
            }
            return 0;
        }
    } else if (msg == WM_CHAR && (wParam == VK_RETURN || wParam == VK_ESCAPE)) {
        return 0;
    } else if (msg == WM_SETFOCUS || msg == WM_KILLFOCUS) {
        InvalidateRect(hWnd, NULL, FALSE);
        if (g_hWnd) InvalidateRect(g_hWnd, &rcSearchBox, FALSE);
    } else if (msg == WM_PAINT) {
        LRESULT res = CallWindowProcW(g_oldSearchEditProc, hWnd, msg, wParam, lParam);
        if (GetWindowTextLengthW(hWnd) == 0) {
            HDC hdc = GetDC(hWnd);
            if (hdc) {
                RECT rc;
                GetClientRect(hWnd, &rc);
                SetBkMode(hdc, TRANSPARENT);
                HGDIOBJ oldF = SelectObject(hdc, g_hEditFont);
                SetTextColor(hdc, GDI_COL_PLACEHOLDER);
                DrawTextW(hdc, L"Ne dinlemek veya indirmek istersin?", -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                SelectObject(hdc, oldF);
                ReleaseDC(hWnd, hdc);
            }
        }
        return res;
    }
    return CallWindowProcW(g_oldSearchEditProc, hWnd, msg, wParam, lParam);
}

static LRESULT CALLBACK FriendEditSubclassProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN) {
        if (wParam == VK_RETURN) { SubmitFriendRequest(g_hWnd); return 0; }
        if (wParam == VK_ESCAPE) { SetFocus(g_hWnd); return 0; }
    } else if (msg == WM_CHAR && (wParam == VK_RETURN || wParam == VK_ESCAPE)) {
        return 0;
    } else if (msg == WM_SETFOCUS || msg == WM_KILLFOCUS) {
        InvalidateRect(hWnd, NULL, FALSE);
        if (g_hWnd) InvalidateRect(g_hWnd, &rcFriendAddBox, FALSE);
    } else if (msg == WM_PAINT) {
        LRESULT res = CallWindowProcW(g_oldFriendAddEditProc, hWnd, msg, wParam, lParam);
        if (GetWindowTextLengthW(hWnd) == 0 && GetFocus() != hWnd) {
            HDC hdc = GetDC(hWnd);
            if (hdc) {
                RECT rc; GetClientRect(hWnd, &rc);
                SetBkMode(hdc, TRANSPARENT);
                HGDIOBJ oldF = SelectObject(hdc, g_hEditFont);
                SetTextColor(hdc, GDI_COL_PLACEHOLDER);
                DrawTextW(hdc, L"Etiket gir (Örn: Selim#8421)", -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                SelectObject(hdc, oldF);
                ReleaseDC(hWnd, hdc);
            }
        }
        return res;
    }
    return CallWindowProcW(g_oldFriendAddEditProc, hWnd, msg, wParam, lParam);
}

static LRESULT CALLBACK RoomJoinEditSubclassProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN) {
        if (wParam == VK_RETURN) { SubmitJoinRoomByCode(g_hWnd); return 0; }
        if (wParam == VK_ESCAPE) { SetFocus(g_hWnd); return 0; }
    } else if (msg == WM_CHAR && (wParam == VK_RETURN || wParam == VK_ESCAPE)) {
        return 0;
    } else if (msg == WM_SETFOCUS || msg == WM_KILLFOCUS) {
        InvalidateRect(hWnd, NULL, FALSE);
        if (g_hWnd) InvalidateRect(g_hWnd, &rcJamCodeBox, FALSE);
    } else if (msg == WM_PAINT) {
        LRESULT res = CallWindowProcW(g_oldRoomJoinEditProc, hWnd, msg, wParam, lParam);
        if (GetWindowTextLengthW(hWnd) == 0 && GetFocus() != hWnd) {
            HDC hdc = GetDC(hWnd);
            if (hdc) {
                RECT rc; GetClientRect(hWnd, &rc);
                SetBkMode(hdc, TRANSPARENT);
                HGDIOBJ oldF = SelectObject(hdc, g_hEditFont);
                SetTextColor(hdc, GDI_COL_PLACEHOLDER);
                DrawTextW(hdc, L"Oda kodu (Örn: K7M9P2)", -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                SelectObject(hdc, oldF);
                ReleaseDC(hWnd, hdc);
            }
        }
        return res;
    }
    return CallWindowProcW(g_oldRoomJoinEditProc, hWnd, msg, wParam, lParam);
}

static LRESULT CALLBACK NameEditSubclassProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN) {
        if (wParam == VK_RETURN) { SubmitNewName(g_hWnd); return 0; }
        if (wParam == VK_ESCAPE) { CancelEditName(); return 0; }
    } else if (msg == WM_CHAR && (wParam == VK_RETURN || wParam == VK_ESCAPE)) {
        return 0;
    }
    return CallWindowProcW(g_oldNameEditProc, hWnd, msg, wParam, lParam);
}

// =============================================================================
// DIRECT2D SPOTIFY DESKTOP ARAYÜZ ÇİZİMİ
// =============================================================================
static void DrawEqualizerBars(float cx, float cy, BOOL isPlaying) {
    DWORD t = GetTickCount();
    float h1 = isPlaying ? (0.35f + 0.65f * fabsf(sinf((float)t * 0.0085f)))        : 0.36f;
    float h2 = isPlaying ? (0.35f + 0.65f * fabsf(sinf((float)t * 0.0085f + 1.3f))) : 0.70f;
    float h3 = isPlaying ? (0.35f + 0.65f * fabsf(sinf((float)t * 0.0085f + 2.6f))) : 0.48f;
    float maxH = SF(13.0f), bw = SF(2.6f), gap = SF(2.2f);
    float totalW = bw * 3.0f + gap * 2.0f;
    float sx = cx - totalW * 0.5f;
    float by = cy + maxH * 0.5f;
    D2D_FillRoundRect(sx,                  by - maxH * h1, bw, maxH * h1, 1.0f, SP_GREEN_HOVER);
    D2D_FillRoundRect(sx + bw + gap,       by - maxH * h2, bw, maxH * h2, 1.0f, SP_GREEN_HOVER);
    D2D_FillRoundRect(sx + (bw + gap) * 2, by - maxH * h3, bw, maxH * h3, 1.0f, SP_GREEN_HOVER);
}

static void DrawFolderBaseName(wchar_t *outBuf, int maxLen) {
    if (!g_cfg.lastFolder[0]) {
        wcsncpy(outBuf, L"Klasör seçilmedi", maxLen - 1);
        outBuf[maxLen - 1] = L'\0';
        return;
    }
    const wchar_t *fn = PathFindFileNameW(g_cfg.lastFolder);
    wcsncpy(outBuf, (fn && fn[0]) ? fn : g_cfg.lastFolder, maxLen - 1);
    outBuf[maxLen - 1] = L'\0';
}

static void RenderTopBar(int w) {
    int topH = GetTopBarH();
    rcTopBar = (RECT){ 0, 0, w, topH };

    // Sol marka rozeti (3D neon mavi cam notalı-dalgalı A logosu)
    EnsureLogoBadgeLoaded();
    float cy = (float)topH * 0.5f;
    float badgeSz = SF(30.0f);
    float badgeX = (float)S(12);
    float badgeY = floorf(cy - badgeSz * 0.5f);
    if (g_pLogoBadgeBmp) {
        D2D_DrawBitmapSquareCrop(g_pLogoBadgeBmp, badgeX, badgeY, badgeSz, badgeSz, SF(6.3f), 1.0f);
    } else {
        D2D_FillRoundRect(badgeX, badgeY, badgeSz, badgeSz, SF(7.5f), SP_LOGO_BADGE_BG);
        D2D_DrawRoundRect(badgeX, badgeY, badgeSz, badgeSz, SF(7.5f), D2D_RGBA(38, 82, 215, 0.50f), 1.0f);
        D2D_DrawIcon(D2D_ICON_LOGO_AURNS, badgeX + badgeSz * 0.5f, cy, SF(16.5f), SP_GREEN_HOVER);
    }
    D2D_DrawText(L"AURNS", badgeX + badgeSz + SF(9.0f), 0.0f, (float)S(90), (float)topH,
                 D2D_FONT_TITLE, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    // Ortalanmış Arama Kapsülü (rcSearchBox UpdateEditLayout tarafından güncel tutulur)
    BOOL searchFocused = (g_hSearchEdit && GetFocus() == g_hSearchEdit);
    BOOL searchHot     = (g_hotZone == ZONE_SEARCH_CAPSULE || g_hotZone == ZONE_SEARCH_CLEAR);
    D2D1_COLOR_F capFill = searchFocused ? SP_BG_INPUT : (searchHot ? SP_BG_HOVER : SP_BG_INPUT);
    float sx = (float)rcSearchBox.left, sy = (float)rcSearchBox.top;
    float sw = (float)(rcSearchBox.right - rcSearchBox.left), sh = (float)(rcSearchBox.bottom - rcSearchBox.top);
    D2D_FillRoundRect(sx, sy, sw, sh, sh * 0.5f, capFill);
    if (searchFocused) {
        D2D_DrawRoundRect(sx, sy, sw, sh, sh * 0.5f, SP_BORDER_FOCUS, 1.3f);
    } else {
        D2D_DrawRoundRect(sx, sy, sw, sh, sh * 0.5f, SP_BORDER_HAIR, 1.0f);
    }
    D2D_DrawIcon(D2D_ICON_SEARCH, sx + (float)S(19), sy + sh * 0.5f, SF(15.0f), searchFocused ? SP_TEXT_PRI : SP_TEXT_SEC);

    if (g_searchQuery[0]) {
        rcSearchClear = (RECT){ rcSearchBox.right - S(32), rcSearchBox.top + S(4), rcSearchBox.right - S(6), rcSearchBox.bottom - S(4) };
        if (g_hotZone == ZONE_SEARCH_CLEAR) {
            D2D_FillCircle((float)(rcSearchClear.left + rcSearchClear.right) * 0.5f, sy + sh * 0.5f, SF(11.0f), SP_BG_ACTIVE);
        }
        D2D_DrawIcon(D2D_ICON_CLEAR, (float)(rcSearchClear.left + rcSearchClear.right) * 0.5f, sy + sh * 0.5f, SF(11.5f), SP_TEXT_SEC);
    } else {
        rcSearchClear = (RECT){0};
    }

    // Sağ Pencere Kontrolleri (- □ ×)
    int btnW = S(44);
    int winH = S(36);
    int winY = (topH - winH) / 2;
    rcWinClose = (RECT){ w - btnW - S(4),     winY, w - S(4),            winY + winH };
    rcWinMax   = (RECT){ rcWinClose.left - btnW, winY, rcWinClose.left,  winY + winH };
    rcWinMin   = (RECT){ rcWinMax.left - btnW,   winY, rcWinMax.left,    winY + winH };

    if (g_hotZone == ZONE_WIN_MIN) {
        D2D_FillRoundRect((float)rcWinMin.left + 2, (float)winY + 2, (float)btnW - 4, (float)winH - 4, 6.0f, SP_BG_HOVER);
    }
    D2D_DrawIcon(D2D_ICON_WIN_MIN, (float)(rcWinMin.left + rcWinMin.right) * 0.5f, (float)topH * 0.5f, SF(11.0f),
                 g_hotZone == ZONE_WIN_MIN ? SP_TEXT_PRI : SP_TEXT_SEC);

    if (g_hotZone == ZONE_WIN_MAX) {
        D2D_FillRoundRect((float)rcWinMax.left + 2, (float)winY + 2, (float)btnW - 4, (float)winH - 4, 6.0f, SP_BG_HOVER);
    }
    D2D_DrawIcon(IsZoomed(g_hWnd) ? D2D_ICON_WIN_RESTORE : D2D_ICON_WIN_MAX,
                 (float)(rcWinMax.left + rcWinMax.right) * 0.5f, (float)topH * 0.5f, SF(11.0f),
                 g_hotZone == ZONE_WIN_MAX ? SP_TEXT_PRI : SP_TEXT_SEC);

    if (g_hotZone == ZONE_WIN_CLOSE) {
        D2D_FillRoundRect((float)rcWinClose.left + 2, (float)winY + 2, (float)btnW - 4, (float)winH - 4, 6.0f, D2D_RGB(214, 34, 48));
    }
    D2D_DrawIcon(D2D_ICON_WIN_CLOSE, (float)(rcWinClose.left + rcWinClose.right) * 0.5f, (float)topH * 0.5f, SF(11.5f),
                 g_hotZone == ZONE_WIN_CLOSE ? SP_TEXT_PRI : SP_TEXT_SEC);

    // Sağ üst Ayarlar çark ikonu (Pencere içi Ayarlar sayfasını açar / geri döner)
    int menuBtnW = S(34);
    rcHeaderMenu = (RECT){ rcWinMin.left - S(10) - menuBtnW, (topH - menuBtnW) / 2, rcWinMin.left - S(10), (topH + menuBtnW) / 2 };
    BOOL settingsActive = (g_activeView == VIEW_SETTINGS);
    if (settingsActive) {
        D2D_FillCircle((float)(rcHeaderMenu.left + rcHeaderMenu.right) * 0.5f, cy, SF(16.0f), SP_GREEN_TINT);
    } else if (g_hotZone == ZONE_HEADER_MENU) {
        D2D_FillCircle((float)(rcHeaderMenu.left + rcHeaderMenu.right) * 0.5f, cy, SF(16.0f), SP_BG_HOVER);
    }
    D2D_DrawIcon(D2D_ICON_SETTINGS, (float)(rcHeaderMenu.left + rcHeaderMenu.right) * 0.5f, cy, SF(17.5f),
                 settingsActive ? SP_GREEN_TEXT : (g_hotZone == ZONE_HEADER_MENU ? SP_TEXT_PRI : SP_TEXT_SEC));

    // Arkadaşlar / Jam hapı (bekleyen istek sayısı veya canlı Jam göstergesi)
    BOOL jamLive = (Jam_GetState() != JAM_STATE_NONE);
    int pendHdr = Friends_GetPendingCount();
    wchar_t frLbl[40];
    if (jamLive) wcscpy(frLbl, L"Canlı Jam");
    else if (pendHdr > 0) _snwprintf(frLbl, 39, L"Arkadaşlar (%d)", pendHdr);
    else wcscpy(frLbl, L"Arkadaşlar");
    frLbl[39] = L'\0';
    int frPillW = S((!jamLive && pendHdr > 0) ? 132 : 112);
    int frPillH = S(32);
    rcHeaderFriends = (RECT){ rcHeaderMenu.left - S(8) - frPillW, (topH - frPillH) / 2, rcHeaderMenu.left - S(8), (topH + frPillH) / 2 };
    D2D1_COLOR_F frBg = jamLive ? SP_GREEN_TINT : ((g_activeView == VIEW_FRIENDS || g_hotZone == ZONE_HEADER_FRIENDS) ? SP_BG_HOVER : SP_BG_INPUT);
    D2D_FillRoundRect((float)rcHeaderFriends.left, (float)rcHeaderFriends.top, (float)frPillW, (float)frPillH, (float)frPillH * 0.5f, frBg);
    D2D_DrawRoundRect((float)rcHeaderFriends.left, (float)rcHeaderFriends.top, (float)frPillW, (float)frPillH, (float)frPillH * 0.5f,
                      (jamLive || pendHdr > 0) ? D2D_RGBA(38, 82, 215, 0.50f) : SP_BORDER_HAIR, 1.0f);
    D2D_DrawIcon(D2D_ICON_FRIENDS, (float)(rcHeaderFriends.left + S(18)), cy, SF(14.5f),
                 (jamLive || pendHdr > 0) ? SP_GREEN_TEXT : SP_TEXT_PRI);
    D2D_DrawText(frLbl,
                 (float)(rcHeaderFriends.left + S(31)), (float)rcHeaderFriends.top, (float)(frPillW - S(38)), (float)frPillH,
                 D2D_FONT_SUB, (jamLive || pendHdr > 0) ? SP_GREEN_TEXT : SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
}

static void RenderSidebar(int w, int h) {
    int topH = GetTopBarH();
    int dockH = GetDockH();
    int gap = GetGapPx();
    int sideW = GetSidebarW(w);
    BOOL compact = IsSidebarCompact(w);

    rcSidebar = (RECT){ gap, topH, gap + sideW, h - dockH };
    float sx = (float)rcSidebar.left, sy = (float)rcSidebar.top;
    float sw = (float)sideW, sh = (float)(rcSidebar.bottom - rcSidebar.top);

    D2D_FillRoundRect(sx, sy, sw, sh, SF(10.0f), SP_BG_SURFACE);
    if (g_cfg.lightTheme) D2D_DrawRoundRect(sx, sy, sw, sh, SF(10.0f), SP_BORDER_HAIR, 1.0f);

    // Üst Yan Menü Başlık Şeridi + Aç/Kapa (Daralt/Genişlet) Düğmesi
    int hdrY = rcSidebar.top + S(10);
    int hdrH = S(34);
    int padX = S(8);
    if (compact) {
        int btnSz = S(34);
        int bx = rcSidebar.left + (sideW - btnSz) / 2;
        rcSideToggle = (RECT){ bx, hdrY, bx + btnSz, hdrY + btnSz };
        if (g_hotZone == ZONE_SIDEBAR_TOGGLE) {
            D2D_FillRoundRect((float)rcSideToggle.left, (float)rcSideToggle.top, (float)btnSz, (float)btnSz, SF(8.0f), SP_BG_HOVER);
        }
        D2D_DrawIcon(D2D_ICON_SIDEBAR_TOGGLE, (float)bx + (float)btnSz * 0.5f, (float)hdrY + (float)btnSz * 0.5f, SF(17.0f),
                     g_hotZone == ZONE_SIDEBAR_TOGGLE ? SP_TEXT_PRI : SP_TEXT_SEC);
    } else {
        D2D_DrawText(L"MENÜ", sx + (float)S(16), (float)hdrY, sw - (float)S(64), (float)hdrH,
                     D2D_FONT_MICRO, SP_TEXT_MUTED, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
        int btnSz = S(32);
        rcSideToggle = (RECT){ rcSidebar.right - padX - btnSz, hdrY + S(1), rcSidebar.right - padX, hdrY + S(1) + btnSz };
        if (g_hotZone == ZONE_SIDEBAR_TOGGLE) {
            D2D_FillRoundRect((float)rcSideToggle.left, (float)rcSideToggle.top, (float)btnSz, (float)btnSz, SF(7.0f), SP_BG_HOVER);
        }
        D2D_DrawIcon(D2D_ICON_SIDEBAR_TOGGLE, (float)(rcSideToggle.left + rcSideToggle.right) * 0.5f,
                     (float)(rcSideToggle.top + rcSideToggle.bottom) * 0.5f, SF(16.0f),
                     g_hotZone == ZONE_SIDEBAR_TOGGLE ? SP_TEXT_PRI : SP_TEXT_SEC);
    }

    int navY = hdrY + hdrH + S(6);
    int navH = S(42);
    int navGap = S(4);

    struct { MainView view; D2DUiIcon icon; D2DUiIcon activeIcon; const wchar_t *label; UiZone zone; RECT *outRc; } navs[3] = {
        { VIEW_LIBRARY, D2D_ICON_LIB,     D2D_ICON_LIB_FILLED, L"Kitaplık",         ZONE_NAV_LIB,     &rcNavLib     },
        { VIEW_SEARCH,  D2D_ICON_SEARCH,  D2D_ICON_SEARCH,     L"Ara ve İndir",     ZONE_NAV_SEARCH,  &rcNavSearch  },
        { VIEW_FRIENDS, D2D_ICON_FRIENDS, D2D_ICON_FRIENDS,    L"Arkadaşlar & Jam", ZONE_NAV_FRIENDS, &rcNavFriends }
    };

    for (int i = 0; i < 3; i++) {
        int y = navY + i * (navH + navGap);
        RECT rcItem = { rcSidebar.left + padX, y, rcSidebar.right - padX, y + navH };
        *navs[i].outRc = rcItem;
        BOOL isActive = (g_activeView == navs[i].view);
        BOOL isHot    = (g_hotZone == navs[i].zone);

        if (isActive) {
            D2D_FillRoundRect((float)rcItem.left, (float)rcItem.top, (float)(rcItem.right - rcItem.left), (float)navH, SF(7.0f), SP_BG_HOVER);
            D2D_FillRoundRect((float)rcItem.left + 2.0f, (float)(rcItem.top + S(10)), SF(3.0f), (float)(navH - S(20)), SF(1.5f), SP_GREEN);
        } else if (isHot) {
            D2D_FillRoundRect((float)rcItem.left, (float)rcItem.top, (float)(rcItem.right - rcItem.left), (float)navH, SF(7.0f), SP_BG_CARD);
        }

        D2D1_COLOR_F icCol = isActive ? SP_TEXT_PRI : (isHot ? SP_TEXT_PRI : SP_TEXT_SEC);
        float icX = compact ? (sx + sw * 0.5f) : (float)(rcItem.left + S(24));
        D2D_DrawIcon(isActive ? navs[i].activeIcon : navs[i].icon, icX, (float)y + (float)navH * 0.5f, SF(18.0f), icCol);

        if (!compact) {
            int pendSide = (navs[i].view == VIEW_FRIENDS) ? Friends_GetPendingCount() : 0;
            BOOL hasBadge = (navs[i].view == VIEW_FRIENDS && (Jam_GetState() != JAM_STATE_NONE || pendSide > 0));
            D2D_DrawText(navs[i].label, (float)(rcItem.left + S(44)), (float)y,
                         (float)(rcItem.right - rcItem.left - S(hasBadge ? 74 : 56)), (float)navH,
                         isActive ? D2D_FONT_BODY_BOLD : D2D_FONT_BODY, icCol,
                         DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
            if (navs[i].view == VIEW_FRIENDS && Jam_GetState() != JAM_STATE_NONE) {
                D2D_FillCircle((float)(rcItem.right - S(12)), (float)y + (float)navH * 0.5f, SF(4.0f), SP_GREEN_HOVER);
            } else if (pendSide > 0) {
                wchar_t pBuf[12];
                _snwprintf(pBuf, 11, L"%d", pendSide);
                pBuf[11] = L'\0';
                float bW = SF(20.0f), bH = SF(16.0f);
                float bX = (float)(rcItem.right - S(8)) - bW;
                float bY = (float)y + ((float)navH - bH) * 0.5f;
                D2D_FillRoundRect(bX, bY, bW, bH, bH * 0.5f, SP_GREEN_HOVER);
                D2D_DrawText(pBuf, bX, bY, bW, bH, D2D_FONT_MICRO, SP_ON_GREEN,
                             DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
            }
        }
    }

    // Alt Bölüm: Ayırıcı Çizgi + Ayarlar Butonu + Sürüm Bilgisi
    int bottomSetH = S(42);
    int creditH = compact ? S(6) : S(34);
    int setY = rcSidebar.bottom - creditH - bottomSetH - S(6);
    int divY = setY - S(10);
    D2D_DrawLine(sx + (float)S(14), (float)divY, sx + sw - (float)S(14), (float)divY, SP_BORDER_HAIR, 1.0f);

    rcNavSettings = (RECT){ rcSidebar.left + padX, setY, rcSidebar.right - padX, setY + bottomSetH };
    BOOL setAct = (g_activeView == VIEW_SETTINGS);
    BOOL setHot = (g_hotZone == ZONE_NAV_SETTINGS);
    if (setAct) {
        D2D_FillRoundRect((float)rcNavSettings.left, (float)rcNavSettings.top,
                          (float)(rcNavSettings.right - rcNavSettings.left), (float)bottomSetH, SF(7.0f), SP_BG_HOVER);
        D2D_FillRoundRect((float)rcNavSettings.left + 2.0f, (float)(rcNavSettings.top + S(10)), SF(3.0f), (float)(bottomSetH - S(20)), SF(1.5f), SP_GREEN);
    } else if (setHot) {
        D2D_FillRoundRect((float)rcNavSettings.left, (float)rcNavSettings.top,
                          (float)(rcNavSettings.right - rcNavSettings.left), (float)bottomSetH, SF(7.0f), SP_BG_CARD);
    }
    D2D1_COLOR_F setCol = setAct ? SP_TEXT_PRI : (setHot ? SP_TEXT_PRI : SP_TEXT_SEC);
    D2D_DrawIcon(D2D_ICON_SETTINGS, compact ? (sx + sw * 0.5f) : (float)(rcNavSettings.left + S(24)),
                 (float)setY + (float)bottomSetH * 0.5f, SF(17.5f), setAct ? SP_GREEN_TEXT : setCol);

    // Orta Bölüm (Geniş Mod): ÇALMA LİSTELERİM (+)
    rcSidePlNewBtn = (RECT){0};
    g_drawnSidePlCount = 0;
    if (!compact) {
        int plSecTop = navY + 3 * (navH + navGap) + S(10);
        if (plSecTop + S(64) < divY) {
            D2D_DrawLine(sx + (float)S(14), (float)plSecTop, sx + sw - (float)S(14), (float)plSecTop, SP_BORDER_HAIR, 1.0f);
            int plHdrY = plSecTop + S(8);
            int plHdrH = S(26);
            D2D_DrawText(L"ÇALMA LİSTELERİM", sx + (float)S(16), (float)plHdrY, sw - (float)S(56), (float)plHdrH,
                         D2D_FONT_MICRO, SP_TEXT_MUTED, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

            int addSz = S(24);
            rcSidePlNewBtn = (RECT){ rcSidebar.right - padX - addSz, plHdrY + S(1), rcSidebar.right - padX, plHdrY + S(1) + addSz };
            D2D_FillRoundRect((float)rcSidePlNewBtn.left, (float)rcSidePlNewBtn.top, (float)addSz, (float)addSz, SF(6.0f),
                              g_hotZone == ZONE_SIDE_PL_NEW ? SP_GREEN : SP_BG_CARD);
            D2D_DrawText(L"+", (float)rcSidePlNewBtn.left, (float)rcSidePlNewBtn.top, (float)addSz, (float)addSz,
                         D2D_FONT_BODY_BOLD, g_hotZone == ZONE_SIDE_PL_NEW ? SP_ON_GREEN : SP_TEXT_PRI,
                         DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

            int rowY = plHdrY + plHdrH + S(4);
            int rowH = S(32);
            int totalPls = UserPlaylists_Count();
            for (int k = 0; k < totalPls && g_drawnSidePlCount < MAX_DRAWN_PL_UI; k++) {
                if (rowY + rowH > divY - S(6)) break;
                const UserPlaylist *pl = UserPlaylists_Get(k);
                if (!pl) continue;
                RECT rItem = { rcSidebar.left + padX, rowY, rcSidebar.right - padX, rowY + rowH };
                rcSidePls[g_drawnSidePlCount] = rItem;
                g_drawnSidePlIdx[g_drawnSidePlCount] = k;

                BOOL isCur = (g_activeView == VIEW_LIBRARY && wcscmp(g_activePlaylistId, pl->id) == 0);
                BOOL isHot = (g_hoverSidePl == k);
                if (isCur) {
                    D2D_FillRoundRect((float)rItem.left, (float)rItem.top, (float)(rItem.right - rItem.left), (float)rowH, SF(6.0f), SP_BG_ACTIVE);
                    D2D_FillRoundRect((float)rItem.left + 2.0f, (float)(rItem.top + S(7)), SF(3.0f), (float)(rowH - S(14)), SF(1.5f), SP_GREEN);
                } else if (isHot) {
                    D2D_FillRoundRect((float)rItem.left, (float)rItem.top, (float)(rItem.right - rItem.left), (float)rowH, SF(6.0f), SP_BG_CARD);
                }
                wchar_t cntStr[16];
                _snwprintf(cntStr, 15, L"%d", pl->trackCount);
                D2D_DrawText(pl->name, (float)(rItem.left + S(12)), (float)rowY, (float)(rItem.right - rItem.left - S(42)), (float)rowH,
                             isCur ? D2D_FONT_BODY_BOLD : D2D_FONT_SUB, isCur ? SP_GREEN_TEXT : SP_TEXT_SEC,
                             DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
                D2D_DrawText(cntStr, (float)(rItem.right - S(30)), (float)rowY, (float)S(22), (float)rowH,
                             D2D_FONT_MICRO, SP_TEXT_MUTED, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

                g_drawnSidePlCount++;
                rowY += rowH + S(2);
            }
            if (totalPls == 0 && rowY + S(28) <= divY - S(4)) {
                D2D_DrawText(L"+ Yeni liste oluştur", sx + (float)S(16), (float)rowY, sw - (float)S(32), (float)S(26),
                             D2D_FONT_MICRO, SP_TEXT_MUTED, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
            }
        }
    }

    if (!compact) {
        D2D_DrawText(L"Ayarlar", (float)(rcNavSettings.left + S(44)), (float)setY,
                     (float)(rcNavSettings.right - rcNavSettings.left - S(52)), (float)bottomSetH,
                     setAct ? D2D_FONT_BODY_BOLD : D2D_FONT_BODY, setCol,
                     DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

        wchar_t verFoot[64];
        _snwprintf(verFoot, 63, L"v%ls  •  Selim Akçelik", APP_VERSION_STR);
        verFoot[63] = L'\0';
        D2D_DrawText(verFoot, sx + (float)S(16), (float)(rcSidebar.bottom - S(30)), sw - (float)S(32), (float)S(20),
                     D2D_FONT_MICRO, SP_TEXT_MUTED,
                     DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
    }
}

static void RenderContentBanners(float cx, float cy, float cw, int *outUsedH) {
    int used = 0;
    rcJamStage = rcJamLeave = rcJamMissingBtn = rcJamBannerCodeBtn = (RECT){0};
    rcDlStage = rcDlCancel = (RECT){0};

    if (Jam_GetState() != JAM_STATE_NONE) {
        int bh = S(46);
        float bx = cx + SF(16.0f), by = cy + SF(10.0f), bw = cw - SF(32.0f);
        rcJamStage = (RECT){ (LONG)bx, (LONG)by, (LONG)(bx + bw), (LONG)(by + bh) };
        D2D_FillRoundRect(bx, by, bw, (float)bh, SF(8.0f), SP_GREEN_SOFT_CARD);
        D2D_DrawRoundRect(bx, by, bw, (float)bh, SF(8.0f), D2D_RGBA(38, 82, 215, 0.45f), 1.0f);

        D2D_FillCircle(bx + SF(18.0f), by + (float)bh * 0.5f, SF(4.5f), SP_GREEN_HOVER);

        wchar_t head[128] = {0}, sub[128] = {0};
        Jam_FormatBannerHeadline(head, 128);
        Jam_GetSyncStatus(sub, 128);

        int lvW = S(68);
        rcJamLeave = (RECT){ (LONG)(bx + bw - lvW - SF(8.0f)), (LONG)(by + SF(8.0f)), (LONG)(bx + bw - SF(8.0f)), (LONG)(by + bh - SF(8.0f)) };
        D2D_FillRoundRect((float)rcJamLeave.left, (float)rcJamLeave.top, (float)lvW, (float)(rcJamLeave.bottom - rcJamLeave.top), SF(6.0f),
                          g_hotZone == ZONE_JAM_LEAVE ? SP_DANGER_HOV : SP_DANGER_BG);
        D2D_DrawText(Jam_GetState() == JAM_STATE_INVITING ? L"İptal" : L"Ayrıl",
                     (float)rcJamLeave.left, (float)rcJamLeave.top, (float)lvW, (float)(rcJamLeave.bottom - rcJamLeave.top),
                     D2D_FONT_SUB, SP_DANGER, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

        int rightLim = rcJamLeave.left - S(8);
        wchar_t codeW[40] = {0};
        Jam_GetRoomDisplayCode(codeW, 40);
        if (codeW[0]) {
            int cwBtn = S(96);
            rcJamBannerCodeBtn = (RECT){ rightLim - cwBtn, rcJamLeave.top, rightLim, rcJamLeave.bottom };
            D2D_FillRoundRect((float)rcJamBannerCodeBtn.left, (float)rcJamBannerCodeBtn.top, (float)cwBtn, (float)(rcJamLeave.bottom - rcJamLeave.top),
                              SF(6.0f), g_hotZone == ZONE_JAM_COPY_CODE ? SP_GREEN_SOFT_BN_HOV : SP_GREEN_SOFT_BTN);
            BOOL copied = (g_copiedRoomTick != 0 && (GetTickCount() - g_copiedRoomTick) < 2000);
            D2D_DrawText(copied ? L"Kopyalandı" : codeW, (float)rcJamBannerCodeBtn.left, (float)rcJamBannerCodeBtn.top, (float)cwBtn, (float)(rcJamLeave.bottom - rcJamLeave.top),
                         D2D_FONT_MICRO, SP_GREEN_TEXT, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
            rightLim = rcJamBannerCodeBtn.left - S(8);
        }

        if (Jam_IsDownloadingTrack()) {
            float ratio = (float)g_jamAutoDlPct / 100.0f;
            if (ratio < 0.0f) ratio = 0.0f;
            if (ratio > 1.0f) ratio = 1.0f;
            D2D_FillRoundRect(bx + SF(32.0f), by + (float)bh - SF(6.0f), (float)rightLim - (bx + SF(40.0f)), SF(3.0f), SF(1.5f), SP_BAR_BG);
            D2D_FillRoundRect(bx + SF(32.0f), by + (float)bh - SF(6.0f), ((float)rightLim - (bx + SF(40.0f))) * ratio, SF(3.0f), SF(1.5f), SP_GREEN);
        } else {
            wchar_t missing[256] = {0};
            Jam_GetMissingTrack(missing, 256);
            if (missing[0]) {
                int dlW = S(78);
                rcJamMissingBtn = (RECT){ rightLim - dlW, rcJamLeave.top, rightLim, rcJamLeave.bottom };
                D2D_FillRoundRect((float)rcJamMissingBtn.left, (float)rcJamMissingBtn.top, (float)dlW, (float)(rcJamLeave.bottom - rcJamLeave.top),
                                  SF(6.0f), g_hotZone == ZONE_JAM_MISSING_DL ? SP_GREEN_HOVER : SP_GREEN);
                D2D_DrawText(L"İndir", (float)rcJamMissingBtn.left, (float)rcJamMissingBtn.top, (float)dlW, (float)(rcJamLeave.bottom - rcJamLeave.top),
                             D2D_FONT_SUB, SP_ON_GREEN, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
                rightLim = rcJamMissingBtn.left - S(8);
            }
        }

        D2D_DrawText(head, bx + SF(32.0f), by + SF(6.0f), (float)rightLim - (bx + SF(36.0f)), SF(18.0f),
                     D2D_FONT_SUB, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
        D2D_DrawText(sub, bx + SF(32.0f), by + SF(23.0f), (float)rightLim - (bx + SF(36.0f)), SF(16.0f),
                     D2D_FONT_MICRO, SP_GREEN_TEXT, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

        used += S(54);
    }

    if (g_dlMode != DL_BANNER_NONE) {
        int bh = S(46);
        float bx = cx + SF(16.0f), by = cy + (float)used + SF(10.0f), bw = cw - SF(32.0f);
        rcDlStage = (RECT){ (LONG)bx, (LONG)by, (LONG)(bx + bw), (LONG)(by + bh) };
        D2D_FillRoundRect(bx, by, bw, (float)bh, SF(8.0f), SP_BG_CARD);
        D2D_DrawRoundRect(bx, by, bw, (float)bh, SF(8.0f), SP_BORDER_HAIR, 1.0f);

        int rightLim = (int)(bx + bw - SF(14.0f));
        BOOL plPaused = (g_dlMode == DL_BANNER_PLAYLIST && DlControl_GetState(&g_plDlCtrl) == DL_STATE_PAUSED);
        BOOL singlePaused = (g_dlMode == DL_BANNER_SINGLE && SearchEngine_IsPaused());
        BOOL isPaused = (g_dlMode == DL_BANNER_PLAYLIST) ? plPaused : singlePaused;
        BOOL showStop = (g_dlMode == DL_BANNER_PLAYLIST && g_dlFinishHideTick == 0 &&
                         (InterlockedCompareExchange(&g_plDlRunning, 0, 0) != 0 || plPaused)) ||
                        (g_dlMode == DL_BANNER_SINGLE && g_dlFinishHideTick == 0 &&
                         (SearchEngine_IsDownloading() || singlePaused));
        if (showStop) {
            int cancelW = S(60);
            rcDlCancel = (RECT){ rightLim - cancelW, (LONG)(by + SF(8.0f)), rightLim, (LONG)(by + bh - SF(8.0f)) };
            D2D_FillRoundRect((float)rcDlCancel.left, (float)rcDlCancel.top, (float)cancelW, (float)(rcDlCancel.bottom - rcDlCancel.top),
                              SF(6.0f), g_hotZone == ZONE_DL_CANCEL ? SP_DANGER_HOV : SP_DANGER_BG);
            D2D_DrawText(L"✕ İptal", (float)rcDlCancel.left, (float)rcDlCancel.top, (float)cancelW, (float)(rcDlCancel.bottom - rcDlCancel.top),
                         D2D_FONT_MICRO, SP_DANGER, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
            rightLim = rcDlCancel.left - S(8);

            int prW = S(84);
            rcDlPauseResume = (RECT){ rightLim - prW, (LONG)(by + SF(8.0f)), rightLim, (LONG)(by + bh - SF(8.0f)) };
            D2D_FillRoundRect((float)rcDlPauseResume.left, (float)rcDlPauseResume.top, (float)prW, (float)(rcDlPauseResume.bottom - rcDlPauseResume.top),
                              SF(6.0f), g_hotZone == ZONE_DL_PAUSE_RESUME ? SP_BG_ACTIVE : SP_BG_HOVER);
            D2D_DrawText(isPaused ? L"▶ Devam Et" : L"⏸ Duraklat", (float)rcDlPauseResume.left, (float)rcDlPauseResume.top, (float)prW, (float)(rcDlPauseResume.bottom - rcDlPauseResume.top),
                         D2D_FONT_MICRO, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
            rightLim = rcDlPauseResume.left - S(8);
        } else {
            rcDlCancel = (RECT){0};
            rcDlPauseResume = (RECT){0};
        }

        wchar_t pctBuf[16];
        _snwprintf(pctBuf, 15, L"%%%d", g_dlPercent);
        D2D_DrawText(pctBuf, (float)(rightLim - S(42)), by + SF(5.0f), (float)S(42), SF(18.0f),
                     D2D_FONT_MICRO, SP_GREEN_TEXT, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
        D2D_DrawText(g_dlHeadline, bx + SF(14.0f), by + SF(5.0f), (float)(rightLim - S(48)) - (bx + SF(14.0f)), SF(18.0f),
                     D2D_FONT_SUB, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
        D2D_DrawText(g_dlSubline, bx + SF(14.0f), by + SF(22.0f), (float)rightLim - (bx + SF(14.0f)), SF(14.0f),
                     D2D_FONT_MICRO, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

        float ratio = (float)g_dlPercent / 100.0f;
        if (ratio < 0.0f) ratio = 0.0f;
        if (ratio > 1.0f) ratio = 1.0f;
        float pbW = bw - SF(28.0f);
        D2D_FillRoundRect(bx + SF(14.0f), by + (float)bh - SF(6.0f), pbW, SF(3.0f), SF(1.5f), SP_BAR_BG);
        D2D_FillRoundRect(bx + SF(14.0f), by + (float)bh - SF(6.0f), pbW * ratio, SF(3.0f), SF(1.5f), SP_GREEN_HOVER);

        used += S(54);
    }

    if (outUsedH) *outUsedH = used;
}

static void RenderContentScrollbar(float cx, float cw, float listTop, float listBot, float contentH) {
    float viewH = listBot - listTop;
    int maxScroll = GetMaxScrollPx(g_hWnd);
    if (maxScroll > 0 && viewH > 40.0f && contentH > viewH) {
        int trackTop = (int)listTop + S(4);
        int trackBot = (int)listBot - S(6);
        int sbX = (int)(cx + cw) - S(10);
        rcScrollbarTrack = (RECT){ sbX - S(4), trackTop, (int)(cx + cw), trackBot };

        float trackH = (float)(trackBot - trackTop);
        float thumbH = trackH * (viewH / contentH);
        if (thumbH < SF(28.0f)) thumbH = SF(28.0f);
        if (thumbH > trackH) thumbH = trackH;
        float ratio = g_scrollPosPx / (float)maxScroll;
        float thumbY = (float)trackTop + ratio * (trackH - thumbH);

        rcScrollbarThumb = (RECT){ sbX, (LONG)thumbY, sbX + S(6), (LONG)(thumbY + thumbH) };
        D2D1_COLOR_F sbCol = (g_isDraggingScrollbar || g_scrollbarHover)
            ? (g_cfg.lightTheme ? D2D_RGB(140, 146, 156) : D2D_RGB(130, 130, 130))
            : (g_cfg.lightTheme ? D2D_RGB(190, 195, 204) : D2D_RGB(72, 72, 72));
        D2D_FillRoundRect((float)sbX, thumbY, SF(5.0f), thumbH, SF(2.5f), sbCol);
    } else {
        rcScrollbarTrack = rcScrollbarThumb = (RECT){0};
    }
}

static void RenderLibraryView(float cx, float cy, float cw, float ch, int bannerH) {
    float heroTop = cy + (float)bannerH;
    int heroH = GetHeroH();
    int colH  = GetColHdrH();

    rcPlChipAll = rcPlNewBtn = rcPlRenameBtn = rcPlDeleteBtn = (RECT){0};
    rcMultiAddPlBtn = rcMultiRemoveBtn = rcMultiExitBtn = (RECT){0};
    for (int i = 0; i < 64; i++) {
        rcTrackRowDlBtns[i] = (RECT){0};
        g_drawnTrackRowDlViewIdx[i] = -1;
    }
    g_drawnPlChipCount = 0;

    int activePlIdx = g_activePlaylistId[0] ? UserPlaylists_FindById(g_activePlaylistId) : -1;
    const UserPlaylist *activePl = (activePlIdx >= 0) ? UserPlaylists_Get(activePlIdx) : NULL;
    int viewCount = GetViewCount();

    // Başlık & alt bilgi + sağdaki oynat/çoklu seçim/liste yönetimi butonları
    float playR = SF(23.0f);
    float playCx = cx + cw - SF(46.0f);
    float playCy = heroTop + SF(38.0f);
    float rightSafe = playCx - playR - SF(14.0f);

    if (g_multiSelectMode) {
        int selCnt = 0;
        int selAkisCnt = 0;
        for (int di = 0; di < viewCount; di++) {
            int gi = GetViewGlobalIdx(di);
            if (IsTrackMultiSelected(gi)) {
                selCnt++;
                const PlaylistItem *it = Playlist_Get(gi);
                if (it && Playlist_IsOnlineKey(it->filePath)) selAkisCnt++;
            }
        }
        float exitW = SF(70.0f), remW = SF(96.0f), addW = SF(124.0f), bh = SF(32.0f), by = playCy - bh * 0.5f;
        float exitX = cx + cw - SF(20.0f) - exitW;
        float remX  = exitX - SF(8.0f) - remW;
        float addX  = remX  - SF(8.0f) - addW;
        rcMultiExitBtn   = (RECT){ (LONG)exitX, (LONG)by, (LONG)(exitX + exitW), (LONG)(by + bh) };
        rcMultiRemoveBtn = (RECT){ (LONG)remX,  (LONG)by, (LONG)(remX + remW),   (LONG)(by + bh) };
        rcMultiAddPlBtn  = (RECT){ (LONG)addX,  (LONG)by, (LONG)(addX + addW),   (LONG)(by + bh) };
        rcHeroPlay = rcHeroShuffle = (RECT){0};

        wchar_t addLbl[48], remLbl[48];
        _snwprintf(addLbl, 47, L"Listeye Ekle (%d)", selCnt);
        _snwprintf(remLbl, 47, L"Kaldır (%d)", selCnt);
        D2D_FillRoundRect(addX, by, addW, bh, SF(16.0f), g_hotZone == ZONE_MULTI_ADD_PL ? SP_GREEN_HOVER : SP_GREEN);
        D2D_DrawText(addLbl, addX, by, addW, bh, D2D_FONT_MICRO, SP_ON_GREEN, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

        D2D_FillRoundRect(remX, by, remW, bh, SF(16.0f), g_hotZone == ZONE_MULTI_REMOVE ? SP_DANGER_HOV : SP_DANGER_BG);
        D2D_DrawRoundRect(remX, by, remW, bh, SF(16.0f), SP_BORDER_HAIR, 1.0f);
        D2D_DrawText(remLbl, remX, by, remW, bh, D2D_FONT_MICRO, SP_DANGER, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

        D2D_FillRoundRect(exitX, by, exitW, bh, SF(16.0f), g_hotZone == ZONE_MULTI_EXIT ? SP_BG_ACTIVE : SP_BG_CARD);
        D2D_DrawRoundRect(exitX, by, exitW, bh, SF(16.0f), SP_BORDER_HAIR, 1.0f);
        D2D_DrawText(L"Vazgeç", exitX, by, exitW, bh, D2D_FONT_MICRO, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
        rightSafe = addX - SF(12.0f);

        if (selAkisCnt > 0) {
            float dlSelW = SF(148.0f);
            float dlSelX = addX - SF(8.0f) - dlSelW;
            rcMultiDownloadSelected = (RECT){ (LONG)dlSelX, (LONG)by, (LONG)(dlSelX + dlSelW), (LONG)(by + bh) };
            wchar_t dlSelLbl[48];
            _snwprintf(dlSelLbl, 47, L"Seçilenleri İndir (%d)", selAkisCnt);
            D2D_FillRoundRect(dlSelX, by, dlSelW, bh, SF(16.0f), g_hotZone == ZONE_MULTI_DOWNLOAD_SELECTED ? SP_GREEN_HOVER : SP_GREEN);
            D2D_DrawText(dlSelLbl, dlSelX, by, dlSelW, bh, D2D_FONT_MICRO, SP_ON_GREEN, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
            rightSafe = dlSelX - SF(12.0f);
        } else {
            rcMultiDownloadSelected = (RECT){0};
        }
    } else {
        rcMultiDownloadSelected = (RECT){0};
        rcHeroPlay = (RECT){ (LONG)(playCx - playR), (LONG)(playCy - playR), (LONG)(playCx + playR), (LONG)(playCy + playR) };
        BOOL playing = Player_IsPlaying();
        D2D1_COLOR_F heroPlayCol = (g_hotZone == ZONE_HERO_PLAY) ? SP_GREEN_HOVER : SP_GREEN;
        D2D_FillCircle(playCx, playCy, (g_hotZone == ZONE_HERO_PLAY) ? playR + 1.0f : playR, heroPlayCol);
        D2D_DrawIcon(playing ? D2D_ICON_PAUSE : D2D_ICON_PLAY, playCx, playCy, SF(18.0f), SP_ON_GREEN);

        float shufR = SF(17.0f);
        float shufCx = playCx - SF(48.0f);
        rcHeroShuffle = (RECT){ (LONG)(shufCx - shufR), (LONG)(playCy - shufR), (LONG)(shufCx + shufR), (LONG)(playCy + shufR) };
        if (g_hotZone == ZONE_HERO_SHUFFLE) {
            D2D_FillCircle(shufCx, playCy, shufR, SP_BG_HOVER);
        }
        D2D_DrawIcon(D2D_ICON_SHUFFLE, shufCx, playCy, SF(16.5f), g_cfg.shuffle ? SP_GREEN_TEXT : SP_TEXT_SEC);
        rightSafe = shufCx - shufR - SF(10.0f);

        if (activePl) {
            int akisCount = 0;
            for (int t = 0; t < activePl->trackCount; t++) {
                if (Playlist_IsOnlineKey(activePl->tracks[t].path)) akisCount++;
            }

            float btnH = SF(28.0f), btnY = playCy - btnH * 0.5f;
            float delW = SF(52.0f), renW = SF(78.0f);
            float delX = rightSafe - delW;
            float renX = delX - SF(6.0f) - renW;
            float dlAllX = renX;
            if (akisCount > 0) {
                float dlAllW = SF(138.0f);
                dlAllX = renX - SF(6.0f) - dlAllW;
                rcHeaderDownloadAll = (RECT){ (LONG)dlAllX, (LONG)btnY, (LONG)(dlAllX + dlAllW), (LONG)(btnY + btnH) };
                wchar_t dlAllLbl[48];
                _snwprintf(dlAllLbl, 47, L"Tümünü İndir (%d)", akisCount);
                D2D_FillRoundRect(dlAllX, btnY, dlAllW, btnH, SF(14.0f), g_hotZone == ZONE_HEADER_DOWNLOAD_ALL ? SP_GREEN_HOVER : SP_GREEN);
                D2D_DrawText(dlAllLbl, dlAllX, btnY, dlAllW, btnH, D2D_FONT_MICRO, SP_ON_GREEN, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
            } else {
                rcHeaderDownloadAll = (RECT){0};
            }
            float leftBoundary = (akisCount > 0) ? dlAllX : renX;
            if (leftBoundary > cx + SF(220.0f)) {
                rcPlDeleteBtn = (RECT){ (LONG)delX, (LONG)btnY, (LONG)(delX + delW), (LONG)(btnY + btnH) };
                rcPlRenameBtn = (RECT){ (LONG)renX, (LONG)btnY, (LONG)(renX + renW), (LONG)(btnY + btnH) };
                D2D_FillRoundRect(renX, btnY, renW, btnH, SF(14.0f), g_hotZone == ZONE_PL_RENAME ? SP_BG_ACTIVE : SP_BG_CARD);
                D2D_DrawRoundRect(renX, btnY, renW, btnH, SF(14.0f), SP_BORDER_HAIR, 1.0f);
                D2D_DrawText(L"Adlandır", renX, btnY, renW, btnH, D2D_FONT_MICRO, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

                D2D_FillRoundRect(delX, btnY, delW, btnH, SF(14.0f), g_hotZone == ZONE_PL_DELETE ? SP_DANGER_HOV : SP_DANGER_BG);
                D2D_DrawText(L"Sil", delX, btnY, delW, btnH, D2D_FONT_MICRO, SP_DANGER, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
                rightSafe = leftBoundary - SF(12.0f);
            }
        } else {
            rcHeaderDownloadAll = (RECT){0};
        }
    }

    const wchar_t *heroTitle = activePl ? activePl->name : L"Kitaplık";
    D2D_DrawText(heroTitle, cx + SF(22.0f), heroTop + SF(12.0f), rightSafe - (cx + SF(22.0f)), SF(32.0f),
                 D2D_FONT_HERO, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

    wchar_t subBuf[256], folderName[64];
    if (activePl) {
        _snwprintf(subBuf, 255, L"%d parça  •  Özel Çalma Listesi", viewCount);
    } else {
        DrawFolderBaseName(folderName, 64);
        _snwprintf(subBuf, 255, L"%d parça  •  %ls", viewCount, folderName);
    }
    subBuf[255] = L'\0';
    D2D_DrawText(subBuf, cx + SF(22.0f), heroTop + SF(46.0f), rightSafe - (cx + SF(22.0f)), SF(18.0f),
                 D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

    // Yatay Sınırsız Çalma Listesi Çipleri: [ Tüm Şarkılar ] [ Liste 1 ] ... [ + Yeni Liste ]
    float chipY = heroTop + SF(76.0f);
    float chipH = SF(30.0f);
    float chipX = cx + SF(20.0f);
    float newBtnW = SF(96.0f);
    float chipLimitR = cx + cw - SF(20.0f);

    float allW = SF(98.0f);
    BOOL allAct = (activePl == NULL);
    rcPlChipAll = (RECT){ (LONG)chipX, (LONG)chipY, (LONG)(chipX + allW), (LONG)(chipY + chipH) };
    D2D_FillRoundRect(chipX, chipY, allW, chipH, SF(15.0f),
                      allAct ? SP_GREEN : (g_hoverPlChip == -1 ? SP_BG_HOVER : SP_BG_CARD));
    if (!allAct) D2D_DrawRoundRect(chipX, chipY, allW, chipH, SF(15.0f), SP_BORDER_HAIR, 1.0f);
    D2D_DrawText(L"Tüm Şarkılar", chipX, chipY, allW, chipH,
                 D2D_FONT_MICRO, allAct ? SP_ON_GREEN : SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    chipX += allW + SF(8.0f);

    int totalPls = UserPlaylists_Count();
    for (int k = 0; k < totalPls && g_drawnPlChipCount < MAX_DRAWN_PL_UI; k++) {
        const UserPlaylist *pl = UserPlaylists_Get(k);
        if (!pl) continue;
        float tw = D2D_MeasureTextWidth(pl->name, D2D_FONT_MICRO, SF(170.0f), chipH);
        float cW = tw + SF(26.0f);
        if (cW < SF(62.0f)) cW = SF(62.0f);
        if (cW > SF(170.0f)) cW = SF(170.0f);
        if (chipX + cW + SF(8.0f) + newBtnW > chipLimitR) break;

        RECT rcC = { (LONG)chipX, (LONG)chipY, (LONG)(chipX + cW), (LONG)(chipY + chipH) };
        rcPlChips[g_drawnPlChipCount] = rcC;
        g_drawnPlChipIdx[g_drawnPlChipCount] = k;

        BOOL isAct = (activePl != NULL && k == activePlIdx);
        BOOL isHot = (g_hoverPlChip == k);
        D2D_FillRoundRect(chipX, chipY, cW, chipH, SF(15.0f),
                          isAct ? SP_GREEN : (isHot ? SP_BG_HOVER : SP_BG_CARD));
        if (!isAct) D2D_DrawRoundRect(chipX, chipY, cW, chipH, SF(15.0f), SP_BORDER_HAIR, 1.0f);
        D2D_DrawText(pl->name, chipX + SF(10.0f), chipY, cW - SF(20.0f), chipH,
                     D2D_FONT_MICRO, isAct ? SP_ON_GREEN : SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

        g_drawnPlChipCount++;
        chipX += cW + SF(8.0f);
    }

    if (chipX + newBtnW <= chipLimitR + SF(2.0f)) {
        rcPlNewBtn = (RECT){ (LONG)chipX, (LONG)chipY, (LONG)(chipX + newBtnW), (LONG)(chipY + chipH) };
        D2D_FillRoundRect(chipX, chipY, newBtnW, chipH, SF(15.0f),
                          g_hotZone == ZONE_PL_NEW ? SP_GREEN_SOFT_BN_HOV : SP_GREEN_SOFT_BTN);
        D2D_DrawText(L"+ Yeni Liste", chipX, chipY, newBtnW, chipH,
                     D2D_FONT_MICRO, SP_GREEN_TEXT, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    }

    // Sütun Başlığı
    float colY = heroTop + (float)heroH;
    D2D_DrawText(L"#", cx + SF(20.0f), colY, SF(30.0f), (float)colH,
                 D2D_FONT_MICRO, SP_TEXT_MUTED, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    D2D_DrawText(L"BAŞLIK", cx + SF(62.0f), colY, cw - SF(140.0f), (float)colH,
                 D2D_FONT_MICRO, SP_TEXT_MUTED, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    D2D_DrawLine(cx + SF(18.0f), colY + (float)colH - 1.0f, cx + cw - SF(18.0f), colY + (float)colH - 1.0f, SP_BORDER_HAIR, 1.0f);

    float listTop = colY + (float)colH;
    float listBot = cy + ch - SF(8.0f);
    rcListArea = (RECT){ (LONG)cx, (LONG)listTop, (LONG)(cx + cw), (LONG)listBot };

    rcLibEmptyFolder = rcLibEmptySearch = (RECT){0};
    if (viewCount == 0) {
        float midY = (listTop + listBot) * 0.5f;
        D2D_DrawIcon(D2D_ICON_MUSIC_NOTE, cx + cw * 0.5f, midY - SF(46.0f), SF(38.0f), SP_TEXT_MUTED);
        if (activePl) {
            D2D_DrawText(L"Bu çalma listesi henüz boş", cx + SF(40.0f), midY - SF(14.0f), cw - SF(80.0f), SF(28.0f),
                         D2D_FONT_H2, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
            D2D_DrawText(L"\"Tüm Şarkılar\" içinden bir parçaya sağ tıkla veya ··· basıp \"Çalma Listesine Ekle\" seç.",
                         cx + SF(40.0f), midY + SF(16.0f), cw - SF(80.0f), SF(22.0f),
                         D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
        } else {
            D2D_DrawText(L"Kitaplığın henüz boş", cx + SF(40.0f), midY - SF(14.0f), cw - SF(80.0f), SF(28.0f),
                         D2D_FONT_H2, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
            D2D_DrawText(L"Müzik klasörü seçebilir veya hemen YouTube üzerinden yüksek hızda parça indirebilirsin",
                         cx + SF(40.0f), midY + SF(16.0f), cw - SF(80.0f), SF(20.0f),
                         D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

            float bw1 = SF(126.0f), bw2 = SF(126.0f), bh = SF(34.0f), gapB = SF(10.0f);
            float startX = cx + (cw - (bw1 + bw2 + gapB)) * 0.5f;
            float btnY = midY + SF(48.0f);
            rcLibEmptyFolder = (RECT){ (LONG)startX, (LONG)btnY, (LONG)(startX + bw1), (LONG)(btnY + bh) };
            rcLibEmptySearch = (RECT){ (LONG)(startX + bw1 + gapB), (LONG)btnY, (LONG)(startX + bw1 + gapB + bw2), (LONG)(btnY + bh) };
            D2D_FillRoundRect((float)rcLibEmptyFolder.left, btnY, bw1, bh, SF(17.0f),
                              g_hotZone == ZONE_LIB_EMPTY_FOLDER ? SP_GREEN_HOVER : SP_GREEN);
            D2D_DrawText(L"Klasör Seç", (float)rcLibEmptyFolder.left, btnY, bw1, bh,
                         D2D_FONT_MICRO, SP_ON_GREEN, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
            D2D_FillRoundRect((float)rcLibEmptySearch.left, btnY, bw2, bh, SF(17.0f),
                              g_hotZone == ZONE_LIB_EMPTY_SEARCH ? SP_BG_ACTIVE : SP_BG_CARD);
            D2D_DrawRoundRect((float)rcLibEmptySearch.left, btnY, bw2, bh, SF(17.0f), SP_BORDER_HAIR, 1.0f);
            D2D_DrawText(L"Ara ve İndir", (float)rcLibEmptySearch.left, btnY, bw2, bh,
                         D2D_FONT_MICRO, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
        }

        rcScrollbarTrack = rcScrollbarThumb = (RECT){0};
        return;
    }

    D2D_PushClip(cx, listTop, cw, listBot - listTop);
    int rowH = GetTrackRowH();
    int firstRow = (int)(g_scrollPosPx / (float)rowH);
    if (firstRow < 0) firstRow = 0;
    float viewH = listBot - listTop;
    int maxVisible = (int)(viewH / (float)rowH) + 3;
    BOOL playing = Player_IsPlaying();

    for (int i = firstRow; i < viewCount && i < firstRow + maxVisible; i++) {
        float ry = listTop + SF(4.0f) + (float)(i * rowH) - g_scrollPosPx;
        if (ry + (float)rowH < listTop || ry > listBot) continue;

        int globalIdx = GetViewGlobalIdx(i);
        const PlaylistItem *item = Playlist_Get(globalIdx);
        if (!item) continue;

        BOOL isPlayingRow = (globalIdx == g_currentTrack);
        BOOL isHoverRow   = (i == g_hoverTrack && !g_isDraggingList);
        BOOL isSelRow     = (globalIdx == g_selectedTrack) || (g_multiSelectMode && IsTrackMultiSelected(globalIdx));

        float rx = cx + SF(12.0f), rw = cw - SF(28.0f), rh = (float)rowH - SF(2.0f);
        if (isHoverRow) {
            D2D_FillRoundRect(rx, ry, rw, rh, SF(6.0f), SP_BG_HOVER);
        } else if (isSelRow) {
            D2D_FillRoundRect(rx, ry, rw, rh, SF(6.0f), SP_BG_ACTIVE);
        }

        if (g_isDraggingList && i == g_dragTargetIndex) {
            D2D_DrawLine(rx + SF(8.0f), ry, rx + rw - SF(8.0f), ry, SP_GREEN_HOVER, 2.0f);
        }

        // Sütun 1: Sıra Numarası / Hover Play / Canlı Gece Mavisi Ekolayzır / Çoklu Seçim
        float col1Cx = rx + SF(26.0f);
        float rowCy  = ry + rh * 0.5f;
        if (g_multiSelectMode) {
            BOOL checked = IsTrackMultiSelected(globalIdx);
            if (checked) {
                D2D_FillRoundRect(col1Cx - SF(8.0f), rowCy - SF(8.0f), SF(16.0f), SF(16.0f), SF(4.0f), SP_GREEN);
                D2D_DrawIcon(D2D_ICON_CHECK, col1Cx, rowCy, SF(11.0f), SP_ON_GREEN);
            } else {
                D2D_DrawRoundRect(col1Cx - SF(8.0f), rowCy - SF(8.0f), SF(16.0f), SF(16.0f), SF(4.0f), SP_TEXT_MUTED, 1.4f);
            }
        } else if (isHoverRow) {
            D2D_DrawIcon((isPlayingRow && playing) ? D2D_ICON_PAUSE : D2D_ICON_PLAY, col1Cx, rowCy, SF(13.0f), SP_TEXT_PRI);
        } else if (isPlayingRow) {
            DrawEqualizerBars(col1Cx, rowCy, playing);
        } else {
            wchar_t idxBuf[16];
            _snwprintf(idxBuf, 15, L"%d", i + 1);
            D2D_DrawText(idxBuf, rx + SF(6.0f), ry, SF(34.0f), rh,
                         D2D_FONT_TIME, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
        }

        // Sütun 2: Temiz Başlık & Sanatçı
        BOOL isOnlineRow = Playlist_IsOnlineKey(item->filePath);
        wchar_t artist[128] = {0}, song[256] = {0};
        Playlist_SplitArtistSong(item->title, artist, 128, song, 256);
        if (!song[0]) wcsncpy(song, item->title, 255);
        if (!artist[0]) wcscpy(artist, isOnlineRow ? L"Çevrimiçi Akış" : L"Yerel Parça");

        float textX = rx + SF(50.0f);
        float badgeW = isOnlineRow ? SF(46.0f) : 0.0f;
        float textRight = rx + rw - SF(42.0f) - (isOnlineRow ? badgeW + SF(68.0f) : 0.0f);
        D2D_DrawText(song, textX, ry + SF(6.0f), textRight - textX, SF(21.0f),
                     isPlayingRow ? D2D_FONT_BODY_BOLD : D2D_FONT_BODY,
                     isPlayingRow ? SP_GREEN_TEXT : SP_TEXT_PRI,
                     DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
        D2D_DrawText(artist, textX, ry + SF(25.0f), textRight - textX, SF(17.0f),
                     D2D_FONT_SUB, isHoverRow ? SP_TEXT_PRI : SP_TEXT_SEC,
                     DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

        if (isOnlineRow) {
            float bx = rx + rw - SF(42.0f) - badgeW;
            float by = rowCy - SF(10.0f);
            D2D_FillRoundRect(bx, by, badgeW, SF(20.0f), SF(10.0f), SP_GREEN_TINT);
            D2D_DrawText(L"AKIŞ", bx, by, badgeW, SF(20.0f),
                         D2D_FONT_MICRO, SP_GREEN_TEXT, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

            float dlBtnW = SF(56.0f);
            float dlBtnX = bx - dlBtnW - SF(6.0f);
            int dlSlot = i - firstRow;
            if (dlSlot >= 0 && dlSlot < 64) {
                g_drawnTrackRowDlViewIdx[dlSlot] = i;
                rcTrackRowDlBtns[dlSlot] = (RECT){ (LONG)dlBtnX, (LONG)by, (LONG)(dlBtnX + dlBtnW), (LONG)(by + SF(20.0f)) };
                BOOL dlHov = (g_hotZone == (ZONE_ROW_DL_BASE + dlSlot));
                D2D_FillRoundRect(dlBtnX, by, dlBtnW, SF(20.0f), SF(10.0f), dlHov ? SP_GREEN_SOFT_BN_HOV : SP_GREEN_SOFT_BTN);
                D2D_DrawText(L"⬇ İndir", dlBtnX, by, dlBtnW, SF(20.0f),
                             D2D_FONT_MICRO, SP_GREEN_TEXT, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
            }
        }

        // Sağ ··· menü ikonu
        if (isHoverRow || isSelRow) {
            D2D_DrawIcon(D2D_ICON_MORE, rx + rw - SF(20.0f), rowCy, SF(16.0f), SP_TEXT_SEC);
        }
    }
    D2D_PopClip();

    RenderContentScrollbar(cx, cw, listTop, listBot, (float)(viewCount * rowH + S(18)));
}

static void RenderSearchView(float cx, float cy, float cw, float ch, int bannerH) {
    float topY = cy + (float)bannerH;

    // İndirme Klasörü Şeridi
    float barH = SF(42.0f);
    D2D_DrawLine(cx + SF(18.0f), topY + barH, cx + cw - SF(18.0f), topY + barH, SP_BORDER_HAIR, 1.0f);

    wchar_t fLabel[MAX_PATH + 32];
    _snwprintf(fLabel, MAX_PATH + 31, L"İndirme Klasörü: %ls", Search_GetDownloadFolder()[0] ? Search_GetDownloadFolder() : g_cfg.lastFolder);
    fLabel[MAX_PATH + 31] = L'\0';

    int chW = S(82);
    rcSearchFolderBtn = (RECT){ (LONG)(cx + cw - SF(18.0f) - chW), (LONG)(topY + SF(7.0f)), (LONG)(cx + cw - SF(18.0f)), (LONG)(topY + SF(35.0f)) };
    D2D_FillRoundRect((float)rcSearchFolderBtn.left, (float)rcSearchFolderBtn.top, (float)chW, SF(28.0f), SF(14.0f),
                      g_hotZone == ZONE_SEARCH_CHOOSE_FOLDER ? SP_BG_ACTIVE : SP_BG_CARD);
    D2D_DrawRoundRect((float)rcSearchFolderBtn.left, (float)rcSearchFolderBtn.top, (float)chW, SF(28.0f), SF(14.0f), SP_BORDER_HAIR, 1.0f);
    D2D_DrawText(L"Değiştir", (float)rcSearchFolderBtn.left, (float)rcSearchFolderBtn.top, (float)chW, SF(28.0f),
                 D2D_FONT_MICRO, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    D2D_DrawIcon(D2D_ICON_FOLDER, cx + SF(26.0f), topY + barH * 0.5f, SF(14.0f), SP_TEXT_SEC);
    D2D_DrawText(fLabel, cx + SF(40.0f), topY, (float)rcSearchFolderBtn.left - (cx + SF(50.0f)), barH,
                 D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

    float scrollTop = topY + barH;
    float scrollBot = cy + ch - SF(8.0f);
    rcListArea = (RECT){ (LONG)cx, (LONG)scrollTop, (LONG)(cx + cw), (LONG)scrollBot };

    g_searchLocalShownCount = 0;
    g_searchYtShownCount = 0;
    g_drawnSearchHistCount = 0;
    rcSearchHistoryClear = (RECT){0};
    rcSearchRowPauseBtn = (RECT){0};
    rcSearchRowCancelBtn = (RECT){0};
    for (int i = 0; i < 16; i++) {
        rcSearchHistoryItems[i] = (RECT){0};
        rcSearchHistoryDels[i] = (RECT){0};
    }
    for (int i = 0; i < SEARCH_MAX_RESULTS; i++) {
        rcSearchYtRows[i] = (RECT){0};
        rcSearchYtPlayBtns[i] = (RECT){0};
        rcSearchYtDlBtns[i] = (RECT){0};
        rcSearchYtPlBtns[i] = (RECT){0};
    }

    D2D_PushClip(cx, scrollTop, cw, scrollBot - scrollTop);
    float y = scrollTop + SF(12.0f) - g_scrollPosPx;
    float padX = cx + SF(20.0f);
    float innerW = cw - SF(40.0f);
    BOOL hasQ = (g_searchQuery[0] != 0);

    // -------------------------------------------------------------------------
    // BÖLÜM 0: ARAMA GEÇMİŞİ (BOŞ DURUMDA SON 15 SORGUDAN TIKLA-ARA & TEKİL/TOPLU SİLME)
    // -------------------------------------------------------------------------
    if (!hasQ) {
        int hCnt = SearchHistory_GetCount();
        g_drawnSearchHistCount = (hCnt > 15) ? 15 : hCnt;
        if (g_drawnSearchHistCount > 0) {
            D2D_DrawText(L"SON ARAMALAR", padX, y, SF(180.0f), SF(24.0f),
                         D2D_FONT_TITLE, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
            float clrW = SF(120.0f), clrH = SF(24.0f);
            rcSearchHistoryClear = (RECT){ (LONG)(padX + innerW - clrW), (LONG)y, (LONG)(padX + innerW), (LONG)(y + clrH) };
            D2D_FillRoundRect((float)rcSearchHistoryClear.left, y, clrW, clrH, SF(12.0f),
                              g_hotZone == ZONE_SEARCH_HISTORY_CLEAR ? SP_BG_ACTIVE : SP_BG_CARD);
            D2D_DrawRoundRect((float)rcSearchHistoryClear.left, y, clrW, clrH, SF(12.0f), SP_BORDER_HAIR, 1.0f);
            D2D_DrawText(L"Geçmişi Temizle", (float)rcSearchHistoryClear.left, y, clrW, clrH,
                         D2D_FONT_MICRO, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
            y += SF(30.0f);

            float chipX = padX;
            float chipY = y;
            for (int hi = 0; hi < g_drawnSearchHistCount; hi++) {
                const wchar_t *hTxt = SearchHistory_GetItem(hi);
                if (!hTxt) continue;
                float txtW = D2D_MeasureTextWidth(hTxt, D2D_FONT_SUB, SF(220.0f), SF(28.0f));
                float itemW = txtW + SF(38.0f);
                if (chipX + itemW > padX + innerW && chipX > padX) {
                    chipX = padX;
                    chipY += SF(34.0f);
                }
                rcSearchHistoryItems[hi] = (RECT){ (LONG)chipX, (LONG)chipY, (LONG)(chipX + itemW - SF(22.0f)), (LONG)(chipY + SF(28.0f)) };
                rcSearchHistoryDels[hi]  = (RECT){ (LONG)(chipX + itemW - SF(22.0f)), (LONG)chipY, (LONG)(chipX + itemW), (LONG)(chipY + SF(28.0f)) };

                BOOL isHov = (g_hotZone == (ZONE_SEARCH_HIST_ITEM_BASE + hi));
                D2D_FillRoundRect(chipX, chipY, itemW, SF(28.0f), SF(14.0f), isHov ? SP_BG_ACTIVE : SP_BG_CARD);
                D2D_DrawRoundRect(chipX, chipY, itemW, SF(28.0f), SF(14.0f), SP_BORDER_HAIR, 1.0f);

                D2D_DrawText(hTxt, chipX + SF(10.0f), chipY, txtW, SF(28.0f),
                             D2D_FONT_SUB, isHov ? SP_TEXT_PRI : SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
                D2D_DrawText(L"×", chipX + itemW - SF(20.0f), chipY, SF(16.0f), SF(28.0f),
                             D2D_FONT_MICRO, SP_TEXT_MUTED, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
                chipX += itemW + SF(8.0f);
            }
            y = chipY + SF(38.0f);
        } else {
            rcSearchHistoryClear = (RECT){0};
        }
    }

    // -------------------------------------------------------------------------
    // BÖLÜM 1: YEREL KİTAPLIK SONUÇLARI (0 MS ANINDA)
    // -------------------------------------------------------------------------
    D2D_DrawText(hasQ ? L"KİTAPLIĞINDAKİ PARÇALAR" : L"SON YEREL PARÇALARIN", padX, y, SF(220.0f), SF(24.0f),
                 D2D_FONT_TITLE, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    float badgeX = padX + D2D_MeasureTextWidth(hasQ ? L"KİTAPLIĞINDAKİ PARÇALAR" : L"SON YEREL PARÇALARIN", D2D_FONT_TITLE, 240.0f, 24.0f) + SF(10.0f);
    D2D_FillRoundRect(badgeX, y + SF(3.0f), SF(52.0f), SF(18.0f), SF(9.0f), SP_GREEN_TINT);
    D2D_DrawText(L"YEREL", badgeX, y + SF(3.0f), SF(52.0f), SF(18.0f),
                 D2D_FONT_MICRO, SP_GREEN_TEXT, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    if (hasQ) {
        wchar_t cntBuf[32];
        _snwprintf(cntBuf, 31, L"%d eşleşme", g_filterCount);
        D2D_DrawText(cntBuf, padX + innerW - SF(110.0f), y, SF(110.0f), SF(24.0f),
                     D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    }
    y += SF(32.0f);

    int maxLocal = hasQ ? (g_filterCount > 8 ? 8 : g_filterCount) : (Playlist_Count() > 5 ? 5 : Playlist_Count());
    if (maxLocal == 0) {
        D2D_DrawText(hasQ ? L"Yerel kitaplıkta eşleşme bulunamadı." : L"Yerel kitaplığın şu an boş.",
                     padX + SF(6.0f), y, innerW, SF(32.0f),
                     D2D_FONT_SUB, SP_TEXT_MUTED, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
        y += SF(38.0f);
    } else {
        for (int i = 0; i < maxLocal && g_searchLocalShownCount < 64; i++) {
            int actual = hasQ ? g_filterIndices[i] : i;
            const PlaylistItem *it = Playlist_Get(actual);
            if (!it) continue;

            float rh = SF(44.0f);
            RECT rBox = { (LONG)padX, (LONG)y, (LONG)(padX + innerW), (LONG)(y + rh) };
            int slot = g_searchLocalShownCount++;
            rcSearchLocalRows[slot] = rBox;
            g_searchLocalActualIdx[slot] = actual;

            BOOL isPlaying = (actual == g_currentTrack);
            D2D_FillRoundRect(padX, y, innerW, rh - SF(2.0f), SF(6.0f), isPlaying ? SP_BG_ACTIVE : SP_BG_CARD);
            D2D_DrawIcon(isPlaying && Player_IsPlaying() ? D2D_ICON_PAUSE : D2D_ICON_PLAY,
                         padX + SF(20.0f), y + (rh - 2) * 0.5f, SF(12.0f), isPlaying ? SP_GREEN_TEXT : SP_TEXT_PRI);

            wchar_t artist[128] = {0}, song[256] = {0};
            Playlist_SplitArtistSong(it->title, artist, 128, song, 256);
            if (!song[0]) wcsncpy(song, it->title, 255);
            if (!artist[0]) wcscpy(artist, L"Yerel Parça");

            D2D_DrawText(song, padX + SF(40.0f), y + SF(4.0f), innerW - SF(140.0f), SF(19.0f),
                         D2D_FONT_BODY_BOLD, isPlaying ? SP_GREEN_TEXT : SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
            D2D_DrawText(artist, padX + SF(40.0f), y + SF(22.0f), innerW - SF(140.0f), SF(15.0f),
                         D2D_FONT_MICRO, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

            D2D_FillRoundRect(padX + innerW - SF(72.0f), y + SF(11.0f), SF(60.0f), SF(20.0f), SF(10.0f), SP_GREEN_TINT);
            D2D_DrawText(L"Çal", padX + innerW - SF(72.0f), y + SF(11.0f), SF(60.0f), SF(20.0f),
                         D2D_FONT_MICRO, SP_GREEN_TEXT, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

            y += SF(48.0f);
        }
    }

    y += SF(12.0f);

    // -------------------------------------------------------------------------
    // BÖLÜM 2: YOUTUBE ARAMA, ANINDA ÇALMA VE İNDİRME SONUÇLARI
    // -------------------------------------------------------------------------
    D2D_DrawText(L"YOUTUBE'DA DİNLE VE İNDİR", padX, y, SF(240.0f), SF(24.0f),
                 D2D_FONT_TITLE, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    float ytBadgeX = padX + D2D_MeasureTextWidth(L"YOUTUBE'DA DİNLE VE İNDİR", D2D_FONT_TITLE, 250.0f, 24.0f) + SF(10.0f);
    D2D_FillRoundRect(ytBadgeX, y + SF(3.0f), SF(68.0f), SF(18.0f), SF(9.0f), SP_YT_BADGE_BG);
    D2D_DrawText(L"YOUTUBE", ytBadgeX, y + SF(3.0f), SF(68.0f), SF(18.0f),
                 D2D_FONT_MICRO, SP_YT_BADGE_FG, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    BOOL isSearching = SearchEngine_IsSearching();
    int ytTotal = SearchEngine_GetCount();
    wchar_t ytStat[64] = {0};
    if (isSearching) wcscpy(ytStat, L"Hızlı aranıyor...");
    else if (hasQ) _snwprintf(ytStat, 63, L"%d sonuç", ytTotal);
    if (ytStat[0]) {
        D2D_DrawText(ytStat, padX + innerW - SF(140.0f), y, SF(140.0f), SF(24.0f),
                     D2D_FONT_SUB, isSearching ? SP_GREEN_TEXT : SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    }
    y += SF(34.0f);

    if (!hasQ) {
        D2D_FillRoundRect(padX, y, innerW, SF(86.0f), SF(8.0f), SP_BG_CARD);
        D2D_DrawText(L"YouTube araması için yukarıdaki arama kutusuna şarkı adı, sanatçı ya da link yaz.",
                     padX + SF(20.0f), y + SF(18.0f), innerW - SF(40.0f), SF(24.0f),
                     D2D_FONT_BODY, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
        D2D_DrawText(L"Enter tuşu anında YouTube araması yapar; yazarken ise 180 ms içinde otomatik başlar.",
                     padX + SF(20.0f), y + SF(44.0f), innerW - SF(40.0f), SF(20.0f),
                     D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
    } else if (ytTotal == 0) {
        D2D_FillRoundRect(padX, y, innerW, SF(74.0f), SF(8.0f), SP_BG_CARD);
        D2D_DrawText(isSearching ? L"YouTube sonuçları getiriliyor..." : L"YouTube'da sonuç bulunamadı. Enter'a basarak tekrar dene.",
                     padX + SF(20.0f), y, innerW - SF(40.0f), SF(74.0f),
                     D2D_FONT_BODY, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
    } else {
        int dlIdx = SearchEngine_GetActiveDownloadIndex();
        int dlPct = SearchEngine_GetDownloadPercent();
        BOOL dlIsPaused = SearchEngine_IsPaused();
        BOOL dlIsActive = SearchEngine_IsDownloading();
        g_searchYtShownCount = ytTotal;

        for (int i = 0; i < ytTotal && i < SEARCH_MAX_RESULTS; i++) {
            SearchEngineItem it;
            if (!SearchEngine_CopyItem(i, &it)) continue;

            float rh = SF(56.0f);
            rcSearchYtRows[i] = (RECT){ (LONG)padX, (LONG)y, (LONG)(padX + innerW), (LONG)(y + rh) };
            BOOL rowHot = (i == g_hoverYtIndex);
            D2D_FillRoundRect(padX, y, innerW, rh, SF(8.0f), rowHot ? SP_BG_HOVER : SP_BG_CARD);

            // Kapak resmi (44x44)
            float imgSize = floorf(SF(44.0f) + 0.5f);
            float imgX = floorf(padX + SF(8.0f) + 0.5f);
            float imgY = floorf(y + SF(6.0f) + 0.5f);
            if (g_searchThumbs[i]) {
                D2D_DrawBitmapSquareCrop(g_searchThumbs[i], imgX, imgY, imgSize, imgSize, SF(6.0f), 1.0f);
            } else {
                D2D_FillRoundRect(imgX, imgY, imgSize, imgSize, SF(6.0f), SP_BG_ACTIVE);
                D2D_DrawIcon(D2D_ICON_MUSIC_NOTE, imgX + imgSize * 0.5f, imgY + imgSize * 0.5f, SF(16.0f), SP_TEXT_MUTED);
            }

            // Sağ düğmeler: [ + Liste ] + [ ▶ Çal ] + [ İndir ] (indirmeden listeye ekleme + anında akış + indirme)
            float btnH = SF(30.0f);
            float btnY = y + (rh - btnH) * 0.5f;
            float dlBtnW = SF(84.0f);
            float dlBtnX = padX + innerW - dlBtnW - SF(10.0f);
            float playBtnW = SF(72.0f);
            float playBtnX = dlBtnX - playBtnW - SF(6.0f);
            float plBtnW = SF(66.0f);
            float plBtnX = playBtnX - plBtnW - SF(6.0f);
            rcSearchYtPlBtns[i]   = (RECT){ (LONG)plBtnX,   (LONG)btnY, (LONG)(plBtnX + plBtnW),     (LONG)(btnY + btnH) };
            rcSearchYtPlayBtns[i] = (RECT){ (LONG)playBtnX, (LONG)btnY, (LONG)(playBtnX + playBtnW), (LONG)(btnY + btnH) };
            rcSearchYtDlBtns[i]   = (RECT){ (LONG)dlBtnX,   (LONG)btnY, (LONG)(dlBtnX + dlBtnW),     (LONG)(btnY + btnH) };

            int localMatch = FindLocalTrackForSearchYtIndex(i);
            BOOL isStreamMatch = (g_onlineStream.active && it.id[0] && _wcsicmp(g_onlineStream.videoId, it.id) == 0);
            BOOL isLocalPlaying = (localMatch >= 0 && g_currentTrack == localMatch && Player_IsPlaying());
            BOOL isThisPlaying = (isStreamMatch && !g_onlineStream.loading && Player_IsPlaying()) || isLocalPlaying;
            BOOL isThisLoading = (isStreamMatch && g_onlineStream.loading);
            BOOL playBtnHot = (rowHot && g_hoverYtBtnKind == 1);
            BOOL dlBtnHot   = (rowHot && g_hoverYtBtnKind == 2);
            BOOL plBtnHot   = (rowHot && g_hoverYtBtnKind == 3);

            // 0) İndirmeden Çalma Listesine Ekle düğmesi
            D2D_FillRoundRect(plBtnX, btnY, plBtnW, btnH, SF(15.0f), plBtnHot ? SP_GREEN_TINT_HI : SP_BG_ACTIVE);
            D2D_DrawRoundRect(plBtnX, btnY, plBtnW, btnH, SF(15.0f), plBtnHot ? SP_GREEN_HOVER : SP_BORDER_HAIR, 1.0f);
            D2D_DrawText(L"+ Liste", plBtnX, btnY, plBtnW, btnH,
                         D2D_FONT_MICRO, plBtnHot ? SP_GREEN_TEXT : SP_TEXT_PRI,
                         DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

            // 1) İndirmeden Doğrudan Çal düğmesi
            if (isThisLoading) {
                D2D_FillRoundRect(playBtnX, btnY, playBtnW, btnH, SF(15.0f), SP_GREEN_TINT_HI);
                D2D_DrawText(L"...", playBtnX, btnY, playBtnW, btnH,
                             D2D_FONT_MICRO, SP_GREEN_TEXT, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
            } else if (isThisPlaying) {
                D2D_FillRoundRect(playBtnX, btnY, playBtnW, btnH, SF(15.0f), SP_GREEN_TINT_HI);
                D2D_DrawRoundRect(playBtnX, btnY, playBtnW, btnH, SF(15.0f), SP_GREEN_HOVER, 1.0f);
                D2D_DrawIcon(D2D_ICON_PAUSE, playBtnX + SF(15.0f), btnY + btnH * 0.5f, SF(11.0f), SP_GREEN_TEXT);
                D2D_DrawText(L"Dur", playBtnX + SF(20.0f), btnY, playBtnW - SF(24.0f), btnH,
                             D2D_FONT_MICRO, SP_GREEN_TEXT, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
            } else {
                D2D_FillRoundRect(playBtnX, btnY, playBtnW, btnH, SF(15.0f),
                                  playBtnHot ? SP_GREEN_TINT_HI : (isStreamMatch ? SP_GREEN_TINT : SP_BG_ACTIVE));
                D2D_DrawRoundRect(playBtnX, btnY, playBtnW, btnH, SF(15.0f),
                                  (playBtnHot || isStreamMatch) ? SP_GREEN_HOVER : SP_BORDER_HAIR, 1.0f);
                D2D_DrawIcon(D2D_ICON_PLAY, playBtnX + SF(16.0f), btnY + btnH * 0.5f, SF(11.0f),
                             (playBtnHot || isStreamMatch) ? SP_GREEN_TEXT : SP_TEXT_PRI);
                D2D_DrawText(isStreamMatch ? L"Devam" : L"Çal", playBtnX + SF(22.0f), btnY, playBtnW - SF(26.0f), btnH,
                             D2D_FONT_MICRO, (playBtnHot || isStreamMatch) ? SP_GREEN_TEXT : SP_TEXT_PRI,
                             DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
            }

            // 2) İndir düğmesi / Yüzde + Duraklat/Devam Et & İptal
            if ((dlIsActive || dlIsPaused) && dlIdx == i) {
                float cancelW = SF(26.0f);
                float gapPx = SF(4.0f);
                float prW = dlBtnW - cancelW - gapPx;
                float prX = dlBtnX;
                float cxBtnX = dlBtnX + prW + gapPx;
                rcSearchRowPauseBtn  = (RECT){ (LONG)prX, (LONG)btnY, (LONG)(prX + prW), (LONG)(btnY + btnH) };
                rcSearchRowCancelBtn = (RECT){ (LONG)cxBtnX, (LONG)btnY, (LONG)(cxBtnX + cancelW), (LONG)(btnY + btnH) };

                D2D_FillRoundRect(prX, btnY, prW, btnH, SF(15.0f),
                                  g_hotZone == ZONE_SEARCH_ROW_PAUSE ? SP_BG_ACTIVE : SP_GREEN_TINT_HI);
                wchar_t pb[24];
                _snwprintf(pb, 23, dlIsPaused ? L"▶ %d%%" : L"⏸ %d%%", dlPct >= 0 ? dlPct : 0);
                pb[23] = L'\0';
                D2D_DrawText(pb, prX, btnY, prW, btnH,
                             D2D_FONT_MICRO, SP_GREEN_TEXT, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

                D2D_FillRoundRect(cxBtnX, btnY, cancelW, btnH, SF(13.0f),
                                  g_hotZone == ZONE_SEARCH_ROW_CANCEL ? SP_DANGER_HOV : SP_DANGER_BG);
                D2D_DrawText(L"✕", cxBtnX, btnY, cancelW, btnH,
                             D2D_FONT_MICRO, SP_DANGER, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
            } else if (SearchEngine_IsIndexQueued(i)) {
                D2D_FillRoundRect(dlBtnX, btnY, dlBtnW, btnH, SF(15.0f), SP_BG_ACTIVE);
                D2D_DrawRoundRect(dlBtnX, btnY, dlBtnW, btnH, SF(15.0f), SP_BORDER_HAIR, 1.0f);
                D2D_DrawText(L"Sırada", dlBtnX, btnY, dlBtnW, btnH,
                             D2D_FONT_MICRO, SP_GREEN_TEXT, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
            } else if (it.downloaded || localMatch >= 0) {
                D2D_FillRoundRect(dlBtnX, btnY, dlBtnW, btnH, SF(15.0f), SP_GREEN_TINT);
                D2D_DrawText(L"İndirildi ✓", dlBtnX, btnY, dlBtnW, btnH,
                             D2D_FONT_MICRO, SP_GREEN_TEXT, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
            } else {
                D2D_FillRoundRect(dlBtnX, btnY, dlBtnW, btnH, SF(15.0f), dlBtnHot ? SP_GREEN_HOVER : SP_GREEN);
                D2D_DrawText(L"İndir", dlBtnX, btnY, dlBtnW, btnH,
                             D2D_FONT_MICRO, SP_ON_GREEN, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
            }

            // Başlık + Kanal • Süre • YOUTUBE
            float tx = imgX + imgSize + SF(12.0f);
            float tw = plBtnX - tx - SF(10.0f);
            const wchar_t *dispTitle = it.cleanTitle[0] ? it.cleanTitle : it.rawTitle;
            D2D_DrawText(dispTitle, tx, y + SF(8.0f), tw, SF(20.0f),
                         D2D_FONT_BODY_BOLD, (isThisPlaying || isThisLoading) ? SP_GREEN_TEXT : SP_TEXT_PRI,
                         DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

            wchar_t durStr[16] = {0}, meta[256] = {0};
            if (it.duration > 0) {
                FormatTime(it.duration, durStr);
                _snwprintf(meta, 255, L"%ls  •  %ls  •  YouTube", it.uploader[0] ? it.uploader : L"YouTube", durStr);
            } else {
                _snwprintf(meta, 255, L"%ls  •  YouTube", it.uploader[0] ? it.uploader : L"YouTube");
            }
            meta[255] = L'\0';
            D2D_DrawText(meta, tx, y + SF(29.0f), tw, SF(16.0f),
                         D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

            y += SF(62.0f);
        }
    }

    D2D_PopClip();
    RenderContentScrollbar(cx, cw, scrollTop, scrollBot, (y + g_scrollPosPx) - scrollTop + SF(16.0f));
}

static void RenderFriendsView(float cx, float cy, float cw, float ch, int bannerH) {
    float topY = cy + (float)bannerH;
    FriendsLayout fl;
    ComputeFriendsLayout((int)cw, (int)topY, (int)roundf(g_scrollPosPx), &fl);
    float pad = (float)fl.pad;

    D2D_DrawText(L"Arkadaşlar ve Canlı Jam", cx + pad, topY + SF(10.0f), SF(224.0f), SF(28.0f),
                 D2D_FONT_H2, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    // Canlı Ağ Bağlantı Göstergesi + Yenile Butonu
    int refW = S(84);
    rcFriendsRefresh = (RECT){ (LONG)(cx + cw - pad - (float)refW), (LONG)(topY + SF(10.0f)), (LONG)(cx + cw - pad), (LONG)(topY + SF(38.0f)) };
    D2D_FillRoundRect((float)rcFriendsRefresh.left, (float)rcFriendsRefresh.top, (float)refW, SF(28.0f), SF(14.0f),
                      g_hotZone == ZONE_FRIENDS_REFRESH ? SP_BG_ACTIVE : SP_BG_CARD);
    D2D_DrawRoundRect((float)rcFriendsRefresh.left, (float)rcFriendsRefresh.top, (float)refW, SF(28.0f), SF(14.0f), SP_BORDER_HAIR, 1.0f);
    D2D_DrawText(L"Yenile", (float)rcFriendsRefresh.left, (float)rcFriendsRefresh.top, (float)refW, SF(28.0f),
                 D2D_FONT_MICRO, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    BOOL netOn = Network_IsConnected();
    float badgeW = SF(96.0f), badgeH = SF(22.0f);
    float badgeX = (float)rcFriendsRefresh.left - SF(10.0f) - badgeW;
    if (badgeX > cx + pad + SF(210.0f)) {
        float badgeY = topY + SF(13.0f);
        D2D_FillRoundRect(badgeX, badgeY, badgeW, badgeH, badgeH * 0.5f,
                          netOn ? SP_GREEN_TINT : (g_cfg.lightTheme ? D2D_RGB(252, 239, 218) : D2D_RGB(48, 38, 22)));
        D2D_DrawText(netOn ? L"● Bağlı" : L"● Bağlanıyor", badgeX, badgeY, badgeW, badgeH,
                     D2D_FONT_MICRO, netOn ? SP_GREEN_TEXT : SP_AMBER,
                     DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    }

    float scrollAreaTop = (float)fl.scrollTop;
    float scrollAreaBot = cy + ch - SF(6.0f);
    rcListArea = (RECT){ (LONG)cx, (LONG)scrollAreaTop, (LONG)(cx + cw), (LONG)scrollAreaBot };

    D2D_PushClip(cx, scrollAreaTop, cw, scrollAreaBot - scrollAreaTop);
    float pX = cx + pad, pY = (float)fl.pY;
    float innerW = (float)fl.innerW, colGap = (float)fl.colGap, colW = (float)fl.colW, cardH = (float)fl.cardH;

    // 1. Sol Kart: Profilin
    D2D_FillRoundRect(pX, pY, colW, cardH, SF(10.0f), SP_BG_CARD);
    D2D_DrawRoundRect(pX, pY, colW, cardH, SF(10.0f), SP_BORDER_HAIR, 1.0f);
    D2D_DrawText(L"SENİN PROFİLİN", pX + SF(14.0f), pY + SF(10.0f), colW - SF(28.0f), SF(16.0f),
                 D2D_FONT_MICRO, SP_TEXT_MUTED, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    wchar_t myName[64] = {0}, myTag[32] = {0};
    Friends_GetMyName(myName, 64);
    Friends_GetMyTag(myTag, 32);

    int editW = S(82);
    rcEditName = (RECT){ (LONG)(pX + colW - SF(14.0f) - editW), (LONG)(pY + SF(31.0f)), (LONG)(pX + colW - SF(14.0f)), (LONG)(pY + SF(57.0f)) };
    D2D_FillRoundRect((float)rcEditName.left, (float)rcEditName.top, (float)editW, SF(26.0f), SF(13.0f),
                      g_isEditingMyName ? SP_GREEN : (g_hotZone == ZONE_EDIT_NAME ? SP_BG_ACTIVE : SP_BG_HOVER));
    D2D_DrawText(g_isEditingMyName ? L"Kaydet" : L"Ad Değiştir", (float)rcEditName.left, (float)rcEditName.top, (float)editW, SF(26.0f),
                 D2D_FONT_MICRO, g_isEditingMyName ? SP_ON_GREEN : SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    if (g_isEditingMyName) {
        float boxEditW = colW - (float)editW - SF(32.0f);
        D2D_FillRoundRect(pX + SF(12.0f), pY + SF(31.0f), boxEditW, SF(26.0f), SF(6.0f), SP_BG_CARD_INPUT);
        D2D_DrawRoundRect(pX + SF(12.0f), pY + SF(31.0f), boxEditW, SF(26.0f), SF(6.0f), SP_BORDER_FOCUS, 1.0f);
    } else {
        D2D_DrawText(myName, pX + SF(14.0f), pY + SF(31.0f), colW - (float)editW - SF(34.0f), SF(26.0f),
                     D2D_FONT_TITLE, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
    }

    rcCopyTag = (RECT){ (LONG)(pX + SF(14.0f)), (LONG)(pY + SF(68.0f)), (LONG)(pX + colW - SF(14.0f)), (LONG)(pY + SF(104.0f)) };
    BOOL tagCopied = (g_copiedTagTick != 0 && (GetTickCount() - g_copiedTagTick) < 2000);
    D2D_FillRoundRect((float)rcCopyTag.left, (float)rcCopyTag.top, colW - SF(28.0f), SF(36.0f), SF(8.0f),
                      tagCopied ? SP_GREEN_SOFT_BTN : (g_hotZone == ZONE_COPY_TAG ? SP_BG_ACTIVE : SP_BG_HOVER));
    float copyBadgeW = SF(90.0f);
    D2D_DrawText(myTag, (float)rcCopyTag.left + SF(12.0f), (float)rcCopyTag.top, colW - SF(42.0f) - copyBadgeW, SF(36.0f),
                 D2D_FONT_BODY_BOLD, tagCopied ? SP_GREEN_TEXT : SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
    D2D_DrawText(tagCopied ? L"Kopyalandı ✓" : L"Kopyala", (float)rcCopyTag.right - copyBadgeW - SF(10.0f), (float)rcCopyTag.top, copyBadgeW, SF(36.0f),
                 D2D_FONT_MICRO, tagCopied ? SP_GREEN_TEXT : SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    D2D_DrawText(L"Sabit kullanıcı etiketin • Değişmez kimlik", pX + SF(14.0f), pY + SF(114.0f), colW - SF(28.0f), SF(20.0f),
                 D2D_FONT_MICRO, SP_TEXT_MUTED, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

    // 2. Sağ Kart: Canlı Jam Odası
    float jX = pX + colW + colGap;
    BOOL jamActive = (Jam_GetState() != JAM_STATE_NONE);
    D2D_FillRoundRect(jX, pY, colW, cardH, SF(10.0f), jamActive ? SP_GREEN_SOFT_CARD : SP_BG_CARD);
    D2D_DrawRoundRect(jX, pY, colW, cardH, SF(10.0f), jamActive ? D2D_RGBA(38, 82, 215, 0.50f) : SP_BORDER_HAIR, 1.0f);
    D2D_DrawText(L"CANLI JAM ODASI", jX + SF(14.0f), pY + SF(10.0f), colW - SF(28.0f), SF(16.0f),
                 D2D_FONT_MICRO, jamActive ? SP_GREEN_TEXT : SP_TEXT_MUTED, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    rcJamStartRoomBtn = rcJamCopyCodeBtn = rcJamCodeJoinBtn = rcJamCodeBox = rcJamCardLeaveBtn = (RECT){0};
    if (!jamActive) {
        rcJamStartRoomBtn = (RECT){ (LONG)(jX + SF(14.0f)), (LONG)(pY + SF(30.0f)), (LONG)(jX + colW - SF(14.0f)), (LONG)(pY + SF(66.0f)) };
        D2D_FillRoundRect((float)rcJamStartRoomBtn.left, (float)rcJamStartRoomBtn.top, colW - SF(28.0f), SF(36.0f), SF(18.0f),
                          g_hotZone == ZONE_JAM_START_ROOM ? SP_GREEN_HOVER : SP_GREEN);
        D2D_DrawText(L"Yeni Jam Odası Kur", (float)rcJamStartRoomBtn.left, (float)rcJamStartRoomBtn.top, colW - SF(28.0f), SF(36.0f),
                     D2D_FONT_BODY_BOLD, SP_ON_GREEN, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

        float joinW = SF(64.0f), boxY = pY + SF(76.0f), boxW = colW - SF(28.0f) - joinW - SF(8.0f);
        rcJamCodeBox = (RECT){ (LONG)(jX + SF(14.0f)), (LONG)boxY, (LONG)(jX + SF(14.0f) + boxW), (LONG)(boxY + SF(36.0f)) };
        BOOL joinFocused = (g_hRoomJoinEdit && GetFocus() == g_hRoomJoinEdit);
        D2D_FillRoundRect((float)rcJamCodeBox.left, boxY, boxW, SF(36.0f), SF(8.0f), SP_BG_CARD_INPUT);
        D2D_DrawRoundRect((float)rcJamCodeBox.left, boxY, boxW, SF(36.0f), SF(8.0f),
                          joinFocused ? SP_BORDER_FOCUS : SP_BORDER_HAIR, 1.0f);

        rcJamCodeJoinBtn = (RECT){ (LONG)(jX + colW - SF(14.0f) - joinW), (LONG)boxY, (LONG)(jX + colW - SF(14.0f)), (LONG)(boxY + SF(36.0f)) };
        D2D_FillRoundRect((float)rcJamCodeJoinBtn.left, boxY, joinW, SF(36.0f), SF(8.0f),
                          g_hotZone == ZONE_JAM_CODE_JOIN ? SP_BG_ACTIVE : SP_BG_HOVER);
        D2D_DrawText(L"Katıl", (float)rcJamCodeJoinBtn.left, boxY, joinW, SF(36.0f),
                     D2D_FONT_SUB, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

        if (g_roomJoinMsg[0]) {
            D2D_DrawText(g_roomJoinMsg, jX + SF(14.0f), pY + SF(116.0f), colW - SF(28.0f), SF(22.0f),
                         D2D_FONT_MICRO, SP_DANGER, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
        } else {
            D2D_DrawText(L"Oda kodu ile arkadaşının odasına katıl", jX + SF(14.0f), pY + SF(116.0f), colW - SF(28.0f), SF(22.0f),
                         D2D_FONT_MICRO, SP_TEXT_MUTED, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
        }
    } else {
        wchar_t codeW[40] = {0}, jHead[128] = {0}, jSub[128] = {0};
        Jam_GetRoomDisplayCode(codeW, 40);
        Jam_FormatBannerHeadline(jHead, 128);
        Jam_GetSyncStatus(jSub, 128);

        D2D_DrawText(jHead, jX + SF(14.0f), pY + SF(29.0f), colW - SF(28.0f), SF(22.0f),
                     D2D_FONT_BODY_BOLD, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
        D2D_DrawTextWrap(jSub, jX + SF(14.0f), pY + SF(52.0f), colW - SF(28.0f), SF(38.0f),
                         D2D_FONT_SUB, SP_GREEN_TEXT, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_NEAR);

        float lvW = SF(74.0f), btnRowY = pY + SF(98.0f), btnRowH = SF(36.0f);
        rcJamCardLeaveBtn = (RECT){ (LONG)(jX + colW - SF(14.0f) - lvW), (LONG)btnRowY, (LONG)(jX + colW - SF(14.0f)), (LONG)(btnRowY + btnRowH) };
        D2D_FillRoundRect((float)rcJamCardLeaveBtn.left, btnRowY, lvW, btnRowH, SF(8.0f),
                          g_hotZone == ZONE_JAM_CARD_LEAVE ? SP_DANGER_HOV : SP_DANGER_BG);
        D2D_DrawText(Jam_GetState() == JAM_STATE_INVITING ? L"İptal" : L"Ayrıl",
                     (float)rcJamCardLeaveBtn.left, btnRowY, lvW, btnRowH,
                     D2D_FONT_SUB, SP_DANGER, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

        float copyW = (float)rcJamCardLeaveBtn.left - (jX + SF(14.0f)) - SF(8.0f);
        rcJamCopyCodeBtn = (RECT){ (LONG)(jX + SF(14.0f)), (LONG)btnRowY, (LONG)(jX + SF(14.0f) + copyW), (LONG)(btnRowY + btnRowH) };
        D2D_FillRoundRect((float)rcJamCopyCodeBtn.left, btnRowY, copyW, btnRowH, SF(8.0f),
                          g_hotZone == ZONE_JAM_COPY_CODE ? SP_GREEN_SOFT_BN_HOV : SP_GREEN_SOFT_BTN);
        BOOL cpd = (g_copiedRoomTick != 0 && (GetTickCount() - g_copiedRoomTick) < 2000);
        wchar_t cLbl[64];
        _snwprintf(cLbl, 63, L"Oda: %ls  •  %ls", codeW, cpd ? L"Kopyalandı ✓" : L"Kopyala");
        cLbl[63] = L'\0';
        D2D_DrawText(cLbl, (float)rcJamCopyCodeBtn.left + SF(10.0f), btnRowY, copyW - SF(20.0f), btnRowH,
                     D2D_FONT_SUB, SP_GREEN_TEXT, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
    }

    // 3. Sekme Hapları (Arkadaşlar | İstekler | Arkadaş Ekle)
    int fc = Friends_GetFriendCount();
    int pendN = Friends_GetPendingCount();
    wchar_t tab0Lbl[48], tab1Lbl[48];
    if (fc > 0) _snwprintf(tab0Lbl, 47, L"Arkadaşlar (%d)", fc);
    else wcscpy(tab0Lbl, L"Arkadaşlar");
    tab0Lbl[47] = L'\0';
    if (pendN > 0) _snwprintf(tab1Lbl, 47, L"İstekler (%d)", pendN);
    else wcscpy(tab1Lbl, L"İstekler");
    tab1Lbl[47] = L'\0';

    const wchar_t *tabLabels[3] = { tab0Lbl, tab1Lbl, L"Arkadaş Ekle" };
    RECT *tabRcs[3] = { &rcFriendsTab0, &rcFriendsTab1, &rcFriendsTab2 };
    UiZone tabZones[3] = { ZONE_FTAB0, ZONE_FTAB1, ZONE_FTAB2 };
    float tx = pX;
    float yTabs = (float)fl.tabsY;
    for (int t = 0; t < 3; t++) {
        float tw = SF(118.0f), th = SF(32.0f);
        *tabRcs[t] = (RECT){ (LONG)tx, (LONG)yTabs, (LONG)(tx + tw), (LONG)(yTabs + th) };
        BOOL active = ((int)g_friendsTab == t);
        D2D_FillRoundRect(tx, yTabs, tw, th, SF(16.0f), active ? SP_BTN_SEL_BG : ((g_hotZone == tabZones[t]) ? SP_BG_ACTIVE : SP_BG_CARD));
        if (!active && g_cfg.lightTheme) D2D_DrawRoundRect(tx, yTabs, tw, th, SF(16.0f), SP_BORDER_HAIR, 1.0f);
        D2D_DrawText(tabLabels[t], tx, yTabs, tw, th,
                     D2D_FONT_SUB, active ? SP_BTN_SEL_FG : SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
        tx += tw + SF(8.0f);
    }

    for (int i = 0; i < MAX_FRIENDS; i++) {
        rcFriendActionBtns[i] = rcFriendRemoveBtns[i] = rcFriendGearBtns[i] = (RECT){0};
    }
    for (int i = 0; i < MAX_REQUESTS; i++) rcReqAcceptBtns[i] = rcReqRejectBtns[i] = (RECT){0};
    rcFriendSendBtn = rcFriendAddBox = (RECT){0};

    float y = (float)fl.tabBodyY;
    if (g_friendsTab == FRIENDS_TAB_LIST) {
        if (fc == 0) {
            D2D_FillRoundRect(pX, y, innerW, SF(76.0f), SF(8.0f), SP_BG_CARD);
            D2D_DrawRoundRect(pX, y, innerW, SF(76.0f), SF(8.0f), SP_BORDER_HAIR, 1.0f);
            D2D_DrawTextWrap(L"Henüz arkadaşın yok. 'Arkadaş Ekle' sekmesinden arkadaşının etiketini ekleyebilirsin.",
                             pX + SF(18.0f), y + SF(14.0f), innerW - SF(36.0f), SF(48.0f),
                             D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        } else {
            for (int i = 0; i < fc; i++) {
                const FriendItem *f = Friends_GetFriend(i);
                if (!f) continue;
                float rh = SF(60.0f);
                D2D_FillRoundRect(pX, y, innerW, rh, SF(8.0f), SP_BG_CARD);
                D2D_DrawRoundRect(pX, y, innerW, rh, SF(8.0f), SP_BORDER_HAIR, 1.0f);

                D2D_FillCircle(pX + SF(22.0f), y + rh * 0.5f, SF(5.0f), f->isOnline ? SP_GREEN_HOVER : SP_TEXT_MUTED);
                wchar_t fTitle[128];
                _snwprintf(fTitle, 127, L"%ls  (%ls)", f->name[0] ? f->name : f->tag, f->tag);
                fTitle[127] = L'\0';
                D2D_DrawText(fTitle, pX + SF(38.0f), y + SF(9.0f), innerW - SF(268.0f), SF(20.0f),
                             D2D_FONT_BODY_BOLD, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

                const wchar_t *subTxt = f->currentTrack[0] ? f->currentTrack : (f->isOnline ? L"Çevrimiçi" : L"Çevrimdışı");
                D2D_DrawText(subTxt, pX + SF(38.0f), y + SF(31.0f), innerW - SF(268.0f), SF(18.0f),
                             D2D_FONT_SUB, (f->isOnline && f->isPlaying) ? SP_GREEN_TEXT : SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

                float rmW = SF(68.0f), actW = SF(90.0f), gearW = SF(30.0f), bh = SF(30.0f);
                rcFriendRemoveBtns[i] = (RECT){ (LONG)(pX + innerW - SF(10.0f) - rmW), (LONG)(y + (rh - bh) * 0.5f), (LONG)(pX + innerW - SF(10.0f)), (LONG)(y + (rh + bh) * 0.5f) };
                BOOL rmHot = (g_hotFriendSub == 2 && g_hotFriendIdx == i);
                D2D_FillRoundRect((float)rcFriendRemoveBtns[i].left, (float)rcFriendRemoveBtns[i].top, rmW, bh, SF(15.0f), rmHot ? SP_DANGER_BG : SP_BG_HOVER);
                D2D_DrawText(L"Kaldır", (float)rcFriendRemoveBtns[i].left, (float)rcFriendRemoveBtns[i].top, rmW, bh,
                             D2D_FONT_MICRO, rmHot ? SP_DANGER : SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

                BOOL inJam = Jam_IsFriendInJam(f->tag);
                BOOL actHot = (g_hotFriendSub == 1 && g_hotFriendIdx == i);
                rcFriendActionBtns[i] = (RECT){ (LONG)(rcFriendRemoveBtns[i].left - SF(8.0f) - actW), rcFriendRemoveBtns[i].top, rcFriendRemoveBtns[i].left - S(8), rcFriendRemoveBtns[i].bottom };
                D2D_FillRoundRect((float)rcFriendActionBtns[i].left, (float)rcFriendActionBtns[i].top, actW, bh, SF(15.0f),
                                  inJam ? (actHot ? SP_GREEN_SOFT_BN_HOV : SP_GREEN_TINT) : (actHot ? SP_GREEN_HOVER : SP_GREEN));
                D2D_DrawText(inJam ? L"Jam'de" : L"Jam Davet", (float)rcFriendActionBtns[i].left, (float)rcFriendActionBtns[i].top, actW, bh,
                             D2D_FONT_MICRO, inJam ? SP_GREEN_TEXT : SP_ON_GREEN, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

                BOOL gearHot = (g_hotZone == (ZONE_FRIEND_GEAR_BASE + i));
                rcFriendGearBtns[i] = (RECT){ (LONG)(rcFriendActionBtns[i].left - SF(6.0f) - gearW), rcFriendRemoveBtns[i].top, rcFriendActionBtns[i].left - S(6), rcFriendRemoveBtns[i].bottom };
                D2D_FillRoundRect((float)rcFriendGearBtns[i].left, (float)rcFriendGearBtns[i].top, gearW, bh, SF(15.0f),
                                  gearHot ? SP_BG_ACTIVE : SP_BG_HOVER);
                D2D_DrawRoundRect((float)rcFriendGearBtns[i].left, (float)rcFriendGearBtns[i].top, gearW, bh, SF(15.0f),
                                  gearHot ? SP_BORDER_FOCUS : SP_BORDER_HAIR, 1.0f);
                D2D_DrawText(L"⚙", (float)rcFriendGearBtns[i].left, (float)rcFriendGearBtns[i].top, gearW, bh,
                             D2D_FONT_BODY, gearHot ? SP_GREEN_TEXT : SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

                y += rh + SF(6.0f);
            }
        }
    } else if (g_friendsTab == FRIENDS_TAB_REQUESTS) {
        if (pendN == 0) {
            D2D_FillRoundRect(pX, y, innerW, SF(76.0f), SF(8.0f), SP_BG_CARD);
            D2D_DrawRoundRect(pX, y, innerW, SF(76.0f), SF(8.0f), SP_BORDER_HAIR, 1.0f);
            D2D_DrawTextWrap(L"Bekleyen arkadaşlık isteği bulunmuyor.", pX + SF(18.0f), y + SF(14.0f), innerW - SF(36.0f), SF(48.0f),
                             D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        } else {
            for (int i = 0; i < pendN; i++) {
                const FriendRequest *rq = Friends_GetPending(i);
                if (!rq) continue;
                float rh = SF(58.0f);
                D2D_FillRoundRect(pX, y, innerW, rh, SF(8.0f), SP_BG_CARD);
                D2D_DrawRoundRect(pX, y, innerW, rh, SF(8.0f), SP_BORDER_HAIR, 1.0f);
                D2D_DrawText(rq->name[0] ? rq->name : rq->tag, pX + SF(16.0f), y + SF(8.0f), innerW - SF(200.0f), SF(20.0f),
                             D2D_FONT_BODY_BOLD, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
                D2D_DrawText(rq->tag, pX + SF(16.0f), y + SF(29.0f), innerW - SF(200.0f), SF(18.0f),
                             D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

                float rw = SF(74.0f), aw = SF(82.0f), bh = SF(30.0f);
                rcReqRejectBtns[i] = (RECT){ (LONG)(pX + innerW - SF(10.0f) - rw), (LONG)(y + (rh - bh) * 0.5f), (LONG)(pX + innerW - SF(10.0f)), (LONG)(y + (rh + bh) * 0.5f) };
                rcReqAcceptBtns[i] = (RECT){ (LONG)(rcReqRejectBtns[i].left - SF(8.0f) - aw), rcReqRejectBtns[i].top, rcReqRejectBtns[i].left - S(8), rcReqRejectBtns[i].bottom };
                BOOL rejHot = (g_hotFriendSub == 4 && g_hotFriendIdx == i);
                BOOL accHot = (g_hotFriendSub == 3 && g_hotFriendIdx == i);
                D2D_FillRoundRect((float)rcReqRejectBtns[i].left, (float)rcReqRejectBtns[i].top, rw, bh, SF(15.0f), rejHot ? SP_DANGER_BG : SP_BG_HOVER);
                D2D_DrawText(L"Reddet", (float)rcReqRejectBtns[i].left, (float)rcReqRejectBtns[i].top, rw, bh, D2D_FONT_MICRO, rejHot ? SP_DANGER : SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
                D2D_FillRoundRect((float)rcReqAcceptBtns[i].left, (float)rcReqAcceptBtns[i].top, aw, bh, SF(15.0f), accHot ? SP_GREEN_HOVER : SP_GREEN);
                D2D_DrawText(L"Kabul Et", (float)rcReqAcceptBtns[i].left, (float)rcReqAcceptBtns[i].top, aw, bh, D2D_FONT_MICRO, SP_ON_GREEN, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
                y += rh + SF(6.0f);
            }
        }
    } else {
        float addCardH = g_friendAddMsg[0] ? SF(152.0f) : SF(118.0f);
        D2D_FillRoundRect(pX, y, innerW, addCardH, SF(10.0f), SP_BG_CARD);
        D2D_DrawRoundRect(pX, y, innerW, addCardH, SF(10.0f), SP_BORDER_HAIR, 1.0f);

        D2D_DrawText(L"Arkadaş Ekle", pX + SF(16.0f), y + SF(12.0f), innerW - SF(32.0f), SF(22.0f),
                     D2D_FONT_BODY_BOLD, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
        D2D_DrawText(L"Arkadaşının kullanıcı etiketini yaz (Örn: Selim#8421 veya #8421)",
                     pX + SF(16.0f), y + SF(35.0f), innerW - SF(32.0f), SF(18.0f),
                     D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

        float cardInner = innerW - SF(32.0f);
        float sendW = SF(124.0f);
        float boxW = (cardInner > SF(500.0f)) ? SF(360.0f) : (cardInner - sendW - SF(10.0f));
        float boxY = y + SF(62.0f);
        float bh = SF(38.0f);
        BOOL addFocused = (g_hFriendAddEdit && GetFocus() == g_hFriendAddEdit);
        rcFriendAddBox = (RECT){ (LONG)(pX + SF(16.0f)), (LONG)boxY, (LONG)(pX + SF(16.0f) + boxW), (LONG)(boxY + bh) };
        D2D_FillRoundRect((float)rcFriendAddBox.left, boxY, boxW, bh, SF(8.0f), SP_BG_CARD_INPUT);
        D2D_DrawRoundRect((float)rcFriendAddBox.left, boxY, boxW, bh, SF(8.0f),
                          addFocused ? SP_BORDER_FOCUS : SP_BORDER_HAIR, 1.0f);

        rcFriendSendBtn = (RECT){ (LONG)(pX + SF(16.0f) + boxW + SF(10.0f)), (LONG)boxY, (LONG)(pX + SF(16.0f) + boxW + SF(10.0f) + sendW), (LONG)(boxY + bh) };
        D2D_FillRoundRect((float)rcFriendSendBtn.left, boxY, sendW, bh, SF(19.0f),
                          g_hotZone == ZONE_FRIEND_SEND ? SP_GREEN_HOVER : SP_GREEN);
        D2D_DrawText(g_isCheckingUser ? L"Aranıyor..." : L"İstek Gönder", (float)rcFriendSendBtn.left, boxY, sendW, bh,
                     D2D_FONT_SUB, SP_ON_GREEN, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

        if (g_friendAddMsg[0]) {
            D2D_DrawText(g_friendAddMsg, pX + SF(16.0f), y + SF(112.0f), innerW - SF(32.0f), SF(24.0f),
                         D2D_FONT_SUB, g_friendAddIsError ? SP_DANGER : SP_GREEN_TEXT,
                         DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
        }
    }

    D2D_PopClip();
    RenderContentScrollbar(cx, cw, scrollAreaTop, scrollAreaBot, (float)GetFriendsContentH());
}

static void RenderSettingsView(float cx, float cy, float cw, float ch, int bannerH) {
    float topY = cy + (float)bannerH;
    int pad = S(22);

    // Üst Sabit Ayarlar Barı: [← Geri] + Ayarlar
    float backW = SF(84.0f), backH = SF(32.0f);
    float backY = topY + SF(16.0f);
    rcSettingsBack = (RECT){ (LONG)(cx + (float)pad), (LONG)backY, (LONG)(cx + (float)pad + backW), (LONG)(backY + backH) };
    D2D_FillRoundRect((float)rcSettingsBack.left, backY, backW, backH, SF(16.0f),
                      g_hotZone == ZONE_SETTINGS_BACK ? SP_BG_ACTIVE : SP_BG_CARD);
    D2D_DrawRoundRect((float)rcSettingsBack.left, backY, backW, backH, SF(16.0f), SP_BORDER_HAIR, 1.0f);
    D2D_DrawIcon(D2D_ICON_BACK, (float)rcSettingsBack.left + SF(20.0f), backY + backH * 0.5f, SF(14.0f), SP_TEXT_PRI);
    D2D_DrawText(L"Geri", (float)rcSettingsBack.left + SF(28.0f), backY, backW - SF(34.0f), backH,
                 D2D_FONT_SUB, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    D2D_DrawText(L"Ayarlar", (float)rcSettingsBack.right + SF(14.0f), topY + SF(12.0f), cw - SF(160.0f), SF(38.0f),
                 D2D_FONT_HERO, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    float scrollTop = topY + SF(54.0f);
    float scrollBot = cy + ch - SF(8.0f);
    rcListArea = (RECT){ (LONG)cx, (LONG)scrollTop, (LONG)(cx + cw), (LONG)scrollBot };

    D2D_PushClip(cx, scrollTop, cw, scrollBot - scrollTop);
    float y = scrollTop + SF(2.0f) - g_scrollPosPx;
    float innerW = cw - (float)(pad * 2);
    if (innerW > SF(760.0f)) innerW = SF(760.0f);
    float pX = cx + (cw - innerW) * 0.5f;
    float rowH = SF(48.0f);

    // Kart 1: GÖRÜNÜM VE DÜZEN
    D2D_DrawText(L"GÖRÜNÜM VE DÜZEN", pX + SF(4.0f), y, innerW, SF(20.0f),
                 D2D_FONT_MICRO, SP_TEXT_MUTED, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    y += SF(21.0f);

    D2D_FillRoundRect(pX, y, innerW, rowH * 2.0f, SF(10.0f), SP_BG_CARD);
    D2D_DrawRoundRect(pX, y, innerW, rowH * 2.0f, SF(10.0f), SP_BORDER_HAIR, 1.0f);
    D2D_DrawLine(pX + SF(16.0f), y + rowH, pX + innerW - SF(16.0f), y + rowH, SP_BORDER_HAIR, 1.0f);

    // Satır 1: Tema (Koyu / Açık)
    D2D_DrawText(L"Tema", pX + SF(18.0f), y + SF(6.0f), innerW - SF(230.0f), SF(20.0f),
                 D2D_FONT_BODY_BOLD, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
    D2D_DrawText(L"Koyu mat veya temiz açık görünüm seçin", pX + SF(18.0f), y + SF(25.0f), innerW - SF(230.0f), SF(17.0f),
                 D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

    float pillW = SF(172.0f), pillH = SF(32.0f);
    float pillX = pX + innerW - SF(16.0f) - pillW;
    float pillY = y + (rowH - pillH) * 0.5f;
    D2D_FillRoundRect(pillX, pillY, pillW, pillH, SF(16.0f), SP_BG_INPUT);
    float segW = pillW * 0.5f - SF(3.0f);
    rcSetThemeDark  = (RECT){ (LONG)(pillX + SF(2.0f)), (LONG)(pillY + SF(2.0f)), (LONG)(pillX + SF(2.0f) + segW), (LONG)(pillY + pillH - SF(2.0f)) };
    rcSetThemeLight = (RECT){ (LONG)(pillX + pillW * 0.5f + SF(1.0f)), (LONG)(pillY + SF(2.0f)), (LONG)(pillX + pillW - SF(2.0f)), (LONG)(pillY + pillH - SF(2.0f)) };

    BOOL isDark = !g_cfg.lightTheme;
    D2D_FillRoundRect((float)rcSetThemeDark.left, (float)rcSetThemeDark.top, segW, pillH - SF(4.0f), SF(14.0f),
                      isDark ? SP_GREEN : (g_hotZone == ZONE_SETTINGS_THEME_DARK ? SP_BG_HOVER : D2D_RGBA(0,0,0,0)));
    D2D_DrawIcon(D2D_ICON_MOON, (float)rcSetThemeDark.left + SF(18.0f), pillY + pillH * 0.5f, SF(13.0f),
                 isDark ? SP_ON_GREEN : SP_TEXT_SEC);
    D2D_DrawText(L"Koyu", (float)rcSetThemeDark.left + SF(24.0f), (float)rcSetThemeDark.top, segW - SF(24.0f), pillH - SF(4.0f),
                 D2D_FONT_MICRO, isDark ? SP_ON_GREEN : SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    D2D_FillRoundRect((float)rcSetThemeLight.left, (float)rcSetThemeLight.top, segW, pillH - SF(4.0f), SF(14.0f),
                      !isDark ? SP_GREEN : (g_hotZone == ZONE_SETTINGS_THEME_LIGHT ? SP_BG_HOVER : D2D_RGBA(0,0,0,0)));
    D2D_DrawIcon(D2D_ICON_SUN, (float)rcSetThemeLight.left + SF(18.0f), pillY + pillH * 0.5f, SF(13.0f),
                 !isDark ? SP_ON_GREEN : SP_TEXT_SEC);
    D2D_DrawText(L"Açık", (float)rcSetThemeLight.left + SF(24.0f), (float)rcSetThemeLight.top, segW - SF(24.0f), pillH - SF(4.0f),
                 D2D_FONT_MICRO, !isDark ? SP_ON_GREEN : SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    // Satır 2: Sol Yan Menü Genişliği
    float y2 = y + rowH;
    D2D_DrawText(L"Sol Menü Görünümü", pX + SF(18.0f), y2 + SF(6.0f), innerW - SF(230.0f), SF(20.0f),
                 D2D_FONT_BODY_BOLD, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
    D2D_DrawText(L"Yan çubuğu geniş veya sadece ikon şeridi olarak kullanın", pX + SF(18.0f), y2 + SF(25.0f), innerW - SF(230.0f), SF(17.0f),
                 D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

    float pill2Y = y2 + (rowH - pillH) * 0.5f;
    D2D_FillRoundRect(pillX, pill2Y, pillW, pillH, SF(16.0f), SP_BG_INPUT);
    rcSetSideWide = (RECT){ (LONG)(pillX + SF(2.0f)), (LONG)(pill2Y + SF(2.0f)), (LONG)(pillX + SF(2.0f) + segW), (LONG)(pill2Y + pillH - SF(2.0f)) };
    rcSetSideRail = (RECT){ (LONG)(pillX + pillW * 0.5f + SF(1.0f)), (LONG)(pill2Y + SF(2.0f)), (LONG)(pillX + pillW - SF(2.0f)), (LONG)(pill2Y + pillH - SF(2.0f)) };
    BOOL isWide = !g_cfg.sidebarCollapsed;
    D2D_FillRoundRect((float)rcSetSideWide.left, (float)rcSetSideWide.top, segW, pillH - SF(4.0f), SF(14.0f),
                      isWide ? SP_BTN_SEL_BG : (g_hotZone == ZONE_SETTINGS_SIDEBAR_WIDE ? SP_BG_HOVER : D2D_RGBA(0,0,0,0)));
    D2D_DrawText(L"Geniş", (float)rcSetSideWide.left, (float)rcSetSideWide.top, segW, pillH - SF(4.0f),
                 D2D_FONT_MICRO, isWide ? SP_BTN_SEL_FG : SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    D2D_FillRoundRect((float)rcSetSideRail.left, (float)rcSetSideRail.top, segW, pillH - SF(4.0f), SF(14.0f),
                      !isWide ? SP_BTN_SEL_BG : (g_hotZone == ZONE_SETTINGS_SIDEBAR_RAIL ? SP_BG_HOVER : D2D_RGBA(0,0,0,0)));
    D2D_DrawText(L"Dar", (float)rcSetSideRail.left, (float)rcSetSideRail.top, segW, pillH - SF(4.0f),
                 D2D_FONT_MICRO, !isWide ? SP_BTN_SEL_FG : SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    y += rowH * 2.0f + SF(12.0f);

    // Kart 1.5: CİHAZ SENKRONİZASYONU (PC ↔ TELEFON — KALICI BAĞLANTI & OTOMATİK İNDİRME)
    rcSetSyncGen = rcSetSyncJoin = rcSetSyncCopy = rcSetSyncUnpair = rcSetSyncAutoOn = rcSetSyncAutoOff = (RECT){0};
    D2D_DrawText(L"CİHAZ SENKRONİZASYONU (PC ↔ TELEFON)", pX + SF(4.0f), y, innerW, SF(20.0f),
                 D2D_FONT_MICRO, SP_TEXT_MUTED, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    y += SF(21.0f);

    D2D_FillRoundRect(pX, y, innerW, rowH * 2.0f, SF(10.0f), SP_BG_CARD);
    D2D_DrawRoundRect(pX, y, innerW, rowH * 2.0f, SF(10.0f), DeviceSync_IsPaired() ? D2D_RGBA(38, 82, 215, 0.45f) : SP_BORDER_HAIR, 1.0f);
    D2D_DrawLine(pX + SF(16.0f), y + rowH, pX + innerW - SF(16.0f), y + rowH, SP_BORDER_HAIR, 1.0f);

    // Satır 1: Kalıcı Eşleştirme Durumu & Butonlar
    BOOL syncPaired = DeviceSync_IsPaired();
    if (syncPaired) {
        wchar_t sCode[16] = {0}, sPeer[96] = {0}, sTitle[96] = {0}, sSub[160] = {0};
        DeviceSync_GetCode(sCode, 16);
        DeviceSync_GetPartnerLabel(sPeer, 96);
        _snwprintf(sTitle, 95, L"Kalıcı Bağlantı Aktif  •  Kod: %ls", sCode);
        sTitle[95] = L'\0';
        if (sPeer[0]) {
            _snwprintf(sSub, 159, L"Eşli cihaz: %ls  •  Bağlantıyı kesene kadar bağlı kalır", sPeer);
        } else {
            wcscpy(sSub, L"Telefonda Ayarlar > Cihaz Eşleştir kısmına bu kodu girin");
        }
        sSub[159] = L'\0';

        D2D_DrawText(sTitle, pX + SF(18.0f), y + SF(6.0f), innerW - SF(230.0f), SF(20.0f),
                     D2D_FONT_BODY_BOLD, SP_GREEN_TEXT, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
        D2D_DrawText(sSub, pX + SF(18.0f), y + SF(25.0f), innerW - SF(230.0f), SF(17.0f),
                     D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

        float unpW = SF(116.0f), cpyW = SF(78.0f), sbh = SF(30.0f), sby = y + (rowH - sbh) * 0.5f;
        float unpX = pX + innerW - SF(16.0f) - unpW;
        float cpyX = unpX - SF(8.0f) - cpyW;
        rcSetSyncUnpair = (RECT){ (LONG)unpX, (LONG)sby, (LONG)(unpX + unpW), (LONG)(sby + sbh) };
        rcSetSyncCopy   = (RECT){ (LONG)cpyX, (LONG)sby, (LONG)(cpyX + cpyW), (LONG)(sby + sbh) };

        D2D_FillRoundRect(cpyX, sby, cpyW, sbh, SF(15.0f), g_hotZone == ZONE_SETTINGS_SYNC_COPY ? SP_BG_ACTIVE : SP_BG_HOVER);
        D2D_DrawRoundRect(cpyX, sby, cpyW, sbh, SF(15.0f), SP_BORDER_HAIR, 1.0f);
        D2D_DrawText(L"Kopyala", cpyX, sby, cpyW, sbh, D2D_FONT_MICRO, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

        D2D_FillRoundRect(unpX, sby, unpW, sbh, SF(15.0f), g_hotZone == ZONE_SETTINGS_SYNC_UNPAIR ? SP_DANGER_HOV : SP_DANGER_BG);
        D2D_DrawRoundRect(unpX, sby, unpW, sbh, SF(15.0f), SP_BORDER_HAIR, 1.0f);
        D2D_DrawText(L"Bağlantıyı Kes", unpX, sby, unpW, sbh, D2D_FONT_MICRO, SP_DANGER, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    } else {
        D2D_DrawText(L"Telefonla PC'yi Kalıcı Bağla", pX + SF(18.0f), y + SF(6.0f), innerW - SF(230.0f), SF(20.0f),
                     D2D_FONT_BODY_BOLD, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
        D2D_DrawText(L"Bağlantıyı kesene kadar bağlı kalır; çevrimdışıyken inenler açılınca otomatik gelir", pX + SF(18.0f), y + SF(25.0f), innerW - SF(230.0f), SF(17.0f),
                     D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

        float joinW = SF(86.0f), genW = SF(106.0f), sbh = SF(30.0f), sby = y + (rowH - sbh) * 0.5f;
        float joinX = pX + innerW - SF(16.0f) - joinW;
        float genX  = joinX - SF(8.0f) - genW;
        rcSetSyncJoin = (RECT){ (LONG)joinX, (LONG)sby, (LONG)(joinX + joinW), (LONG)(sby + sbh) };
        rcSetSyncGen  = (RECT){ (LONG)genX,  (LONG)sby, (LONG)(genX + genW),   (LONG)(sby + sbh) };

        D2D_FillRoundRect(genX, sby, genW, sbh, SF(15.0f), g_hotZone == ZONE_SETTINGS_SYNC_GEN ? SP_GREEN_HOVER : SP_GREEN);
        D2D_DrawText(L"Kod Oluştur", genX, sby, genW, sbh, D2D_FONT_MICRO, SP_ON_GREEN, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

        D2D_FillRoundRect(joinX, sby, joinW, sbh, SF(15.0f), g_hotZone == ZONE_SETTINGS_SYNC_JOIN ? SP_BG_ACTIVE : SP_BG_HOVER);
        D2D_DrawRoundRect(joinX, sby, joinW, sbh, SF(15.0f), SP_BORDER_HAIR, 1.0f);
        D2D_DrawText(L"Kod Gir", joinX, sby, joinW, sbh, D2D_FONT_MICRO, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    }

    // Satır 2: İndirilenleri Otomatik Eşitle (Açık / Kapalı)
    float sy2 = y + rowH;
    D2D_DrawText(L"İndirilen Şarkıyı Diğer Cihaza Otomatik İndir", pX + SF(18.0f), sy2 + SF(6.0f), innerW - SF(230.0f), SF(20.0f),
                 D2D_FONT_BODY_BOLD, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
    D2D_DrawText(L"Kapalıysa cihazlar bağlı kalır ama otomatik indirme duraklatılır", pX + SF(18.0f), sy2 + SF(25.0f), innerW - SF(230.0f), SF(17.0f),
                 D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

    float sPillY = sy2 + (rowH - pillH) * 0.5f;
    D2D_FillRoundRect(pillX, sPillY, pillW, pillH, SF(16.0f), SP_BG_INPUT);
    rcSetSyncAutoOn  = (RECT){ (LONG)(pillX + SF(2.0f)), (LONG)(sPillY + SF(2.0f)), (LONG)(pillX + SF(2.0f) + segW), (LONG)(sPillY + pillH - SF(2.0f)) };
    rcSetSyncAutoOff = (RECT){ (LONG)(pillX + pillW * 0.5f + SF(1.0f)), (LONG)(sPillY + SF(2.0f)), (LONG)(pillX + pillW - SF(2.0f)), (LONG)(sPillY + pillH - SF(2.0f)) };
    BOOL syncAuto = (g_cfg.syncAutoDownload != 0);
    D2D_FillRoundRect((float)rcSetSyncAutoOn.left, (float)rcSetSyncAutoOn.top, segW, pillH - SF(4.0f), SF(14.0f),
                      syncAuto ? SP_GREEN : (g_hotZone == ZONE_SETTINGS_SYNC_AUTO_ON ? SP_BG_HOVER : D2D_RGBA(0,0,0,0)));
    D2D_DrawText(L"Açık", (float)rcSetSyncAutoOn.left, (float)rcSetSyncAutoOn.top, segW, pillH - SF(4.0f),
                 D2D_FONT_MICRO, syncAuto ? SP_ON_GREEN : SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    D2D_FillRoundRect((float)rcSetSyncAutoOff.left, (float)rcSetSyncAutoOff.top, segW, pillH - SF(4.0f), SF(14.0f),
                      !syncAuto ? SP_BTN_SEL_BG : (g_hotZone == ZONE_SETTINGS_SYNC_AUTO_OFF ? SP_BG_HOVER : D2D_RGBA(0,0,0,0)));
    D2D_DrawText(L"Kapalı", (float)rcSetSyncAutoOff.left, (float)rcSetSyncAutoOff.top, segW, pillH - SF(4.0f),
                 D2D_FONT_MICRO, !syncAuto ? SP_BTN_SEL_FG : SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    y += rowH * 2.0f + SF(12.0f);

    // Kart 2: KİTAPLIK VE LİSTE ARAÇLARI
    D2D_DrawText(L"KİTAPLIK VE LİSTE ARAÇLARI", pX + SF(4.0f), y, innerW, SF(20.0f),
                 D2D_FONT_MICRO, SP_TEXT_MUTED, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    y += SF(21.0f);

    D2D_FillRoundRect(pX, y, innerW, rowH * 5.0f, SF(10.0f), SP_BG_CARD);
    D2D_DrawRoundRect(pX, y, innerW, rowH * 5.0f, SF(10.0f), SP_BORDER_HAIR, 1.0f);
    for (int k = 1; k < 5; k++) {
        D2D_DrawLine(pX + SF(16.0f), y + rowH * (float)k, pX + innerW - SF(16.0f), y + rowH * (float)k, SP_BORDER_HAIR, 1.0f);
    }

    const wchar_t *folderPath = g_cfg.lastFolder[0] ? g_cfg.lastFolder : L"Henüz klasör seçilmedi";
    struct {
        D2DUiIcon icon; const wchar_t *title; const wchar_t *sub; const wchar_t *btn;
        UiZone zone; RECT *outRc; BOOL danger;
    } libRows[5] = {
        { D2D_ICON_FOLDER, L"Müzik Klasörü Seç",         folderPath,                                                 L"Değiştir",   ZONE_SETTINGS_FOLDER,         &rcSetFolder,        FALSE },
        { D2D_ICON_IMPORT, L"Spotify Listesi İçe Aktar", L"Spotify linkiyle içe aktar (indir veya indirmeden çal)",    L"Spotify",    ZONE_SETTINGS_SPOTIFY_IMPORT, &rcSetSpotifyImport, FALSE },
        { D2D_ICON_IMPORT, L"Çalma Listesi İçe Aktar",   L".m3u8 aç ve eksik parçaları otomatik indir",                L"İçe Aktar",  ZONE_SETTINGS_IMPORT,         &rcSetImport,        FALSE },
        { D2D_ICON_EXPORT, L"Çalma Listesi Dışa Aktar",  L"Hangi listeyi paylaşacağını seç (.m3u8)",                   L"Dışa Aktar", ZONE_SETTINGS_EXPORT,         &rcSetExport,        FALSE },
        { D2D_ICON_CLEAR,  L"Listeyi Temizle",           L"Ekrandaki listeyi sıfırlar (dosyaları silmez)",             L"Temizle",    ZONE_SETTINGS_CLEAR,          &rcSetClear,         TRUE  }
    };
    float actBtnW = SF(116.0f), actBtnH = SF(30.0f);
    for (int i = 0; i < 5; i++) {
        float ry = y + rowH * (float)i;
        D2D_DrawIcon(libRows[i].icon, pX + SF(26.0f), ry + rowH * 0.5f, SF(16.0f), libRows[i].danger ? SP_DANGER : SP_TEXT_SEC);
        D2D_DrawText(libRows[i].title, pX + SF(46.0f), ry + SF(6.0f), innerW - actBtnW - SF(72.0f), SF(20.0f),
                     D2D_FONT_BODY_BOLD, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
        D2D_DrawText(libRows[i].sub, pX + SF(46.0f), ry + SF(25.0f), innerW - actBtnW - SF(72.0f), SF(17.0f),
                     D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

        float bx = pX + innerW - SF(16.0f) - actBtnW;
        float by = ry + (rowH - actBtnH) * 0.5f;
        *libRows[i].outRc = (RECT){ (LONG)bx, (LONG)by, (LONG)(bx + actBtnW), (LONG)(by + actBtnH) };
        BOOL hot = (g_hotZone == libRows[i].zone);
        D2D1_COLOR_F bBg = libRows[i].danger ? (hot ? SP_DANGER_HOV : SP_DANGER_BG) : (hot ? SP_BG_ACTIVE : SP_BG_HOVER);
        D2D_FillRoundRect(bx, by, actBtnW, actBtnH, SF(15.0f), bBg);
        D2D_DrawRoundRect(bx, by, actBtnW, actBtnH, SF(15.0f), SP_BORDER_HAIR, 1.0f);
        D2D_DrawText(libRows[i].btn, bx, by, actBtnW, actBtnH,
                     D2D_FONT_MICRO, libRows[i].danger ? SP_DANGER : SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    }

    y += rowH * 5.0f + SF(12.0f);

    // Kart 3: UYGULAMA VE GÜNCELLEME
    D2D_DrawText(L"UYGULAMA VE GÜNCELLEME", pX + SF(4.0f), y, innerW, SF(20.0f),
                 D2D_FONT_MICRO, SP_TEXT_MUTED, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    y += SF(21.0f);

    D2D_FillRoundRect(pX, y, innerW, rowH, SF(10.0f), SP_BG_CARD);
    D2D_DrawRoundRect(pX, y, innerW, rowH, SF(10.0f), SP_BORDER_HAIR, 1.0f);

    wchar_t verDesc[128];
    _snwprintf(verDesc, 127, L"Sürüm v%ls  •  Yapımcı: Muhammed Selim Akçelik", APP_VERSION_STR);
    verDesc[127] = L'\0';
    D2D_DrawIcon(D2D_ICON_REFRESH, pX + SF(26.0f), y + rowH * 0.5f, SF(16.0f), SP_GREEN_TEXT);
    D2D_DrawText(L"ΛURNS Masaüstü Oynatıcı", pX + SF(46.0f), y + SF(6.0f), innerW - SF(210.0f), SF(20.0f),
                 D2D_FONT_BODY_BOLD, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
    D2D_DrawText(verDesc, pX + SF(46.0f), y + SF(25.0f), innerW - SF(210.0f), SF(17.0f),
                 D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

    float upW = SF(154.0f), upH = SF(32.0f);
    float upX = pX + innerW - SF(16.0f) - upW;
    float upY = y + (rowH - upH) * 0.5f;
    rcSetUpdate = (RECT){ (LONG)upX, (LONG)upY, (LONG)(upX + upW), (LONG)(upY + upH) };
    D2D_FillRoundRect(upX, upY, upW, upH, SF(16.0f), g_hotZone == ZONE_SETTINGS_UPDATE ? SP_GREEN_HOVER : SP_GREEN);
    D2D_DrawText(L"Güncellemeleri Denetle", upX, upY, upW, upH,
                 D2D_FONT_MICRO, SP_ON_GREEN, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    y += rowH + SF(16.0f);

    D2D_PopClip();
    RenderContentScrollbar(cx, cw, scrollTop, scrollBot, (y + g_scrollPosPx) - scrollTop);
}

static void RenderToastInvite(int w, int h) {
    rcToastBox = rcToastAccept = rcToastReject = (RECT){0};
    if (!Jam_HasPendingInvite()) return;

    wchar_t invName[64] = {0}, invTag[32] = {0};
    Jam_GetPendingInviteInfo(invName, invTag);
    if (!invName[0] && !invTag[0]) return;

    float tw = SF(310.0f), th = SF(88.0f);
    float tx = (float)w - tw - SF(20.0f), ty = (float)(h - GetDockH()) - th - SF(14.0f);
    rcToastBox = (RECT){ (LONG)tx, (LONG)ty, (LONG)(tx + tw), (LONG)(ty + th) };

    D2D_FillRoundRect(tx, ty, tw, th, SF(10.0f), SP_BG_CARD);
    D2D_DrawRoundRect(tx, ty, tw, th, SF(10.0f), D2D_RGBA(38, 82, 215, 0.50f), 1.2f);

    wchar_t line[128];
    _snwprintf(line, 127, L"%ls seninle canlı Jam başlattı", invName[0] ? invName : invTag);
    D2D_DrawText(line, tx + SF(14.0f), ty + SF(10.0f), tw - SF(28.0f), SF(22.0f),
                 D2D_FONT_BODY_BOLD, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

    float bw = SF(128.0f), bh = SF(30.0f), by = ty + SF(44.0f);
    rcToastAccept = (RECT){ (LONG)(tx + SF(14.0f)), (LONG)by, (LONG)(tx + SF(14.0f) + bw), (LONG)(by + bh) };
    rcToastReject = (RECT){ (LONG)(tx + tw - SF(14.0f) - bw), (LONG)by, (LONG)(tx + tw - SF(14.0f)), (LONG)(by + bh) };
    D2D_FillRoundRect((float)rcToastAccept.left, by, bw, bh, SF(15.0f), g_hotZone == ZONE_TOAST_ACCEPT ? SP_GREEN_HOVER : SP_GREEN);
    D2D_DrawText(L"Katıl", (float)rcToastAccept.left, by, bw, bh, D2D_FONT_MICRO, SP_ON_GREEN, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    D2D_FillRoundRect((float)rcToastReject.left, by, bw, bh, SF(15.0f), SP_BG_HOVER);
    D2D_DrawText(L"Reddet", (float)rcToastReject.left, by, bw, bh, D2D_FONT_MICRO, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
}

static void RenderBottomPlayerBar(int w, int h) {
    int dockH = GetDockH();
    int dockTop = h - dockH;
    rcDock = (RECT){ 0, dockTop, w, h };

    D2D_FillRect(0.0f, (float)dockTop, (float)w, (float)dockH, SP_BG_SHELL);
    D2D_DrawLine(0.0f, (float)dockTop + 0.5f, (float)w, (float)dockTop + 0.5f, SP_BORDER_HAIR, 1.0f);

    // -------------------------------------------------------------------------
    // SOL BÖLGE: Albüm Kapağı (56x56) + Tam Başlık & Sanatçı
    // -------------------------------------------------------------------------
    float leftW = (float)w * 0.30f;
    if (leftW < SF(230.0f)) leftW = SF(230.0f);
    if (leftW > SF(340.0f)) leftW = SF(340.0f);

    float artSz = SF(56.0f);
    float artX = SF(16.0f);
    float artY = floorf((float)dockTop + ((float)dockH - artSz) * 0.5f);

    if (g_pPlayingThumb) {
        D2D_DrawBitmapSquareCrop(g_pPlayingThumb, artX, artY, artSz, artSz, SF(6.0f), 1.0f);
        D2D_DrawRoundRect(artX, artY, artSz, artSz, SF(6.0f), SP_BORDER_HAIR, 1.0f);
    } else {
        D2D_FillRoundRect(artX, artY, artSz, artSz, SF(6.0f), SP_BG_CARD);
        D2D_DrawRoundRect(artX, artY, artSz, artSz, SF(6.0f), SP_BORDER_HAIR, 1.0f);
        D2D_DrawIcon(D2D_ICON_MUSIC_NOTE, artX + artSz * 0.5f, artY + artSz * 0.5f, SF(20.0f), SP_TEXT_MUTED);
    }

    const PlaylistItem *curIt = (g_currentTrack >= 0 && g_currentTrack < Playlist_Count()) ? Playlist_Get(g_currentTrack) : NULL;
    wchar_t song[256] = {0}, artist[128] = {0};
    if (curIt) {
        Playlist_SplitArtistSong(curIt->title, artist, 128, song, 256);
        if (!song[0]) wcsncpy(song, curIt->title, 255);
        if (!artist[0]) wcscpy(artist, L"Yerel Parça");
    } else if (g_onlineStream.active) {
        Playlist_SplitArtistSong(g_onlineStream.title, artist, 128, song, 256);
        if (!song[0]) wcsncpy(song, g_onlineStream.title, 255);
        const wchar_t *baseArt = artist[0] ? artist : (g_onlineStream.artist[0] ? g_onlineStream.artist : L"YouTube");
        wchar_t onlineSub[128] = {0};
        _snwprintf(onlineSub, 127, L"%ls  •  %ls", baseArt, g_onlineStream.loading ? L"Bağlanıyor..." : L"Çevrimiçi");
        onlineSub[127] = L'\0';
        wcsncpy(artist, onlineSub, 127);
        artist[127] = L'\0';
    } else {
        wcscpy(song, L"AURNS");
        wcscpy(artist, L"Bir parça seçin");
    }

    float tX = artX + artSz + SF(14.0f);
    float tW = leftW - tX - SF(12.0f);
    if (tW < SF(80.0f)) tW = SF(80.0f);
    D2D_DrawText(song, tX, (float)dockTop + SF(19.0f), tW, SF(22.0f),
                 D2D_FONT_TITLE, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
    D2D_DrawText(artist, tX, (float)dockTop + SF(42.0f), tW, SF(18.0f),
                 D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);

    // -------------------------------------------------------------------------
    // SAĞ BÖLGE: Ses İkonu & Keskin 5px Slider
    // -------------------------------------------------------------------------
    int vol = Player_GetVolume();
    float volW = SF(102.0f);
    float volRight = floorf((float)w - SF(20.0f));
    float volLeft  = floorf(volRight - volW);
    float barCy    = floorf((float)dockTop + (float)dockH * 0.5f);
    float sliderH  = SF(5.0f);
    float sliderY  = floorf(barCy - sliderH * 0.5f);

    rcVolBar = (RECT){ (LONG)volLeft, (LONG)sliderY, (LONG)volRight, (LONG)(sliderY + sliderH) };
    rcVolHit = (RECT){ rcVolBar.left - S(6), (LONG)(barCy - SF(14.0f)), rcVolBar.right + S(6), (LONG)(barCy + SF(14.0f)) };
    rcSpeaker = (RECT){ (LONG)(volLeft - SF(34.0f)), (LONG)(barCy - SF(14.0f)), (LONG)(volLeft - SF(6.0f)), (LONG)(barCy + SF(14.0f)) };

    D2D_DrawIcon(vol == 0 ? D2D_ICON_SPEAKER_MUTE : D2D_ICON_SPEAKER,
                 (float)(rcSpeaker.left + rcSpeaker.right) * 0.5f, barCy, SF(16.5f),
                 vol == 0 ? SP_DANGER : (g_hotZone == ZONE_SPEAKER ? SP_TEXT_PRI : SP_TEXT_SEC));

    BOOL volActive = (g_hotZone == ZONE_VOL || g_isDraggingVol);
    float vRatio = (float)vol / 100.0f;
    if (vRatio < 0.0f) vRatio = 0.0f; if (vRatio > 1.0f) vRatio = 1.0f;
    D2D_FillRoundRect(volLeft, sliderY, volW, sliderH, sliderH * 0.5f, SP_BAR_BG);
    if (vRatio > 0.0f) {
        D2D_FillRoundRect(volLeft, sliderY, volW * vRatio, sliderH, sliderH * 0.5f,
                          volActive ? (g_cfg.lightTheme ? SP_GREEN : SP_GREEN_TEXT) : SP_GREEN_HOVER);
    }
    if (volActive) {
        D2D_FillCircle(volLeft + volW * vRatio, barCy, SF(7.5f), SP_GREEN_TINT_HI);
    }
    D2D_FillCircle(volLeft + volW * vRatio, barCy, volActive ? SF(5.8f) : SF(4.2f), SP_TEXT_PRI);

    // -------------------------------------------------------------------------
    // ORTA BÖLGE: Shuffle · Prev · Circle Play/Pause · Next · Repeat + 5px Seekbar
    // -------------------------------------------------------------------------
    float centerMinL = leftW + SF(8.0f);
    float centerMaxR = (float)rcSpeaker.left - SF(16.0f);
    float centerCx = floorf((float)w * 0.5f);
    float halfCenter = SF(242.0f);
    if (centerCx - halfCenter < centerMinL || centerCx + halfCenter > centerMaxR) {
        centerCx = floorf((centerMinL + centerMaxR) * 0.5f);
        halfCenter = (centerMaxR - centerMinL) * 0.48f;
    }
    if (halfCenter < SF(136.0f)) halfCenter = SF(136.0f);

    float ctrlCy = floorf((float)dockTop + SF(28.0f));
    float playR  = SF(18.0f);
    rcPlay = (RECT){ (LONG)(centerCx - playR), (LONG)(ctrlCy - playR), (LONG)(centerCx + playR), (LONG)(ctrlCy + playR) };
    BOOL isPlaying = Player_IsPlaying();
    D2D_FillCircle(centerCx, ctrlCy, g_hotZone == ZONE_PLAY ? playR + 1.0f : playR, SP_PLAY_BG);
    D2D_DrawIcon(isPlaying ? D2D_ICON_PAUSE : D2D_ICON_PLAY, centerCx, ctrlCy, SF(15.5f), SP_PLAY_FG);

    float stepX = SF(44.0f);
    rcPrev    = (RECT){ (LONG)(centerCx - stepX - S(16)), (LONG)(ctrlCy - S(16)), (LONG)(centerCx - stepX + S(16)), (LONG)(ctrlCy + S(16)) };
    rcNext    = (RECT){ (LONG)(centerCx + stepX - S(16)), (LONG)(ctrlCy - S(16)), (LONG)(centerCx + stepX + S(16)), (LONG)(ctrlCy + S(16)) };
    rcShuffle = (RECT){ (LONG)(centerCx - stepX * 2.0f - S(16)), (LONG)(ctrlCy - S(16)), (LONG)(centerCx - stepX * 2.0f + S(16)), (LONG)(ctrlCy + S(16)) };
    rcRepeat  = (RECT){ (LONG)(centerCx + stepX * 2.0f - S(16)), (LONG)(ctrlCy - S(16)), (LONG)(centerCx + stepX * 2.0f + S(16)), (LONG)(ctrlCy + S(16)) };

    D2D_DrawIcon(D2D_ICON_PREV, centerCx - stepX, ctrlCy, SF(16.0f), g_hotZone == ZONE_PREV ? SP_TEXT_PRI : SP_TEXT_SEC);
    D2D_DrawIcon(D2D_ICON_NEXT, centerCx + stepX, ctrlCy, SF(16.0f), g_hotZone == ZONE_NEXT ? SP_TEXT_PRI : SP_TEXT_SEC);

    D2D_DrawIcon(D2D_ICON_SHUFFLE, centerCx - stepX * 2.0f, ctrlCy, SF(16.0f),
                 g_cfg.shuffle ? SP_GREEN_TEXT : (g_hotZone == ZONE_SHUFFLE ? SP_TEXT_PRI : SP_TEXT_SEC));
    if (g_cfg.shuffle) D2D_FillCircle(centerCx - stepX * 2.0f, ctrlCy + SF(13.5f), SF(2.2f), SP_GREEN_TEXT);

    D2D_DrawIcon(g_cfg.repeat == 2 ? D2D_ICON_REPEAT_ONE : D2D_ICON_REPEAT, centerCx + stepX * 2.0f, ctrlCy, SF(16.0f),
                 g_cfg.repeat ? SP_GREEN_TEXT : (g_hotZone == ZONE_REPEAT ? SP_TEXT_PRI : SP_TEXT_SEC));
    if (g_cfg.repeat) D2D_FillCircle(centerCx + stepX * 2.0f, ctrlCy + SF(13.5f), SF(2.2f), SP_GREEN_TEXT);

    // Seek çubuğu + yüksek kontrastlı süre sayaçları
    int durSec = Player_GetDuration();
    if (durSec <= 0 && g_onlineStream.active && g_onlineStream.durationSec > 0) {
        durSec = g_onlineStream.durationSec;
    }
    int posSec = g_isDraggingSeek ? g_seekDragSec : Player_GetPosition();
    if (posSec > durSec && durSec > 0) posSec = durSec;
    wchar_t tL[16], tR[16];
    FormatTime(posSec, tL);
    FormatTime(durSec, tR);

    float seekCy = floorf((float)dockTop + SF(63.0f));
    float timeW  = SF(40.0f);
    float barL   = floorf(centerCx - halfCenter + timeW + SF(8.0f));
    float barR   = floorf(centerCx + halfCenter - timeW - SF(8.0f));
    float barW   = barR - barL;
    if (barW < SF(60.0f)) barW = SF(60.0f);

    D2D_DrawText(tL, barL - timeW - SF(8.0f), seekCy - SF(10.0f), timeW, SF(20.0f),
                 D2D_FONT_TIME, g_isDraggingSeek ? SP_TEXT_PRI : SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    D2D_DrawText(tR, barR + SF(8.0f), seekCy - SF(10.0f), timeW, SF(20.0f),
                 D2D_FONT_TIME, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    float seekH = SF(5.0f);
    float seekY = floorf(seekCy - seekH * 0.5f);
    rcSeekBar = (RECT){ (LONG)barL, (LONG)seekY, (LONG)barR, (LONG)(seekY + seekH) };
    rcSeekHit = (RECT){ rcSeekBar.left - S(4), (LONG)(seekCy - SF(12.0f)), rcSeekBar.right + S(4), (LONG)(seekCy + SF(12.0f)) };

    BOOL seekActive = (g_hotZone == ZONE_SEEK || g_isDraggingSeek);
    float sRatio = (durSec > 0) ? ((float)posSec / (float)durSec) : 0.0f;
    if (sRatio < 0.0f) sRatio = 0.0f; if (sRatio > 1.0f) sRatio = 1.0f;

    D2D_FillRoundRect(barL, seekY, barW, seekH, seekH * 0.5f, SP_BAR_BG);
    if (sRatio > 0.0f) {
        D2D_FillRoundRect(barL, seekY, barW * sRatio, seekH, seekH * 0.5f,
                          seekActive ? (g_cfg.lightTheme ? SP_GREEN : SP_GREEN_TEXT) : SP_GREEN_HOVER);
    }
    if (durSec > 0) {
        float knobX = barL + barW * sRatio;
        if (seekActive) D2D_FillCircle(knobX, seekCy, SF(8.5f), SP_GREEN_TINT_HI);
        D2D_FillCircle(knobX, seekCy, seekActive ? SF(6.2f) : SF(4.5f), SP_TEXT_PRI);
    }
}

static void RenderPlaylistModalOverlay(int w, int h) {
    rcPlModalBox = rcPlModalSave = rcPlModalCancel = (RECT){0};
    if (g_plPromptMode == 0) return;

    D2D_FillRect(0.0f, 0.0f, (float)w, (float)h, D2D_RGBA(0, 0, 0, 0.58f));
    float mw = SF(340.0f), mh = SF(162.0f);
    float mx = floorf(((float)w - mw) * 0.5f);
    float my = floorf(((float)h - mh) * 0.5f);
    rcPlModalBox = (RECT){ (LONG)mx, (LONG)my, (LONG)(mx + mw), (LONG)(my + mh) };

    D2D_FillRoundRect(mx, my, mw, mh, SF(12.0f), SP_BG_CARD);
    D2D_DrawRoundRect(mx, my, mw, mh, SF(12.0f), D2D_RGBA(38, 82, 215, 0.55f), 1.2f);

    const wchar_t *mTitle = (g_plPromptMode == 5) ? L"Spotify Çalma Listesi Linki Yapıştır"
        : ((g_plPromptMode == 4) ? L"Cihaz Eşleştirme Kodu"
        : ((g_plPromptMode == 2) ? L"Çalma Listesini Adlandır"
        : ((g_plPromptMode == 3 || g_plPromptMode == 6) ? L"Yeni Liste Oluştur ve Ekle" : L"Yeni Çalma Listesi")));
    D2D_DrawText(mTitle, mx + SF(20.0f), my + SF(16.0f), mw - SF(40.0f), SF(24.0f),
                 D2D_FONT_H2, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    D2D_FillRoundRect(mx + SF(20.0f), my + SF(54.0f), mw - SF(40.0f), SF(38.0f), SF(8.0f), SP_BG_CARD_INPUT);
    D2D_DrawRoundRect(mx + SF(20.0f), my + SF(54.0f), mw - SF(40.0f), SF(38.0f), SF(8.0f), SP_BORDER_FOCUS, 1.0f);

    float btnW = SF(96.0f), btnH = SF(32.0f), btnY = my + mh - SF(46.0f);
    float saveX = mx + mw - SF(20.0f) - btnW;
    float cancelX = saveX - SF(10.0f) - btnW;
    rcPlModalCancel = (RECT){ (LONG)cancelX, (LONG)btnY, (LONG)(cancelX + btnW), (LONG)(btnY + btnH) };
    rcPlModalSave   = (RECT){ (LONG)saveX,   (LONG)btnY, (LONG)(saveX + btnW),   (LONG)(btnY + btnH) };

    D2D_FillRoundRect(cancelX, btnY, btnW, btnH, SF(16.0f),
                      g_hotZone == ZONE_PL_MODAL_CANCEL ? SP_BG_ACTIVE : SP_BG_HOVER);
    D2D_DrawText(L"Vazgeç", cancelX, btnY, btnW, btnH, D2D_FONT_MICRO, SP_TEXT_PRI,
                 DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

    D2D_FillRoundRect(saveX, btnY, btnW, btnH, SF(16.0f),
                      g_hotZone == ZONE_PL_MODAL_SAVE ? SP_GREEN_HOVER : SP_GREEN);
    const wchar_t *saveLbl = (g_plPromptMode == 5) ? L"İçe Aktar"
        : ((g_plPromptMode == 4) ? L"Bağlan" : ((g_plPromptMode == 2) ? L"Kaydet" : L"Oluştur"));
    D2D_DrawText(saveLbl, saveX, btnY, btnW, btnH,
                 D2D_FONT_MICRO, SP_ON_GREEN, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
}

static void RenderGlassModalOverlay(int w, int h) {
    rcGlassBox = rcGlassBtn1 = rcGlassBtn2 = rcGlassBtn3 = (RECT){0};
    for (int i = 0; i < 24; i++) rcGlassItems[i] = (RECT){0};
    if (g_glassModalKind == GLASS_MODAL_NONE) return;

    BOOL isMenu = (g_glassModalKind == GLASS_MODAL_MENU_TRACK ||
                   g_glassModalKind == GLASS_MODAL_MENU_ADD_PL ||
                   g_glassModalKind == GLASS_MODAL_MENU_EXPORT);
    D2D1_COLOR_F glassBg = g_cfg.lightTheme ? D2D_RGBA(244, 247, 255, 0.96f) : D2D_RGBA(12, 20, 42, 0.95f);
    D2D1_COLOR_F glassBorder = g_cfg.lightTheme ? D2D_RGBA(22, 53, 138, 0.42f) : D2D_RGBA(107, 153, 255, 0.56f);

    D2D_FillRect(0.0f, 0.0f, (float)w, (float)h, D2D_RGBA(0, 0, 0, isMenu ? 0.30f : 0.62f));

    if (isMenu) {
        int shown = g_glassItemCount > 14 ? 14 : g_glassItemCount;
        float rowH = SF(34.0f), hdrH = SF(34.0f), padY = SF(8.0f);
        float mw = SF(270.0f);
        float mh = hdrH + (float)shown * rowH + padY * 2.0f;
        float mx = (float)g_glassMenuAnchor.x;
        float my = (float)g_glassMenuAnchor.y;
        if (mx + mw > (float)w - SF(12.0f)) mx = (float)w - mw - SF(12.0f);
        if (my + mh > (float)h - SF(12.0f)) my = (float)h - mh - SF(12.0f);
        if (mx < SF(12.0f)) mx = SF(12.0f);
        if (my < SF(12.0f)) my = SF(12.0f);
        rcGlassBox = (RECT){ (LONG)mx, (LONG)my, (LONG)(mx + mw), (LONG)(my + mh) };

        D2D_FillRoundRect(mx, my, mw, mh, SF(12.0f), glassBg);
        D2D_DrawRoundRect(mx, my, mw, mh, SF(12.0f), glassBorder, 1.2f);
        D2D_DrawText(g_glassTitle, mx + SF(14.0f), my + SF(6.0f), mw - SF(28.0f), hdrH - SF(4.0f),
                     D2D_FONT_MICRO, SP_GREEN_TEXT, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
        D2D_DrawLine(mx + SF(10.0f), my + hdrH, mx + mw - SF(10.0f), my + hdrH, SP_BORDER_HAIR, 1.0f);

        float iy = my + hdrH + padY * 0.5f;
        for (int k = 0; k < shown; k++) {
            float rx = mx + SF(8.0f), rw = mw - SF(16.0f), rh = rowH - SF(2.0f);
            rcGlassItems[k] = (RECT){ (LONG)rx, (LONG)iy, (LONG)(rx + rw), (LONG)(iy + rh) };
            BOOL hov = (g_hotZone == (ZONE_GLASS_MODAL_ITEM_BASE + k));
            BOOL danger = (g_glassItemIds[k] == IDM_CTX_DELETE_DISK || g_glassItemIds[k] == IDM_CTX_REMOVE);
            if (hov) D2D_FillRoundRect(rx, iy, rw, rh, SF(7.0f), danger ? SP_DANGER_BG : SP_GREEN_TINT);
            D2D_DrawText(g_glassItemLabels[k], rx + SF(10.0f), iy, rw - SF(20.0f), rh,
                         D2D_FONT_SUB, danger ? (hov ? SP_DANGER : SP_TEXT_PRI) : (hov ? SP_GREEN_TEXT : SP_TEXT_PRI),
                         DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
            iy += rowH;
        }
        return;
    }

    float mw = SF(440.0f);
    if (mw > (float)w - SF(36.0f)) mw = (float)w - SF(36.0f);
    float msgH = (g_glassMsg[0] && (g_glassModalKind == GLASS_MODAL_CONFIRM || g_glassModalKind == GLASS_MODAL_INFO)) ? SF(118.0f) : (g_glassMsg[0] ? SF(42.0f) : 0.0f);
    float listH = (g_glassModalKind == GLASS_MODAL_JAM_PREF || g_glassModalKind == GLASS_MODAL_IMPORT_CHOICE) ? ((float)g_glassItemCount * SF(44.0f) + SF(6.0f)) : 0.0f;
    float mh = SF(116.0f) + msgH + listH;
    if (mh > (float)h - SF(36.0f)) mh = (float)h - SF(36.0f);
    float mx = floorf(((float)w - mw) * 0.5f);
    float my = floorf(((float)h - mh) * 0.5f);
    rcGlassBox = (RECT){ (LONG)mx, (LONG)my, (LONG)(mx + mw), (LONG)(my + mh) };

    D2D_FillRoundRect(mx, my, mw, mh, SF(14.0f), glassBg);
    D2D_FillGradientVRounded(mx, my, mw, SF(64.0f), SF(14.0f), D2D_RGBA(38, 82, 215, 0.22f), D2D_RGBA(0, 0, 0, 0.0f));
    D2D_DrawRoundRect(mx, my, mw, mh, SF(14.0f), glassBorder, 1.3f);

    float cy = my + SF(18.0f);
    D2D_DrawText(g_glassTitle, mx + SF(22.0f), cy, mw - SF(44.0f), SF(26.0f),
                 D2D_FONT_H2, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
    cy += SF(32.0f);

    if (g_glassMsg[0]) {
        D2D_DrawTextWrap(g_glassMsg, mx + SF(22.0f), cy, mw - SF(44.0f), msgH,
                         D2D_FONT_SUB, SP_TEXT_SEC, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
        cy += msgH;
    }

    if (g_glassModalKind == GLASS_MODAL_JAM_PREF || g_glassModalKind == GLASS_MODAL_IMPORT_CHOICE) {
        for (int k = 0; k < g_glassItemCount && k < 8; k++) {
            float rx = mx + SF(22.0f), rw = mw - SF(44.0f), rh = SF(38.0f);
            rcGlassItems[k] = (RECT){ (LONG)rx, (LONG)cy, (LONG)(rx + rw), (LONG)(cy + rh) };
            BOOL hov = (g_hotZone == (ZONE_GLASS_MODAL_ITEM_BASE + k));
            BOOL sel = (g_glassModalKind == GLASS_MODAL_JAM_PREF && g_glassItemIds[k] == g_glassSelectedPref);
            D2D_FillRoundRect(rx, cy, rw, rh, SF(9.0f),
                              sel ? SP_GREEN_TINT_HI : (hov ? SP_BG_ACTIVE : SP_BG_CARD));
            D2D_DrawRoundRect(rx, cy, rw, rh, SF(9.0f),
                              (sel || hov) ? SP_GREEN_HOVER : SP_BORDER_HAIR, sel ? 1.5f : 1.0f);
            D2D_DrawText(g_glassItemLabels[k], rx + SF(14.0f), cy, rw - SF(28.0f), rh,
                         D2D_FONT_SUB, (sel || hov) ? SP_TEXT_PRI : SP_TEXT_SEC,
                         DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, TRUE);
            cy += SF(44.0f);
        }
    }

    float btnY = my + mh - SF(50.0f), btnH = SF(34.0f);
    if (g_glassModalKind == GLASS_MODAL_INFO) {
        float btnW = SF(110.0f);
        float b1X = mx + mw - SF(22.0f) - btnW;
        rcGlassBtn1 = (RECT){ (LONG)b1X, (LONG)btnY, (LONG)(b1X + btnW), (LONG)(btnY + btnH) };
        D2D_FillRoundRect(b1X, btnY, btnW, btnH, SF(17.0f), g_hotZone == ZONE_GLASS_MODAL_BTN1 ? SP_GREEN_HOVER : SP_GREEN);
        D2D_DrawText(L"Tamam", b1X, btnY, btnW, btnH, D2D_FONT_MICRO, SP_ON_GREEN, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    } else if (g_glassModalKind == GLASS_MODAL_IMPORT_CHOICE) {
        float btnW = SF(102.0f);
        float b2X = mx + mw - SF(22.0f) - btnW;
        rcGlassBtn2 = (RECT){ (LONG)b2X, (LONG)btnY, (LONG)(b2X + btnW), (LONG)(btnY + btnH) };
        D2D_FillRoundRect(b2X, btnY, btnW, btnH, SF(17.0f), g_hotZone == ZONE_GLASS_MODAL_BTN2 ? SP_BG_ACTIVE : SP_BG_HOVER);
        D2D_DrawText(L"Vazgeç", b2X, btnY, btnW, btnH, D2D_FONT_MICRO, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    } else {
        float btnW = SF(110.0f);
        float b1X = mx + mw - SF(22.0f) - btnW;
        float b2X = b1X - SF(10.0f) - btnW;
        rcGlassBtn2 = (RECT){ (LONG)b2X, (LONG)btnY, (LONG)(b2X + btnW), (LONG)(btnY + btnH) };
        rcGlassBtn1 = (RECT){ (LONG)b1X, (LONG)btnY, (LONG)(b1X + btnW), (LONG)(btnY + btnH) };

        D2D_FillRoundRect(b2X, btnY, btnW, btnH, SF(17.0f), g_hotZone == ZONE_GLASS_MODAL_BTN2 ? SP_BG_ACTIVE : SP_BG_HOVER);
        D2D_DrawText(g_glassModalKind == GLASS_MODAL_CONFIRM ? L"Hayır" : L"Vazgeç", b2X, btnY, btnW, btnH,
                     D2D_FONT_MICRO, SP_TEXT_PRI, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);

        BOOL isDangerConfirm = (g_glassModalKind == GLASS_MODAL_CONFIRM && g_glassConfirmAction == CONFIRM_DELETE_TRACK_DISK);
        BOOL isDangerLightHover = (isDangerConfirm && g_cfg.lightTheme && g_hotZone == ZONE_GLASS_MODAL_BTN1);
        D2D_FillRoundRect(b1X, btnY, btnW, btnH, SF(17.0f),
                          isDangerConfirm ? (g_hotZone == ZONE_GLASS_MODAL_BTN1 ? SP_DANGER_HOV : SP_DANGER)
                                          : (g_hotZone == ZONE_GLASS_MODAL_BTN1 ? SP_GREEN_HOVER : SP_GREEN));
        D2D_DrawText(g_glassModalKind == GLASS_MODAL_CONFIRM ? L"Evet" : L"Kaydet", b1X, btnY, btnW, btnH,
                     D2D_FONT_MICRO, isDangerLightHover ? SP_DANGER : SP_ON_GREEN, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, FALSE);
    }
}

static void RenderWholeUI(HWND hWnd, HDC hPrintDC) {
    RECT rc;
    GetClientRect(hWnd, &rc);
    int w = rc.right, h = rc.bottom;
    if (w <= 0 || h <= 0) return;

    if (!D2D_BeginFrame(hWnd, w, h, hPrintDC)) return;

    D2D_Clear(SP_BG_SHELL);
    RenderTopBar(w);
    RenderSidebar(w, h);

    int gap = GetGapPx();
    int sideW = GetSidebarW(w);
    int topH = GetTopBarH();
    int dockH = GetDockH();

    float cx = (float)(gap + sideW + gap);
    float cy = (float)topH;
    float cw = (float)(w - gap) - cx;
    float ch = (float)(h - dockH) - cy;
    if (cw < SF(120.0f)) cw = SF(120.0f);
    if (ch < SF(120.0f)) ch = SF(120.0f);
    rcContent = (RECT){ (LONG)cx, (LONG)cy, (LONG)(cx + cw), (LONG)(cy + ch) };

    D2D_FillRoundRect(cx, cy, cw, ch, SF(10.0f), SP_BG_SURFACE);

    // Üst yumuşak En Koyu Gece Mavisi stüdyo degrade parlaması
    D2D1_COLOR_F washTop;
    if (g_cfg.lightTheme) {
        washTop = (g_activeView == VIEW_LIBRARY) ? D2D_RGB(221, 230, 252) : D2D_RGB(238, 242, 250);
    } else {
        washTop = (g_activeView == VIEW_LIBRARY)
            ? (Jam_GetState() != JAM_STATE_NONE ? D2D_RGB(14, 28, 68) : D2D_RGB(11, 24, 61))
            : (g_activeView == VIEW_FRIENDS ? D2D_RGB(16, 28, 56) : D2D_RGB(22, 24, 34));
    }
    D2D_FillGradientVRounded(cx, cy, cw, SF(150.0f), SF(10.0f), washTop, SP_BG_SURFACE);
    if (g_cfg.lightTheme) D2D_DrawRoundRect(cx, cy, cw, ch, SF(10.0f), SP_BORDER_HAIR, 1.0f);

    int bannerH = 0;
    RenderContentBanners(cx, cy, cw, &bannerH);

    if (g_activeView == VIEW_LIBRARY)       RenderLibraryView(cx, cy, cw, ch, bannerH);
    else if (g_activeView == VIEW_SEARCH)   RenderSearchView(cx, cy, cw, ch, bannerH);
    else if (g_activeView == VIEW_FRIENDS)  RenderFriendsView(cx, cy, cw, ch, bannerH);
    else                                    RenderSettingsView(cx, cy, cw, ch, bannerH);

    RenderBottomPlayerBar(w, h);
    RenderToastInvite(w, h);
    RenderPlaylistModalOverlay(w, h);
    RenderGlassModalOverlay(w, h);

    D2D_EndFrame();
}

// =============================================================================
// HİT TESTİ VE ETKİLEŞİMLER
// =============================================================================
static int HitTestLibraryTrack(HWND hWnd, POINT pt) {
    (void)hWnd;
    if (g_activeView != VIEW_LIBRARY) return -1;
    int listTop = rcListArea.top;
    int listBot = rcListArea.bottom;
    if (pt.x < rcListArea.left || pt.x > rcListArea.right - S(14) || pt.y < listTop || pt.y >= listBot) {
        return -1;
    }
    int idx = (int)(((float)(pt.y - (listTop + S(4))) + g_scrollPosPx) / (float)GetTrackRowH());
    if (idx < 0 || idx >= GetViewCount()) return -1;
    return idx;
}

static int HitTestSearchYtRow(POINT pt) {
    if (g_activeView != VIEW_SEARCH) return -1;
    if (!PtInRect(&rcListArea, pt)) return -1;
    for (int i = 0; i < g_searchYtShownCount && i < SEARCH_MAX_RESULTS; i++) {
        if (PtInRect(&rcSearchYtRows[i], pt)) return i;
    }
    return -1;
}

static UiZone HitTestZones(POINT pt) {
    if (g_glassModalKind != GLASS_MODAL_NONE) {
        if (rcGlassBtn1.right > 0 && PtInRect(&rcGlassBtn1, pt)) return ZONE_GLASS_MODAL_BTN1;
        if (rcGlassBtn2.right > 0 && PtInRect(&rcGlassBtn2, pt)) return ZONE_GLASS_MODAL_BTN2;
        if (rcGlassBtn3.right > 0 && PtInRect(&rcGlassBtn3, pt)) return ZONE_GLASS_MODAL_BTN3;
        for (int k = 0; k < g_glassItemCount && k < 24; k++) {
            if (rcGlassItems[k].right > 0 && PtInRect(&rcGlassItems[k], pt)) {
                return (UiZone)(ZONE_GLASS_MODAL_ITEM_BASE + k);
            }
        }
        if (rcGlassBox.right > 0 && !PtInRect(&rcGlassBox, pt)) return ZONE_GLASS_MODAL_CLOSE;
        return ZONE_NONE;
    }
    if (g_plPromptMode != 0) {
        if (PtInRect(&rcPlModalSave, pt))   return ZONE_PL_MODAL_SAVE;
        if (PtInRect(&rcPlModalCancel, pt)) return ZONE_PL_MODAL_CANCEL;
        return ZONE_NONE;
    }
    if (Jam_HasPendingInvite()) {
        if (PtInRect(&rcToastAccept, pt)) return ZONE_TOAST_ACCEPT;
        if (PtInRect(&rcToastReject, pt)) return ZONE_TOAST_REJECT;
    }
    if (PtInRect(&rcWinClose, pt))      return ZONE_WIN_CLOSE;
    if (PtInRect(&rcWinMax, pt))        return ZONE_WIN_MAX;
    if (PtInRect(&rcWinMin, pt))        return ZONE_WIN_MIN;
    if (PtInRect(&rcHeaderMenu, pt))    return ZONE_HEADER_MENU;
    if (PtInRect(&rcHeaderFriends, pt)) return ZONE_HEADER_FRIENDS;
    if (g_searchQuery[0] && PtInRect(&rcSearchClear, pt)) return ZONE_SEARCH_CLEAR;
    if (PtInRect(&rcSearchBox, pt))     return ZONE_SEARCH_CAPSULE;

    if (PtInRect(&rcSideToggle, pt))    return ZONE_SIDEBAR_TOGGLE;
    if (PtInRect(&rcNavLib, pt))        return ZONE_NAV_LIB;
    if (PtInRect(&rcNavSearch, pt))     return ZONE_NAV_SEARCH;
    if (PtInRect(&rcNavFriends, pt))    return ZONE_NAV_FRIENDS;
    if (PtInRect(&rcNavSettings, pt))   return ZONE_NAV_SETTINGS;
    if (rcSidePlNewBtn.right > 0 && PtInRect(&rcSidePlNewBtn, pt)) return ZONE_SIDE_PL_NEW;

    if (Jam_GetState() != JAM_STATE_NONE) {
        if (rcJamLeave.right > 0 && PtInRect(&rcJamLeave, pt)) return ZONE_JAM_LEAVE;
        if (rcJamBannerCodeBtn.right > 0 && PtInRect(&rcJamBannerCodeBtn, pt)) return ZONE_JAM_COPY_CODE;
        if (rcJamMissingBtn.right > 0 && PtInRect(&rcJamMissingBtn, pt)) return ZONE_JAM_MISSING_DL;
    }
    if (g_dlMode != DL_BANNER_NONE) {
        if (rcDlCancel.right > 0 && PtInRect(&rcDlCancel, pt)) return ZONE_DL_CANCEL;
        if (rcDlPauseResume.right > 0 && PtInRect(&rcDlPauseResume, pt)) return ZONE_DL_PAUSE_RESUME;
    }

    if (g_activeView == VIEW_LIBRARY) {
        if (rcMultiDownloadSelected.right > 0 && PtInRect(&rcMultiDownloadSelected, pt)) return ZONE_MULTI_DOWNLOAD_SELECTED;
        if (rcMultiAddPlBtn.right > 0  && PtInRect(&rcMultiAddPlBtn, pt))  return ZONE_MULTI_ADD_PL;
        if (rcMultiRemoveBtn.right > 0 && PtInRect(&rcMultiRemoveBtn, pt)) return ZONE_MULTI_REMOVE;
        if (rcMultiExitBtn.right > 0   && PtInRect(&rcMultiExitBtn, pt))   return ZONE_MULTI_EXIT;
        if (rcHeroPlay.right > 0      && PtInRect(&rcHeroPlay, pt))      return ZONE_HERO_PLAY;
        if (rcHeroShuffle.right > 0   && PtInRect(&rcHeroShuffle, pt))   return ZONE_HERO_SHUFFLE;
        if (rcHeaderDownloadAll.right > 0 && PtInRect(&rcHeaderDownloadAll, pt)) return ZONE_HEADER_DOWNLOAD_ALL;
        if (rcPlRenameBtn.right > 0   && PtInRect(&rcPlRenameBtn, pt))   return ZONE_PL_RENAME;
        if (rcPlDeleteBtn.right > 0   && PtInRect(&rcPlDeleteBtn, pt))   return ZONE_PL_DELETE;
        if (rcPlChipAll.right > 0     && PtInRect(&rcPlChipAll, pt))     return ZONE_PL_CHIP_ALL;
        if (rcPlNewBtn.right > 0      && PtInRect(&rcPlNewBtn, pt))      return ZONE_PL_NEW;
        if (rcLibEmptyFolder.right > 0 && PtInRect(&rcLibEmptyFolder, pt)) return ZONE_LIB_EMPTY_FOLDER;
        if (rcLibEmptySearch.right > 0 && PtInRect(&rcLibEmptySearch, pt)) return ZONE_LIB_EMPTY_SEARCH;
        for (int k = 0; k < 64; k++) {
            if (rcTrackRowDlBtns[k].right > 0 && PtInRect(&rcTrackRowDlBtns[k], pt)) {
                return (UiZone)(ZONE_ROW_DL_BASE + k);
            }
        }
    } else if (g_activeView == VIEW_SEARCH) {
        if (PtInRect(&rcSearchFolderBtn, pt)) return ZONE_SEARCH_CHOOSE_FOLDER;
        if (rcSearchHistoryClear.right > 0 && PtInRect(&rcSearchHistoryClear, pt)) return ZONE_SEARCH_HISTORY_CLEAR;
        for (int hi = 0; hi < g_drawnSearchHistCount && hi < 15; hi++) {
            if (rcSearchHistoryDels[hi].right > 0 && PtInRect(&rcSearchHistoryDels[hi], pt)) {
                return (UiZone)(ZONE_SEARCH_HIST_DEL_BASE + hi);
            }
            if (rcSearchHistoryItems[hi].right > 0 && PtInRect(&rcSearchHistoryItems[hi], pt)) {
                return (UiZone)(ZONE_SEARCH_HIST_ITEM_BASE + hi);
            }
        }
        if (rcSearchRowPauseBtn.right > 0 && PtInRect(&rcSearchRowPauseBtn, pt)) return ZONE_SEARCH_ROW_PAUSE;
        if (rcSearchRowCancelBtn.right > 0 && PtInRect(&rcSearchRowCancelBtn, pt)) return ZONE_SEARCH_ROW_CANCEL;
    } else if (g_activeView == VIEW_FRIENDS) {
        if (PtInRect(&rcFriendsRefresh, pt)) return ZONE_FRIENDS_REFRESH;
        if (PtInRect(&rcListArea, pt)) {
            if (PtInRect(&rcEditName, pt))       return ZONE_EDIT_NAME;
            if (PtInRect(&rcCopyTag, pt))        return ZONE_COPY_TAG;
            if (PtInRect(&rcFriendsTab0, pt))    return ZONE_FTAB0;
            if (PtInRect(&rcFriendsTab1, pt))    return ZONE_FTAB1;
            if (PtInRect(&rcFriendsTab2, pt))    return ZONE_FTAB2;
            if (rcJamStartRoomBtn.right > 0 && PtInRect(&rcJamStartRoomBtn, pt)) return ZONE_JAM_START_ROOM;
            if (rcJamCopyCodeBtn.right > 0  && PtInRect(&rcJamCopyCodeBtn, pt))  return ZONE_JAM_COPY_CODE;
            if (rcJamCodeJoinBtn.right > 0  && PtInRect(&rcJamCodeJoinBtn, pt))  return ZONE_JAM_CODE_JOIN;
            if (rcJamCardLeaveBtn.right > 0 && PtInRect(&rcJamCardLeaveBtn, pt)) return ZONE_JAM_CARD_LEAVE;
            if (rcFriendSendBtn.right > 0   && PtInRect(&rcFriendSendBtn, pt))   return ZONE_FRIEND_SEND;
            if (g_friendsTab == FRIENDS_TAB_LIST) {
                for (int fi = 0; fi < Friends_GetFriendCount() && fi < MAX_FRIENDS; fi++) {
                    if (rcFriendGearBtns[fi].right > 0 && PtInRect(&rcFriendGearBtns[fi], pt)) {
                        return (UiZone)(ZONE_FRIEND_GEAR_BASE + fi);
                    }
                }
            }
        }
    } else if (g_activeView == VIEW_SETTINGS) {
        if (PtInRect(&rcSettingsBack, pt))   return ZONE_SETTINGS_BACK;
        if (PtInRect(&rcSetThemeDark, pt))   return ZONE_SETTINGS_THEME_DARK;
        if (PtInRect(&rcSetThemeLight, pt))  return ZONE_SETTINGS_THEME_LIGHT;
        if (PtInRect(&rcSetSideWide, pt))    return ZONE_SETTINGS_SIDEBAR_WIDE;
        if (PtInRect(&rcSetSideRail, pt))    return ZONE_SETTINGS_SIDEBAR_RAIL;
        if (rcSetSyncGen.right > 0     && PtInRect(&rcSetSyncGen, pt))     return ZONE_SETTINGS_SYNC_GEN;
        if (rcSetSyncJoin.right > 0    && PtInRect(&rcSetSyncJoin, pt))    return ZONE_SETTINGS_SYNC_JOIN;
        if (rcSetSyncCopy.right > 0    && PtInRect(&rcSetSyncCopy, pt))    return ZONE_SETTINGS_SYNC_COPY;
        if (rcSetSyncUnpair.right > 0  && PtInRect(&rcSetSyncUnpair, pt))  return ZONE_SETTINGS_SYNC_UNPAIR;
        if (rcSetSyncAutoOn.right > 0  && PtInRect(&rcSetSyncAutoOn, pt))  return ZONE_SETTINGS_SYNC_AUTO_ON;
        if (rcSetSyncAutoOff.right > 0 && PtInRect(&rcSetSyncAutoOff, pt)) return ZONE_SETTINGS_SYNC_AUTO_OFF;
        if (PtInRect(&rcSetFolder, pt))        return ZONE_SETTINGS_FOLDER;
        if (PtInRect(&rcSetSpotifyImport, pt)) return ZONE_SETTINGS_SPOTIFY_IMPORT;
        if (PtInRect(&rcSetImport, pt))        return ZONE_SETTINGS_IMPORT;
        if (PtInRect(&rcSetExport, pt))      return ZONE_SETTINGS_EXPORT;
        if (PtInRect(&rcSetClear, pt))       return ZONE_SETTINGS_CLEAR;
        if (PtInRect(&rcSetUpdate, pt))      return ZONE_SETTINGS_UPDATE;
    }

    if (PtInRect(&rcPlay, pt))    return ZONE_PLAY;
    if (PtInRect(&rcPrev, pt))    return ZONE_PREV;
    if (PtInRect(&rcNext, pt))    return ZONE_NEXT;
    if (PtInRect(&rcShuffle, pt)) return ZONE_SHUFFLE;
    if (PtInRect(&rcRepeat, pt))  return ZONE_REPEAT;
    if (PtInRect(&rcSpeaker, pt)) return ZONE_SPEAKER;
    if (PtInRect(&rcSeekHit, pt)) return ZONE_SEEK;
    if (PtInRect(&rcVolHit, pt))  return ZONE_VOL;
    return ZONE_NONE;
}

static void TogglePlayPauseAction(void) {
    if (Player_IsPlaying()) {
        Player_Pause();
        SyncLocalTrackToFriends();
        if (Jam_IsActive()) Jam_BroadcastPause(Player_GetPositionMs());
    } else {
        if (g_currentTrack >= 0 || (g_onlineStream.active && !g_onlineStream.loading)) {
            Player_Play();
            SyncLocalTrackToFriends();
            if (Jam_IsActive()) Jam_BroadcastResume(Player_GetPositionMs());
        } else if (g_onlineStream.active && g_onlineStream.loading) {
            return;
        } else if (GetViewCount() > 0) {
            int startIdx = (g_selectedTrack >= 0 && FindViewPosForGlobal(g_selectedTrack) >= 0)
                ? g_selectedTrack : GetViewGlobalIdx(0);
            PlayTrack(startIdx);
        } else if (Playlist_Count() > 0) {
            PlayTrack(0);
        }
    }
    InvalidateRect(g_hWnd, NULL, FALSE);
}

static void ShowMultiSelectPlaylistMenu(HWND hWnd, POINT clientPt) {
    g_plPendingAddMulti = TRUE;
    g_plPendingAddTrackGlobal = -1;
    OpenGlassAddPlMenu(hWnd, clientPt, NULL, FALSE);
}

static void ShowTrackContextMenu(HWND hWnd, int dispIdx, POINT clientPt) {
    int globalIdx = GetViewGlobalIdx(dispIdx);
    if (globalIdx < 0) return;
    g_selectedTrack = globalIdx;
    g_plPendingAddTrackGlobal = globalIdx;
    g_plPendingAddMulti = FALSE;
    InvalidateRect(hWnd, NULL, FALSE);

    const PlaylistItem *it = Playlist_Get(globalIdx);
    BOOL isOnline = (it && Playlist_IsOnlineKey(it->filePath));

    CloseGlassModal(NULL);
    g_glassModalKind = GLASS_MODAL_MENU_TRACK;
    g_glassMenuAnchor = clientPt;
    wcsncpy(g_glassTitle, (it && it->title[0]) ? it->title : L"Parça İşlemleri", 127);
    g_glassTitle[127] = L'\0';
    g_glassItemCount = 0;

    wcscpy(g_glassItemLabels[g_glassItemCount], L"Şimdi Çal"); g_glassItemIds[g_glassItemCount++] = IDM_CTX_PLAY;
    if (isOnline) {
        wcscpy(g_glassItemLabels[g_glassItemCount], L"Bilgisayara İndir"); g_glassItemIds[g_glassItemCount++] = IDM_CTX_DOWNLOAD_ONLINE;
    }
    wcscpy(g_glassItemLabels[g_glassItemCount], L"Çalma Listesine Ekle  →"); g_glassItemIds[g_glassItemCount++] = -1001;
    if (g_activePlaylistId[0]) {
        wcscpy(g_glassItemLabels[g_glassItemCount], L"Bu Çalma Listesinden Çıkar"); g_glassItemIds[g_glassItemCount++] = IDM_CTX_PL_REMOVE_ITEM;
    }
    wcscpy(g_glassItemLabels[g_glassItemCount], L"Birden Fazla Seç"); g_glassItemIds[g_glassItemCount++] = IDM_CTX_MULTI_SELECT;
    if (!isOnline) {
        wcscpy(g_glassItemLabels[g_glassItemCount], L"Dosya Konumunu Aç"); g_glassItemIds[g_glassItemCount++] = IDM_CTX_OPEN_FOLDER;
        wcscpy(g_glassItemLabels[g_glassItemCount], L"Kitaplıktan Kaldır");  g_glassItemIds[g_glassItemCount++] = IDM_CTX_REMOVE;
        wcscpy(g_glassItemLabels[g_glassItemCount], L"Cihazdan Sil");        g_glassItemIds[g_glassItemCount++] = IDM_CTX_DELETE_DISK;
    }
    UpdateEditLayout(hWnd);
    InvalidateRect(hWnd, NULL, FALSE);
}

static void ExecuteDeleteTrackFromDisk(HWND hWnd, int trackIdx) {
    if (trackIdx < 0 || trackIdx >= Playlist_Count()) return;
    const PlaylistItem *it = Playlist_Get(trackIdx);
    if (!it || !it->filePath[0]) return;
    wchar_t delPath[MAX_PATH];
    wcsncpy(delPath, it->filePath, MAX_PATH - 1);
    delPath[MAX_PATH - 1] = L'\0';
    if (trackIdx == g_currentTrack) {
        Player_Stop(); ReleasePlayingBitmap(); g_currentTrack = -1;
    } else if (g_currentTrack > trackIdx) {
        g_currentTrack--;
    }
    Playlist_Remove(trackIdx);
    RemoveHiddenTrackPath(delPath);
    UserPlaylists_RemovePathEverywhere(delPath);
    UserPlaylists_Save(L"user_playlists.json");
    DeleteFileW(delPath);
    SavePlaylistPersistence();
    if (g_selectedTrack >= Playlist_Count()) g_selectedTrack = Playlist_Count() - 1;
    SyncLocalTrackToFriends();
    ApplyFilter(g_searchQuery);
    if (hWnd) InvalidateRect(hWnd, NULL, FALSE);
}

static void CompleteSpotifyOrJsonImport(HWND hWnd, BOOL downloadMissing) {
    SpotifyFetchedPayload *sp = g_glassSpotifyPayload;
    g_glassSpotifyPayload = NULL;
    wchar_t jsonPath[MAX_PATH];
    wcsncpy(jsonPath, g_glassExtraStr, MAX_PATH - 1);
    jsonPath[MAX_PATH - 1] = L'\0';
    CloseGlassModal(hWnd);

    if (sp) {
        const wchar_t *plName = sp->playlistName[0] ? sp->playlistName : L"Spotify Listesi";
        wchar_t newPlId[48] = {0};
        int plIdx = UserPlaylists_Create(plName, newPlId, 48);
        if (plIdx >= 0) {
            for (int i = 0; i < sp->trackCount; i++) {
                wchar_t fullTitle[384];
                if (sp->tracks[i].artist[0]) _snwprintf(fullTitle, 383, L"%ls - %ls", sp->tracks[i].artist, sp->tracks[i].title);
                else _snwprintf(fullTitle, 383, L"%ls", sp->tracks[i].title);
                fullTitle[383] = L'\0';

                int found = Playlist_FindBestMatch(fullTitle, NULL);
                if (found >= 0) {
                    const PlaylistItem *loc = Playlist_Get(found);
                    if (loc) UserPlaylists_AddTrack(plIdx, loc->filePath);
                } else {
                    wchar_t spKey[MAX_PATH] = {0};
                    Playlist_FormatOnlineSpKey(sp->tracks[i].artist, sp->tracks[i].title, spKey, MAX_PATH);
                    if (spKey[0]) UserPlaylists_AddTrack(plIdx, spKey);
                }
            }
            UserPlaylists_Save(L"user_playlists.json");
            SwitchView(VIEW_LIBRARY, FALSE);
            SelectActivePlaylistById(newPlId);

            if (downloadMissing) {
                EnqueuePlaylistAkisTracks(plIdx, FALSE);
            } else {
                for (int k = 0; k < sp->trackCount && k < 2; k++) {
                    wchar_t q[384];
                    if (sp->tracks[k].artist[0]) _snwprintf(q, 383, L"%ls - %ls", sp->tracks[k].artist, sp->tracks[k].title);
                    else _snwprintf(q, 383, L"%ls", sp->tracks[k].title);
                    q[383] = L'\0';
                    Innertube_PrefetchSearchTitleAsync(q);
                }
                g_dlMode = DL_BANNER_SINGLE;
                g_dlPercent = 100;
                wcscpy(g_dlHeadline, L"SPOTIFY LİSTESİ EKLENDİ (İNDİRMEDEN)");
                _snwprintf(g_dlSubline, 255, L"'%ls' • %d parça eklendi, tıklayınca anında çalar", plName, sp->trackCount);
                g_dlSubline[255] = L'\0';
                g_dlFinishHideTick = GetTickCount() + 4000;
                UpdateTimerSchedule(hWnd);
            }
        }
        free(sp);
    } else if (jsonPath[0]) {
        wchar_t firstPlId[48] = {0};
        int imported = UserPlaylists_ImportJsonFile(jsonPath, TRUE, firstPlId, 48);
        if (imported <= 0) {
            OpenGlassInfo(hWnd, L"Çalma Listesi İçe Aktarma", L"JSON çalma listesi okunamadı veya geçerli bir parça bulunamadı.");
            return;
        }
        UserPlaylists_Save(L"user_playlists.json");
        SwitchView(VIEW_LIBRARY, FALSE);
        if (firstPlId[0]) SelectActivePlaylistById(firstPlId);
        int plIdx = firstPlId[0] ? UserPlaylists_FindById(firstPlId) : -1;
        if (downloadMissing && plIdx >= 0) {
            EnqueuePlaylistAkisTracks(plIdx, FALSE);
        } else {
            g_dlMode = DL_BANNER_PLAYLIST;
            g_dlPercent = 100;
            wcscpy(g_dlHeadline, L"JSON ÇALMA LİSTESİ EKLENDİ");
            _snwprintf(g_dlSubline, 255, L"%d liste içe aktarıldı • İstersen sonradan indirebilirsin", imported);
            g_dlSubline[255] = L'\0';
            g_dlFinishHideTick = GetTickCount() + 3500;
            UpdateTimerSchedule(hWnd);
        }
    }
    if (hWnd) InvalidateRect(hWnd, NULL, FALSE);
}

static void ExecuteGlassModalDecision(HWND hWnd, UiZone hit) {
    GlassModalKind kind = g_glassModalKind;
    if (kind == GLASS_MODAL_NONE) return;

    if (kind == GLASS_MODAL_INFO) {
        CloseGlassModal(hWnd);
        return;
    }

    if (kind == GLASS_MODAL_CONFIRM) {
        if (hit == ZONE_GLASS_MODAL_BTN1) {
            GlassConfirmAction act = g_glassConfirmAction;
            wchar_t extraStr[MAX_PATH], urlCopy[512];
            int extraInt = g_glassExtraInt;
            wcsncpy(extraStr, g_glassExtraStr, MAX_PATH - 1); extraStr[MAX_PATH - 1] = L'\0';
            wcsncpy(urlCopy, g_glassUpdateUrl, 511); urlCopy[511] = L'\0';
            CloseGlassModal(hWnd);

            if (act == CONFIRM_INITIAL_SYNC) {
                int pubCount = DeviceSync_EnableInitialLibrarySync();
                g_dlMode = DL_BANNER_SINGLE;
                g_dlPercent = 100;
                wcscpy(g_dlHeadline, L"MEVCUT LİSTE EŞİTLEMESİ BAŞLATILDI");
                _snwprintf(g_dlSubline, 255, L"%d yerel parça paylaşıldı • Eksikler otomatik inecek", pubCount);
                g_dlSubline[255] = L'\0';
                g_dlFinishHideTick = GetTickCount() + 4500;
                UpdateTimerSchedule(hWnd);
            } else if (act == CONFIRM_DELETE_TRACK_DISK) {
                ExecuteDeleteTrackFromDisk(hWnd, extraInt);
            } else if (act == CONFIRM_DELETE_PLAYLIST) {
                UserPlaylists_Delete(extraInt);
                UserPlaylists_Save(L"user_playlists.json");
                SelectActivePlaylistById(L"");
            } else if (act == CONFIRM_REMOVE_FRIEND) {
                Friends_Remove(extraStr);
                ClampScrollTargets(hWnd); UpdateEditLayout(hWnd);
            } else if (act == CONFIRM_UNPAIR_DEVICE) {
                DeviceSync_Unpair();
                g_cfg.syncCode[0] = L'\0';
                g_cfg.syncPairedAt = 0;
                Config_Save(&g_cfg, L"config.json");
            } else if (act == CONFIRM_UPDATE_AVAILABLE) {
                g_dlMode = DL_BANNER_UPDATE; g_dlFinishHideTick = 0; g_dlPercent = 0;
                wcscpy(g_dlHeadline, L"AURNS GÜNCELLENİYOR");
                wcscpy(g_dlSubline, L"Yeni sürüm paketi indiriliyor...");
                Updater_StartUpdateAsync(hWnd, urlCopy);
            }
            if (hWnd) InvalidateRect(hWnd, NULL, FALSE);
        } else if (hit == ZONE_GLASS_MODAL_BTN2 || hit == ZONE_GLASS_MODAL_CLOSE) {
            CloseGlassModal(hWnd);
        }
        return;
    }

    if (kind == GLASS_MODAL_JAM_PREF) {
        if (hit >= ZONE_GLASS_MODAL_ITEM_BASE && hit < ZONE_GLASS_MODAL_ITEM_BASE + g_glassItemCount) {
            int k = (int)(hit - ZONE_GLASS_MODAL_ITEM_BASE);
            g_glassSelectedPref = g_glassItemIds[k];
            if (hWnd) InvalidateRect(hWnd, NULL, FALSE);
            return;
        }
        if (hit == ZONE_GLASS_MODAL_BTN2 || hit == ZONE_GLASS_MODAL_CLOSE) {
            BOOL wasRuntimeAsk = g_glassIsJamRuntimeAsk;
            CloseGlassModal(hWnd);
            if (wasRuntimeAsk) {
                g_jamSessionPrefOverride = FRIEND_JAM_PREF_STREAM;
                g_jamSessionAskShown = TRUE;
                if (g_jamPendingSyncAfterAsk.valid) {
                    JamRemoteSync tmp = g_jamPendingSyncAfterAsk;
                    memset(&g_jamPendingSyncAfterAsk, 0, sizeof(g_jamPendingSyncAfterAsk));
                    ApplyRemoteJamSync(&tmp);
                }
            }
            return;
        }
        if (hit == ZONE_GLASS_MODAL_BTN1) {
            int pref = (g_glassSelectedPref >= FRIEND_JAM_PREF_ASK && g_glassSelectedPref <= FRIEND_JAM_PREF_DOWNLOAD_TEMP)
                ? g_glassSelectedPref : FRIEND_JAM_PREF_ASK;
            wchar_t tagCopy[MAX_PATH];
            wcsncpy(tagCopy, g_glassExtraStr, MAX_PATH - 1); tagCopy[MAX_PATH - 1] = L'\0';
            BOOL isAccept = g_glassIsAcceptFlow;
            BOOL isSend = g_glassIsJamSendFlow;
            BOOL isRuntime = g_glassIsJamRuntimeAsk;
            CloseGlassModal(hWnd);

            if (isRuntime) {
                g_jamSessionPrefOverride = pref;
                g_jamSessionAskShown = TRUE;
                if (g_jamPendingSyncAfterAsk.valid) {
                    JamRemoteSync tmp = g_jamPendingSyncAfterAsk;
                    memset(&g_jamPendingSyncAfterAsk, 0, sizeof(g_jamPendingSyncAfterAsk));
                    ApplyRemoteJamSync(&tmp);
                }
            } else if (isAccept) {
                Friends_AcceptRequest(tagCopy);
                Friends_SetJamPref(tagCopy, pref);
                g_friendsTab = FRIENDS_TAB_LIST;
                ClampScrollTargets(hWnd); UpdateEditLayout(hWnd);
            } else if (isSend) {
                Friends_SetPendingJamPref(tagCopy, pref);
                TriggerPendingFriendRequestSend(hWnd, tagCopy);
            } else {
                Friends_SetJamPref(tagCopy, pref);
                if (Jam_IsActive() && g_jamPeerTag[0] && Friends_SameUserTag(g_jamPeerTag, tagCopy)) {
                    g_jamSessionPrefOverride = (pref == FRIEND_JAM_PREF_ASK) ? -1 : pref;
                }
            }
            if (hWnd) InvalidateRect(hWnd, NULL, FALSE);
        }
        return;
    }

    if (kind == GLASS_MODAL_IMPORT_CHOICE) {
        if (hit == ZONE_GLASS_MODAL_ITEM_BASE) {
            CompleteSpotifyOrJsonImport(hWnd, TRUE);
        } else if (hit == ZONE_GLASS_MODAL_ITEM_BASE + 1) {
            CompleteSpotifyOrJsonImport(hWnd, FALSE);
        } else if (hit == ZONE_GLASS_MODAL_BTN2 || hit == ZONE_GLASS_MODAL_CLOSE) {
            CloseGlassModal(hWnd);
        }
        return;
    }

    // GLASS_MODAL_MENU_*
    if (hit == ZONE_GLASS_MODAL_CLOSE) {
        CloseGlassModal(hWnd);
        return;
    }
    if (hit >= ZONE_GLASS_MODAL_ITEM_BASE && hit < ZONE_GLASS_MODAL_ITEM_BASE + g_glassItemCount) {
        int k = (int)(hit - ZONE_GLASS_MODAL_ITEM_BASE);
        int cmd = g_glassItemIds[k];
        if (kind == GLASS_MODAL_MENU_TRACK) {
            if (cmd == -1001) {
                POINT anchor = g_glassMenuAnchor;
                const PlaylistItem *it = (g_selectedTrack >= 0) ? Playlist_Get(g_selectedTrack) : NULL;
                wchar_t checkPath[MAX_PATH] = {0};
                if (it && it->filePath[0]) wcsncpy(checkPath, it->filePath, MAX_PATH - 1);
                OpenGlassAddPlMenu(hWnd, anchor, checkPath, FALSE);
                return;
            }
            CloseGlassModal(hWnd);
            SendMessageW(hWnd, WM_COMMAND, (WPARAM)cmd, 0);
        } else if (kind == GLASS_MODAL_MENU_ADD_PL) {
            BOOL isSearchOnline = g_glassAddPlIsSearchOnline;
            CloseGlassModal(hWnd);
            if (isSearchOnline) {
                if (cmd == IDM_CTX_PL_ADD_NEW) {
                    OpenPlaylistPromptModal(hWnd, 6, -1, L"");
                } else if (cmd >= IDM_CTX_PL_ADD_BASE && cmd <= IDM_CTX_PL_ADD_MAX) {
                    int plIdx = cmd - IDM_CTX_PL_ADD_BASE;
                    const UserPlaylist *pl = UserPlaylists_Get(plIdx);
                    if (pl && g_plPendingOnlineKey[0]) {
                        UserPlaylists_AddTrack(plIdx, g_plPendingOnlineKey);
                        UserPlaylists_Save(L"user_playlists.json");
                        RebuildActivePlaylistView();
                        g_dlMode = DL_BANNER_SINGLE; g_dlPercent = 100;
                        wcscpy(g_dlHeadline, L"ÇALMA LİSTESİNE EKLENDİ (İNDİRMEDEN)");
                        _snwprintf(g_dlSubline, 255, L"'%ls' listesine eklendi • Tıklayınca anında çalar", pl->name);
                        g_dlSubline[255] = L'\0';
                        g_dlFinishHideTick = GetTickCount() + 2800;
                        UpdateTimerSchedule(hWnd);
                        InvalidateRect(hWnd, NULL, FALSE);
                    }
                    g_plPendingOnlineKey[0] = L'\0';
                }
            } else {
                SendMessageW(hWnd, WM_COMMAND, (WPARAM)cmd, 0);
            }
        } else if (kind == GLASS_MODAL_MENU_EXPORT) {
            CloseGlassModal(hWnd);
            DoExportChosenPlaylist(hWnd, cmd);
        }
    }
}

// =============================================================================
// ANA PENCERE MESAJ DÖNGÜSÜ
// =============================================================================
static int RescanFolderAndPromoteNewTracks(const wchar_t *folder, BOOL scrollIfLibrary) {
    if (!folder || !folder[0]) return 0;
    int oldCount = Playlist_Count();
    Playlist_ScanFolder(folder);
    int newCount = Playlist_Count();
    if (newCount <= oldCount) return 0;

    int addedCount = newCount - oldCount;
    for (int i = 0; i < addedCount; i++) {
        const PlaylistItem *addedIt = Playlist_Get(oldCount + i);
        if (addedIt) RemoveHiddenTrackPath(addedIt->filePath);
        Playlist_Move(oldCount + i, 0);
    }
    if (g_currentTrack >= 0) g_currentTrack += addedCount;
    g_selectedTrack = 0;
    if (scrollIfLibrary && g_activeView == VIEW_LIBRARY) g_scrollTargetPx = 0.0f;
    SavePlaylistPersistence();
    return addedCount;
}

static void StepTrackPrev(HWND hWnd) {
    if (g_onlineStream.active) {
        int prevYt = g_onlineStream.searchIdx - 1;
        if (prevYt >= 0 && prevYt < SearchEngine_GetCount()) {
            HandleSearchYtDirectPlay(hWnd, prevYt);
            return;
        }
    }
    int p = FindPrevInActiveView(g_currentTrack);
    if (p >= 0) { PlayTrack(p); ScrollTrackIntoView(p); }
}

static void StepTrackNext(HWND hWnd) {
    if (g_onlineStream.active) {
        int nextYt = g_onlineStream.searchIdx + 1;
        if (nextYt >= 0 && nextYt < SearchEngine_GetCount()) {
            HandleSearchYtDirectPlay(hWnd, nextYt);
            return;
        }
    }
    int n = FindNextInActiveView(g_currentTrack, g_cfg.shuffle, g_cfg.repeat == 2 ? 1 : g_cfg.repeat);
    if (n >= 0) { PlayTrack(n); ScrollTrackIntoView(n); }
}

static BOOL g_wantIdleTrim = FALSE;

static LRESULT CALLBACK MainWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_MOUSEMOVE || msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP ||
        msg == WM_MOUSEWHEEL || msg == WM_KEYDOWN || msg == WM_RBUTTONUP) {
        g_lastInputTick = GetTickCount();
        if (msg != WM_MOUSEMOVE) SetTimer(hWnd, IDT_IDLE_TRIM, 1500, NULL);
    }

    switch (msg) {
        case WM_NCCALCSIZE: {
            if (wParam == TRUE) {
                if (IsZoomed(hWnd)) {
                    NCCALCSIZE_PARAMS *ncp = (NCCALCSIZE_PARAMS*)lParam;
                    HMONITOR hm = MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST);
                    MONITORINFO mi;
                    mi.cbSize = sizeof(mi);
                    if (GetMonitorInfoW(hm, &mi)) ncp->rgrc[0] = mi.rcWork;
                }
                return 0;
            }
            break;
        }

        case WM_NCACTIVATE: {
            if (!IsIconic(hWnd)) return TRUE;
            break;
        }

        case WM_NCHITTEST: {
            POINT scr = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
            POINT pt = scr;
            ScreenToClient(hWnd, &pt);
            RECT rc;
            GetClientRect(hWnd, &rc);

            if (!IsZoomed(hWnd)) {
                int b = S(6);
                BOOL left   = pt.x < b;
                BOOL right  = pt.x >= rc.right - b;
                BOOL top    = pt.y < b;
                BOOL bottom = pt.y >= rc.bottom - b;
                if (top && left)     return HTTOPLEFT;
                if (top && right)    return HTTOPRIGHT;
                if (bottom && left)  return HTBOTTOMLEFT;
                if (bottom && right) return HTBOTTOMRIGHT;
                if (left)   return HTLEFT;
                if (right)  return HTRIGHT;
                if (top)    return HTTOP;
                if (bottom) return HTBOTTOM;
            }
            if (pt.y >= 0 && pt.y < GetTopBarH()) {
                if (PtInRect(&rcWinMin, pt) || PtInRect(&rcWinMax, pt) || PtInRect(&rcWinClose, pt) ||
                    PtInRect(&rcHeaderMenu, pt) || PtInRect(&rcHeaderFriends, pt) || PtInRect(&rcSearchBox, pt)) {
                    return HTCLIENT;
                }
                return HTCAPTION;
            }
            return HTCLIENT;
        }

        case WM_CREATE: {
            g_hWnd = hWnd;
            InitializeCriticalSection(&g_plDlCs);
            g_plDlCsReady = TRUE;
            DlControl_Init(&g_plDlCtrl);

            BOOL useDark = TRUE;
            DwmSetWindowAttribute(hWnd, 20, &useDark, sizeof(useDark));
            DwmSetWindowAttribute(hWnd, 19, &useDark, sizeof(useDark));
            DWORD cornerPref = 2; // DWMWCP_ROUND
            DwmSetWindowAttribute(hWnd, 33, &cornerPref, sizeof(cornerPref));
            MARGINS dwmMargins = { 0, 0, 0, 1 };
            DwmExtendFrameIntoClientArea(hWnd, &dwmMargins);
            SetWindowPos(hWnd, NULL, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

            typedef UINT(WINAPI *GetDpiForWindowProc)(HWND);
            GetDpiForWindowProc pGetDpi = (GetDpiForWindowProc)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow");
            int dpi = pGetDpi ? (int)pGetDpi(hWnd) : 96;
            if (dpi <= 0) dpi = 96;

            InitEditFont(dpi);
            D2D_Init(hWnd, dpi);

            g_hBrSearchBg    = CreateSolidBrush(GDI_COL_SEARCH_BG);
            g_hBrCardInputBg = CreateSolidBrush(GDI_COL_CARD_INPUT_BG);

            g_hSearchEdit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                            0, 0, 0, 0, hWnd, (HMENU)IDC_HEADER_SEARCH, GetModuleHandle(NULL), NULL);
            SendMessageW(g_hSearchEdit, WM_SETFONT, (WPARAM)g_hEditFont, TRUE);
            g_oldSearchEditProc = (WNDPROC)SetWindowLongPtrW(g_hSearchEdit, GWLP_WNDPROC, (LONG_PTR)SearchBoxSubclassProc);

            g_hFriendAddEdit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL,
                                               0, 0, 0, 0, hWnd, (HMENU)IDC_FRIEND_ADD_EDIT, GetModuleHandle(NULL), NULL);
            SendMessageW(g_hFriendAddEdit, WM_SETFONT, (WPARAM)g_hEditFont, TRUE);
            g_oldFriendAddEditProc = (WNDPROC)SetWindowLongPtrW(g_hFriendAddEdit, GWLP_WNDPROC, (LONG_PTR)FriendEditSubclassProc);

            g_hNameEdit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL,
                                          0, 0, 0, 0, hWnd, (HMENU)IDC_MY_NAME_EDIT, GetModuleHandle(NULL), NULL);
            SendMessageW(g_hNameEdit, WM_SETFONT, (WPARAM)g_hEditFont, TRUE);
            g_oldNameEditProc = (WNDPROC)SetWindowLongPtrW(g_hNameEdit, GWLP_WNDPROC, (LONG_PTR)NameEditSubclassProc);

            g_hRoomJoinEdit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL,
                                              0, 0, 0, 0, hWnd, (HMENU)IDC_ROOM_JOIN_EDIT, GetModuleHandle(NULL), NULL);
            SendMessageW(g_hRoomJoinEdit, WM_SETFONT, (WPARAM)g_hEditFont, TRUE);
            g_oldRoomJoinEditProc = (WNDPROC)SetWindowLongPtrW(g_hRoomJoinEdit, GWLP_WNDPROC, (LONG_PTR)RoomJoinEditSubclassProc);

            g_hPlPromptEdit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL,
                                              0, 0, 0, 0, hWnd, (HMENU)IDC_PL_PROMPT_EDIT, GetModuleHandle(NULL), NULL);
            SendMessageW(g_hPlPromptEdit, WM_SETFONT, (WPARAM)g_hEditFont, TRUE);
            g_oldPlPromptEditProc = (WNDPROC)SetWindowLongPtrW(g_hPlPromptEdit, GWLP_WNDPROC, (LONG_PTR)PlPromptEditSubclassProc);

            Player_Init(hWnd);
            Playlist_Init();
            UserPlaylists_Init();
            UserPlaylists_Load(L"user_playlists.json");
            Jam_Init();
            Config_Load(&g_cfg, L"config.json");
            ApplyThemeResources(hWnd);
            Player_SetVolume(g_cfg.volume);
            if (g_cfg.volume > 0) g_preMuteVol = g_cfg.volume;
            SearchEngine_Init(hWnd, g_cfg.lastFolder);
            SearchHistory_Init();
            SearchHistory_Load(NULL);

            DragAcceptFiles(hWnd, TRUE);
            PostMessageW(hWnd, WM_APP_POST_INIT, 0, 0);
            return 0;
        }

        case WM_APP_POST_INIT: {
            Friends_Init();
            DeviceSync_Init(g_cfg.syncCode, g_cfg.syncAutoDownload, g_cfg.syncPairedAt);
            // KESİN HAFİFLİK: Cihaz eşitleme kodu yoksa açılışta SIFIR ağ soketi / SIFIR arka plan iş parçacığı!
            if (g_cfg.syncCode[0]) {
                EnsureSocialNetworkStarted();
            }

            if (g_cfg.lastFolder[0] && GetFileAttributesW(g_cfg.lastFolder) != INVALID_FILE_ATTRIBUTES) {
                Playlist_ScanFolder(g_cfg.lastFolder);
                ApplySavedPlaylistPersistence(TRUE);
                if (Playlist_Count() > 0) g_selectedTrack = 0;
            } else {
                wchar_t defDir[MAX_PATH];
                EnsureDefaultMusicFolder(defDir, MAX_PATH);
                Playlist_ScanFolder(defDir);
                ApplySavedPlaylistPersistence(TRUE);
                if (Playlist_Count() > 0) g_selectedTrack = 0;
            }
            RebuildActivePlaylistView();

            int argc = 0;
            LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
            if (argv) {
                for (int i = 1; i < argc; i++) {
                    DWORD attr = GetFileAttributesW(argv[i]);
                    if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
                        const wchar_t *ext = PathFindExtensionW(argv[i]);
                        if (_wcsicmp(ext, L".m3u") == 0 || _wcsicmp(ext, L".m3u8") == 0 ||
                            _wcsicmp(ext, L".aurns") == 0 || _wcsicmp(ext, L".json") == 0) {
                            HandleSmartPlaylistImport(argv[i]);
                        } else {
                            Playlist_Add(argv[i]);
                        }
                    }
                }
                LocalFree(argv);
            }

            UpdateEditLayout(hWnd);
            UpdateTimerSchedule(hWnd);
            InvalidateRect(hWnd, NULL, FALSE);

            Updater_Init();
            // Açılışta otomatik güncelleme ağı çalıştırılmaz (Ayarlar'dan istenince denetlenir -> 0ms / 0 KB ağ yükü)
            SetTimer(hWnd, IDT_IDLE_TRIM, 450, NULL);
            return 0;
        }

        case WM_CTLCOLOREDIT: {
            HWND hCtrl = (HWND)lParam;
            HDC hdcEdit = (HDC)wParam;
            if (hCtrl == g_hSearchEdit) {
                SetBkColor(hdcEdit, GDI_COL_SEARCH_BG);
                SetTextColor(hdcEdit, GDI_COL_EDIT_FG);
                return (LRESULT)g_hBrSearchBg;
            }
            if (hCtrl == g_hFriendAddEdit || hCtrl == g_hNameEdit || hCtrl == g_hRoomJoinEdit || hCtrl == g_hPlPromptEdit) {
                SetBkColor(hdcEdit, GDI_COL_CARD_INPUT_BG);
                SetTextColor(hdcEdit, GDI_COL_EDIT_FG);
                return (LRESULT)g_hBrCardInputBg;
            }
            break;
        }

        case WM_COMMAND: {
            int wmId = LOWORD(wParam);
            if (wmId == IDC_HEADER_SEARCH && HIWORD(wParam) == EN_CHANGE) {
                wchar_t q[128] = {0};
                GetWindowTextW(g_hSearchEdit, q, 127);
                StrTrimW(q, L" \t\r\n");
                BOOL hadQuery = (g_searchQuery[0] != 0);
                ApplyFilter(q);
                if (q[0]) {
                    static BOOL s_ytWarmed = FALSE;
                    if (!s_ytWarmed) { s_ytWarmed = TRUE; Innertube_WarmUpAsync(); }
                    if (g_activeView != VIEW_SEARCH) SwitchView(VIEW_SEARCH, TRUE);
                    SetTimer(hWnd, IDT_SEARCH_DEBOUNCE, 180, NULL);
                } else {
                    KillTimer(hWnd, IDT_SEARCH_DEBOUNCE);
                    SearchEngine_CancelAndClear();
                    ReleaseSearchBitmaps();
                    if (g_searchAutoEntered && g_activeView == VIEW_SEARCH) SwitchView(VIEW_LIBRARY, FALSE);
                }
                if (hadQuery != (g_searchQuery[0] != 0)) UpdateEditLayout(hWnd);
                return 0;
            }
            if (wmId == CMD_ACT_FOLDER) { SelectFolderDialog(); return 0; }
            if (wmId == CMD_ACT_IMPORT) { ImportPlaylistDialog(); return 0; }
            if (wmId == CMD_ACT_EXPORT) { ExportPlaylistDialog(); return 0; }
            if (wmId == CMD_ACT_CLEAR)  { ClearLibraryAction(); return 0; }
            if (wmId == CMD_ACT_UPDATE) { Updater_CheckAsync(hWnd, TRUE); return 0; }

            if (wmId == IDM_CTX_MULTI_SELECT && g_selectedTrack >= 0) {
                g_multiSelectMode = TRUE;
                ClearMultiSelected();
                SetTrackMultiSelected(g_selectedTrack, 1);
                InvalidateRect(hWnd, NULL, FALSE);
                return 0;
            }
            if (wmId == IDM_CTX_PLAY && g_selectedTrack >= 0) { PlayTrack(g_selectedTrack); return 0; }
            if (wmId == IDM_CTX_DOWNLOAD_ONLINE && g_selectedTrack >= 0) {
                const PlaylistItem *it = Playlist_Get(g_selectedTrack);
                if (it && Playlist_IsOnlineKey(it->filePath)) {
                    wchar_t ytId[16] = {0}, title[256] = {0};
                    if (Playlist_ParseOnlineKey(it->filePath, ytId, 16, title, 256)) {
                        MissingPlaylistTrack one;
                        memset(&one, 0, sizeof(one));
                        wcsncpy(one.ytId, ytId, 15);
                        wcsncpy(one.title, title[0] ? title : it->title, 255);
                        EnqueueSharedPlaylistDownloads(&one, 1, g_activePlaylistId[0] ? g_activePlaylistId : NULL);
                    }
                }
                return 0;
            }
            if (wmId == IDM_CTX_OPEN_FOLDER && g_selectedTrack >= 0) {
                const PlaylistItem *it = Playlist_Get(g_selectedTrack);
                if (it && it->filePath[0]) {
                    wchar_t param[MAX_PATH + 32];
                    _snwprintf(param, MAX_PATH + 31, L"/select,\"%ls\"", it->filePath);
                    ShellExecuteW(hWnd, L"open", L"explorer.exe", param, NULL, SW_SHOWNORMAL);
                }
                return 0;
            }
            if (wmId == IDM_CTX_PL_ADD_NEW) {
                OpenPlaylistPromptModal(hWnd, 3, -1, L"");
                return 0;
            }
            if (wmId >= IDM_CTX_PL_ADD_BASE && wmId <= IDM_CTX_PL_ADD_MAX) {
                int targetPlIdx = wmId - IDM_CTX_PL_ADD_BASE;
                AddPendingTracksToPlaylistIndex(targetPlIdx);
                InvalidateRect(hWnd, NULL, FALSE);
                return 0;
            }
            if (wmId == IDM_CTX_PL_REMOVE_ITEM && g_activePlaylistId[0] && g_selectedTrack >= 0) {
                int lIdx = UserPlaylists_FindById(g_activePlaylistId);
                const PlaylistItem *it = Playlist_Get(g_selectedTrack);
                if (lIdx >= 0 && it && it->filePath[0]) {
                    UserPlaylists_RemoveTrackByPath(lIdx, it->filePath);
                    UserPlaylists_Save(L"user_playlists.json");
                    RebuildActivePlaylistView();
                    ClampScrollTargets(hWnd);
                    InvalidateRect(hWnd, NULL, FALSE);
                }
                return 0;
            }
            if (wmId == IDM_CTX_REMOVE && g_selectedTrack >= 0) {
                SendMessageW(hWnd, WM_KEYDOWN, VK_DELETE, 0);
                return 0;
            }
            if (wmId == IDM_CTX_DELETE_DISK && g_selectedTrack >= 0 && g_selectedTrack < Playlist_Count()) {
                const PlaylistItem *it = Playlist_Get(g_selectedTrack);
                if (it && it->filePath[0]) {
                    wchar_t msgBox[384];
                    _snwprintf(msgBox, 383, L"\"%ls\" dosyasını cihazınızdan kalıcı olarak silmek istiyor musunuz?", it->title);
                    msgBox[383] = L'\0';
                    OpenGlassConfirm(hWnd, CONFIRM_DELETE_TRACK_DISK, L"Cihazdan Sil", msgBox, NULL, g_selectedTrack);
                }
                return 0;
            }
            break;
        }

        case 0x02E0 /* WM_DPICHANGED */: {
            int newDpi = HIWORD(wParam);
            InitEditFont(newDpi);
            D2D_SetDpi(newDpi);
            if (g_hSearchEdit)    SendMessageW(g_hSearchEdit, WM_SETFONT, (WPARAM)g_hEditFont, TRUE);
            if (g_hFriendAddEdit) SendMessageW(g_hFriendAddEdit, WM_SETFONT, (WPARAM)g_hEditFont, TRUE);
            if (g_hNameEdit)      SendMessageW(g_hNameEdit, WM_SETFONT, (WPARAM)g_hEditFont, TRUE);
            if (g_hRoomJoinEdit)  SendMessageW(g_hRoomJoinEdit, WM_SETFONT, (WPARAM)g_hEditFont, TRUE);
            if (g_hPlPromptEdit)  SendMessageW(g_hPlPromptEdit, WM_SETFONT, (WPARAM)g_hEditFont, TRUE);
            RECT *prc = (RECT*)lParam;
            SetWindowPos(hWnd, NULL, prc->left, prc->top, prc->right - prc->left, prc->bottom - prc->top, SWP_NOZORDER | SWP_NOACTIVATE);
            UpdateEditLayout(hWnd);
            InvalidateRect(hWnd, NULL, FALSE);
            return 0;
        }

        case WM_ACTIVATE: {
            g_isWindowActive = (LOWORD(wParam) != WA_INACTIVE);
            UpdateTimerSchedule(hWnd);
            if (!g_isWindowActive) {
                KillTimer(hWnd, IDT_IDLE_TRIM);
                D2D_TrimMemory();
                g_wantIdleTrim = TRUE;
            } else {
                SetTimer(hWnd, IDT_IDLE_TRIM, 600, NULL);
            }
            break;
        }

        case WM_SIZE: {
            if (wParam == SIZE_MINIMIZED) {
                g_isMinimized = TRUE;
                UpdateTimerSchedule(hWnd);
                KillTimer(hWnd, IDT_IDLE_TRIM);
                D2D_TrimMemory();
                g_wantIdleTrim = TRUE;
            } else {
                g_isMinimized = FALSE;
                UpdateTimerSchedule(hWnd);
                ClampScrollTargets(hWnd);
                UpdateEditLayout(hWnd);
                InvalidateRect(hWnd, NULL, FALSE);
            }
            break;
        }

        case WM_TIMER: {
            if (wParam == IDT_SEARCH_DEBOUNCE) {
                KillTimer(hWnd, IDT_SEARCH_DEBOUNCE);
                wchar_t q[128] = {0};
                if (g_hSearchEdit) GetWindowTextW(g_hSearchEdit, q, 127);
                StrTrimW(q, L" \t\r\n");
                if (q[0]) {
                    SearchHistory_Add(q);
                    SearchHistory_Save(NULL);
                    ReleaseSearchBitmaps();
                    g_searchThumbGen = SearchEngine_StartSearch(q);
                    InvalidateRect(hWnd, &rcContent, FALSE);
                }
                return 0;
            }
            if (wParam == IDT_IDLE_TRIM) {
                if (g_animTimerActive || g_isDraggingSeek || g_isDraggingVol || g_isDraggingList ||
                    g_isDraggingScrollbar || GetKeyState(VK_LBUTTON) < 0 ||
                    (g_isWindowActive && !g_isMinimized && (GetTickCount() - g_lastInputTick) < 300)) {
                    return 0;
                }
                KillTimer(hWnd, IDT_IDLE_TRIM);
                D2D_TrimMemory();
                g_wantIdleTrim = TRUE;
                return 0;
            }
            if (wParam == IDT_ANIM_TIMER) {
                DWORD now = GetTickCount();
                float dt = (float)(now - g_lastAnimTick) * 0.001f;
                g_lastAnimTick = now;
                if (dt <= 0.0f || dt > 0.05f) dt = 0.012f;

                BOOL mScroll = StepSpring(&g_scrollPosPx, &g_scrollVelPx, g_scrollTargetPx, 28.0f, 1.0f, dt, 0.25f);
                if (g_activeView == VIEW_FRIENDS) UpdateEditLayout(hWnd);
                InvalidateRect(hWnd, &rcContent, FALSE);
                if (!mScroll && !g_isDraggingList) {
                    KillTimer(hWnd, IDT_ANIM_TIMER);
                    g_animTimerActive = FALSE;
                    SetTimer(hWnd, IDT_IDLE_TRIM, 250, NULL);
                }
                return 0;
            }
            if (wParam == IDT_UPDATE_TIMER) {
                if (g_isMinimized) {
                    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
                    return 0;
                }
                DWORD now = GetTickCount();
                if (g_isCheckingUser) {
                    DWORD elapsed = now - g_checkUserStartTick;
                    BOOL foundLive = Friends_CheckUserFound(g_checkTargetTag);
                    if (foundLive || (elapsed >= 1300 && Network_IsConnected())) {
                        if (Friends_SendRequest(g_checkTargetTag)) {
                            g_friendAddIsError = FALSE;
                            wcscpy(g_friendAddMsg, foundLive
                                   ? L"✓ Kullanıcı bulundu ve arkadaşlık isteği gönderildi!"
                                   : L"✓ İstek gönderildi (offline posta kutusuna bırakıldı)");
                            SetWindowTextW(g_hFriendAddEdit, L"");
                        } else {
                            g_friendAddIsError = TRUE;
                            wcscpy(g_friendAddMsg, L"Ağ bağlantısı bekleniyor, tekrar deneyin!");
                        }
                        g_isCheckingUser = FALSE;
                        ClampScrollTargets(hWnd);
                        UpdateEditLayout(hWnd);
                        UpdateTimerSchedule(hWnd);
                        InvalidateRect(hWnd, NULL, FALSE);
                    } else if (elapsed > 3800) {
                        Friends_CancelProbe();
                        g_friendAddIsError = TRUE;
                        wcscpy(g_friendAddMsg, L"Ağ bağlantısı kurulamadı! İnterneti kontrol edin.");
                        g_isCheckingUser = FALSE;
                        ClampScrollTargets(hWnd);
                        UpdateEditLayout(hWnd);
                        UpdateTimerSchedule(hWnd);
                        InvalidateRect(hWnd, NULL, FALSE);
                    } else if (elapsed >= 450 && elapsed < 700) {
                        Friends_ProbeUser(g_checkTargetTag);
                    }
                }
                if (g_dlFinishHideTick != 0 && (int)(now - g_dlFinishHideTick) >= 0) {
                    g_dlFinishHideTick = 0;
                    g_dlMode = DL_BANNER_NONE;
                    UpdateEditLayout(hWnd);
                    UpdateTimerSchedule(hWnd);
                    InvalidateRect(hWnd, NULL, FALSE);
                }
                if (Jam_GetState() != JAM_STATE_NONE) {
                    Jam_CheckTimeouts();
                    Friends_CheckTimeouts();
                    if (now - g_lastFriendsRefreshTick >= 4000) {
                        g_lastFriendsRefreshTick = now;
                        Friends_RequestAllStatuses();
                    }
                    if (g_copiedRoomTick != 0 && (now - g_copiedRoomTick) >= 2000) g_copiedRoomTick = 0;
                    if (g_isWindowActive && !g_isMinimized) InvalidateRect(hWnd, NULL, FALSE);
                } else if (Jam_HasPendingInvite() && g_isWindowActive && !g_isMinimized) {
                    InvalidateRect(hWnd, &rcToastBox, FALSE);
                }
                if (g_isWindowActive && !g_isMinimized && Player_IsPlaying() && !g_isDraggingSeek) {
                    InvalidateRect(hWnd, &rcDock, FALSE);
                    if (g_activeView == VIEW_LIBRARY && g_currentTrack >= 0) {
                        InvalidateRect(hWnd, &rcListArea, FALSE);
                    }
                }
                return 0;
            }
            break;
        }

        case WM_APP_SEARCH_DONE: {
            LONG doneGen = (LONG)wParam;
            if (doneGen == SearchEngine_GetGeneration()) {
                ApplyFilter(g_searchQuery);
                ClampScrollTargets(hWnd);
                // İlk 3 YouTube sonucunun akışını arka planda ön-ısıt -> ▶ Çal anında (0 ms bekleme!)
                int ytCnt = SearchEngine_GetCount();
                for (int pi = 0; pi < ytCnt && pi < 3; pi++) {
                    SearchEngineItem pit;
                    if (SearchEngine_CopyItem(pi, &pit) && wcslen(pit.id) == 11) {
                        Innertube_PrefetchAsync(pit.id);
                    }
                }
                InvalidateRect(hWnd, &rcContent, FALSE);
            }
            return 0;
        }

        case WM_APP_SEARCH_THUMB_READY: {
            int idx = (int)wParam;
            LONG gen = (LONG)lParam;
            BYTE *bytes = NULL;
            DWORD size = 0;
            if (idx >= 0 && idx < SEARCH_MAX_RESULTS && SearchEngine_ConsumeThumbBytes(idx, gen, &bytes, &size)) {
                if (g_searchThumbs[idx]) D2D_FreeBitmap(g_searchThumbs[idx]);
                g_searchThumbs[idx] = D2D_CreateBitmapFromMemory(bytes, size);
                free(bytes);
                if (g_activeView == VIEW_SEARCH) InvalidateRect(hWnd, &rcContent, FALSE);
            }
            return 0;
        }

        case WM_APP_PLAYING_THUMB_READY: {
            wchar_t *ytId = (wchar_t*)wParam;
            SearchThumbPayload *pl = (SearchThumbPayload*)lParam;
            if (ytId && pl) {
                BOOL matched = FALSE;
                if (g_currentTrack >= 0 && g_currentTrack < Playlist_Count()) {
                    const PlaylistItem *it = Playlist_Get(g_currentTrack);
                    wchar_t curId[16] = {0};
                    if (it) Playlist_ExtractYouTubeId(it->filePath, curId, 16);
                    if (curId[0] && _wcsicmp(curId, ytId) == 0) matched = TRUE;
                } else if (g_onlineStream.active && g_onlineStream.videoId[0] &&
                           _wcsicmp(g_onlineStream.videoId, ytId) == 0) {
                    matched = TRUE;
                }
                if (matched && pl->bytes && pl->size > 0) {
                    if (g_pPlayingThumb) D2D_FreeBitmap(g_pPlayingThumb);
                    g_pPlayingThumb = D2D_CreateBitmapFromMemory(pl->bytes, pl->size);
                    InvalidateRect(hWnd, &rcDock, FALSE);
                }
            }
            if (pl) { if (pl->bytes) free(pl->bytes); free(pl); }
            if (ytId) free(ytId);
            return 0;
        }

        case WM_APP_STREAM_READY: {
            OnlineStreamReadyPayload *pl = (OnlineStreamReadyPayload*)wParam;
            if (pl) {
                BOOL idMatches = (!g_onlineStream.videoId[0] ||
                                  (pl->videoId[0] && _wcsicmp(g_onlineStream.videoId, pl->videoId) == 0));
                if (g_onlineStream.active &&
                    pl->gen == InterlockedCompareExchange(&g_streamResolveGen, 0, 0) &&
                    idMatches) {
                    if (!g_onlineStream.videoId[0] && pl->videoId[0]) {
                        wcsncpy(g_onlineStream.videoId, pl->videoId, 15);
                        g_onlineStream.videoId[15] = L'\0';
                        _snwprintf(g_playingThumbKey, MAX_PATH - 1, L"stream:%ls", pl->videoId);
                        g_playingThumbKey[MAX_PATH - 1] = L'\0';
                        SearchEngine_FetchSingleThumbAsync(pl->videoId, hWnd);
                    }
                    g_onlineStream.loading = FALSE;
                    BOOL isJamStream = (g_onlineStream.playlistTrackIdx == -2);
                    BOOL openOk = (pl->ok && pl->localUrl[0])
                        ? (isJamStream ? Player_OpenFileAtMs(pl->localUrl, GetWantedJamLivePosMs(), !g_jamWantPlaying)
                                       : Player_OpenFile(pl->localUrl))
                        : FALSE;
                    if (openOk) {
                        SyncLocalTrackToFriends();
                        if (isJamStream) {
                            Jam_SetSyncStatus(g_jamWantPlaying ? L"İndirmeden akıştan çalınıyor • Canlı senkronize"
                                                               : L"İndirmeden akıştan çalınıyor • Duraklatmada", FALSE, NULL);
                            Jam_RequestPartnerStateNow();
                        } else if (Jam_GetState() != JAM_STATE_NONE && !g_isSyncingFromRemote && g_onlineStream.title[0]) {
                            Jam_SetSyncStatus(L"✓ Çevrimiçi akış senkronize", FALSE, NULL);
                            Jam_BroadcastState(TRUE, g_onlineStream.title, g_onlineStream.videoId, 0);
                        }
                    } else {
                        ClearOnlineStreamState();
                        g_dlMode = DL_BANNER_SINGLE;
                        g_dlPercent = 0;
                        wcscpy(g_dlHeadline, L"ÇEVRİMİÇİ AKIŞ AÇILAMADI");
                        wcscpy(g_dlSubline, L"İnternet bağlantınızı kontrol edip tekrar deneyin veya İndir'i kullanın");
                        g_dlFinishHideTick = GetTickCount() + 3000;
                    }
                    UpdateTimerSchedule(hWnd);
                    InvalidateRect(hWnd, NULL, FALSE);
                }
                free(pl);
            }
            return 0;
        }

        case WM_APP_SPOTIFY_FETCHED: {
            SpotifyFetchedPayload *sp = (SpotifyFetchedPayload*)wParam;
            g_dlMode = DL_BANNER_NONE;
            if (!sp || sp->trackCount <= 0) {
                if (sp) free(sp);
                OpenGlassInfo(hWnd, L"Spotify İçe Aktarma",
                              L"Spotify çalma listesi okunamadı.\n\nLütfen herkese açık bir Spotify çalma listesi veya albüm bağlantısı yapıştırın.");
                return 0;
            }
            OpenGlassImportChoiceModal(hWnd, sp, NULL);
            return 0;
        }

        case WM_APP_PLAYER_ERROR: {
            if (g_onlineStream.active && !g_onlineStream.loading) {
                if (!g_onlineStream.retried && g_onlineStream.videoId[0]) {
                    g_onlineStream.retried = TRUE;
                    g_onlineStream.loading = TRUE;
                    Innertube_InvalidateCachedStream(g_onlineStream.videoId);
                    LONG newGen = InterlockedIncrement(&g_streamResolveGen);
                    StreamProxy_CancelActive();
                    OnlineStreamResolveJob *job = (OnlineStreamResolveJob*)calloc(1, sizeof(OnlineStreamResolveJob));
                    if (job) {
                        job->gen = newGen;
                        wcsncpy(job->videoId, g_onlineStream.videoId, 15);
                        job->videoId[15] = L'\0';
                        HANDLE hT = CreateThread(NULL, 0, OnlineStreamResolveThread, job, 0, NULL);
                        if (hT) {
                            CloseHandle(hT);
                            UpdateTimerSchedule(hWnd);
                            InvalidateRect(hWnd, NULL, FALSE);
                            return 0;
                        }
                        free(job);
                    }
                }
                ClearOnlineStreamState();
                g_dlMode = DL_BANNER_SINGLE;
                g_dlPercent = 0;
                wcscpy(g_dlHeadline, L"ÇEVRİMİÇİ AKIŞ AÇILAMADI");
                wcscpy(g_dlSubline, L"Akış bağlantısı kesildi, lütfen tekrar deneyin veya İndir'i kullanın");
                g_dlFinishHideTick = GetTickCount() + 3000;
            }
            UpdateTimerSchedule(hWnd);
            InvalidateRect(hWnd, NULL, FALSE);
            return 0;
        }

        case WM_APP_TRACK_ENDED: {
            if (Jam_IsActive() && !Jam_IsHost()) {
                Player_Pause(); Player_SetPositionMs(0);
                SyncLocalTrackToFriends();
                InvalidateRect(hWnd, NULL, FALSE);
                return 0;
            }
            if (g_onlineStream.active && g_onlineStream.searchIdx >= 0) {
                if (g_cfg.repeat == 2) {
                    Player_SetPositionMs(0);
                    Player_Play();
                    InvalidateRect(hWnd, &rcDock, FALSE);
                    return 0;
                }
                int ytTotal = SearchEngine_GetCount();
                int nextYt = g_onlineStream.searchIdx + 1;
                if (nextYt >= 0 && nextYt < ytTotal) {
                    HandleSearchYtDirectPlay(hWnd, nextYt);
                    return 0;
                }
                Player_Stop();
                SyncLocalTrackToFriends();
                InvalidateRect(hWnd, NULL, FALSE);
                return 0;
            }
            int nextIdx = FindNextInActiveView(g_currentTrack, g_cfg.shuffle, g_cfg.repeat);
            if (nextIdx >= 0) { PlayTrack(nextIdx); ScrollTrackIntoView(nextIdx); }
            else { Player_Stop(); SyncLocalTrackToFriends(); InvalidateRect(hWnd, NULL, FALSE); }
            return 0;
        }

        case WM_APP_NETWORK_EVENT: {
            NetEvent *evt = (NetEvent*)wParam;
            if (evt) {
                BOOL needRepaint = FALSE;
                if (evt->type == NET_EVENT_CONNECTED) {
                    Friends_OnNetworkConnected();
                    Jam_OnNetworkConnected();
                    DeviceSync_OnNetworkConnected();
                    TriggerImmediateFriendsRefresh();
                    if (Jam_IsActive() && g_currentTrack < 0 && InterlockedCompareExchange(&g_jamAutoDlBusy, 0, 0) == 0) {
                        Jam_RequestPartnerStateNow();
                    }
                    if (g_activeView == VIEW_FRIENDS || g_activeView == VIEW_SETTINGS) needRepaint = TRUE;
                } else if (evt->type == NET_EVENT_MESSAGE) {
                    JamState beforeState = Jam_GetState();
                    Friends_HandleNetworkMessage(evt->topic, evt->payload);
                    Jam_HandleNetworkMessage(evt->topic, evt->payload);

                    MissingPlaylistTrack syncMissing[64];
                    BOOL syncChanged = FALSE;
                    int syncCnt = DeviceSync_HandleNetworkMessage(evt->topic, evt->payload, syncMissing, 64, &syncChanged);
                    if (syncCnt > 0) {
                        EnqueueSharedPlaylistDownloads(syncMissing, syncCnt, NULL);
                        _snwprintf(g_dlHeadline, 159, L"CİHAZ SENKRONİZASYONU  •  1 / %d Parça", g_dlTotalCount);
                        g_dlHeadline[159] = L'\0';
                        needRepaint = TRUE;
                    }

                    wchar_t askTarget[32] = {0};
                    while (Jam_PollStateRequestTarget(askTarget, 32)) SendCurrentJamTrackToPeer(askTarget);

                    JamRemoteSync rs;
                    if (Jam_PollRemoteSync(&rs)) { ApplyRemoteJamSync(&rs); needRepaint = TRUE; }

                    if (Jam_GetState() == JAM_STATE_NONE && beforeState != JAM_STATE_NONE) {
                        g_jamWantTitle[0] = L'\0'; g_jamWantYtId[0] = L'\0';
                        InterlockedExchange(&g_jamAutoDlCancel, 1);
                        CleanupJamSessionTempTracks();
                        needRepaint = TRUE;
                    }
                    if (Jam_GetState() != beforeState || g_activeView == VIEW_FRIENDS || (syncChanged && g_activeView == VIEW_SETTINGS) || Jam_HasPendingInvite()) {
                        ClampScrollTargets(hWnd);
                        UpdateEditLayout(hWnd);
                        UpdateTimerSchedule(hWnd);
                        needRepaint = TRUE;
                    }
                }
                free(evt);
                if (needRepaint && !g_isMinimized) InvalidateRect(hWnd, NULL, FALSE);
                SetTimer(hWnd, IDT_IDLE_TRIM, 350, NULL);
            }
            return 0;
        }

        case WM_APP_JAM_AUTODL_PROG: {
            int pct = (int)wParam;
            if (pct < 0) pct = 0; if (pct > 100) pct = 100;
            g_jamAutoDlPct = pct;
            if (Jam_IsActive() && Jam_IsDownloadingTrack()) {
                wchar_t msgBuf[128];
                _snwprintf(msgBuf, 127, L"Ortak şarkı indiriliyor (%%%d) • Canlı saniyeye eşitlenecek", pct);
                Jam_SetSyncStatus(msgBuf, TRUE, NULL);
                InvalidateRect(hWnd, &rcContent, FALSE);
            }
            return 0;
        }

        case WM_APP_JAM_AUTODL_DONE: {
            BOOL ok = (BOOL)wParam;
            JamAutoDlTask *task = (JamAutoDlTask*)lParam;
            InterlockedExchange(&g_jamAutoDlBusy, 0);
            if (task) {
                if (!Jam_IsActive()) {
                    g_jamWantTitle[0] = L'\0'; g_jamWantYtId[0] = L'\0';
                } else if (!g_jamWantTitle[0] && !g_jamWantYtId[0]) {
                    // Kullanici veya uzak taraf indirme bitmeden baska mevcut bir sarkiya gecti
                } else {
                    BOOL switchedMidDl = (g_jamWantYtId[0] && task->ytId[0] && _wcsicmp(g_jamWantYtId, task->ytId) != 0) ||
                                         (g_jamWantTitle[0] && task->title[0] && _wcsicmp(g_jamWantTitle, task->title) != 0);
                    const wchar_t *scanFolder = task->folder[0] ? task->folder : g_cfg.lastFolder;
                    if (switchedMidDl) {
                        if (ok && scanFolder[0]) {
                            Playlist_ScanFolder(scanFolder);
                            ApplySavedPlaylistPersistence(FALSE);
                            SavePlaylistPersistence();
                            ApplyFilter(g_searchQuery);
                        }
                        LaunchWantedJamDownloadIfIdle();
                        free(task);
                        InvalidateRect(hWnd, NULL, FALSE);
                        return 0;
                    }
                    if (ok && scanFolder[0]) {
                        int prevCount = Playlist_Count();
                        Playlist_ScanFolder(scanFolder);
                        int curCount = Playlist_Count();

                        int found = Playlist_FindBestMatch(task->title, task->ytId);
                        if (found < 0 && curCount > prevCount) {
                            found = curCount - 1;
                        }
                        if (found >= 0) {
                            const PlaylistItem *itFound = Playlist_Get(found);
                            wchar_t foundPath[MAX_PATH] = {0};
                            if (itFound) {
                                wcsncpy(foundPath, itFound->filePath, MAX_PATH - 1);
                                RemoveHiddenTrackPath(foundPath);
                            }
                            if (found >= prevCount) {
                                if (found > 0) {
                                    Playlist_Move(found, 0);
                                    if (g_currentTrack == found) g_currentTrack = 0;
                                    else if (g_currentTrack >= 0 && g_currentTrack < found) g_currentTrack++;
                                    found = 0;
                                }
                                if (foundPath[0]) {
                                    AddJamTempDownloadedPath(foundPath);
                                }
                            }
                        } else {
                            ApplySavedPlaylistPersistence(FALSE);
                            found = Playlist_FindBestMatch(task->title, task->ytId);
                        }
                        SavePlaylistPersistence();
                        ApplyFilter(g_searchQuery);
                        if (found >= 0) {
                            int targetMs = GetWantedJamLivePosMs();
                            BOOL startPaused = !g_jamWantPlaying;
                            g_jamWantTitle[0] = L'\0'; g_jamWantYtId[0] = L'\0';
                            PlayTrackAtMs(found, targetMs, startPaused, TRUE);
                            ScrollTrackIntoView(found);
                            Jam_SetSyncStatus(startPaused ? L"Otomatik indirildi • Duraklatmada hazır" : L"Otomatik indirildi • Canlı senkronize", FALSE, NULL);
                            Jam_RequestPartnerStateNow();
                        } else {
                            Jam_SetSyncStatus(L"Şarkı bulunamadı • Ara sekmesinden ekleyebilirsin", FALSE, task->title);
                        }
                    } else {
                        Jam_SetSyncStatus(L"Otomatik indirilemedi • Ara sekmesinden indir", FALSE, task->title);
                    }
                }
                free(task);
            }
            InvalidateRect(hWnd, NULL, FALSE);
            return 0;
        }

        case WM_APP_SINGLE_DL_PROGRESS: {
            int pct = (int)wParam;
            if (pct < 0) {
                if (g_dlMode == DL_BANNER_SINGLE && !SearchEngine_IsDownloading() && SearchEngine_GetQueueCount() == 0) {
                    wcscpy(g_dlHeadline, L"BAĞLANTI / AKIŞ HATASI");
                    g_dlFinishHideTick = GetTickCount() + 2200;
                    UpdateTimerSchedule(hWnd);
                }
                UpdateEditLayout(hWnd);
                InvalidateRect(hWnd, NULL, FALSE);
                return 0;
            }
            if (g_dlMode != DL_BANNER_PLAYLIST && g_dlMode != DL_BANNER_UPDATE) {
                int qRem = SearchEngine_GetQueueCount();
                g_dlMode = DL_BANNER_SINGLE;
                g_dlFinishHideTick = 0;
                g_dlPercent = pct;
                if (qRem > 0) {
                    _snwprintf(g_dlHeadline, 159, L"MÜZİK İNDİRİLİYOR  •  Sırada %d parça", qRem);
                    g_dlHeadline[159] = L'\0';
                } else {
                    wcscpy(g_dlHeadline, L"MÜZİK İNDİRİLİYOR");
                }
                Search_GetActiveDownloadTitle(g_dlSubline, 256);
                if (!g_dlSubline[0]) wcscpy(g_dlSubline, L"Yüksek kaliteli ses dosyası hazırlanıyor...");
                InvalidateRect(hWnd, &rcContent, FALSE);
            }
            return 0;
        }

        case WM_APP_PL_DL_PROGRESS: {
            int pct = (int)wParam;
            MissingPlaylistTrack *started = (MissingPlaylistTrack*)lParam;
            if (started) {
                wcsncpy(g_dlSubline, started->title, 255); g_dlSubline[255] = L'\0';
                free(started);
            }
            int curNum = g_dlDoneCount + 1;
            if (curNum > g_dlTotalCount && g_dlTotalCount > 0) curNum = g_dlTotalCount;
            g_dlMode = DL_BANNER_PLAYLIST;
            g_dlFinishHideTick = 0;
            g_dlPercent = pct;
            _snwprintf(g_dlHeadline, 159, L"PAYLAŞILAN LİSTE YÜKLENİYOR  •  %d / %d Parça", curNum, g_dlTotalCount);
            InvalidateRect(hWnd, &rcContent, FALSE);
            return 0;
        }

        case WM_APP_PL_DL_TRACK_DONE: {
            PlDlTrackDonePayload *done = (PlDlTrackDonePayload*)lParam;
            if ((BOOL)wParam) {
                g_dlDoneCount++;
                if (g_cfg.lastFolder[0]) {
                    int addedNow = RescanFolderAndPromoteNewTracks(g_cfg.lastFolder, TRUE);
                    int matchIdx = (done && (done->title[0] || done->ytId[0]))
                        ? Playlist_FindExactForYoutube(done->title, done->ytId) : -1;
                    if (matchIdx < 0 && addedNow > 0) matchIdx = 0;
                    const PlaylistItem *dlIt = (matchIdx >= 0) ? Playlist_Get(matchIdx) : NULL;

                    if (dlIt && dlIt->filePath[0]) {
                        BOOL anyPlChanged = FALSE;
                        if (g_plDlTargetPlaylistId[0]) {
                            int tPlIdx = UserPlaylists_FindById(g_plDlTargetPlaylistId);
                            if (tPlIdx >= 0) {
                                BOOL replaced = (done && done->origKey[0] &&
                                                 UserPlaylists_ReplaceTrackPath(tPlIdx, done->origKey, dlIt->filePath));
                                if (!replaced) {
                                    UserPlaylists_AddTrack(tPlIdx, dlIt->filePath);
                                }
                                anyPlChanged = TRUE;
                            }
                        }
                        if (done && done->origKey[0]) {
                            for (int pi = 0; pi < UserPlaylists_Count(); pi++) {
                                if (UserPlaylists_ReplaceTrackPath(pi, done->origKey, dlIt->filePath)) {
                                    anyPlChanged = TRUE;
                                }
                            }
                        }
                        if (anyPlChanged) {
                            UserPlaylists_Save(L"user_playlists.json");
                            RebuildActivePlaylistView();
                        }
                    }
                    if (g_selectedTrack < 0 && Playlist_Count() > 0) g_selectedTrack = 0;
                    ApplyFilter(g_searchQuery);
                    ClampScrollTargets(hWnd);
                    InvalidateRect(hWnd, NULL, FALSE);
                }
            }
            if (done) free(done);
            return 0;
        }

        case WM_APP_PL_DL_ALL_DONE: {
            int okCount = (int)wParam; BOOL cancelled = (BOOL)lParam;
            if (g_cfg.lastFolder[0]) {
                int addedNow = RescanFolderAndPromoteNewTracks(g_cfg.lastFolder, FALSE);
                if (addedNow == 0) {
                    SavePlaylistPersistence();
                } else if (g_plDlTargetPlaylistId[0]) {
                    int tPlIdx = UserPlaylists_FindById(g_plDlTargetPlaylistId);
                    if (tPlIdx >= 0) {
                        for (int i = addedNow - 1; i >= 0; i--) {
                            const PlaylistItem *newIt = Playlist_Get(i);
                            if (newIt && newIt->filePath[0]) UserPlaylists_AddTrack(tPlIdx, newIt->filePath);
                        }
                        UserPlaylists_Save(L"user_playlists.json");
                        RebuildActivePlaylistView();
                    }
                }
                if (g_selectedTrack < 0 && Playlist_Count() > 0) g_selectedTrack = 0;
                ApplyFilter(g_searchQuery);
            }
            g_plDlTargetPlaylistId[0] = L'\0';
            g_dlMode = DL_BANNER_PLAYLIST;
            if (cancelled) {
                wcscpy(g_dlHeadline, L"OTOMATİK İNDİRME DURDURULDU");
                _snwprintf(g_dlSubline, 255, L"%d parça kitaplığınıza eklendi", okCount);
            } else {
                g_dlPercent = 100;
                wcscpy(g_dlHeadline, L"SENKRONİZASYON / LİSTE HAZIR (%100)");
                _snwprintf(g_dlSubline, 255, L"%d parça otomatik indirildi ve kitaplığın en üstüne eklendi", okCount);
            }
            g_dlFinishHideTick = GetTickCount() + 4000;
            UpdateTimerSchedule(hWnd);
            InvalidateRect(hWnd, NULL, FALSE);
            return 0;
        }

        case WM_APP_FILE_DOWNLOADED: {
            const wchar_t *downFolder = Search_GetDownloadFolder();
            if (downFolder && downFolder[0]) {
                wcsncpy(g_cfg.lastFolder, downFolder, MAX_PATH - 1);
                g_cfg.lastFolder[MAX_PATH - 1] = L'\0';
                Config_Save(&g_cfg, L"config.json");
            }
            if (g_cfg.lastFolder[0]) {
                int addedCount = RescanFolderAndPromoteNewTracks(g_cfg.lastFolder, TRUE);
                if (addedCount > 0) {
                    BOOL updatedPls = FALSE;
                    for (int i = addedCount - 1; i >= 0; i--) {
                        const PlaylistItem *newIt = Playlist_Get(i);
                        if (!newIt || !newIt->filePath[0]) continue;
                        wchar_t ytId[16] = {0};
                        Playlist_ExtractYouTubeId(newIt->filePath, ytId, 16);
                        if (DeviceSync_IsPaired() && ytId[0]) {
                            DeviceSync_NotifyLocalDownload(ytId, newIt->title);
                        }
                        for (int pi = 0; pi < UserPlaylists_Count(); pi++) {
                            const UserPlaylist *pl = UserPlaylists_Get(pi);
                            if (!pl) continue;
                            for (int ti = 0; ti < pl->trackCount; ti++) {
                                const wchar_t *p = pl->tracks[ti].path;
                                if (!Playlist_IsOnlineKey(p)) continue;
                                wchar_t kYt[16] = {0}, kTitle[256] = {0};
                                if (Playlist_ParseOnlineKey(p, kYt, 16, kTitle, 256)) {
                                    BOOL same = (ytId[0] && kYt[0] && _wcsicmp(ytId, kYt) == 0) ||
                                                (kTitle[0] && Playlist_IsSameTrack(i, kTitle, kYt));
                                    if (same && UserPlaylists_ReplaceTrackPath(pi, p, newIt->filePath)) {
                                        updatedPls = TRUE;
                                    }
                                }
                            }
                        }
                    }
                    if (updatedPls) {
                        UserPlaylists_Save(L"user_playlists.json");
                        RebuildActivePlaylistView();
                    }
                }
                ApplyFilter(g_searchQuery);
                ClampScrollTargets(hWnd);

                if ((g_dlMode == DL_BANNER_SINGLE || g_dlMode == DL_BANNER_NONE) && !SearchEngine_IsDownloading() && SearchEngine_GetQueueCount() == 0) {
                    g_dlMode = DL_BANNER_SINGLE;
                    g_dlPercent = 100;
                    wcscpy(g_dlHeadline, L"MÜZİK İNDİRİLDİ (%100)");
                    const PlaylistItem *topIt = Playlist_Get(0);
                    if (topIt) { wcsncpy(g_dlSubline, topIt->title, 255); g_dlSubline[255] = L'\0'; }
                    g_dlFinishHideTick = GetTickCount() + 2600;
                    UpdateTimerSchedule(hWnd);
                }

                if (addedCount > 0) {
                    wchar_t missing[256] = {0};
                    Jam_GetMissingTrack(missing, 256);
                    if (Jam_IsActive() && missing[0]) {
                        int mIdx = Playlist_FindBestMatch(missing, g_jamWantYtId);
                        if (mIdx >= 0) {
                            int targetMs = GetWantedJamLivePosMs();
                            BOOL startPaused = !g_jamWantPlaying;
                            g_jamWantTitle[0] = L'\0'; g_jamWantYtId[0] = L'\0';
                            PlayTrackAtMs(mIdx, targetMs, startPaused, TRUE);
                            Jam_SetSyncStatus(L"Canlı milisaniye senkronize", FALSE, NULL);
                            Jam_RequestPartnerStateNow();
                        }
                    }
                }
                InvalidateRect(hWnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_APP_UPDATE_PROGRESS: {
            int pct = (int)wParam; if (pct < 0) pct = 0; if (pct > 100) pct = 100;
            g_dlMode = DL_BANNER_UPDATE;
            g_dlFinishHideTick = 0;
            g_dlPercent = pct;
            wcscpy(g_dlHeadline, L"AURNS GÜNCELLENİYOR");
            wcscpy(g_dlSubline, L"Yeni sürüm paketi indiriliyor, lütfen bekleyin...");
            InvalidateRect(hWnd, &rcContent, FALSE);
            return 0;
        }

        case WM_APP_UPDATE_DONE: {
            if (!wParam) {
                g_dlMode = DL_BANNER_NONE; g_dlFinishHideTick = 0;
                OpenGlassInfo(hWnd, L"Güncelleme Hatası",
                              L"Güncelleme dosyası indirilemedi.\nLütfen internet bağlantınızı kontrol edip tekrar deneyin.");
            }
            return 0;
        }

        case WM_APP_UPDATE_CHECK_DONE: {
            UpdateInfo *info = (UpdateInfo*)lParam;
            if (info) {
                if (info->hasUpdate) {
                    wchar_t prompt[512];
                    _snwprintf(prompt, 511,
                               info->changelog[0]
                               ? L"Yeni güncelleme hazır!\nMevcut: v%ls  →  Yeni: v%ls\n\n%ls\n\nŞimdi otomatik güncellensin mi?"
                               : L"Yeni güncelleme hazır!\nMevcut: v%ls  →  Yeni: v%ls\n\nŞimdi otomatik güncellensin mi?",
                               APP_VERSION_STR, info->newVersion, info->changelog);
                    prompt[511] = L'\0';
                    OpenGlassConfirm(hWnd, CONFIRM_UPDATE_AVAILABLE, L"Güncelleme Mevcut", prompt, info->downloadUrl, 0);
                } else if (info->isManual) {
                    wchar_t buf[256];
                    _snwprintf(buf, 255, info->checkSuccess
                               ? L"Zaten en güncel sürümü kullanıyorsunuz. (v%ls)"
                               : L"Güncelleme sunucusuna şu an ulaşılamadı. (v%ls)", APP_VERSION_STR);
                    buf[255] = L'\0';
                    OpenGlassInfo(hWnd, L"Güncelleme Kontrolü", buf);
                }
                free(info);
            }
            SetTimer(hWnd, IDT_IDLE_TRIM, 400, NULL);
            g_wantIdleTrim = TRUE;
            return 0;
        }

        case WM_DROPFILES: {
            HDROP hDrop = (HDROP)wParam;
            UINT count = DragQueryFileW(hDrop, 0xFFFFFFFF, NULL, 0);
            for (UINT i = 0; i < count; i++) {
                wchar_t filePath[MAX_PATH];
                DragQueryFileW(hDrop, i, filePath, MAX_PATH);
                DWORD attr = GetFileAttributesW(filePath);
                if (attr != INVALID_FILE_ATTRIBUTES) {
                    if (attr & FILE_ATTRIBUTE_DIRECTORY) {
                        Playlist_ScanFolder(filePath);
                    } else {
                        const wchar_t *ext = PathFindExtensionW(filePath);
                        if (_wcsicmp(ext, L".m3u") == 0 || _wcsicmp(ext, L".m3u8") == 0 ||
                            _wcsicmp(ext, L".aurns") == 0 || _wcsicmp(ext, L".json") == 0) {
                            HandleSmartPlaylistImport(filePath);
                        } else {
                            Playlist_Add(filePath);
                        }
                    }
                }
            }
            DragFinish(hDrop);
            if (g_selectedTrack < 0 && Playlist_Count() > 0) g_selectedTrack = 0;
            ApplyFilter(g_searchQuery);
            InvalidateRect(hWnd, NULL, FALSE);
            return 0;
        }

        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            POINT pt = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
            ScreenToClient(hWnd, &pt);
            RECT rcClient; GetClientRect(hWnd, &rcClient);
            if (pt.y >= rcClient.bottom - GetDockH()) {
                int vol = Player_GetVolume() + (delta > 0 ? 5 : -5);
                Player_SetVolume(vol);
                if (Player_GetVolume() > 0) g_preMuteVol = Player_GetVolume();
                g_cfg.volume = Player_GetVolume();
                Config_Save(&g_cfg, L"config.json");
                InvalidateRect(hWnd, &rcDock, FALSE);
            } else if (PtInRect(&rcContent, pt)) {
                float step = ((float)delta / 120.0f) * ((float)GetTrackRowH() * 2.4f);
                g_scrollTargetPx -= step;
                ClampScrollTargets(hWnd);
                StartAnimLoop(hWnd);
            }
            return 0;
        }

        case WM_MOUSELEAVE: {
            if (g_hotZone != ZONE_NONE || g_hoverTrack != -1 || g_scrollbarHover || g_hoverYtIndex != -1 ||
                g_hoverYtBtnKind != 0 || g_hoverPlChip != -2 || g_hoverSidePl != -1 || g_hotFriendSub != 0) {
                g_hotZone = ZONE_NONE; g_hoverTrack = -1; g_scrollbarHover = FALSE;
                g_hoverYtIndex = -1; g_hoverYtBtnKind = 0; g_hoverPlChip = -2; g_hoverSidePl = -1;
                g_hotFriendSub = 0; g_hotFriendIdx = -1;
                InvalidateRect(hWnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_MOUSEMOVE: {
            POINT pt = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hWnd, 0 };
            TrackMouseEvent(&tme);

            if (g_isDraggingScrollbar) {
                int maxScroll = GetMaxScrollPx(hWnd);
                int sbTop = rcScrollbarTrack.top, sbBot = rcScrollbarTrack.bottom;
                int trackH = sbBot - sbTop;
                int thumbH = rcScrollbarThumb.bottom - rcScrollbarThumb.top;
                if (maxScroll > 0 && trackH > thumbH) {
                    float ratio = (float)(pt.y - g_scrollbarDragGrabOffsetY - sbTop) / (float)(trackH - thumbH);
                    if (ratio < 0.0f) ratio = 0.0f; if (ratio > 1.0f) ratio = 1.0f;
                    g_scrollPosPx = g_scrollTargetPx = ratio * (float)maxScroll;
                    g_scrollVelPx = 0.0f;
                    if (g_activeView == VIEW_FRIENDS) UpdateEditLayout(hWnd);
                    InvalidateRect(hWnd, &rcContent, FALSE);
                }
                return 0;
            }
            if (g_isDraggingSeek) {
                int dur = Player_GetDuration();
                if (dur > 0 && rcSeekBar.right > rcSeekBar.left) {
                    float ratio = (float)(pt.x - rcSeekBar.left) / (float)(rcSeekBar.right - rcSeekBar.left);
                    if (ratio < 0.0f) ratio = 0.0f; if (ratio > 1.0f) ratio = 1.0f;
                    g_seekDragSec = (int)(ratio * (float)dur);
                    InvalidateRect(hWnd, &rcDock, FALSE);
                }
                return 0;
            }
            if (g_isDraggingVol) {
                if (rcVolBar.right > rcVolBar.left) {
                    float ratio = (float)(pt.x - rcVolBar.left) / (float)(rcVolBar.right - rcVolBar.left);
                    if (ratio < 0.0f) ratio = 0.0f; if (ratio > 1.0f) ratio = 1.0f;
                    int vol = (int)(ratio * 100.0f + 0.5f);
                    Player_SetVolume(vol);
                    if (vol > 0) g_preMuteVol = vol;
                    g_cfg.volume = vol;
                    InvalidateRect(hWnd, &rcDock, FALSE);
                }
                return 0;
            }
            if ((wParam & MK_LBUTTON) && g_dragFromIndex >= 0 && g_activeView == VIEW_LIBRARY) {
                if (!g_isDraggingList && abs(pt.y - g_mouseDownPt.y) > S(7)) {
                    g_isDraggingList = TRUE; g_pressedTrack = -1;
                }
                if (g_isDraggingList) {
                    int vc = GetViewCount();
                    int target = (int)(((float)(pt.y - (rcListArea.top + S(4))) + g_scrollPosPx) / (float)GetTrackRowH());
                    if (target < 0) target = 0;
                    if (target >= vc) target = vc - 1;
                    if (target != g_dragTargetIndex) {
                        g_dragTargetIndex = target;
                        InvalidateRect(hWnd, &rcContent, FALSE);
                    }
                    return 0;
                }
            }

            BOOL need = FALSE;
            UiZone nh = HitTestZones(pt);
            if (nh != g_hotZone) { g_hotZone = nh; need = TRUE; }

            int nhSidePl = -1;
            for (int si = 0; si < g_drawnSidePlCount; si++) {
                if (PtInRect(&rcSidePls[si], pt)) { nhSidePl = g_drawnSidePlIdx[si]; break; }
            }
            if (nhSidePl != g_hoverSidePl) { g_hoverSidePl = nhSidePl; need = TRUE; }

            int nhChip = -2;
            if (g_activeView == VIEW_LIBRARY) {
                if (rcPlChipAll.right > 0 && PtInRect(&rcPlChipAll, pt)) nhChip = -1;
                else {
                    for (int ci = 0; ci < g_drawnPlChipCount; ci++) {
                        if (PtInRect(&rcPlChips[ci], pt)) { nhChip = g_drawnPlChipIdx[ci]; break; }
                    }
                }
            }
            if (nhChip != g_hoverPlChip) { g_hoverPlChip = nhChip; need = TRUE; }

            BOOL sbHov = (rcScrollbarTrack.right > 0 && PtInRect(&rcScrollbarTrack, pt));
            if (sbHov != g_scrollbarHover) { g_scrollbarHover = sbHov; need = TRUE; }

            BOOL noModal = (g_plPromptMode == 0 && g_glassModalKind == GLASS_MODAL_NONE);
            int nht = (!sbHov && noModal) ? HitTestLibraryTrack(hWnd, pt) : -1;
            if (nht != g_hoverTrack) { g_hoverTrack = nht; need = TRUE; }

            int nyt = noModal ? HitTestSearchYtRow(pt) : -1;
            int nytBtn = 0;
            if (nyt >= 0 && nyt < SEARCH_MAX_RESULTS) {
                if (PtInRect(&rcSearchYtPlayBtns[nyt], pt)) nytBtn = 1;
                else if (PtInRect(&rcSearchYtDlBtns[nyt], pt)) nytBtn = 2;
                else if (PtInRect(&rcSearchYtPlBtns[nyt], pt)) nytBtn = 3;
            }
            if (nyt != g_hoverYtIndex || nytBtn != g_hoverYtBtnKind) {
                g_hoverYtIndex = nyt; g_hoverYtBtnKind = nytBtn; need = TRUE;
            }

            int nfSub = 0, nfIdx = -1;
            if (g_activeView == VIEW_FRIENDS && noModal && PtInRect(&rcListArea, pt)) {
                if (g_friendsTab == FRIENDS_TAB_LIST) {
                    for (int fi = 0; fi < Friends_GetFriendCount(); fi++) {
                        if (PtInRect(&rcFriendActionBtns[fi], pt)) { nfSub = 1; nfIdx = fi; break; }
                        if (PtInRect(&rcFriendRemoveBtns[fi], pt)) { nfSub = 2; nfIdx = fi; break; }
                    }
                } else if (g_friendsTab == FRIENDS_TAB_REQUESTS) {
                    for (int pi = 0; pi < Friends_GetPendingCount(); pi++) {
                        if (PtInRect(&rcReqAcceptBtns[pi], pt)) { nfSub = 3; nfIdx = pi; break; }
                        if (PtInRect(&rcReqRejectBtns[pi], pt)) { nfSub = 4; nfIdx = pi; break; }
                    }
                }
            }
            if (nfSub != g_hotFriendSub || nfIdx != g_hotFriendIdx) {
                g_hotFriendSub = nfSub; g_hotFriendIdx = nfIdx; need = TRUE;
            }

            if (need) InvalidateRect(hWnd, NULL, FALSE);
            return 0;
        }

        case WM_RBUTTONUP: {
            POINT pt = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
            int idx = HitTestLibraryTrack(hWnd, pt);
            if (idx >= 0) {
                ShowTrackContextMenu(hWnd, idx, pt);
                return 0;
            }
            break;
        }

        case WM_LBUTTONDBLCLK: {
            POINT pt = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
            if (g_activeView == VIEW_SEARCH) {
                int yt = HitTestSearchYtRow(pt);
                if (yt >= 0) {
                    if (PtInRect(&rcSearchYtDlBtns[yt], pt)) HandleSearchYtActivate(hWnd, yt);
                    else HandleSearchYtDirectPlay(hWnd, yt);
                    return 0;
                }
            }
            break;
        }

        case WM_LBUTTONDOWN: {
            POINT pt = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
            SetFocus(hWnd);
            SetCapture(hWnd);

            UiZone hit = HitTestZones(pt);
            g_pressedZone = hit;
            g_pressedTrack = -1;

            if (g_glassModalKind != GLASS_MODAL_NONE) {
                ReleaseCapture();
                ExecuteGlassModalDecision(hWnd, hit);
                return 0;
            }
            if (g_plPromptMode != 0) {
                ReleaseCapture();
                if (hit == ZONE_PL_MODAL_SAVE) { SubmitPlaylistPromptModal(hWnd); return 0; }
                if (hit == ZONE_PL_MODAL_CANCEL || !PtInRect(&rcPlModalBox, pt)) { ClosePlaylistPromptModal(hWnd); return 0; }
                return 0;
            }

            if (hit == ZONE_WIN_MIN)   { ReleaseCapture(); ShowWindow(hWnd, SW_MINIMIZE); return 0; }
            if (hit == ZONE_WIN_MAX)   { ReleaseCapture(); ShowWindow(hWnd, IsZoomed(hWnd) ? SW_RESTORE : SW_MAXIMIZE); return 0; }
            if (hit == ZONE_WIN_CLOSE) { ReleaseCapture(); PostMessageW(hWnd, WM_CLOSE, 0, 0); return 0; }

            if (hit == ZONE_HEADER_MENU || hit == ZONE_NAV_SETTINGS) {
                ReleaseCapture();
                if (g_activeView == VIEW_SETTINGS) SwitchView(g_prevNonSettingsView, FALSE);
                else SwitchView(VIEW_SETTINGS, FALSE);
                return 0;
            }
            if (hit == ZONE_SIDEBAR_TOGGLE) {
                ReleaseCapture();
                g_cfg.sidebarCollapsed = !g_cfg.sidebarCollapsed;
                Config_Save(&g_cfg, L"config.json");
                UpdateEditLayout(hWnd);
                InvalidateRect(hWnd, NULL, FALSE);
                return 0;
            }
            if (hit == ZONE_SETTINGS_BACK) {
                ReleaseCapture();
                SwitchView(g_prevNonSettingsView, FALSE);
                return 0;
            }
            if (hit == ZONE_SETTINGS_THEME_DARK || hit == ZONE_SETTINGS_THEME_LIGHT) {
                ReleaseCapture();
                int wantLight = (hit == ZONE_SETTINGS_THEME_LIGHT) ? 1 : 0;
                if (g_cfg.lightTheme != wantLight) {
                    g_cfg.lightTheme = wantLight;
                    Config_Save(&g_cfg, L"config.json");
                    ApplyThemeResources(hWnd);
                }
                return 0;
            }
            if (hit == ZONE_SETTINGS_SIDEBAR_WIDE || hit == ZONE_SETTINGS_SIDEBAR_RAIL) {
                ReleaseCapture();
                int wantCol = (hit == ZONE_SETTINGS_SIDEBAR_RAIL) ? 1 : 0;
                if (g_cfg.sidebarCollapsed != wantCol) {
                    g_cfg.sidebarCollapsed = wantCol;
                    Config_Save(&g_cfg, L"config.json");
                    UpdateEditLayout(hWnd);
                    InvalidateRect(hWnd, NULL, FALSE);
                }
                return 0;
            }

            if (hit == ZONE_SEARCH_CAPSULE && g_hSearchEdit) {
                ReleaseCapture();
                SetFocus(g_hSearchEdit);
                return 0;
            }
            if (hit == ZONE_SEARCH_CLEAR) {
                ReleaseCapture();
                if (g_hSearchEdit) SetWindowTextW(g_hSearchEdit, L"");
                KillTimer(hWnd, IDT_SEARCH_DEBOUNCE);
                ApplyFilter(L"");
                SearchEngine_CancelAndClear();
                ReleaseSearchBitmaps();
                if (g_searchAutoEntered) SwitchView(VIEW_LIBRARY, FALSE);
                UpdateEditLayout(hWnd);
                return 0;
            }
            if (hit == ZONE_HEADER_FRIENDS || hit == ZONE_NAV_FRIENDS) {
                ReleaseCapture();
                SwitchView(VIEW_FRIENDS, FALSE);
                return 0;
            }
            if (hit == ZONE_NAV_LIB)    { ReleaseCapture(); SwitchView(VIEW_LIBRARY, FALSE); return 0; }
            if (hit == ZONE_NAV_SEARCH || hit == ZONE_LIB_EMPTY_SEARCH) {
                ReleaseCapture();
                SwitchView(VIEW_SEARCH, FALSE);
                if (g_hSearchEdit) SetFocus(g_hSearchEdit);
                return 0;
            }
            if (hit == ZONE_SETTINGS_FOLDER || hit == ZONE_SEARCH_CHOOSE_FOLDER || hit == ZONE_LIB_EMPTY_FOLDER) { ReleaseCapture(); SelectFolderDialog(); return 0; }
            if (hit == ZONE_SETTINGS_IMPORT) { ReleaseCapture(); ImportPlaylistDialog(); return 0; }
            if (hit == ZONE_SETTINGS_SPOTIFY_IMPORT) { ReleaseCapture(); OpenPlaylistPromptModal(hWnd, 5, -1, L""); return 0; }
            if (hit == ZONE_SETTINGS_EXPORT) { ReleaseCapture(); ExportPlaylistDialog(); return 0; }
            if (hit == ZONE_SETTINGS_CLEAR)  { ReleaseCapture(); ClearLibraryAction();   return 0; }
            if (hit == ZONE_SETTINGS_UPDATE) { ReleaseCapture(); Updater_CheckAsync(hWnd, TRUE); return 0; }
            if (hit == ZONE_SETTINGS_SYNC_GEN) {
                ReleaseCapture();
                EnsureSocialNetworkStarted();
                wchar_t newCode[16] = {0};
                DeviceSync_GenerateCode(newCode, 16);
                LONGLONG nowSec = DeviceSync_NowUnixSec();
                wcscpy(g_cfg.syncCode, newCode);
                g_cfg.syncPairedAt = nowSec;
                Config_Save(&g_cfg, L"config.json");
                DeviceSync_Pair(newCode, g_cfg.syncAutoDownload, nowSec);
                CopyToClipboard(hWnd, newCode);
                g_dlMode = DL_BANNER_SINGLE;
                g_dlPercent = 100;
                _snwprintf(g_dlHeadline, 159, L"EŞLEŞTİRME KODU KOPYALANDI: %ls", newCode);
                wcscpy(g_dlSubline, L"Telefonda Ayarlar > Cihaz Eşleştir bölümüne yapıştırın");
                g_dlFinishHideTick = GetTickCount() + 4000;
                UpdateTimerSchedule(hWnd);
                InvalidateRect(hWnd, NULL, FALSE);
                PromptInitialLibrarySyncAfterPair(hWnd);
                return 0;
            }
            if (hit == ZONE_SETTINGS_SYNC_JOIN) {
                ReleaseCapture();
                OpenPlaylistPromptModal(hWnd, 4, -1, L"");
                return 0;
            }
            if (hit == ZONE_SETTINGS_SYNC_COPY) {
                ReleaseCapture();
                wchar_t curCode[16] = {0};
                DeviceSync_GetCode(curCode, 16);
                if (curCode[0]) {
                    CopyToClipboard(hWnd, curCode);
                    g_dlMode = DL_BANNER_SINGLE;
                    g_dlPercent = 100;
                    _snwprintf(g_dlHeadline, 159, L"EŞLEŞTİRME KODU KOPYALANDI: %ls", curCode);
                    wcscpy(g_dlSubline, L"Diğer cihazda Ayarlar > Cihaz Eşleştir kısmına girebilirsiniz");
                    g_dlFinishHideTick = GetTickCount() + 3000;
                    UpdateTimerSchedule(hWnd);
                    InvalidateRect(hWnd, NULL, FALSE);
                }
                return 0;
            }
            if (hit == ZONE_SETTINGS_SYNC_UNPAIR) {
                ReleaseCapture();
                OpenGlassConfirm(hWnd, CONFIRM_UNPAIR_DEVICE, L"Bağlantıyı Kes",
                                 L"Eşli cihaz bağlantısını kesmek istiyor musunuz?\n(Mevcut şarkılarınız cihazınızdan silinmez.)",
                                 NULL, 0);
                return 0;
            }
            if (hit == ZONE_SETTINGS_SYNC_AUTO_ON || hit == ZONE_SETTINGS_SYNC_AUTO_OFF) {
                ReleaseCapture();
                int nv = (hit == ZONE_SETTINGS_SYNC_AUTO_ON) ? 1 : 0;
                if (g_cfg.syncAutoDownload != nv) {
                    g_cfg.syncAutoDownload = nv;
                    Config_Save(&g_cfg, L"config.json");
                    DeviceSync_SetAutoDownload(nv);
                    if (nv && DeviceSync_IsPaired()) {
                        MissingPlaylistTrack pend[DEVICE_SYNC_MAX_OUT];
                        int cnt = DeviceSync_CollectPendingFromLastPeer(pend, DEVICE_SYNC_MAX_OUT);
                        if (cnt > 0) {
                            EnqueueSharedPlaylistDownloads(pend, cnt, NULL);
                            _snwprintf(g_dlHeadline, 159, L"CİHAZ SENKRONİZASYONU  •  1 / %d Parça", g_dlTotalCount);
                            g_dlHeadline[159] = L'\0';
                        }
                    }
                    InvalidateRect(hWnd, NULL, FALSE);
                }
                return 0;
            }

            if (hit == ZONE_TOAST_ACCEPT) {
                ReleaseCapture();
                wchar_t invTag[32] = {0}, invName[64] = {0};
                Jam_GetPendingInviteInfo(invName, invTag);
                if (invTag[0]) {
                    wcsncpy(g_jamPeerTag, invTag, 31);
                    g_jamPeerTag[31] = L'\0';
                }
                g_jamSessionAskShown = FALSE;
                g_jamSessionPrefOverride = -1;
                Jam_AcceptInvite();
                ClampScrollTargets(hWnd); UpdateEditLayout(hWnd); UpdateTimerSchedule(hWnd); TriggerImmediateFriendsRefresh();
                InvalidateRect(hWnd, NULL, FALSE); return 0;
            }
            if (hit == ZONE_TOAST_REJECT) {
                ReleaseCapture(); Jam_RejectInvite(); InvalidateRect(hWnd, NULL, FALSE); return 0;
            }

            if (hit == ZONE_SIDE_PL_NEW || hit == ZONE_PL_NEW) {
                ReleaseCapture();
                OpenPlaylistPromptModal(hWnd, 1, -1, L"");
                return 0;
            }
            if (hit == ZONE_PL_CHIP_ALL) {
                ReleaseCapture();
                SelectActivePlaylistById(L"");
                return 0;
            }
            if (hit == ZONE_PL_RENAME && g_activePlaylistId[0]) {
                ReleaseCapture();
                int plIdx = UserPlaylists_FindById(g_activePlaylistId);
                const UserPlaylist *pl = UserPlaylists_Get(plIdx);
                if (pl) OpenPlaylistPromptModal(hWnd, 2, plIdx, pl->name);
                return 0;
            }
            if (hit == ZONE_PL_DELETE && g_activePlaylistId[0]) {
                ReleaseCapture();
                int plIdx = UserPlaylists_FindById(g_activePlaylistId);
                const UserPlaylist *pl = UserPlaylists_Get(plIdx);
                if (pl) {
                    wchar_t ask[224];
                    _snwprintf(ask, 223, L"\"%ls\" çalma listesini silmek istiyor musunuz?\n(Şarkı dosyalarınız cihazınızdan silinmez.)", pl->name);
                    ask[223] = L'\0';
                    OpenGlassConfirm(hWnd, CONFIRM_DELETE_PLAYLIST, L"Çalma Listesini Sil", ask, NULL, plIdx);
                }
                return 0;
            }
            if (hit == ZONE_HEADER_DOWNLOAD_ALL && g_activePlaylistId[0]) {
                ReleaseCapture();
                int plIdx = UserPlaylists_FindById(g_activePlaylistId);
                if (plIdx >= 0) EnqueuePlaylistAkisTracks(plIdx, FALSE);
                return 0;
            }
            if (hit == ZONE_MULTI_DOWNLOAD_SELECTED) {
                ReleaseCapture();
                if (g_activePlaylistId[0]) {
                    int plIdx = UserPlaylists_FindById(g_activePlaylistId);
                    if (plIdx >= 0) EnqueuePlaylistAkisTracks(plIdx, TRUE);
                } else {
                    int vc = GetViewCount();
                    MissingPlaylistTrack *items = (MissingPlaylistTrack*)calloc((size_t)MAX_IMPORT_MISSING, sizeof(MissingPlaylistTrack));
                    wchar_t (*origKeys)[MAX_PATH] = (wchar_t (*)[MAX_PATH])calloc((size_t)MAX_IMPORT_MISSING, sizeof(*origKeys));
                    if (items && origKeys) {
                        int cnt = 0;
                        for (int di = 0; di < vc && cnt < MAX_IMPORT_MISSING; di++) {
                            int gi = GetViewGlobalIdx(di);
                            if (!IsTrackMultiSelected(gi)) continue;
                            const PlaylistItem *it = Playlist_Get(gi);
                            if (it && Playlist_IsOnlineKey(it->filePath)) {
                                wchar_t ytId[16] = {0}, title[256] = {0};
                                if (Playlist_ParseOnlineKey(it->filePath, ytId, 16, title, 256)) {
                                    wcsncpy(items[cnt].ytId, ytId, 15);
                                    wcsncpy(items[cnt].title, title[0] ? title : it->title, 255);
                                    wcsncpy(origKeys[cnt], it->filePath, MAX_PATH - 1);
                                    cnt++;
                                }
                            }
                        }
                        if (cnt > 0) EnqueueSharedPlaylistDownloadsWithKeys(items, origKeys, cnt, NULL);
                    }
                    if (items) free(items);
                    if (origKeys) free(origKeys);
                }
                g_multiSelectMode = FALSE;
                ClearMultiSelected();
                InvalidateRect(hWnd, NULL, FALSE);
                return 0;
            }
            if (hit >= ZONE_ROW_DL_BASE && hit < ZONE_ROW_DL_MAX) {
                ReleaseCapture();
                int slot = (int)(hit - ZONE_ROW_DL_BASE);
                int vIdx = (slot >= 0 && slot < 64) ? g_drawnTrackRowDlViewIdx[slot] : -1;
                int gIdx = (vIdx >= 0) ? GetViewGlobalIdx(vIdx) : -1;
                const PlaylistItem *it = (gIdx >= 0) ? Playlist_Get(gIdx) : NULL;
                if (it && Playlist_IsOnlineKey(it->filePath)) {
                    wchar_t ytId[16] = {0}, title[256] = {0};
                    if (Playlist_ParseOnlineKey(it->filePath, ytId, 16, title, 256)) {
                        MissingPlaylistTrack one;
                        wchar_t origKey[1][MAX_PATH];
                        memset(&one, 0, sizeof(one));
                        wcsncpy(one.ytId, ytId, 15);
                        wcsncpy(one.title, title[0] ? title : it->title, 255);
                        wcsncpy(origKey[0], it->filePath, MAX_PATH - 1);
                        origKey[0][MAX_PATH - 1] = L'\0';
                        EnqueueSharedPlaylistDownloadsWithKeys(&one, origKey, 1, g_activePlaylistId[0] ? g_activePlaylistId : NULL);
                    }
                }
                return 0;
            }
            if (hit == ZONE_MULTI_ADD_PL) {
                ReleaseCapture();
                int checkedCount = 0;
                int vc = GetViewCount();
                for (int di = 0; di < vc; di++) {
                    int gi = GetViewGlobalIdx(di);
                    if (IsTrackMultiSelected(gi)) checkedCount++;
                }
                if (checkedCount > 0) ShowMultiSelectPlaylistMenu(hWnd, pt);
                return 0;
            }
            if (hit == ZONE_MULTI_REMOVE) {
                ReleaseCapture();
                RemoveMultiSelectedTracks(hWnd);
                return 0;
            }
            if (hit == ZONE_MULTI_EXIT) {
                ReleaseCapture();
                g_multiSelectMode = FALSE;
                ClearMultiSelected();
                InvalidateRect(hWnd, NULL, FALSE);
                return 0;
            }

            if (hit == ZONE_HERO_PLAY || hit == ZONE_PLAY) { TogglePlayPauseAction(); return 0; }
            if (hit == ZONE_HERO_SHUFFLE || hit == ZONE_SHUFFLE) {
                g_cfg.shuffle = !g_cfg.shuffle; Config_Save(&g_cfg, L"config.json");
                InvalidateRect(hWnd, NULL, FALSE); return 0;
            }
            if (hit == ZONE_PREV) {
                StepTrackPrev(hWnd);
                InvalidateRect(hWnd, NULL, FALSE); return 0;
            }
            if (hit == ZONE_NEXT) {
                StepTrackNext(hWnd);
                InvalidateRect(hWnd, NULL, FALSE); return 0;
            }
            if (hit == ZONE_REPEAT) {
                g_cfg.repeat = (g_cfg.repeat + 1) % 3; Config_Save(&g_cfg, L"config.json");
                InvalidateRect(hWnd, &rcDock, FALSE); return 0;
            }
            if (hit == ZONE_SPEAKER) {
                if (Player_GetVolume() > 0) { g_preMuteVol = Player_GetVolume(); Player_SetVolume(0); }
                else Player_SetVolume(g_preMuteVol > 0 ? g_preMuteVol : 80);
                g_cfg.volume = Player_GetVolume(); Config_Save(&g_cfg, L"config.json");
                InvalidateRect(hWnd, &rcDock, FALSE); return 0;
            }
            if (hit == ZONE_SEEK) {
                int durMs = Player_GetDurationMs();
                if (durMs > 0 && rcSeekBar.right > rcSeekBar.left) {
                    float ratio = (float)(pt.x - rcSeekBar.left) / (float)(rcSeekBar.right - rcSeekBar.left);
                    if (ratio < 0.0f) ratio = 0.0f; if (ratio > 1.0f) ratio = 1.0f;
                    int seekMs = (int)(ratio * (float)durMs);
                    g_seekDragSec = seekMs / 1000;
                    g_isDraggingSeek = TRUE;
                    Player_SetPositionMs(seekMs);
                    if (Jam_IsActive()) Jam_BroadcastSeek(seekMs);
                    InvalidateRect(hWnd, &rcDock, FALSE);
                }
                return 0;
            }
            if (hit == ZONE_VOL) {
                g_isDraggingVol = TRUE;
                SendMessageW(hWnd, WM_MOUSEMOVE, wParam, lParam);
                return 0;
            }

            if (hit == ZONE_DL_PAUSE_RESUME) {
                ReleaseCapture();
                if (g_dlMode == DL_BANNER_PLAYLIST) {
                    if (DlControl_GetState(&g_plDlCtrl) == DL_STATE_PAUSED) ResumeSharedPlaylistDownloads();
                    else PauseSharedPlaylistDownloads();
                } else if (g_dlMode == DL_BANNER_SINGLE) {
                    if (SearchEngine_IsPaused()) {
                        if (SearchEngine_ResumeDownloads()) wcscpy(g_dlHeadline, L"MÜZİK İNDİRİLİYOR");
                    } else {
                        if (SearchEngine_PauseDownloads()) wcscpy(g_dlHeadline, L"İNDİRME DURAKLATILDI");
                    }
                }
                InvalidateRect(hWnd, NULL, FALSE);
                return 0;
            }
            if (hit == ZONE_DL_CANCEL) {
                if (g_dlMode == DL_BANNER_PLAYLIST) {
                    CancelSharedPlaylistDownloads();
                    g_dlMode = DL_BANNER_NONE;
                    g_dlFinishHideTick = 0;
                    UpdateEditLayout(hWnd);
                    InvalidateRect(hWnd, NULL, FALSE);
                } else if (g_dlMode == DL_BANNER_SINGLE) {
                    SearchEngine_CancelDownloads();
                    g_dlMode = DL_BANNER_NONE;
                    g_dlFinishHideTick = 0;
                    UpdateEditLayout(hWnd);
                    InvalidateRect(hWnd, NULL, FALSE);
                }
                ReleaseCapture();
                return 0;
            }
            if (hit == ZONE_JAM_COPY_CODE) { CopyActiveJamCodeToClipboard(hWnd); ReleaseCapture(); return 0; }
            if (hit == ZONE_JAM_LEAVE || hit == ZONE_JAM_CARD_LEAVE) {
                g_jamWantTitle[0] = L'\0'; g_jamWantYtId[0] = L'\0';
                InterlockedExchange(&g_jamAutoDlCancel, 1);
                Jam_Leave(); CleanupJamSessionTempTracks();
                g_jamPeerTag[0] = L'\0'; g_jamSessionPrefOverride = -1; g_jamSessionAskShown = FALSE;
                ClampScrollTargets(hWnd); UpdateEditLayout(hWnd); UpdateTimerSchedule(hWnd);
                ReleaseCapture(); InvalidateRect(hWnd, NULL, FALSE); return 0;
            }
            if (hit == ZONE_JAM_MISSING_DL) {
                wchar_t missing[256] = {0};
                Jam_GetMissingTrack(missing, 256);
                ReleaseCapture();
                SwitchView(VIEW_SEARCH, FALSE);
                if (missing[0] && g_hSearchEdit) {
                    SetWindowTextW(g_hSearchEdit, missing);
                    ApplyFilter(missing);
                    ReleaseSearchBitmaps();
                    g_searchThumbGen = SearchEngine_StartSearch(missing);
                }
                return 0;
            }

            // Arkadaşlar görünümü etkileşimleri
            if (g_activeView == VIEW_FRIENDS) {
                if (hit == ZONE_FRIENDS_REFRESH) { ReleaseCapture(); TriggerImmediateFriendsRefresh(); InvalidateRect(hWnd, NULL, FALSE); return 0; }
                if (hit == ZONE_EDIT_NAME) {
                    ReleaseCapture();
                    if (g_isEditingMyName) SubmitNewName(hWnd);
                    else {
                        g_isEditingMyName = TRUE;
                        wchar_t curName[64] = {0}; Friends_GetMyName(curName, 64);
                        UpdateEditLayout(hWnd);
                        if (g_hNameEdit) { SetWindowTextW(g_hNameEdit, curName); SetFocus(g_hNameEdit); SendMessageW(g_hNameEdit, EM_SETSEL, 0, -1); }
                        InvalidateRect(hWnd, NULL, FALSE);
                    }
                    return 0;
                }
                if (hit == ZONE_COPY_TAG) {
                    ReleaseCapture();
                    wchar_t myTag[32] = {0}; Friends_GetMyTag(myTag, 32);
                    CopyToClipboard(hWnd, myTag); g_copiedTagTick = GetTickCount();
                    InvalidateRect(hWnd, NULL, FALSE); return 0;
                }
                if (hit == ZONE_FTAB0 || hit == ZONE_FTAB1 || hit == ZONE_FTAB2) {
                    ReleaseCapture();
                    g_friendsTab = (hit == ZONE_FTAB0) ? FRIENDS_TAB_LIST : (hit == ZONE_FTAB1 ? FRIENDS_TAB_REQUESTS : FRIENDS_TAB_ADD);
                    if (g_friendsTab == FRIENDS_TAB_LIST) TriggerImmediateFriendsRefresh();
                    else if (g_friendsTab == FRIENDS_TAB_ADD) { g_friendAddMsg[0] = L'\0'; g_friendAddIsError = FALSE; }
                    ClampScrollTargets(hWnd);
                    UpdateEditLayout(hWnd);
                    if (g_friendsTab == FRIENDS_TAB_ADD && g_hFriendAddEdit && IsWindowVisible(g_hFriendAddEdit)) {
                        SetFocus(g_hFriendAddEdit);
                    }
                    InvalidateRect(hWnd, NULL, FALSE);
                    return 0;
                }
                if (hit == ZONE_FRIEND_SEND)  { ReleaseCapture(); SubmitFriendRequest(hWnd); return 0; }
                if (hit == ZONE_JAM_CODE_JOIN){ ReleaseCapture(); SubmitJoinRoomByCode(hWnd); return 0; }
                if (hit == ZONE_JAM_START_ROOM){
                    ReleaseCapture(); EnsureSocialNetworkStarted(); Jam_CreateRoom();
                    ClampScrollTargets(hWnd); UpdateEditLayout(hWnd); UpdateTimerSchedule(hWnd);
                    InvalidateRect(hWnd, NULL, FALSE); return 0;
                }

                if (PtInRect(&rcListArea, pt)) {
                    if (rcJamCodeBox.right > 0 && PtInRect(&rcJamCodeBox, pt) && g_hRoomJoinEdit && IsWindowVisible(g_hRoomJoinEdit)) {
                        ReleaseCapture(); SetFocus(g_hRoomJoinEdit); return 0;
                    }
                    if (rcFriendAddBox.right > 0 && PtInRect(&rcFriendAddBox, pt) && g_hFriendAddEdit && IsWindowVisible(g_hFriendAddEdit)) {
                        ReleaseCapture(); SetFocus(g_hFriendAddEdit); return 0;
                    }
                    if (g_friendsTab == FRIENDS_TAB_LIST) {
                        if (hit >= ZONE_FRIEND_GEAR_BASE && hit < ZONE_FRIEND_GEAR_MAX) {
                            int fi = (int)(hit - ZONE_FRIEND_GEAR_BASE);
                            const FriendItem *fIt = Friends_GetFriend(fi);
                            ReleaseCapture();
                            if (fIt) OpenGlassJamPrefModal(hWnd, fIt->tag, fIt->name, FALSE, FALSE, FALSE);
                            return 0;
                        }
                        for (int fi = 0; fi < Friends_GetFriendCount(); fi++) {
                            if (PtInRect(&rcFriendActionBtns[fi], pt)) {
                                const FriendItem *fIt = Friends_GetFriend(fi);
                                ReleaseCapture();
                                if (fIt) {
                                    if (!Jam_IsFriendInJam(fIt->tag)) {
                                        wcsncpy(g_jamPeerTag, fIt->tag, 31);
                                        g_jamPeerTag[31] = L'\0';
                                        g_jamSessionAskShown = FALSE;
                                        g_jamSessionPrefOverride = -1;
                                        EnsureSocialNetworkStarted();
                                        Jam_InviteFriend(fIt->tag, fIt->name);
                                        ClampScrollTargets(hWnd); UpdateEditLayout(hWnd); UpdateTimerSchedule(hWnd);
                                    } else if (Jam_GetState() == JAM_STATE_INVITING && Jam_GetMemberCount() == 0) {
                                        Jam_Leave(); CleanupJamSessionTempTracks();
                                        g_jamPeerTag[0] = L'\0'; g_jamSessionPrefOverride = -1; g_jamSessionAskShown = FALSE;
                                        ClampScrollTargets(hWnd); UpdateEditLayout(hWnd); UpdateTimerSchedule(hWnd);
                                    }
                                }
                                InvalidateRect(hWnd, NULL, FALSE);
                                return 0;
                            }
                            if (PtInRect(&rcFriendRemoveBtns[fi], pt)) {
                                const FriendItem *fIt = Friends_GetFriend(fi);
                                ReleaseCapture();
                                if (fIt) {
                                    wchar_t msgBox[128];
                                    _snwprintf(msgBox, 127, L"%ls arkadaş listenden çıkarılsın mı?", fIt->name);
                                    msgBox[127] = L'\0';
                                    OpenGlassConfirm(hWnd, CONFIRM_REMOVE_FRIEND, L"Arkadaşı Kaldır", msgBox, fIt->tag, 0);
                                }
                                return 0;
                            }
                        }
                    } else if (g_friendsTab == FRIENDS_TAB_REQUESTS) {
                        for (int pi = 0; pi < Friends_GetPendingCount(); pi++) {
                            if (PtInRect(&rcReqAcceptBtns[pi], pt)) {
                                const FriendRequest *rq = Friends_GetPending(pi);
                                ReleaseCapture();
                                if (rq) {
                                    OpenGlassJamPrefModal(hWnd, rq->tag, rq->name[0] ? rq->name : rq->tag, TRUE, FALSE, FALSE);
                                }
                                return 0;
                            }
                            if (PtInRect(&rcReqRejectBtns[pi], pt)) {
                                const FriendRequest *rq = Friends_GetPending(pi);
                                ReleaseCapture();
                                if (rq) {
                                    Friends_RejectRequest(rq->tag);
                                    ClampScrollTargets(hWnd); UpdateEditLayout(hWnd);
                                }
                                InvalidateRect(hWnd, NULL, FALSE);
                                return 0;
                            }
                        }
                    }
                }
            }

            // Arama görünümü tıklamaları
            if (g_activeView == VIEW_SEARCH) {
                if (hit == ZONE_SEARCH_HISTORY_CLEAR) {
                    ReleaseCapture();
                    SearchHistory_Clear();
                    SearchHistory_Save(NULL);
                    ClampScrollTargets(hWnd);
                    InvalidateRect(hWnd, NULL, FALSE);
                    return 0;
                }
                if (hit >= ZONE_SEARCH_HIST_DEL_BASE && hit < ZONE_SEARCH_HIST_DEL_MAX) {
                    int hi = (int)(hit - ZONE_SEARCH_HIST_DEL_BASE);
                    ReleaseCapture();
                    SearchHistory_RemoveAt(hi);
                    SearchHistory_Save(NULL);
                    ClampScrollTargets(hWnd);
                    InvalidateRect(hWnd, NULL, FALSE);
                    return 0;
                }
                if (hit >= ZONE_SEARCH_HIST_ITEM_BASE && hit < ZONE_SEARCH_HIST_ITEM_MAX) {
                    int hi = (int)(hit - ZONE_SEARCH_HIST_ITEM_BASE);
                    const wchar_t *hTxt = SearchHistory_GetItem(hi);
                    ReleaseCapture();
                    if (hTxt && hTxt[0]) {
                        wchar_t qCopy[128];
                        wcsncpy(qCopy, hTxt, 127); qCopy[127] = L'\0';
                        if (g_hSearchEdit) SetWindowTextW(g_hSearchEdit, qCopy);
                        KillTimer(hWnd, IDT_SEARCH_DEBOUNCE);
                        SearchHistory_Add(qCopy);
                        SearchHistory_Save(NULL);
                        ApplyFilter(qCopy);
                        ReleaseSearchBitmaps();
                        g_searchThumbGen = SearchEngine_StartSearch(qCopy);
                        UpdateEditLayout(hWnd);
                        InvalidateRect(hWnd, NULL, FALSE);
                    }
                    return 0;
                }
                if (hit == ZONE_SEARCH_ROW_PAUSE) {
                    ReleaseCapture();
                    if (SearchEngine_IsPaused()) {
                        if (SearchEngine_ResumeDownloads()) wcscpy(g_dlHeadline, L"MÜZİK İNDİRİLİYOR");
                    } else {
                        if (SearchEngine_PauseDownloads()) wcscpy(g_dlHeadline, L"İNDİRME DURAKLATILDI");
                    }
                    InvalidateRect(hWnd, NULL, FALSE);
                    return 0;
                }
                if (hit == ZONE_SEARCH_ROW_CANCEL) {
                    ReleaseCapture();
                    SearchEngine_CancelDownloads();
                    if (g_dlMode == DL_BANNER_SINGLE) {
                        g_dlMode = DL_BANNER_NONE;
                        g_dlFinishHideTick = 0;
                        UpdateEditLayout(hWnd);
                    }
                    InvalidateRect(hWnd, NULL, FALSE);
                    return 0;
                }
                for (int i = 0; i < g_searchLocalShownCount; i++) {
                    if (PtInRect(&rcSearchLocalRows[i], pt)) {
                        ReleaseCapture();
                        PlayTrack(g_searchLocalActualIdx[i]);
                        return 0;
                    }
                }
                for (int i = 0; i < g_searchYtShownCount && i < SEARCH_MAX_RESULTS; i++) {
                    if (PtInRect(&rcSearchYtPlBtns[i], pt)) {
                        ReleaseCapture();
                        HandleSearchYtAddToPlaylist(hWnd, i);
                        return 0;
                    }
                    if (PtInRect(&rcSearchYtPlayBtns[i], pt)) {
                        ReleaseCapture();
                        HandleSearchYtDirectPlay(hWnd, i);
                        return 0;
                    }
                    if (PtInRect(&rcSearchYtDlBtns[i], pt)) {
                        ReleaseCapture();
                        HandleSearchYtActivate(hWnd, i);
                        return 0;
                    }
                }
            }

            // Kaydırma çubuğu
            if (GetMaxScrollPx(hWnd) > 0 && rcScrollbarTrack.right > 0 && PtInRect(&rcScrollbarTrack, pt)) {
                if (PtInRect(&rcScrollbarThumb, pt)) {
                    g_isDraggingScrollbar = TRUE;
                    g_scrollbarDragGrabOffsetY = pt.y - rcScrollbarThumb.top;
                } else {
                    g_isDraggingScrollbar = TRUE;
                    g_scrollbarDragGrabOffsetY = (rcScrollbarThumb.bottom - rcScrollbarThumb.top) / 2;
                    SendMessageW(hWnd, WM_MOUSEMOVE, wParam, lParam);
                }
                InvalidateRect(hWnd, &rcContent, FALSE);
                return 0;
            }

            // Kenar çubuğu özel çalma listeleri & kitaplık çip tıklamaları
            for (int si = 0; si < g_drawnSidePlCount; si++) {
                if (PtInRect(&rcSidePls[si], pt)) {
                    ReleaseCapture();
                    const UserPlaylist *pl = UserPlaylists_Get(g_drawnSidePlIdx[si]);
                    if (pl) {
                        if (g_activeView != VIEW_LIBRARY) SwitchView(VIEW_LIBRARY, FALSE);
                        SelectActivePlaylistById(pl->id);
                    }
                    return 0;
                }
            }
            if (g_activeView == VIEW_LIBRARY) {
                for (int ci = 0; ci < g_drawnPlChipCount; ci++) {
                    if (PtInRect(&rcPlChips[ci], pt)) {
                        ReleaseCapture();
                        const UserPlaylist *pl = UserPlaylists_Get(g_drawnPlChipIdx[ci]);
                        if (pl) SelectActivePlaylistById(pl->id);
                        return 0;
                    }
                }
            }

            // Kitaplık satır tıklama & sürükle-bırak (idx: görünüm indeksi, globalIdx: Playlist_Get indeksi)
            int idx = HitTestLibraryTrack(hWnd, pt);
            if (idx >= 0) {
                int globalIdx = GetViewGlobalIdx(idx);
                if (globalIdx < 0) { ReleaseCapture(); return 0; }
                if (pt.x >= rcListArea.right - S(52)) {
                    ReleaseCapture();
                    ShowTrackContextMenu(hWnd, idx, pt);
                    return 0;
                }
                if (g_multiSelectMode) {
                    BYTE cur = IsTrackMultiSelected(globalIdx);
                    SetTrackMultiSelected(globalIdx, !cur);
                    g_selectedTrack = globalIdx;
                    InvalidateRect(hWnd, &rcContent, FALSE);
                    ReleaseCapture();
                    return 0;
                }
                g_pressedTrack = idx;
                g_selectedTrack = globalIdx;
                g_dragFromIndex = idx;
                g_dragTargetIndex = idx;
                g_mouseDownPt = pt;
                g_isDraggingList = FALSE;
                InvalidateRect(hWnd, &rcContent, FALSE);
            }
            return 0;
        }

        case WM_LBUTTONUP: {
            POINT pt = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
            ReleaseCapture();
            BOOL need = (g_pressedZone != ZONE_NONE || g_pressedTrack != -1);
            g_pressedZone = ZONE_NONE;
            int relTrack = g_pressedTrack;
            g_pressedTrack = -1;

            if (g_isDraggingScrollbar) { g_isDraggingScrollbar = FALSE; need = TRUE; }
            if (g_isDraggingSeek) {
                g_isDraggingSeek = FALSE;
                int seekMs = g_seekDragSec * 1000;
                int durMs = Player_GetDurationMs();
                if (durMs > 0 && rcSeekBar.right > rcSeekBar.left) {
                    float r = (float)(pt.x - rcSeekBar.left) / (float)(rcSeekBar.right - rcSeekBar.left);
                    if (r < 0.0f) r = 0.0f; if (r > 1.0f) r = 1.0f;
                    seekMs = (int)(r * (float)durMs);
                }
                Player_SetPositionMs(seekMs);
                if (Jam_IsActive()) Jam_BroadcastSeek(seekMs);
                need = TRUE;
            }
            if (g_isDraggingVol) { g_isDraggingVol = FALSE; Config_Save(&g_cfg, L"config.json"); need = TRUE; }

            if (g_isDraggingList && g_dragFromIndex >= 0 && g_dragTargetIndex >= 0) {
                if (g_dragFromIndex != g_dragTargetIndex) {
                    if (g_activePlaylistId[0]) {
                        int plIdx = UserPlaylists_FindById(g_activePlaylistId);
                        if (plIdx >= 0 && !g_searchQuery[0]) {
                            UserPlaylists_MoveTrack(plIdx, g_dragFromIndex, g_dragTargetIndex);
                            UserPlaylists_Save(L"user_playlists.json");
                            RebuildActivePlaylistView();
                            g_selectedTrack = GetViewGlobalIdx(g_dragTargetIndex);
                        }
                    } else if (!g_searchQuery[0]) {
                        Playlist_Move(g_dragFromIndex, g_dragTargetIndex);
                        if (g_currentTrack == g_dragFromIndex) g_currentTrack = g_dragTargetIndex;
                        else if (g_currentTrack > g_dragFromIndex && g_currentTrack <= g_dragTargetIndex) g_currentTrack--;
                        else if (g_currentTrack < g_dragFromIndex && g_currentTrack >= g_dragTargetIndex) g_currentTrack++;
                        g_selectedTrack = g_dragTargetIndex;
                        SavePlaylistPersistence();
                        RebuildActivePlaylistView();
                    }
                }
                need = TRUE;
            } else if (!g_isDraggingList && relTrack >= 0) {
                if (HitTestLibraryTrack(hWnd, pt) == relTrack) {
                    int gIdx = GetViewGlobalIdx(relTrack);
                    if (gIdx >= 0) PlayTrack(gIdx);
                    need = TRUE;
                }
            }
            g_isDraggingList = FALSE;
            g_dragFromIndex = g_dragTargetIndex = -1;
            if (need) InvalidateRect(hWnd, NULL, FALSE);
            return 0;
        }

        case WM_KEYDOWN: {
            if (GetKeyState(VK_CONTROL) < 0) {
                if (wParam == 'R' || wParam == 'r') {
                    g_cfg.repeat = (g_cfg.repeat + 1) % 3; Config_Save(&g_cfg, L"config.json");
                    InvalidateRect(hWnd, &rcDock, FALSE); return 0;
                }
                if (wParam == 'S' || wParam == 's') {
                    g_cfg.shuffle = !g_cfg.shuffle; Config_Save(&g_cfg, L"config.json");
                    InvalidateRect(hWnd, &rcDock, FALSE); return 0;
                }
                if (wParam == 'F' || wParam == 'f' || wParam == 'K' || wParam == 'k') {
                    if (g_hSearchEdit) { SetFocus(g_hSearchEdit); SendMessageW(g_hSearchEdit, EM_SETSEL, 0, -1); }
                    return 0;
                }
            }
            switch (wParam) {
                case VK_SPACE: TogglePlayPauseAction(); return 0;
                case VK_LEFT: {
                    int pos = Player_GetPositionMs() - 5000; if (pos < 0) pos = 0;
                    Player_SetPositionMs(pos); if (Jam_IsActive()) Jam_BroadcastSeek(pos);
                    InvalidateRect(hWnd, &rcDock, FALSE); return 0;
                }
                case VK_RIGHT: {
                    int pos = Player_GetPositionMs() + 5000; int dur = Player_GetDurationMs();
                    if (dur > 0 && pos > dur) pos = dur;
                    Player_SetPositionMs(pos); if (Jam_IsActive()) Jam_BroadcastSeek(pos);
                    InvalidateRect(hWnd, &rcDock, FALSE); return 0;
                }
                case VK_UP: {
                    int vol = Player_GetVolume() + 5; Player_SetVolume(vol);
                    if (Player_GetVolume() > 0) g_preMuteVol = Player_GetVolume();
                    g_cfg.volume = Player_GetVolume(); Config_Save(&g_cfg, L"config.json");
                    InvalidateRect(hWnd, &rcDock, FALSE); return 0;
                }
                case VK_DOWN: {
                    int vol = Player_GetVolume() - 5; Player_SetVolume(vol);
                    if (Player_GetVolume() > 0) g_preMuteVol = Player_GetVolume();
                    g_cfg.volume = Player_GetVolume(); Config_Save(&g_cfg, L"config.json");
                    InvalidateRect(hWnd, &rcDock, FALSE); return 0;
                }
                case VK_RETURN: {
                    if (g_activeView == VIEW_LIBRARY && g_selectedTrack >= 0 && g_selectedTrack < Playlist_Count()) PlayTrack(g_selectedTrack);
                    return 0;
                }
                case VK_ESCAPE: {
                    if (g_glassModalKind != GLASS_MODAL_NONE) {
                        CloseGlassModal(hWnd);
                        return 0;
                    }
                    if (g_plPromptMode != 0) {
                        ClosePlaylistPromptModal(hWnd);
                        return 0;
                    }
                    if (g_multiSelectMode) {
                        g_multiSelectMode = FALSE;
                        ClearMultiSelected();
                        InvalidateRect(hWnd, NULL, FALSE); return 0;
                    }
                    if (g_activeView == VIEW_SETTINGS) { SwitchView(g_prevNonSettingsView, FALSE); return 0; }
                    if (g_activeView != VIEW_LIBRARY) { SwitchView(VIEW_LIBRARY, FALSE); return 0; }
                    break;
                }
                case VK_DELETE: {
                    if (g_activeView == VIEW_LIBRARY && g_multiSelectMode) {
                        RemoveMultiSelectedTracks(hWnd);
                        if (g_activePlaylistId[0]) {
                            g_selectedTrack = (g_viewCount > 0) ? GetViewGlobalIdx(0) : -1;
                        }
                        ClampScrollTargets(hWnd);
                        return 0;
                    }
                    if (g_activeView == VIEW_LIBRARY && g_activePlaylistId[0]) {
                        int plIdx = UserPlaylists_FindById(g_activePlaylistId);
                        if (plIdx >= 0 && g_selectedTrack >= 0) {
                            const PlaylistItem *rem = Playlist_Get(g_selectedTrack);
                            if (rem && rem->filePath[0]) UserPlaylists_RemoveTrackByPath(plIdx, rem->filePath);
                            UserPlaylists_Save(L"user_playlists.json");
                            RebuildActivePlaylistView();
                            g_selectedTrack = (g_viewCount > 0) ? GetViewGlobalIdx(0) : -1;
                            ClampScrollTargets(hWnd);
                            InvalidateRect(hWnd, NULL, FALSE);
                        }
                        return 0;
                    }
                    if (g_activeView == VIEW_LIBRARY && g_selectedTrack >= 0 && g_selectedTrack < Playlist_Count()) {
                        const PlaylistItem *rem = Playlist_Get(g_selectedTrack);
                        if (rem) {
                            AddHiddenTrackPath(rem->filePath);
                            UserPlaylists_RemovePathEverywhere(rem->filePath);
                        }
                        if (g_selectedTrack == g_currentTrack) { Player_Stop(); ReleasePlayingBitmap(); g_currentTrack = -1; }
                        else if (g_currentTrack > g_selectedTrack) g_currentTrack--;
                        Playlist_Remove(g_selectedTrack); SavePlaylistPersistence(); UserPlaylists_Save(L"user_playlists.json");
                        if (g_selectedTrack >= Playlist_Count()) g_selectedTrack = Playlist_Count() - 1;
                        SyncLocalTrackToFriends(); ApplyFilter(g_searchQuery); InvalidateRect(hWnd, NULL, FALSE);
                        return 0;
                    }
                    break;
                }
                default: {
                    if (g_activeView == VIEW_LIBRARY && ((wParam >= 'A' && wParam <= 'Z') || (wParam >= '0' && wParam <= '9'))) {
                        int found = Playlist_FindByPrefix((wchar_t)wParam, g_selectedTrack);
                        if (found >= 0) { g_selectedTrack = found; ScrollTrackIntoView(found); InvalidateRect(hWnd, NULL, FALSE); }
                    }
                    break;
                }
            }
            break;
        }

        case WM_GETMINMAXINFO: {
            MINMAXINFO *mmi = (MINMAXINFO*)lParam;
            mmi->ptMinTrackSize.x = S(760);
            mmi->ptMinTrackSize.y = S(560);
            return 0;
        }

        case WM_PAINT: {
            if (wParam != 0) {
                RenderWholeUI(hWnd, (HDC)wParam);
                return 0;
            }
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            RenderWholeUI(hWnd, hdc);
            EndPaint(hWnd, &ps);
            if (!g_animTimerActive && !g_isDraggingSeek && !g_isDraggingVol &&
                !g_isDraggingList && !g_isDraggingScrollbar && GetKeyState(VK_LBUTTON) >= 0) {
                SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
            }
            return 0;
        }

        case WM_PRINTCLIENT: {
            RenderWholeUI(hWnd, (HDC)wParam);
            return 0;
        }

        case WM_APPCOMMAND: {
            int cmd = GET_APPCOMMAND_LPARAM(lParam);
            if (cmd == APPCOMMAND_MEDIA_PLAY_PAUSE) { TogglePlayPauseAction(); UpdateTimerSchedule(hWnd); return TRUE; }
            if (cmd == APPCOMMAND_MEDIA_NEXTTRACK) { StepTrackNext(hWnd); return TRUE; }
            if (cmd == APPCOMMAND_MEDIA_PREVIOUSTRACK) { StepTrackPrev(hWnd); return TRUE; }
            if (cmd == APPCOMMAND_MEDIA_STOP) {
                ClearOnlineStreamState();
                Player_Stop(); InvalidateRect(hWnd, &rcDock, FALSE); UpdateTimerSchedule(hWnd); return TRUE;
            }
            break;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_CLOSE:
            DestroyWindow(hWnd);
            return 0;

        case WM_DESTROY: {
            KillTimer(hWnd, IDT_UPDATE_TIMER);
            KillTimer(hWnd, IDT_SEARCH_DEBOUNCE);
            if (g_animTimerActive) KillTimer(hWnd, IDT_ANIM_TIMER);
            InterlockedExchange(&g_plDlCancel, 1);
            CancelSharedPlaylistDownloads();
            InterlockedExchange(&g_jamAutoDlCancel, 1);
            ClearOnlineStreamState();

            Jam_Leave();
            CleanupJamSessionTempTracks();
            Friends_NotifyOffline();
            Network_Close();
            SearchEngine_Shutdown();

            Player_Shutdown();
            StreamProxy_Shutdown();
            Playlist_Free();
            UserPlaylists_Free();
            ReleaseSearchBitmaps();
            ReleasePlayingBitmap();
            if (g_pLogoBadgeBmp) { D2D_FreeBitmap(g_pLogoBadgeBmp); g_pLogoBadgeBmp = NULL; }
            D2D_Shutdown();

            if (g_viewIndices)   { free(g_viewIndices);   g_viewIndices = NULL; }
            if (g_filterIndices) { free(g_filterIndices); g_filterIndices = NULL; }
            if (g_plDlCsReady && InterlockedCompareExchange(&g_plDlRunning, 0, 0) == 0) {
                DeleteCriticalSection(&g_plDlCs);
                g_plDlCsReady = FALSE;
            }
            DlControl_Destroy(&g_plDlCtrl);
            if (g_hEditFont)      { DeleteObject(g_hEditFont);      g_hEditFont = NULL; }
            if (g_hBrSearchBg)    { DeleteObject(g_hBrSearchBg);    g_hBrSearchBg = NULL; }
            if (g_hBrCardInputBg) { DeleteObject(g_hBrCardInputBg); g_hBrCardInputBg = NULL; }

            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR pCmdLine, int nCmdShow) {
    (void)hInstance; (void)hPrevInstance; (void)pCmdLine;

    typedef HRESULT(WINAPI *SetAppIDProc)(PCWSTR);
    HMODULE hShell = LoadLibraryW(L"shell32.dll");
    if (hShell) {
        SetAppIDProc pSetAppID = (SetAppIDProc)GetProcAddress(hShell, "SetCurrentProcessExplicitAppUserModelID");
        if (pSetAppID) pSetAppID(L"Aurns.MusicPlayer.SpotifyStudio.App");
    }

    typedef BOOL(WINAPI *SetDpiCtxProc)(DPI_AWARENESS_CONTEXT);
    HMODULE hUser = GetModuleHandleW(L"user32.dll");
    if (hUser) {
        SetDpiCtxProc pSetDpi = (SetDpiCtxProc)GetProcAddress(hUser, "SetProcessDpiAwarenessContext");
        if (pSetDpi) pSetDpi(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        else SetProcessDPIAware();
    }

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX icex = { sizeof(icex), ICC_WIN95_CLASSES | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icex);

    HINSTANCE hInst = GetModuleHandleW(NULL);
    HICON hMainIcon  = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    HICON hSmallIcon = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);

    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize        = sizeof(WNDCLASSEXW);
    wc.style         = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc   = MainWndProc;
    wc.hInstance     = hInst;
    wc.hIcon         = hMainIcon ? hMainIcon : LoadIcon(NULL, IDI_APPLICATION);
    wc.hIconSm       = hSmallIcon ? hSmallIcon : wc.hIcon;
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszClassName = L"AurnsNativeClass";
    RegisterClassExW(&wc);

    int screenDpi = 96;
    HDC hdcScreen = GetDC(NULL);
    if (hdcScreen) { screenDpi = GetDeviceCaps(hdcScreen, LOGPIXELSY); ReleaseDC(NULL, hdcScreen); }
    if (screenDpi <= 0) screenDpi = 96;

    int winW = MulDiv(1040, screenDpi, 96);
    int winH = MulDiv(700,  screenDpi, 96);

    HWND hWnd = CreateWindowExW(
        WS_EX_ACCEPTFILES,
        L"AurnsNativeClass",
        L"AURNS",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, winW, winH,
        NULL, NULL, hInst, NULL
    );
    if (!hWnd) { CoUninitialize(); return 1; }

    if (hMainIcon)  SendMessageW(hWnd, WM_SETICON, ICON_BIG,   (LPARAM)hMainIcon);
    if (hSmallIcon) SendMessageW(hWnd, WM_SETICON, ICON_SMALL, (LPARAM)hSmallIcon);

    int show = (nCmdShow == 0 || nCmdShow == SW_HIDE) ? SW_SHOWNORMAL : nCmdShow;
    ShowWindow(hWnd, show);
    UpdateWindow(hWnd);

    HANDLE hSelfProc = GetCurrentProcess();
    MSG msg;
    BOOL quitReceived = FALSE;
    BOOL trimmedSinceMsg = FALSE;
    while (!quitReceived) {
        BOOL processedAny = FALSE;
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            processedAny = TRUE;
            if (msg.message == WM_QUIT) {
                quitReceived = TRUE;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (quitReceived) break;
        if (processedAny) trimmedSinceMsg = FALSE;

        BOOL isBusy = g_animTimerActive || g_isDraggingSeek || g_isDraggingVol ||
                      g_isDraggingList || g_isDraggingScrollbar || (GetKeyState(VK_LBUTTON) < 0);
        DWORD idleMs = GetTickCount() - g_lastInputTick;
        BOOL canTrim = !isBusy && (!g_isWindowActive || g_isMinimized || idleMs >= 350);

        if (canTrim && (!trimmedSinceMsg || g_wantIdleTrim)) {
            g_wantIdleTrim = FALSE;
            trimmedSinceMsg = TRUE;
            D2D_TrimMemory();
            SetProcessWorkingSetSize(hSelfProc, (SIZE_T)-1, (SIZE_T)-1);
        }

        // Kırpma tamamlandıysa INFINITE uyku -> 0 uyanma, 0% CPU, 0 sayfa hatası!
        DWORD waitMs = (isBusy || trimmedSinceMsg) ? INFINITE : 400;
        MsgWaitForMultipleObjects(0, NULL, FALSE, waitMs, QS_ALLINPUT);
    }

    CoUninitialize();
    return (int)msg.wParam;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    (void)lpCmdLine;
    return wWinMain(hInstance, hPrevInstance, GetCommandLineW(), nCmdShow);
}
