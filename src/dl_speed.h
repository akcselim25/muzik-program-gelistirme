#ifndef DL_SPEED_H
#define DL_SPEED_H

#include <windows.h>

typedef void (*DlSpeedProgressFn)(int percent, void *userData);

typedef struct {
    LONGLONG start;
    LONGLONG end;
} DlByteRange;

typedef struct {
    wchar_t id[64];
    wchar_t ext[16];
    wchar_t protocol[32];
    LONGLONG fileSize;
    wchar_t url[8192];
    wchar_t title[256];
} DlResolvedMedia;

typedef struct {
    const wchar_t *url;
    const wchar_t *destPath;
    const wchar_t *userAgent;
    LONGLONG knownTotalBytes; // <= 0 ise HEAD ile kesin boyut sorgulanir
    int maxChannels;          // <= 0 ise varsayilan 8 paralel kanal
} DlSpeedRequest;

// Dosya boyutuna gore optimal paralel byte araligi sayisini ve araliklarini hesaplar
int DlSpeed_ComputeByteRanges(LONGLONG totalBytes, int maxChannels, DlByteRange *outRanges, int cap);

// Basligi Windows dosya sistemi icin guvenli dosya adina temizler
BOOL DlSpeed_SanitizeFilenameW(const wchar_t *rawTitle, wchar_t *outBuf, int maxLen);

// URL sonuna ?range= veya &range= ekler (zaten varsa degistirmez)
BOOL DlSpeed_BuildRangeUrlW(const wchar_t *baseUrl, LONGLONG start, LONGLONG end, wchar_t *outUrl, int maxLen);

// yt-dlp --print tek satirlik metadata ciktisini ayristirir
BOOL DlSpeed_ParseYtDlpPrintLine(const char *utf8Line, DlResolvedMedia *outMedia);

// Cok kanalli (8 paralel baglanti) WinHTTP Range indirme motoru
BOOL DlSpeed_RunParallelHttpDownload(const DlSpeedRequest *req,
                                     volatile LONG *pCancelFlag,
                                     DlSpeedProgressFn onProgress,
                                     void *userData);

typedef enum {
    DL_STATE_IDLE = 0,
    DL_STATE_DOWNLOADING = 1,
    DL_STATE_PAUSED = 2,
    DL_STATE_CANCELLED = 3
} DlState;

#define DL_CONTROL_MAX_HANDLES 32

typedef struct {
    volatile LONG    state;      // DlState
    volatile LONG    stopFlag;   // 0: aktif, 1: pause/cancel nedeniyle dur
    CRITICAL_SECTION cs;
    BOOL             csReady;
    void            *handles[DL_CONTROL_MAX_HANDLES];
    wchar_t          activeDestPath[MAX_PATH];
} DlControl;

void    DlControl_Init(DlControl *ctrl);
void    DlControl_Destroy(DlControl *ctrl);
void    DlControl_Begin(DlControl *ctrl);
void    DlControl_Pause(DlControl *ctrl);
void    DlControl_Resume(DlControl *ctrl);
void    DlControl_Cancel(DlControl *ctrl);
void    DlControl_Complete(DlControl *ctrl);
DlState DlControl_GetState(const DlControl *ctrl);
BOOL    DlSpeed_CleanupPartFiles(const wchar_t *destPath);

BOOL DlSpeed_RunParallelHttpDownloadEx(const DlSpeedRequest *req,
                                       DlControl *ctrl,
                                       DlSpeedProgressFn onProgress,
                                       void *userData);

#endif // DL_SPEED_H
