#ifndef SEARCH_H
#define SEARCH_H

#include <windows.h>
#include "dl_speed.h"

#define WM_APP_FILE_DOWNLOADED     (WM_APP + 102)
#define WM_APP_SINGLE_DL_PROGRESS  (WM_APP + 103) // wParam: 0..100 yuzde, -1 hata/bitti
#define WM_APP_SEARCH_DONE         (WM_APP + 201) // wParam: gen, lParam: resultCount
#define WM_APP_SEARCH_THUMB_READY  (WM_APP + 203) // wParam: index, lParam: gen
#define WM_APP_PLAYING_THUMB_READY (WM_APP + 206) // wParam: heap wchar_t* ytId, lParam: SearchThumbPayload*

#define SEARCH_MAX_RESULTS 24

typedef struct {
    wchar_t id[64];
    wchar_t rawTitle[256];
    wchar_t cleanTitle[256];
    wchar_t uploader[128];
    wchar_t url[512];
    int     duration;
    BYTE   *thumbBytes;
    DWORD   thumbSize;
    int     thumbState; // 0: yok, 1: yukleniyor, 2: hazir, 3: hata
    BOOL    downloaded;
} SearchEngineItem;

typedef struct {
    BYTE *bytes;
    DWORD size;
} SearchThumbPayload;

typedef void (*YtDlpProgressFn)(int percent, void *userData);

const wchar_t* Search_GetDownloadFolder(void);
void Search_GetActiveDownloadTitle(wchar_t *outTitle, int maxLen);

// Ana pencere icine gomulu ULTRA HAFIF YouTube arama ve kapak motoru
void SearchEngine_Init(HWND hNotifyWnd, const wchar_t *downloadFolder);
void SearchEngine_Shutdown(void);
void SearchEngine_SetDownloadFolder(const wchar_t *folder);
LONG SearchEngine_StartSearch(const wchar_t *query);
void SearchEngine_CancelAndClear(void);
BOOL SearchEngine_IsSearching(void);
int  SearchEngine_GetCount(void);
LONG SearchEngine_GetGeneration(void);
BOOL SearchEngine_CopyItem(int index, SearchEngineItem *outItem);
BOOL SearchEngine_ConsumeThumbBytes(int index, LONG expectedGen, BYTE **outBytes, DWORD *outSize);
BOOL SearchEngine_StartDownload(int index, const wchar_t *destFolder);
void SearchEngine_CancelDownloads(void);
BOOL SearchEngine_IsDownloading(void);
int  SearchEngine_GetDownloadPercent(void);
int  SearchEngine_GetDownloadingIndex(void);
int  SearchEngine_GetQueueCount(void);
BOOL SearchEngine_IsIndexQueued(int index);
void SearchEngine_FetchSingleThumbAsync(const wchar_t *ytId, HWND hNotifyWnd);

DlState SearchEngine_GetDownloadState(void);
BOOL SearchEngine_PauseDownloads(void);
BOOL SearchEngine_ResumeDownloads(void);
BOOL SearchEngine_IsPaused(void);
int  SearchEngine_GetActiveDownloadIndex(void);

// Ortak canli yuzde okuyuculu yt-dlp / Innertube indirme motoru
BOOL Search_RunYtDlpDownload(const wchar_t *targetSpec,
                             const wchar_t *destFolder,
                             volatile LONG *pCancelFlag,
                             YtDlpProgressFn onProgress,
                             void *userData);

BOOL Search_RunYtDlpDownloadEx(const wchar_t *targetSpec,
                               const wchar_t *destFolder,
                               DlControl *ctrl,
                               YtDlpProgressFn onProgress,
                               void *userData);

typedef BOOL (*SearchDownloadHookFn)(const wchar_t *targetSpec,
                                     const wchar_t *destFolder,
                                     DlControl *ctrl,
                                     YtDlpProgressFn onProgress,
                                     void *userData);
void SearchEngine_SetDownloadHookForTest(SearchDownloadHookFn fn);
void SearchEngine_SetResultsForTest(const SearchEngineItem *items, int count);

#endif // SEARCH_H
