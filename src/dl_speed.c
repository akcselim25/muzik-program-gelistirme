#include "dl_speed.h"
#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#ifndef WINHTTP_OPTION_MAX_CONNS_PER_SERVER
#define WINHTTP_OPTION_MAX_CONNS_PER_SERVER 73
#endif

#ifndef WINHTTP_OPTION_MAX_CONNS_PER_1_0_SERVER
#define WINHTTP_OPTION_MAX_CONNS_PER_1_0_SERVER 74
#endif

#define DL_DEFAULT_MAX_CHANNELS 8
#define DL_SLICE_BUFFER_BYTES   (256 * 1024)
#define DL_SLICE_MAX_RETRIES    2
#define DL_RESUME_MAGIC         0x41555231U // "AUR1"
#define DL_DEFAULT_UA           L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36"

typedef struct {
    DWORD       magic;
    LONGLONG    totalBytes;
    int         partCount;
    DlByteRange ranges[16];
    LONGLONG    done[16];
} DlResumeMeta;

static void BuildPartAndResumePaths(const wchar_t *destPath, wchar_t *outPart, int partCap, wchar_t *outResume, int resumeCap) {
    if (outPart && partCap > 0) {
        _snwprintf(outPart, (size_t)(partCap - 1), L"%ls.part", destPath ? destPath : L"");
        outPart[partCap - 1] = L'\0';
    }
    if (outResume && resumeCap > 0) {
        _snwprintf(outResume, (size_t)(resumeCap - 1), L"%ls.part.resume", destPath ? destPath : L"");
        outResume[resumeCap - 1] = L'\0';
    }
}

BOOL DlSpeed_CleanupPartFiles(const wchar_t *destPath) {
    if (!destPath || !destPath[0]) return FALSE;
    wchar_t partPath[MAX_PATH + 32];
    wchar_t resumePath[MAX_PATH + 32];
    BuildPartAndResumePaths(destPath, partPath, MAX_PATH + 32, resumePath, MAX_PATH + 32);
    BOOL ok1 = DeleteFileW(partPath);
    BOOL ok2 = DeleteFileW(resumePath);
    return ok1 || ok2;
}

static void CloseRegisteredHandles(DlControl *ctrl) {
    if (!ctrl) return;
    HINTERNET toClose[DL_CONTROL_MAX_HANDLES];
    int count = 0;

    if (ctrl->csReady) EnterCriticalSection(&ctrl->cs);
    for (int i = 0; i < DL_CONTROL_MAX_HANDLES; i++) {
        if (ctrl->handles[i]) {
            toClose[count++] = (HINTERNET)ctrl->handles[i];
            ctrl->handles[i] = NULL;
        }
    }
    if (ctrl->csReady) LeaveCriticalSection(&ctrl->cs);

    for (int i = 0; i < count; i++) {
        WinHttpCloseHandle(toClose[i]);
    }
}

static BOOL DlControl_RegisterHandle(DlControl *ctrl, HINTERNET h) {
    if (!h) return FALSE;
    if (!ctrl) return TRUE;

    if (ctrl->csReady) EnterCriticalSection(&ctrl->cs);
    BOOL stop = (__atomic_load_n(&ctrl->stopFlag, __ATOMIC_ACQUIRE) != 0);
    BOOL added = FALSE;
    if (!stop) {
        for (int i = 0; i < DL_CONTROL_MAX_HANDLES; i++) {
            if (ctrl->handles[i] == NULL) {
                ctrl->handles[i] = (void*)h;
                added = TRUE;
                break;
            }
        }
    }
    if (ctrl->csReady) LeaveCriticalSection(&ctrl->cs);

    if (stop || !added) {
        WinHttpCloseHandle(h);
        return FALSE;
    }
    return TRUE;
}

static void DlControl_CloseHandle(DlControl *ctrl, HINTERNET *ph) {
    if (!ph || !*ph) return;
    HINTERNET h = *ph;
    *ph = NULL;
    if (!ctrl) {
        WinHttpCloseHandle(h);
        return;
    }
    BOOL found = FALSE;
    if (ctrl->csReady) EnterCriticalSection(&ctrl->cs);
    for (int i = 0; i < DL_CONTROL_MAX_HANDLES; i++) {
        if (ctrl->handles[i] == (void*)h) {
            ctrl->handles[i] = NULL;
            found = TRUE;
            break;
        }
    }
    if (ctrl->csReady) LeaveCriticalSection(&ctrl->cs);

    if (found) {
        WinHttpCloseHandle(h);
    }
}

void DlControl_Init(DlControl *ctrl) {
    if (!ctrl) return;
    memset(ctrl, 0, sizeof(*ctrl));
    InitializeCriticalSection(&ctrl->cs);
    ctrl->csReady = TRUE;
}

void DlControl_Destroy(DlControl *ctrl) {
    if (!ctrl) return;
    CloseRegisteredHandles(ctrl);
    if (ctrl->csReady) {
        DeleteCriticalSection(&ctrl->cs);
        ctrl->csReady = FALSE;
    }
}

void DlControl_Begin(DlControl *ctrl) {
    if (!ctrl) return;
    CloseRegisteredHandles(ctrl);
    if (ctrl->csReady) EnterCriticalSection(&ctrl->cs);
    __atomic_store_n(&ctrl->stopFlag, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&ctrl->state, (LONG)DL_STATE_DOWNLOADING, __ATOMIC_RELEASE);
    ctrl->activeDestPath[0] = L'\0';
    if (ctrl->csReady) LeaveCriticalSection(&ctrl->cs);
}

void DlControl_Pause(DlControl *ctrl) {
    if (!ctrl) return;
    if (ctrl->csReady) EnterCriticalSection(&ctrl->cs);
    __atomic_store_n(&ctrl->stopFlag, 1, __ATOMIC_RELEASE);
    __atomic_store_n(&ctrl->state, (LONG)DL_STATE_PAUSED, __ATOMIC_RELEASE);
    if (ctrl->csReady) LeaveCriticalSection(&ctrl->cs);
    CloseRegisteredHandles(ctrl);
}

void DlControl_Resume(DlControl *ctrl) {
    if (!ctrl) return;
    if (ctrl->csReady) EnterCriticalSection(&ctrl->cs);
    __atomic_store_n(&ctrl->stopFlag, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&ctrl->state, (LONG)DL_STATE_DOWNLOADING, __ATOMIC_RELEASE);
    if (ctrl->csReady) LeaveCriticalSection(&ctrl->cs);
}

void DlControl_Cancel(DlControl *ctrl) {
    if (!ctrl) return;
    wchar_t destCopy[MAX_PATH] = {0};
    if (ctrl->csReady) EnterCriticalSection(&ctrl->cs);
    __atomic_store_n(&ctrl->stopFlag, 1, __ATOMIC_RELEASE);
    __atomic_store_n(&ctrl->state, (LONG)DL_STATE_CANCELLED, __ATOMIC_RELEASE);
    if (ctrl->activeDestPath[0]) {
        wcsncpy(destCopy, ctrl->activeDestPath, MAX_PATH - 1);
        destCopy[MAX_PATH - 1] = L'\0';
        ctrl->activeDestPath[0] = L'\0';
    }
    if (ctrl->csReady) LeaveCriticalSection(&ctrl->cs);

    CloseRegisteredHandles(ctrl);
    if (destCopy[0]) {
        DlSpeed_CleanupPartFiles(destCopy);
    }
}

void DlControl_Complete(DlControl *ctrl) {
    if (!ctrl) return;
    if (ctrl->csReady) EnterCriticalSection(&ctrl->cs);
    __atomic_store_n(&ctrl->stopFlag, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&ctrl->state, (LONG)DL_STATE_IDLE, __ATOMIC_RELEASE);
    ctrl->activeDestPath[0] = L'\0';
    if (ctrl->csReady) LeaveCriticalSection(&ctrl->cs);
}

DlState DlControl_GetState(const DlControl *ctrl) {
    if (!ctrl) return DL_STATE_IDLE;
    return (DlState)__atomic_load_n(&ctrl->state, __ATOMIC_ACQUIRE);
}

int DlSpeed_ComputeByteRanges(LONGLONG totalBytes, int maxChannels, DlByteRange *outRanges, int cap) {
    if (totalBytes <= 0 || !outRanges || cap <= 0) return 0;

    int channels;
    if (totalBytes > 1200000LL) {
        channels = 8;
    } else if (totalBytes > 250000LL) {
        channels = 6;
    } else if (totalBytes > 65536LL) {
        channels = 2;
    } else {
        channels = 1;
    }

    int limit = (maxChannels > 0) ? maxChannels : DL_DEFAULT_MAX_CHANNELS;
    if (channels > limit) channels = limit;
    if (channels > cap) channels = cap;
    if (channels < 1) channels = 1;
    if ((LONGLONG)channels > totalBytes) channels = (int)totalBytes;

    LONGLONG chunk = totalBytes / (LONGLONG)channels;
    for (int i = 0; i < channels; i++) {
        LONGLONG start = (LONGLONG)i * chunk;
        LONGLONG end = (i == channels - 1) ? (totalBytes - 1) : (((LONGLONG)(i + 1) * chunk) - 1);
        outRanges[i].start = start;
        outRanges[i].end = end;
    }
    return channels;
}

BOOL DlSpeed_SanitizeFilenameW(const wchar_t *rawTitle, wchar_t *outBuf, int maxLen) {
    if (!outBuf || maxLen <= 1) return FALSE;
    outBuf[0] = L'\0';

    if (rawTitle) {
        int pos = 0;
        for (const wchar_t *p = rawTitle; *p && pos < maxLen - 1; p++) {
            wchar_t ch = *p;
            if (ch < 32 || ch == L' ' || wcschr(L"\\/:*?\"<>|", ch) != NULL) {
                if (pos > 0 && outBuf[pos - 1] != L' ') {
                    outBuf[pos++] = L' ';
                }
            } else {
                outBuf[pos++] = ch;
            }
        }
        outBuf[pos] = L'\0';

        // Coklu bosluklari sadele ve bas/son bosluk-noktalari kirp
        int start = 0;
        while (outBuf[start] == L' ' || outBuf[start] == L'.') start++;
        if (start > 0) {
            memmove(outBuf, outBuf + start, (wcslen(outBuf + start) + 1) * sizeof(wchar_t));
        }
        int len = (int)wcslen(outBuf);
        while (len > 0 && (outBuf[len - 1] == L' ' || outBuf[len - 1] == L'.')) {
            outBuf[--len] = L'\0';
        }
    }

    if (!outBuf[0]) {
        wcsncpy(outBuf, L"Aurns_Track", maxLen - 1);
        outBuf[maxLen - 1] = L'\0';
    }
    return TRUE;
}

BOOL DlSpeed_BuildRangeUrlW(const wchar_t *baseUrl, LONGLONG start, LONGLONG end, wchar_t *outUrl, int maxLen) {
    if (!baseUrl || !baseUrl[0] || !outUrl || maxLen <= 0 || start < 0 || end < start) return FALSE;

    if (wcsstr(baseUrl, L"?range=") != NULL || wcsstr(baseUrl, L"&range=") != NULL) {
        if ((int)wcslen(baseUrl) >= maxLen) return FALSE;
        wcscpy(outUrl, baseUrl);
        return TRUE;
    }

    wchar_t sep = (wcschr(baseUrl, L'?') != NULL) ? L'&' : L'?';
    int written = _snwprintf(outUrl, maxLen - 1, L"%ls%lcrange=%lld-%lld", baseUrl, sep, start, end);
    if (written < 0 || written >= maxLen) {
        outUrl[maxLen - 1] = L'\0';
        return FALSE;
    }
    outUrl[written] = L'\0';
    return TRUE;
}

BOOL DlSpeed_ParseYtDlpPrintLine(const char *utf8Line, DlResolvedMedia *outMedia) {
    if (!utf8Line || !utf8Line[0] || !outMedia) return FALSE;
    memset(outMedia, 0, sizeof(*outMedia));

    // Format: id \t ext \t protocol \t filesize \t url \t title
    const char *p0 = utf8Line;
    const char *t1 = strchr(p0, '\t');
    if (!t1) return FALSE;
    const char *t2 = strchr(t1 + 1, '\t');
    if (!t2) return FALSE;
    const char *t3 = strchr(t2 + 1, '\t');
    if (!t3) return FALSE;
    const char *t4 = strchr(t3 + 1, '\t');
    if (!t4) return FALSE;
    const char *t5 = strchr(t4 + 1, '\t');
    if (!t5) return FALSE;

    char bufId[128] = {0};
    char bufExt[32] = {0};
    char bufProto[64] = {0};
    char bufSize[64] = {0};
    char bufUrl[8192] = {0};

    size_t l0 = (size_t)(t1 - p0);
    size_t l1 = (size_t)(t2 - (t1 + 1));
    size_t l2 = (size_t)(t3 - (t2 + 1));
    size_t l3 = (size_t)(t4 - (t3 + 1));
    size_t l4 = (size_t)(t5 - (t4 + 1));

    if (l0 == 0 || l0 >= sizeof(bufId)) return FALSE;
    if (l1 == 0 || l1 >= sizeof(bufExt)) return FALSE;
    if (l2 == 0 || l2 >= sizeof(bufProto)) return FALSE;
    if (l3 >= sizeof(bufSize)) return FALSE;
    if (l4 < 8 || l4 >= sizeof(bufUrl)) return FALSE;

    memcpy(bufId, p0, l0);
    memcpy(bufExt, t1 + 1, l1);
    memcpy(bufProto, t2 + 1, l2);
    memcpy(bufSize, t3 + 1, l3);
    memcpy(bufUrl, t4 + 1, l4);

    if (strncmp(bufUrl, "http://", 7) != 0 && strncmp(bufUrl, "https://", 8) != 0) {
        return FALSE;
    }

    MultiByteToWideChar(CP_UTF8, 0, bufId, -1, outMedia->id, 63);
    MultiByteToWideChar(CP_UTF8, 0, bufExt, -1, outMedia->ext, 15);
    MultiByteToWideChar(CP_UTF8, 0, bufProto, -1, outMedia->protocol, 31);
    MultiByteToWideChar(CP_UTF8, 0, bufUrl, -1, outMedia->url, 8191);

    const char *rawTitle = t5 + 1;
    MultiByteToWideChar(CP_UTF8, 0, rawTitle, -1, outMedia->title, 255);

    if (bufSize[0] >= '0' && bufSize[0] <= '9') {
        outMedia->fileSize = _atoi64(bufSize);
    } else {
        outMedia->fileSize = 0;
    }
    return TRUE;
}

typedef struct {
    wchar_t host[512];
    wchar_t basePath[8192];
    INTERNET_PORT port;
    BOOL isHttps;
} ParsedUrlParts;

static BOOL CrackUrlParts(const wchar_t *url, ParsedUrlParts *outParts) {
    if (!url || !outParts) return FALSE;
    memset(outParts, 0, sizeof(*outParts));

    URL_COMPONENTS uc;
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = outParts->host;
    uc.dwHostNameLength = 511;
    uc.lpszUrlPath = outParts->basePath;
    uc.dwUrlPathLength = 8191;

    if (!WinHttpCrackUrl(url, 0, 0, &uc)) {
        return FALSE;
    }
    if (uc.nScheme != INTERNET_SCHEME_HTTP && uc.nScheme != INTERNET_SCHEME_HTTPS) {
        return FALSE;
    }
    outParts->port = uc.nPort;
    outParts->isHttps = (uc.nScheme == INTERNET_SCHEME_HTTPS);
    return (outParts->host[0] != L'\0' && outParts->basePath[0] != L'\0');
}

typedef struct {
    const wchar_t *host;
    INTERNET_PORT port;
    BOOL isHttps;
    const wchar_t *baseUrl;
    const wchar_t *basePath;
    const wchar_t *partPath;
    const wchar_t *userAgent;
    LONGLONG totalBytes;
    volatile LONG *pCancelFlag;
    DlControl *ctrl;
    volatile LONG aborted;
    volatile LONGLONG bytesDone;
    volatile LONG lastPct;
    LONGLONG sliceDone[16];
    DlSpeedProgressFn onProgress;
    void *userData;
} ParallelDownloadCtx;

typedef struct {
    ParallelDownloadCtx *ctx;
    DlByteRange range;
    LONGLONG initialDone;
    int sliceIndex;
    BOOL succeeded;
} SliceWorkerArg;

static BOOL ShouldStopCtx(const ParallelDownloadCtx *ctx) {
    if (!ctx) return TRUE;
    if (ctx->pCancelFlag && *ctx->pCancelFlag != 0) return TRUE;
    if (ctx->ctrl && __atomic_load_n(&ctx->ctrl->stopFlag, __ATOMIC_ACQUIRE) != 0) return TRUE;
    if (__atomic_load_n(&ctx->aborted, __ATOMIC_RELAXED) != 0) return TRUE;
    return FALSE;
}

static BOOL ShouldStopFlags(volatile LONG *pCancelFlag, const DlControl *ctrl) {
    if (pCancelFlag && *pCancelFlag != 0) return TRUE;
    if (ctrl && __atomic_load_n(&ctrl->stopFlag, __ATOMIC_ACQUIRE) != 0) return TRUE;
    return FALSE;
}

static HINTERNET OpenFastWinHttpSession(const wchar_t *ua, DWORD accessType) {
    HINTERNET hSession = WinHttpOpen(ua, accessType, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return NULL;
    WinHttpSetTimeouts(hSession, 5000, 6000, 10000, 10000);
    DWORD maxConns = 16;
    WinHttpSetOption(hSession, WINHTTP_OPTION_MAX_CONNS_PER_SERVER, &maxConns, sizeof(maxConns));
    WinHttpSetOption(hSession, WINHTTP_OPTION_MAX_CONNS_PER_1_0_SERVER, &maxConns, sizeof(maxConns));
    return hSession;
}

static BOOL SaveResumeMeta(const wchar_t *resumePath,
                           LONGLONG totalBytes,
                           int partCount,
                           const DlByteRange *ranges,
                           const LONGLONG *sliceDone) {
    if (!resumePath || !resumePath[0] || totalBytes <= 0 || partCount <= 0 || partCount > 16) return FALSE;
    DlResumeMeta meta;
    memset(&meta, 0, sizeof(meta));
    meta.magic = DL_RESUME_MAGIC;
    meta.totalBytes = totalBytes;
    meta.partCount = partCount;
    for (int i = 0; i < partCount; i++) {
        meta.ranges[i] = ranges[i];
        LONGLONG maxSlice = (ranges[i].end - ranges[i].start) + 1;
        LONGLONG d = sliceDone[i];
        if (d < 0) d = 0;
        if (d > maxSlice) d = maxSlice;
        meta.done[i] = d;
    }
    HANDLE hFile = CreateFileW(resumePath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return FALSE;
    DWORD written = 0;
    BOOL ok = WriteFile(hFile, &meta, (DWORD)sizeof(meta), &written, NULL) && written == sizeof(meta);
    CloseHandle(hFile);
    return ok;
}

static BOOL LoadResumeMeta(const wchar_t *partPath,
                           const wchar_t *resumePath,
                           LONGLONG totalBytes,
                           int partCount,
                           const DlByteRange *ranges,
                           LONGLONG *outDone) {
    if (!partPath || !resumePath || totalBytes <= 0 || partCount <= 0 || partCount > 16 || !outDone) return FALSE;

    HANDLE hPart = CreateFileW(partPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hPart == INVALID_HANDLE_VALUE) return FALSE;
    LARGE_INTEGER partSize = {0};
    BOOL partOk = GetFileSizeEx(hPart, &partSize) && partSize.QuadPart == totalBytes;
    CloseHandle(hPart);
    if (!partOk) return FALSE;

    HANDLE hRes = CreateFileW(resumePath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hRes == INVALID_HANDLE_VALUE) return FALSE;
    DlResumeMeta meta;
    memset(&meta, 0, sizeof(meta));
    DWORD got = 0;
    BOOL readOk = ReadFile(hRes, &meta, (DWORD)sizeof(meta), &got, NULL) && got == sizeof(meta);
    CloseHandle(hRes);
    if (!readOk) return FALSE;

    if (meta.magic != DL_RESUME_MAGIC || meta.totalBytes != totalBytes || meta.partCount != partCount) {
        return FALSE;
    }
    for (int i = 0; i < partCount; i++) {
        if (meta.ranges[i].start != ranges[i].start || meta.ranges[i].end != ranges[i].end) {
            return FALSE;
        }
        LONGLONG maxSlice = (ranges[i].end - ranges[i].start) + 1;
        if (meta.done[i] < 0 || meta.done[i] > maxSlice) {
            return FALSE;
        }
    }
    for (int i = 0; i < partCount; i++) {
        outDone[i] = meta.done[i];
    }
    return TRUE;
}

static BOOL DownloadSingleFullStreamNoRange(const ParsedUrlParts *parts,
                                            const wchar_t *ua,
                                            const wchar_t *partPath,
                                            const wchar_t *destPath,
                                            LONGLONG expectedBytes,
                                            volatile LONG *pCancelFlag,
                                            DlControl *ctrl,
                                            DlSpeedProgressFn onProgress,
                                            void *userData) {
    if (!parts || !partPath || !destPath) return FALSE;
    DWORD accessTypes[2] = { WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY };
    BOOL ok = FALSE;
    BYTE *buf = (BYTE*)malloc(DL_SLICE_BUFFER_BYTES);
    if (!buf) return FALSE;

    for (int m = 0; m < 2 && !ok; m++) {
        if (ShouldStopFlags(pCancelFlag, ctrl)) break;
        HINTERNET hSess = OpenFastWinHttpSession(ua, accessTypes[m]);
        if (!DlControl_RegisterHandle(ctrl, hSess)) continue;
        HINTERNET hConn = WinHttpConnect(hSess, parts->host, parts->port, 0);
        if (!DlControl_RegisterHandle(ctrl, hConn)) {
            DlControl_CloseHandle(ctrl, &hSess);
            continue;
        }
        DWORD flags = parts->isHttps ? WINHTTP_FLAG_SECURE : 0;
        HINTERNET hReq = WinHttpOpenRequest(hConn, L"GET", parts->basePath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
        if (DlControl_RegisterHandle(ctrl, hReq)) {
            wchar_t uaHdr[512];
            _snwprintf(uaHdr, 511, L"User-Agent: %ls\r\nAccept: */*\r\n", ua);
            uaHdr[511] = L'\0';
            WinHttpAddRequestHeaders(hReq, uaHdr, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD);
            DWORD redir = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
            WinHttpSetOption(hReq, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof(redir));

            DeleteFileW(partPath);
            if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(hReq, NULL)) {
                DWORD statusCode = 0, scSize = sizeof(statusCode);
                WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &statusCode, &scSize, NULL);
                if (statusCode >= 200 && statusCode < 300) {
                    LONGLONG streamTotal = expectedBytes;
                    if (streamTotal <= 0) {
                        wchar_t lenBuf[64] = {0};
                        DWORD lenSize = sizeof(lenBuf);
                        if (WinHttpQueryHeaders(hReq, WINHTTP_QUERY_CONTENT_LENGTH, NULL, lenBuf, &lenSize, NULL)) {
                            streamTotal = _wtoi64(lenBuf);
                        }
                    }
                    HANDLE hFile = CreateFileW(partPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
                    if (hFile != INVALID_HANDLE_VALUE) {
                        LONGLONG readTotal = 0;
                        int lastPct = 5;
                        BOOL ioOk = TRUE;
                        DWORD got = 0;
                        while (!ShouldStopFlags(pCancelFlag, ctrl) &&
                               WinHttpReadData(hReq, buf, DL_SLICE_BUFFER_BYTES, &got) && got > 0) {
                            DWORD written = 0;
                            if (!WriteFile(hFile, buf, got, &written, NULL) || written != got) {
                                ioOk = FALSE;
                                break;
                            }
                            readTotal += (LONGLONG)got;
                            if (onProgress && streamTotal > 0) {
                                int pct = 5 + (int)((readTotal * 94LL) / streamTotal);
                                if (pct > 99) pct = 99;
                                if (pct > lastPct) {
                                    lastPct = pct;
                                    onProgress(pct, userData);
                                }
                            }
                        }
                        CloseHandle(hFile);
                        BOOL sizeOk = (streamTotal > 0) ? (readTotal >= streamTotal && readTotal >= 16384) : (readTotal >= 32768);
                        if (ioOk && sizeOk && !ShouldStopFlags(pCancelFlag, ctrl)) {
                            if (MoveFileExW(partPath, destPath, MOVEFILE_REPLACE_EXISTING)) {
                                if (onProgress) onProgress(100, userData);
                                ok = TRUE;
                            }
                        }
                    }
                }
            }
            if (!ok) DeleteFileW(partPath);
            DlControl_CloseHandle(ctrl, &hReq);
        }
        DlControl_CloseHandle(ctrl, &hConn);
        DlControl_CloseHandle(ctrl, &hSess);
    }
    free(buf);
    return ok;
}

static BOOL ProbeContentLengthViaHead(ParallelDownloadCtx *ctx, LONGLONG *outLen) {
    if (!ctx || !outLen) return FALSE;
    *outLen = 0;

    DWORD accessTypes[2] = { WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY };
    for (int i = 0; i < 2; i++) {
        if (ShouldStopCtx(ctx)) return FALSE;
        HINTERNET hSession = OpenFastWinHttpSession(ctx->userAgent, accessTypes[i]);
        if (!DlControl_RegisterHandle(ctx->ctrl, hSession)) continue;
        HINTERNET hConnect = WinHttpConnect(hSession, ctx->host, ctx->port, 0);
        if (!DlControl_RegisterHandle(ctx->ctrl, hConnect)) {
            DlControl_CloseHandle(ctx->ctrl, &hSession);
            continue;
        }

        DWORD flags = ctx->isHttps ? WINHTTP_FLAG_SECURE : 0;
        HINTERNET hReq = WinHttpOpenRequest(hConnect, L"HEAD", ctx->basePath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
        BOOL ok = FALSE;
        if (DlControl_RegisterHandle(ctx->ctrl, hReq)) {
            wchar_t uaHdr[512];
            _snwprintf(uaHdr, 511, L"User-Agent: %ls\r\nAccept: */*\r\n", ctx->userAgent);
            uaHdr[511] = L'\0';
            WinHttpAddRequestHeaders(hReq, uaHdr, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD);

            if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(hReq, NULL)) {
                DWORD statusCode = 0, scSize = sizeof(statusCode);
                WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &statusCode, &scSize, NULL);
                if (statusCode >= 200 && statusCode < 400) {
                    wchar_t lenBuf[64] = {0};
                    DWORD lenSize = sizeof(lenBuf);
                    if (WinHttpQueryHeaders(hReq, WINHTTP_QUERY_CONTENT_LENGTH, NULL, lenBuf, &lenSize, NULL)) {
                        LONGLONG clen = _wtoi64(lenBuf);
                        if (clen > 0) {
                            *outLen = clen;
                            ok = TRUE;
                        }
                    }
                }
            }
            DlControl_CloseHandle(ctx->ctrl, &hReq);
        }
        DlControl_CloseHandle(ctx->ctrl, &hConnect);
        DlControl_CloseHandle(ctx->ctrl, &hSession);
        if (ok) return TRUE;
    }
    return FALSE;
}

static void ReportAtomicProgress(ParallelDownloadCtx *ctx) {
    if (!ctx || !ctx->onProgress || ctx->totalBytes <= 0) return;
    LONGLONG done = __atomic_load_n(&ctx->bytesDone, __ATOMIC_RELAXED);
    int pct = 5 + (int)((done * 94LL) / ctx->totalBytes);
    if (pct < 5) pct = 5;
    if (pct > 99) pct = 99;

    LONG prev = __atomic_load_n(&ctx->lastPct, __ATOMIC_RELAXED);
    while (pct > prev) {
        if (__atomic_compare_exchange_n(&ctx->lastPct, &prev, (LONG)pct, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {
            ctx->onProgress(pct, ctx->userData);
            break;
        }
    }
}

static BOOL DownloadSingleSliceAttempt(ParallelDownloadCtx *ctx,
                                       HINTERNET hConnect,
                                       HANDLE hFile,
                                       BYTE *buffer,
                                       int sliceIndex,
                                       LONGLONG sliceStart,
                                       LONGLONG sliceEnd,
                                       BOOL useQueryRangeParam,
                                       LONGLONG *ioPartRead) {
    LONGLONG partRead = *ioPartRead;
    LONGLONG targetBytes = (sliceEnd - sliceStart) + 1;
    LONGLONG curStart = sliceStart + partRead;
    if (curStart > sliceEnd) return TRUE;
    if (ShouldStopCtx(ctx)) return FALSE;

    const wchar_t *reqPath = ctx->basePath;
    wchar_t *dynUrl = NULL;
    wchar_t *dynPath = NULL;

    if (useQueryRangeParam) {
        dynUrl = (wchar_t*)malloc(8192 * sizeof(wchar_t));
        if (!dynUrl) return FALSE;
        if (!DlSpeed_BuildRangeUrlW(ctx->baseUrl, curStart, sliceEnd, dynUrl, 8192)) {
            free(dynUrl);
            return FALSE;
        }
        ParsedUrlParts subParts;
        if (!CrackUrlParts(dynUrl, &subParts)) {
            free(dynUrl);
            return FALSE;
        }
        dynPath = _wcsdup(subParts.basePath);
        free(dynUrl);
        if (!dynPath) return FALSE;
        reqPath = dynPath;
    }

    DWORD flags = ctx->isHttps ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hReq = WinHttpOpenRequest(hConnect, L"GET", reqPath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (dynPath) free(dynPath);
    if (!DlControl_RegisterHandle(ctx->ctrl, hReq)) return FALSE;

    wchar_t headers[768];
    if (useQueryRangeParam) {
        _snwprintf(headers, 767, L"User-Agent: %ls\r\nAccept: */*\r\n", ctx->userAgent);
    } else {
        _snwprintf(headers, 767, L"User-Agent: %ls\r\nAccept: */*\r\nRange: bytes=%lld-%lld\r\n", ctx->userAgent, curStart, sliceEnd);
    }
    headers[767] = L'\0';
    WinHttpAddRequestHeaders(hReq, headers, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD);

    BOOL attemptOk = FALSE;
    if (!ShouldStopCtx(ctx) &&
        WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(hReq, NULL)) {
        DWORD statusCode = 0, scSize = sizeof(statusCode);
        WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &statusCode, &scSize, NULL);

        BOOL statusOk = (statusCode == 206 || statusCode == 200);
        if (statusOk && useQueryRangeParam && curStart == sliceStart) {
            wchar_t lenBuf[64] = {0};
            DWORD lenSize = sizeof(lenBuf);
            if (WinHttpQueryHeaders(hReq, WINHTTP_QUERY_CONTENT_LENGTH, NULL, lenBuf, &lenSize, NULL)) {
                LONGLONG respLen = _wtoi64(lenBuf);
                LONGLONG remainingNeed = targetBytes - partRead;
                if (respLen > 0 && respLen != remainingNeed) {
                    statusOk = FALSE;
                }
            }
        }
        if (statusOk && !useQueryRangeParam && statusCode == 200 && curStart > 0) {
            statusOk = FALSE;
        }

        if (statusOk) {
            LARGE_INTEGER seekPos;
            seekPos.QuadPart = curStart;
            if (SetFilePointerEx(hFile, seekPos, NULL, FILE_BEGIN)) {
                while (partRead < targetBytes) {
                    if (ShouldStopCtx(ctx)) break;
                    LONGLONG rem = targetBytes - partRead;
                    DWORD want = (rem > (LONGLONG)DL_SLICE_BUFFER_BYTES) ? (DWORD)DL_SLICE_BUFFER_BYTES : (DWORD)rem;
                    DWORD got = 0;
                    if (!WinHttpReadData(hReq, buffer, want, &got) || got == 0) {
                        break;
                    }
                    DWORD written = 0;
                    if (!WriteFile(hFile, buffer, got, &written, NULL) || written != got) {
                        break;
                    }
                    partRead += (LONGLONG)got;
                    *ioPartRead = partRead;
                    if (sliceIndex >= 0 && sliceIndex < 16) {
                        ctx->sliceDone[sliceIndex] = partRead;
                    }
                    __atomic_add_fetch(&ctx->bytesDone, (LONGLONG)got, __ATOMIC_RELAXED);
                    ReportAtomicProgress(ctx);
                }
                attemptOk = (partRead == targetBytes);
            }
        }
    }

    DlControl_CloseHandle(ctx->ctrl, &hReq);
    return attemptOk;
}

static DWORD WINAPI SliceDownloadThreadProc(LPVOID param) {
    SliceWorkerArg *arg = (SliceWorkerArg*)param;
    ParallelDownloadCtx *ctx = arg->ctx;
    arg->succeeded = FALSE;

    LONGLONG targetBytes = (arg->range.end - arg->range.start) + 1;
    LONGLONG partRead = arg->initialDone;
    if (partRead >= targetBytes) {
        ctx->sliceDone[arg->sliceIndex] = targetBytes;
        arg->succeeded = TRUE;
        return 0;
    }

    HANDLE hFile = CreateFileW(
        ctx->partPath,
        GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );
    if (hFile == INVALID_HANDLE_VALUE) {
        __atomic_store_n(&ctx->aborted, 1, __ATOMIC_RELAXED);
        return 1;
    }

    BYTE *buffer = (BYTE*)malloc(DL_SLICE_BUFFER_BYTES);
    if (!buffer) {
        CloseHandle(hFile);
        __atomic_store_n(&ctx->aborted, 1, __ATOMIC_RELAXED);
        return 1;
    }

    HINTERNET hSession = OpenFastWinHttpSession(ctx->userAgent, WINHTTP_ACCESS_TYPE_NO_PROXY);
    if (!DlControl_RegisterHandle(ctx->ctrl, hSession)) hSession = NULL;
    HINTERNET hConnect = hSession ? WinHttpConnect(hSession, ctx->host, ctx->port, 0) : NULL;
    if (!DlControl_RegisterHandle(ctx->ctrl, hConnect)) hConnect = NULL;

    BOOL useQueryRange = (wcsstr(ctx->baseUrl, L"googlevideo.com") != NULL);

    for (int attempt = 0; attempt <= DL_SLICE_MAX_RETRIES; attempt++) {
        if (ShouldStopCtx(ctx)) break;
        if (!hConnect) {
            DlControl_CloseHandle(ctx->ctrl, &hSession);
            hSession = OpenFastWinHttpSession(ctx->userAgent, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY);
            if (!DlControl_RegisterHandle(ctx->ctrl, hSession)) hSession = NULL;
            hConnect = hSession ? WinHttpConnect(hSession, ctx->host, ctx->port, 0) : NULL;
            if (!DlControl_RegisterHandle(ctx->ctrl, hConnect)) hConnect = NULL;
            if (!hConnect) continue;
        }

        if (DownloadSingleSliceAttempt(ctx, hConnect, hFile, buffer, arg->sliceIndex, arg->range.start, arg->range.end, useQueryRange, &partRead)) {
            arg->succeeded = TRUE;
            break;
        }
        if (useQueryRange) {
            useQueryRange = FALSE;
            if (ShouldStopCtx(ctx)) break;
            if (DownloadSingleSliceAttempt(ctx, hConnect, hFile, buffer, arg->sliceIndex, arg->range.start, arg->range.end, FALSE, &partRead)) {
                arg->succeeded = TRUE;
                break;
            }
        }
        if (ShouldStopCtx(ctx)) break;
        if (attempt == 0) {
            DlControl_CloseHandle(ctx->ctrl, &hConnect);
            DlControl_CloseHandle(ctx->ctrl, &hSession);
            hSession = OpenFastWinHttpSession(ctx->userAgent, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY);
            if (!DlControl_RegisterHandle(ctx->ctrl, hSession)) hSession = NULL;
            hConnect = hSession ? WinHttpConnect(hSession, ctx->host, ctx->port, 0) : NULL;
            if (!DlControl_RegisterHandle(ctx->ctrl, hConnect)) hConnect = NULL;
        }
        if (attempt < DL_SLICE_MAX_RETRIES && !ShouldStopCtx(ctx)) {
            Sleep((DWORD)(80 * (attempt + 1)));
        }
    }

    DlControl_CloseHandle(ctx->ctrl, &hConnect);
    DlControl_CloseHandle(ctx->ctrl, &hSession);
    free(buffer);
    CloseHandle(hFile);

    if (!arg->succeeded) {
        __atomic_store_n(&ctx->aborted, 1, __ATOMIC_RELAXED);
    }
    return arg->succeeded ? 0 : 1;
}

static BOOL RunParallelHttpDownloadInternal(const DlSpeedRequest *req,
                                            volatile LONG *pCancelFlag,
                                            DlControl *ctrl,
                                            DlSpeedProgressFn onProgress,
                                            void *userData) {
    if (!req || !req->url || !req->url[0] || !req->destPath || !req->destPath[0]) return FALSE;
    if (ShouldStopFlags(pCancelFlag, ctrl)) return FALSE;

    ParsedUrlParts *parts = (ParsedUrlParts*)calloc(1, sizeof(ParsedUrlParts));
    if (!parts) return FALSE;
    if (!CrackUrlParts(req->url, parts)) {
        free(parts);
        return FALSE;
    }

    const wchar_t *ua = (req->userAgent && req->userAgent[0]) ? req->userAgent : DL_DEFAULT_UA;

    wchar_t partPath[MAX_PATH + 32];
    wchar_t resumePath[MAX_PATH + 32];
    BuildPartAndResumePaths(req->destPath, partPath, MAX_PATH + 32, resumePath, MAX_PATH + 32);

    if (ctrl) {
        if (ctrl->csReady) EnterCriticalSection(&ctrl->cs);
        wcsncpy(ctrl->activeDestPath, req->destPath, MAX_PATH - 1);
        ctrl->activeDestPath[MAX_PATH - 1] = L'\0';
        if (ctrl->csReady) LeaveCriticalSection(&ctrl->cs);
    }

    ParallelDownloadCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.host = parts->host;
    ctx.port = parts->port;
    ctx.isHttps = parts->isHttps;
    ctx.baseUrl = req->url;
    ctx.basePath = parts->basePath;
    ctx.partPath = partPath;
    ctx.userAgent = ua;
    ctx.totalBytes = req->knownTotalBytes;
    ctx.pCancelFlag = pCancelFlag;
    ctx.ctrl = ctrl;
    ctx.lastPct = 5;
    ctx.onProgress = onProgress;
    ctx.userData = userData;

    if (ctx.totalBytes <= 0) {
        LONGLONG probed = 0;
        if (ProbeContentLengthViaHead(&ctx, &probed) && probed > 0) {
            ctx.totalBytes = probed;
        }
    }

    if (ShouldStopFlags(pCancelFlag, ctrl)) {
        if (ctrl && DlControl_GetState(ctrl) == DL_STATE_CANCELLED) {
            DlSpeed_CleanupPartFiles(req->destPath);
        }
        free(parts);
        return FALSE;
    }

    if (ctx.totalBytes <= 0 || (req->maxChannels <= 1 && !ctrl)) {
        DeleteFileW(partPath);
        DeleteFileW(resumePath);
        BOOL directOk = DownloadSingleFullStreamNoRange(parts, ua, partPath, req->destPath, ctx.totalBytes, pCancelFlag, ctrl, onProgress, userData);
        free(parts);
        return directOk;
    }

    DlByteRange ranges[16];
    int partCount = DlSpeed_ComputeByteRanges(ctx.totalBytes, req->maxChannels, ranges, 16);
    if (partCount <= 0) {
        free(parts);
        return FALSE;
    }

    LONGLONG initialDone[16];
    memset(initialDone, 0, sizeof(initialDone));
    BOOL resumingFromPart = LoadResumeMeta(partPath, resumePath, ctx.totalBytes, partCount, ranges, initialDone);

    if (resumingFromPart) {
        LONGLONG sumDone = 0;
        for (int i = 0; i < partCount; i++) {
            ctx.sliceDone[i] = initialDone[i];
            sumDone += initialDone[i];
        }
        ctx.bytesDone = sumDone;
        int initPct = 5 + (int)((sumDone * 94LL) / ctx.totalBytes);
        if (initPct < 5) initPct = 5;
        if (initPct > 99) initPct = 99;
        ctx.lastPct = (LONG)initPct;
        if (onProgress) onProgress(initPct, userData);
    } else {
        DeleteFileW(partPath);
        DeleteFileW(resumePath);

        HANDLE hPre = CreateFileW(partPath, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (hPre == INVALID_HANDLE_VALUE) {
            free(parts);
            return FALSE;
        }
        LARGE_INTEGER liTotal;
        liTotal.QuadPart = ctx.totalBytes;
        BOOL allocOk = SetFilePointerEx(hPre, liTotal, NULL, FILE_BEGIN) && SetEndOfFile(hPre);
        CloseHandle(hPre);
        if (!allocOk) {
            DeleteFileW(partPath);
            free(parts);
            return FALSE;
        }
        if (onProgress) onProgress(5, userData);
    }

    SliceWorkerArg args[16];
    HANDLE threads[16];
    int started = 0;
    for (int i = 0; i < partCount; i++) {
        args[i].ctx = &ctx;
        args[i].range = ranges[i];
        args[i].initialDone = initialDone[i];
        args[i].sliceIndex = i;
        args[i].succeeded = FALSE;
        threads[i] = CreateThread(NULL, 0, SliceDownloadThreadProc, &args[i], 0, NULL);
        if (threads[i]) {
            started++;
        } else {
            __atomic_store_n(&ctx.aborted, 1, __ATOMIC_RELAXED);
            break;
        }
    }

    if (started > 0) {
        WaitForMultipleObjects((DWORD)started, threads, TRUE, INFINITE);
        for (int i = 0; i < started; i++) {
            CloseHandle(threads[i]);
        }
    }

    BOOL allOk = (started == partCount) && !ShouldStopFlags(pCancelFlag, ctrl);
    for (int i = 0; allOk && i < partCount; i++) {
        if (!args[i].succeeded) allOk = FALSE;
    }

    if (allOk) {
        HANDLE hVerify = CreateFileW(partPath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (hVerify != INVALID_HANDLE_VALUE) {
            LARGE_INTEGER realSize;
            realSize.QuadPart = 0;
            if (!GetFileSizeEx(hVerify, &realSize) || realSize.QuadPart != ctx.totalBytes || realSize.QuadPart < 1024) {
                allOk = FALSE;
            } else {
                // Windows Media Foundation ftypdash + edts/elst (0:00 PLAYBACK_ENDED) hatasini onlemek icin edts -> free
                BYTE hdr[1024];
                DWORD nRead = 0;
                if (ReadFile(hVerify, hdr, sizeof(hdr), &nRead, NULL) && nRead >= 64 &&
                    memcmp(hdr + 4, "ftypdash", 8) == 0) {
                    for (DWORD i = 24; i + 16 <= nRead; i++) {
                        if (hdr[i] == 0 && hdr[i + 1] == 0 && hdr[i + 2] == 0 &&
                            hdr[i + 3] >= 16 && hdr[i + 3] <= 128 &&
                            memcmp(hdr + i + 4, "edts", 4) == 0 &&
                            memcmp(hdr + i + 12, "elst", 4) == 0) {
                            memcpy(hdr + i + 4, "free", 4);
                            LARGE_INTEGER zero = {0};
                            if (SetFilePointerEx(hVerify, zero, NULL, FILE_BEGIN)) {
                                DWORD nWr = 0;
                                WriteFile(hVerify, hdr, nRead, &nWr, NULL);
                            }
                            break;
                        }
                    }
                }
            }
            CloseHandle(hVerify);
        } else {
            allOk = FALSE;
        }
    }

    if (allOk) {
        if (MoveFileExW(partPath, req->destPath, MOVEFILE_REPLACE_EXISTING)) {
            DeleteFileW(resumePath);
            if (onProgress) onProgress(100, userData);
            free(parts);
            return TRUE;
        }
        allOk = FALSE;
    }

    BOOL isPaused = (ctrl && DlControl_GetState(ctrl) == DL_STATE_PAUSED);
    BOOL isCancelled = (ctrl && DlControl_GetState(ctrl) == DL_STATE_CANCELLED) || (pCancelFlag && *pCancelFlag != 0);

    if (isPaused) {
        SaveResumeMeta(resumePath, ctx.totalBytes, partCount, ranges, ctx.sliceDone);
        free(parts);
        return FALSE;
    }

    DlSpeed_CleanupPartFiles(req->destPath);
    if (!isCancelled) {
        allOk = DownloadSingleFullStreamNoRange(parts, ua, partPath, req->destPath, ctx.totalBytes, pCancelFlag, ctrl, onProgress, userData);
    }

    free(parts);
    return allOk;
}

BOOL DlSpeed_RunParallelHttpDownload(const DlSpeedRequest *req,
                                     volatile LONG *pCancelFlag,
                                     DlSpeedProgressFn onProgress,
                                     void *userData) {
    return RunParallelHttpDownloadInternal(req, pCancelFlag, NULL, onProgress, userData);
}

BOOL DlSpeed_RunParallelHttpDownloadEx(const DlSpeedRequest *req,
                                       DlControl *ctrl,
                                       DlSpeedProgressFn onProgress,
                                       void *userData) {
    if (ctrl && (DlControl_GetState(ctrl) == DL_STATE_IDLE || DlControl_GetState(ctrl) == DL_STATE_CANCELLED)) {
        DlControl_Begin(ctrl);
    }
    return RunParallelHttpDownloadInternal(req, NULL, ctrl, onProgress, userData);
}
