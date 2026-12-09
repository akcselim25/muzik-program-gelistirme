#include <windows.h>
#include <shlwapi.h>
#include <shlobj.h>
#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "search.h"
#include "playlist.h"
#include "dl_speed.h"
#include "innertube.h"
#include "updater.h"

static HWND             g_hNotifyWnd = NULL;
static CRITICAL_SECTION g_searchCs;
static BOOL             g_searchCsReady = FALSE;

static wchar_t          g_downloadFolder[MAX_PATH] = {0};
static wchar_t          g_activeDlTitle[256] = {0};
static wchar_t          g_activeDlId[64] = {0};

#define SEARCH_DL_QUEUE_MAX 64
typedef struct {
    wchar_t id[64];
    wchar_t url[512];
    wchar_t title[256];
    wchar_t folder[MAX_PATH];
} SearchDlQueueItem;

static SearchDlQueueItem g_dlQueue[SEARCH_DL_QUEUE_MAX];
static int               g_dlQueueCount = 0;
static SearchDlQueueItem g_activeItem;
static BOOL              g_hasActiveItem = FALSE;
static volatile LONG     g_dlCancelAll = 0;
static DlControl         g_dlCtrl;
static HANDLE            g_dlThreadHandle = NULL;
static SearchDownloadHookFn g_dlTestHook = NULL;

static SearchEngineItem g_results[SEARCH_MAX_RESULTS];
static int              g_resultCount = 0;
static volatile LONG    g_isSearching = 0;
static volatile LONG    g_isDownloading = 0;
static volatile LONG    g_downloadPct = -1;
static volatile LONG    g_downloadingIdx = -1;
static volatile LONG    g_searchGen = 0;
static volatile LONG    g_searchCancelSlots[16] = {0};

void Search_GetActiveDownloadTitle(wchar_t *outTitle, int maxLen) {
    if (!outTitle || maxLen <= 0) return;
    if (g_searchCsReady) {
        EnterCriticalSection(&g_searchCs);
        wcsncpy(outTitle, g_activeDlTitle, maxLen - 1);
        outTitle[maxLen - 1] = L'\0';
        LeaveCriticalSection(&g_searchCs);
    } else {
        wcsncpy(outTitle, g_activeDlTitle, maxLen - 1);
        outTitle[maxLen - 1] = L'\0';
    }
}

const wchar_t* Search_GetDownloadFolder(void) {
    return g_downloadFolder;
}

static int ParseYtDlpPercentLine(const char *line) {
    if (!line) return -1;
    const char *dlTag = strstr(line, "[download]");
    if (!dlTag) return -1;
    const char *pctSign = strchr(dlTag + 10, '%');
    if (!pctSign) return -1;

    const char *p = pctSign - 1;
    while (p > dlTag && ((*p >= '0' && *p <= '9') || *p == '.')) {
        p--;
    }
    p++;
    if (p >= pctSign) return -1;

    double val = atof(p);
    if (val < 0.0 || val > 100.0) return -1;
    return (int)(val + 0.5);
}

static BOOL FileExistsNonDirW(const wchar_t *path) {
    if (!path || !path[0]) return FALSE;
    DWORD attr = GetFileAttributesW(path);
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
}

static BOOL DownloadBinaryWinHttpWithRedirect(const wchar_t *url, const wchar_t *destPath, volatile LONG *pCancelFlag) {
    if (!url || !destPath) return FALSE;
    URL_COMPONENTS uc;
    wchar_t host[256] = {0}, pathBuf[2048] = {0};
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host;
    uc.dwHostNameLength = 255;
    uc.lpszUrlPath = pathBuf;
    uc.dwUrlPathLength = 2047;
    if (!WinHttpCrackUrl(url, 0, 0, &uc) || !host[0] || !pathBuf[0]) return FALSE;

    DWORD accessTypes[2] = { WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY };
    BOOL ok = FALSE;
    for (int modeIdx = 0; modeIdx < 2 && !ok; modeIdx++) {
        if (pCancelFlag && *pCancelFlag != 0) break;
        HINTERNET hSession = WinHttpOpen(L"Aurns/1.0", accessTypes[modeIdx], WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!hSession) continue;
        WinHttpSetTimeouts(hSession, 10000, 10000, 20000, 30000);

        HINTERNET hConnect = WinHttpConnect(hSession, host, uc.nPort, 0);
        if (!hConnect) {
            WinHttpCloseHandle(hSession);
            continue;
        }

        DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
        HINTERNET hReq = WinHttpOpenRequest(hConnect, L"GET", pathBuf, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
        if (!hReq) {
            WinHttpCloseHandle(hConnect);
            WinHttpCloseHandle(hSession);
            continue;
        }

        DWORD redir = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
        WinHttpSetOption(hReq, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof(redir));

        wchar_t partPath[MAX_PATH + 16];
        _snwprintf(partPath, MAX_PATH + 15, L"%ls.part", destPath);
        partPath[MAX_PATH + 15] = L'\0';
        DeleteFileW(partPath);

        if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
            WinHttpReceiveResponse(hReq, NULL)) {
            DWORD statusCode = 0, scSize = sizeof(statusCode);
            WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &statusCode, &scSize, NULL);
            if (statusCode >= 200 && statusCode < 300) {
                HANDLE hFile = CreateFileW(partPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
                if (hFile != INVALID_HANDLE_VALUE) {
                    const DWORD bufSize = 131072;
                    BYTE *buf = (BYTE*)malloc(bufSize);
                    if (buf) {
                        DWORD got = 0;
                        LONGLONG total = 0;
                        BOOL ioOk = TRUE;
                        while ((!pCancelFlag || *pCancelFlag == 0) &&
                               WinHttpReadData(hReq, buf, bufSize, &got) && got > 0) {
                            DWORD written = 0;
                            if (!WriteFile(hFile, buf, got, &written, NULL) || written != got) {
                                ioOk = FALSE;
                                break;
                            }
                            total += got;
                        }
                        free(buf);
                        CloseHandle(hFile);
                        if (ioOk && (!pCancelFlag || *pCancelFlag == 0) && total > 500000 && Updater_HasValidPeHeader(partPath)) {
                            ok = MoveFileExW(partPath, destPath, MOVEFILE_REPLACE_EXISTING);
                        }
                    } else {
                        CloseHandle(hFile);
                    }
                }
            }
        }
        if (!ok) DeleteFileW(partPath);

        WinHttpCloseHandle(hReq);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
    }
    return ok;
}

static BOOL ResolveYtDlpCommandEx(wchar_t *outCmd, int maxLen, BOOL allowAutoDownload, volatile LONG *pCancelFlag) {
    if (!outCmd || maxLen <= 0) return FALSE;
    outCmd[0] = L'\0';

    // 1. Aurns.exe yanindaki yt-dlp.exe
    wchar_t localExe[MAX_PATH] = {0};
    if (GetModuleFileNameW(NULL, localExe, MAX_PATH - 1) > 0) {
        PathRemoveFileSpecW(localExe);
        PathAppendW(localExe, L"yt-dlp.exe");
        if (FileExistsNonDirW(localExe)) {
            _snwprintf(outCmd, maxLen - 1, L"\"%ls\"", localExe);
            outCmd[maxLen - 1] = L'\0';
            return TRUE;
        }
    }

    // 2. %LOCALAPPDATA%\Aurns\yt-dlp.exe
    wchar_t appDataDir[MAX_PATH] = {0};
    wchar_t cachedYtExe[MAX_PATH] = {0};
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, SHGFP_TYPE_CURRENT, appDataDir)) && appDataDir[0]) {
        PathAppendW(appDataDir, L"Aurns");
        SHCreateDirectoryExW(NULL, appDataDir, NULL);
        _snwprintf(cachedYtExe, MAX_PATH - 1, L"%ls\\yt-dlp.exe", appDataDir);
        cachedYtExe[MAX_PATH - 1] = L'\0';
        if (FileExistsNonDirW(cachedYtExe)) {
            _snwprintf(outCmd, maxLen - 1, L"\"%ls\"", cachedYtExe);
            outCmd[maxLen - 1] = L'\0';
            return TRUE;
        }
    }

    // 3. Sistem PATH uzerinde var mi?
    wchar_t pathExe[MAX_PATH] = {0};
    if (SearchPathW(NULL, L"yt-dlp.exe", NULL, MAX_PATH - 1, pathExe, NULL) > 0 && FileExistsNonDirW(pathExe)) {
        _snwprintf(outCmd, maxLen - 1, L"\"%ls\"", pathExe);
        outCmd[maxLen - 1] = L'\0';
        return TRUE;
    }

    // 4. Yalnizca yedek akista gerekirse resmi yt-dlp.exe surumunu otomatik indir
    if (allowAutoDownload && cachedYtExe[0]) {
        if (DownloadBinaryWinHttpWithRedirect(
                L"https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe",
                cachedYtExe,
                pCancelFlag)) {
            _snwprintf(outCmd, maxLen - 1, L"\"%ls\"", cachedYtExe);
            outCmd[maxLen - 1] = L'\0';
            return TRUE;
        }
    }

    return FALSE;
}

static BOOL BuildSafeTrackDestPath(const wchar_t *destFolder,
                                   const wchar_t *rawTitle,
                                   const wchar_t *id,
                                   const wchar_t *ext,
                                   wchar_t *outPath,
                                   int maxLen) {
    if (!destFolder || !destFolder[0] || !id || !id[0] || !ext || !ext[0] || !outPath || maxLen < MAX_PATH) {
        return FALSE;
    }
    wchar_t cleanTitle[256];
    DlSpeed_SanitizeFilenameW((rawTitle && rawTitle[0]) ? rawTitle : id, cleanTitle, 256);

    size_t folderLen = wcslen(destFolder);
    size_t suffixLen = 4 + wcslen(id) + 2 + wcslen(ext) + 8;
    if (folderLen + suffixLen + 10 >= (size_t)maxLen) return FALSE;

    size_t maxTitleLen = (size_t)maxLen - folderLen - suffixLen - 1;
    if (wcslen(cleanTitle) > maxTitleLen) {
        cleanTitle[maxTitleLen] = L'\0';
    }
    _snwprintf(outPath, maxLen - 1, L"%ls\\%ls [%ls].%ls", destFolder, cleanTitle, id, ext);
    outPath[maxLen - 1] = L'\0';
    return TRUE;
}

static BOOL ResolveDirectAudioMeta(const wchar_t *ytExe,
                                   const wchar_t *targetSpec,
                                   volatile LONG *pCancelFlag,
                                   DlResolvedMedia *outMedia) {
    if (!ytExe || !targetSpec || !outMedia) return FALSE;
    memset(outMedia, 0, sizeof(*outMedia));

    wchar_t cmdLine[2048];
    _snwprintf(cmdLine, 2047,
               L"%s --encoding utf-8 --no-warnings --no-playlist -f \"ba[ext=m4a]/ba\" --print \"%%(id)s\t%%(ext)s\t%%(protocol)s\t%%(filesize)s\t%%(url)s\t%%(title)s\" \"%s\"",
               ytExe, targetSpec);
    cmdLine[2047] = L'\0';

    HANDLE hRead = NULL, hWrite = NULL;
    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
    if (!CreatePipe(&hRead, &hWrite, &sa, 0)) {
        return FALSE;
    }
    SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hWrite;
    si.hStdError  = NULL;

    PROCESS_INFORMATION pi = {0};
    if (!CreateProcessW(NULL, cmdLine, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(hRead);
        CloseHandle(hWrite);
        return FALSE;
    }
    CloseHandle(hWrite);

    char *lineBuf = (char*)malloc(16384);
    int linePos = 0;
    BOOL found = FALSE;
    if (lineBuf) {
        char buf[2048];
        DWORD bytesRead = 0;
        while (ReadFile(hRead, buf, sizeof(buf), &bytesRead, NULL) && bytesRead > 0) {
            if (pCancelFlag && *pCancelFlag != 0) {
                TerminateProcess(pi.hProcess, 1);
                break;
            }
            for (DWORD i = 0; i < bytesRead; i++) {
                char ch = buf[i];
                if (ch == '\n' || ch == '\r') {
                    if (linePos > 0) {
                        lineBuf[linePos] = '\0';
                        if (!found && DlSpeed_ParseYtDlpPrintLine(lineBuf, outMedia)) {
                            found = TRUE;
                        }
                        linePos = 0;
                    }
                } else if (linePos < 16383) {
                    lineBuf[linePos++] = ch;
                }
            }
        }
        if (!found && linePos > 0) {
            lineBuf[linePos] = '\0';
            if (DlSpeed_ParseYtDlpPrintLine(lineBuf, outMedia)) {
                found = TRUE;
            }
        }
        free(lineBuf);
    }

    CloseHandle(hRead);
    WaitForSingleObject(pi.hProcess, 10000);
    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    if (pCancelFlag && *pCancelFlag != 0) return FALSE;
    return (found && exitCode == 0);
}

static BOOL RunYtDlpDirectFallback(const wchar_t *ytExe,
                                   const wchar_t *targetSpec,
                                   const wchar_t *destFolder,
                                   volatile LONG *pCancelFlag,
                                   YtDlpProgressFn onProgress,
                                   void *userData) {
    wchar_t cmdLine[2048];
    _snwprintf(cmdLine, 2047,
               L"%s --progress --newline --no-warnings --no-part --force-overwrites --retries 3 --fragment-retries 3 --concurrent-fragments 8 --http-chunk-size 4M --buffer-size 16M -f \"ba[ext=m4a]/ba\" --no-playlist -o \"%s\\%%(title)s [%%(id)s].%%(ext)s\" \"%s\"",
               ytExe, destFolder, targetSpec);
    cmdLine[2047] = L'\0';

    HANDLE hRead = NULL, hWrite = NULL;
    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
    if (!CreatePipe(&hRead, &hWrite, &sa, 0)) {
        return FALSE;
    }
    SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hWrite;
    si.hStdError  = hWrite;

    PROCESS_INFORMATION pi = {0};
    if (!CreateProcessW(NULL, cmdLine, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(hRead);
        CloseHandle(hWrite);
        return FALSE;
    }
    CloseHandle(hWrite);

    char buffer[1024];
    char lineBuf[512];
    int linePos = 0;
    int bestPct = 3;
    DWORD bytesRead = 0;
    ULONGLONG startMs = GetTickCount64();

    for (;;) {
        if (pCancelFlag && *pCancelFlag != 0) {
            TerminateProcess(pi.hProcess, 1);
            break;
        }
        DWORD avail = 0;
        if (!PeekNamedPipe(hRead, NULL, 0, NULL, &avail, NULL)) {
            break;
        }
        if (avail == 0) {
            DWORD w = WaitForSingleObject(pi.hProcess, 150);
            if (w == WAIT_OBJECT_0) {
                if (!PeekNamedPipe(hRead, NULL, 0, NULL, &avail, NULL) || avail == 0) break;
            } else if (GetTickCount64() - startMs > 45000ULL) {
                TerminateProcess(pi.hProcess, 1);
                break;
            } else {
                continue;
            }
        }
        DWORD toRead = (avail < sizeof(buffer) - 1) ? avail : (DWORD)(sizeof(buffer) - 1);
        if (!ReadFile(hRead, buffer, toRead, &bytesRead, NULL) || bytesRead == 0) {
            break;
        }
        for (DWORD i = 0; i < bytesRead; i++) {
            char ch = buffer[i];
            if (ch == '\n' || ch == '\r') {
                if (linePos > 0) {
                    lineBuf[linePos] = '\0';
                    int pct = ParseYtDlpPercentLine(lineBuf);
                    if (pct >= 0) {
                        if (pct > 99) pct = 99;
                        if (pct > bestPct) {
                            bestPct = pct;
                            if (onProgress) onProgress(bestPct, userData);
                        }
                    }
                    linePos = 0;
                }
            } else if (linePos < (int)sizeof(lineBuf) - 1) {
                lineBuf[linePos++] = ch;
            }
        }
    }

    CloseHandle(hRead);
    WaitForSingleObject(pi.hProcess, 5000);
    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    if (pCancelFlag && *pCancelFlag != 0) return FALSE;
    BOOL success = (exitCode == 0);
    if (success && onProgress) {
        onProgress(100, userData);
    }
    return success;
}

static BOOL TryDirectInnertubeDownload(const wchar_t *targetSpec,
                                       const wchar_t *destFolder,
                                       volatile LONG *pCancelFlag,
                                       DlControl *ctrl,
                                       YtDlpProgressFn onProgress,
                                       void *userData) {
    if (!targetSpec || !targetSpec[0] || !destFolder || !destFolder[0]) return FALSE;
    volatile LONG *effCancel = pCancelFlag ? pCancelFlag : (ctrl ? &ctrl->stopFlag : NULL);
    if (effCancel && *effCancel != 0) return FALSE;

    wchar_t videoId[64] = {0};
    wchar_t fallbackTitle[256] = {0};

    if (!Innertube_ExtractVideoIdW(targetSpec, videoId, 64)) {
        const wchar_t *searchText = targetSpec;
        if (_wcsnicmp(targetSpec, L"ytsearch1:", 10) == 0) {
            searchText = targetSpec + 10;
        } else if (wcsstr(targetSpec, L"://") != NULL) {
            return FALSE;
        }
        while (*searchText == L' ' || *searchText == L'\t') searchText++;
        if (!searchText[0]) return FALSE;

        InnertubeSearchItem firstHit;
        if (Innertube_Search(searchText, &firstHit, 1, effCancel) <= 0 || !firstHit.id[0]) {
            return FALSE;
        }
        wcsncpy(videoId, firstHit.id, 63);
        videoId[63] = L'\0';
        wcsncpy(fallbackTitle, firstHit.title, 255);
        fallbackTitle[255] = L'\0';
    }

    if (effCancel && *effCancel != 0) return FALSE;

    InnertubeStreamInfo *stream = (InnertubeStreamInfo*)calloc(1, sizeof(InnertubeStreamInfo));
    if (!stream) return FALSE;

    BOOL ok = FALSE;
    for (int resolveAttempt = 0; resolveAttempt < 2 && !ok; resolveAttempt++) {
        if (effCancel && *effCancel != 0) break;
        if (resolveAttempt > 0) {
            Innertube_InvalidateCachedStream(videoId);
        }
        memset(stream, 0, sizeof(*stream));
        if (!Innertube_ResolveAudioStream(videoId, stream, effCancel)) {
            break;
        }
        BOOL isManifest = (wcsstr(stream->url, L"manifest.googlevideo.com") != NULL ||
                           wcsstr(stream->url, L".m3u8") != NULL);
        if (!isManifest && stream->url[0]) {
            const wchar_t *useTitle = stream->title[0] ? stream->title : fallbackTitle;
            const wchar_t *useExt = stream->ext[0] ? stream->ext : L"m4a";
            wchar_t destPath[MAX_PATH];
            if (BuildSafeTrackDestPath(destFolder, useTitle, videoId, useExt, destPath, MAX_PATH)) {
                DlSpeedRequest dlReq;
                memset(&dlReq, 0, sizeof(dlReq));
                dlReq.url = stream->url;
                dlReq.destPath = destPath;
                dlReq.userAgent = stream->userAgent;
                dlReq.knownTotalBytes = stream->contentLength;
                dlReq.maxChannels = 8;

                BOOL stepOk = ctrl
                    ? DlSpeed_RunParallelHttpDownloadEx(&dlReq, ctrl, onProgress, userData)
                    : DlSpeed_RunParallelHttpDownload(&dlReq, effCancel, onProgress, userData);

                if (stepOk) {
                    ok = TRUE;
                } else if (!effCancel || *effCancel == 0) {
                    dlReq.maxChannels = 1;
                    stepOk = ctrl
                        ? DlSpeed_RunParallelHttpDownloadEx(&dlReq, ctrl, onProgress, userData)
                        : DlSpeed_RunParallelHttpDownload(&dlReq, effCancel, onProgress, userData);
                    if (stepOk) {
                        ok = TRUE;
                    }
                }
            }
        }
    }

    free(stream);
    return ok;
}

static BOOL RunYtDlpDownloadInternal(const wchar_t *targetSpec,
                                     const wchar_t *destFolder,
                                     volatile LONG *pCancelFlag,
                                     DlControl *ctrl,
                                     YtDlpProgressFn onProgress,
                                     void *userData) {
    if (!targetSpec || !targetSpec[0] || !destFolder || !destFolder[0]) return FALSE;
    volatile LONG *effCancel = pCancelFlag ? pCancelFlag : (ctrl ? &ctrl->stopFlag : NULL);
    if (effCancel && *effCancel != 0) return FALSE;

    SHCreateDirectoryExW(NULL, destFolder, NULL);
    if (onProgress) onProgress(2, userData);

    // 1. Sifir dis dosya bagimlilikli yerel Innertube + 8 kanalli WinHTTP motoru
    if (TryDirectInnertubeDownload(targetSpec, destFolder, pCancelFlag, ctrl, onProgress, userData)) {
        return TRUE;
    }
    if (effCancel && *effCancel != 0) return FALSE;

    // 2. Yedek Cozucu: Varsa mevcut yt-dlp.exe'yi kullan, yoksa otomatik indirip calistir
    wchar_t ytExe[MAX_PATH + 8];
    if (!ResolveYtDlpCommandEx(ytExe, MAX_PATH + 8, TRUE, effCancel)) {
        return FALSE;
    }

    DlResolvedMedia *media = (DlResolvedMedia*)malloc(sizeof(DlResolvedMedia));
    if (media) {
        if (ResolveDirectAudioMeta(ytExe, targetSpec, effCancel, media)) {
            BOOL isDirectHttp = (_wcsicmp(media->protocol, L"https") == 0 || _wcsicmp(media->protocol, L"http") == 0);
            BOOL isManifest = (wcsstr(media->url, L"manifest.googlevideo.com") != NULL ||
                               wcsstr(media->url, L".m3u8") != NULL);
            if (isDirectHttp && !isManifest) {
                wchar_t destPath[MAX_PATH];
                if (BuildSafeTrackDestPath(destFolder, media->title, media->id, media->ext, destPath, MAX_PATH)) {
                    DlSpeedRequest dlReq;
                    memset(&dlReq, 0, sizeof(dlReq));
                    dlReq.url = media->url;
                    dlReq.destPath = destPath;
                    dlReq.knownTotalBytes = media->fileSize;
                    dlReq.maxChannels = 8;

                    BOOL stepOk = ctrl
                        ? DlSpeed_RunParallelHttpDownloadEx(&dlReq, ctrl, onProgress, userData)
                        : DlSpeed_RunParallelHttpDownload(&dlReq, effCancel, onProgress, userData);
                    if (stepOk) {
                        free(media);
                        return TRUE;
                    }
                }
            }
        }
        free(media);
    }

    if (effCancel && *effCancel != 0) return FALSE;
    if (onProgress) onProgress(4, userData);

    return RunYtDlpDirectFallback(ytExe, targetSpec, destFolder, effCancel, onProgress, userData);
}

BOOL Search_RunYtDlpDownload(const wchar_t *targetSpec,
                             const wchar_t *destFolder,
                             volatile LONG *pCancelFlag,
                             YtDlpProgressFn onProgress,
                             void *userData) {
    return RunYtDlpDownloadInternal(targetSpec, destFolder, pCancelFlag, NULL, onProgress, userData);
}

BOOL Search_RunYtDlpDownloadEx(const wchar_t *targetSpec,
                               const wchar_t *destFolder,
                               DlControl *ctrl,
                               YtDlpProgressFn onProgress,
                               void *userData) {
    if (ctrl && (DlControl_GetState(ctrl) == DL_STATE_IDLE || DlControl_GetState(ctrl) == DL_STATE_CANCELLED)) {
        DlControl_Begin(ctrl);
    }
    return RunYtDlpDownloadInternal(targetSpec, destFolder, NULL, ctrl, onProgress, userData);
}

// =============================================================================
// ANA PENCERE İCİ GÖMÜLÜ YOUTUBE ARAMA + HAFİF KAPAK ÖNBELLEK MOTORU
// =============================================================================

static void FreeResultsLocked(void) {
    for (int i = 0; i < SEARCH_MAX_RESULTS; i++) {
        if (g_results[i].thumbBytes) {
            free(g_results[i].thumbBytes);
            g_results[i].thumbBytes = NULL;
        }
        g_results[i].thumbSize = 0;
        g_results[i].thumbState = 0;
    }
    g_resultCount = 0;
}

static BOOL FetchYouTubeThumbWithSession(HINTERNET hConnect, const wchar_t *ytId, BYTE **outBytes, DWORD *outSize) {
    if (!hConnect || !ytId || !ytId[0] || !outBytes || !outSize) return FALSE;
    *outBytes = NULL;
    *outSize = 0;

    static const wchar_t *variants[2] = { L"mqdefault", L"default" };
    for (int v = 0; v < 2; v++) {
        wchar_t path[160];
        _snwprintf(path, 159, L"/vi/%ls/%ls.jpg", ytId, variants[v]);
        path[159] = L'\0';

        HINTERNET hReq = WinHttpOpenRequest(hConnect, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
        if (!hReq) continue;

        BOOL ok = FALSE;
        if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
            WinHttpReceiveResponse(hReq, NULL)) {
            DWORD status = 0, scLen = sizeof(status);
            WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &status, &scLen, NULL);
            if (status >= 200 && status < 300) {
                DWORD cap = 65536;
                DWORD total = 0;
                BYTE *buf = (BYTE*)malloc(cap);
                if (buf) {
                    BYTE chunk[8192];
                    DWORD got = 0;
                    while (WinHttpReadData(hReq, chunk, sizeof(chunk), &got) && got > 0) {
                        if (total + got > 262144) { total = 0; break; } // kapak max 256 KB
                        if (total + got > cap) {
                            DWORD newCap = cap * 2;
                            BYTE *nb = (BYTE*)realloc(buf, newCap);
                            if (!nb) { total = 0; break; }
                            buf = nb;
                            cap = newCap;
                        }
                        memcpy(buf + total, chunk, got);
                        total += got;
                    }
                    if (total > 256) {
                        *outBytes = buf;
                        *outSize = total;
                        ok = TRUE;
                    } else {
                        free(buf);
                    }
                }
            }
        }
        WinHttpCloseHandle(hReq);
        if (ok) return TRUE;
    }
    return FALSE;
}

typedef struct {
    LONG gen;
    int  count;
    wchar_t ids[12][64];
} ThumbBatchParam;

static DWORD WINAPI ThumbBatchThread(LPVOID param) {
    ThumbBatchParam *tp = (ThumbBatchParam*)param;
    if (!tp) return 0;

    HINTERNET hSession = WinHttpOpen(L"Aurns/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) {
        hSession = WinHttpOpen(L"Aurns/1.0", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    }
    if (hSession) {
        WinHttpSetTimeouts(hSession, 4000, 4000, 6000, 8000);
        HINTERNET hConnect = WinHttpConnect(hSession, L"i.ytimg.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
        if (hConnect) {
            for (int i = 0; i < tp->count; i++) {
                if (InterlockedCompareExchange(&g_searchGen, 0, 0) != tp->gen) break;
                BYTE *bytes = NULL;
                DWORD size = 0;
                if (FetchYouTubeThumbWithSession(hConnect, tp->ids[i], &bytes, &size)) {
                    if (InterlockedCompareExchange(&g_searchGen, 0, 0) != tp->gen || !g_searchCsReady) {
                        free(bytes);
                        break;
                    }
                    EnterCriticalSection(&g_searchCs);
                    BOOL stored = FALSE;
                    if (i < g_resultCount && wcscmp(g_results[i].id, tp->ids[i]) == 0) {
                        if (g_results[i].thumbBytes) free(g_results[i].thumbBytes);
                        g_results[i].thumbBytes = bytes;
                        g_results[i].thumbSize  = size;
                        g_results[i].thumbState = 2;
                        stored = TRUE;
                    }
                    LeaveCriticalSection(&g_searchCs);
                    if (!stored) {
                        free(bytes);
                    } else if (g_hNotifyWnd && IsWindow(g_hNotifyWnd)) {
                        PostMessageW(g_hNotifyWnd, WM_APP_SEARCH_THUMB_READY, (WPARAM)i, (LPARAM)tp->gen);
                    }
                }
            }
            WinHttpCloseHandle(hConnect);
        }
        WinHttpCloseHandle(hSession);
    }
    free(tp);
    return 0;
}

typedef struct {
    LONG gen;
    wchar_t query[256];
} EmbeddedSearchTask;

static DWORD WINAPI EmbeddedSearchThread(LPVOID param) {
    EmbeddedSearchTask *task = (EmbeddedSearchTask*)param;
    if (!task) return 0;

    volatile LONG *pCancel = &g_searchCancelSlots[task->gen & 15];
    InnertubeSearchItem *itItems = (InnertubeSearchItem*)calloc(SEARCH_MAX_RESULTS, sizeof(InnertubeSearchItem));
    int count = 0;
    if (itItems && *pCancel == 0) {
        count = Innertube_Search(task->query, itItems, SEARCH_MAX_RESULTS, pCancel);
    }

    if (*pCancel == 0 && InterlockedCompareExchange(&g_searchGen, 0, 0) == task->gen && g_searchCsReady) {
        ThumbBatchParam *tp = (ThumbBatchParam*)calloc(1, sizeof(ThumbBatchParam));

        EnterCriticalSection(&g_searchCs);
        FreeResultsLocked();
        if (itItems && count > 0) {
            for (int i = 0; i < count && g_resultCount < SEARCH_MAX_RESULTS; i++) {
                SearchEngineItem *dst = &g_results[g_resultCount];
                memset(dst, 0, sizeof(*dst));
                wcsncpy(dst->id, itItems[i].id, 63);
                wcsncpy(dst->rawTitle, itItems[i].title, 255);
                wcsncpy(dst->uploader, itItems[i].uploader, 127);
                wcsncpy(dst->url, itItems[i].url, 511);
                dst->duration = itItems[i].duration;
                Playlist_CleanTitle(dst->rawTitle, dst->cleanTitle, 256);
                if (!dst->cleanTitle[0]) wcsncpy(dst->cleanTitle, dst->rawTitle, 255);

                if (tp && tp->count < 12 && dst->id[0]) {
                    dst->thumbState = 1;
                    wcsncpy(tp->ids[tp->count], dst->id, 63);
                    tp->count++;
                }
                g_resultCount++;
            }
        }
        int finalCount = g_resultCount;
        LeaveCriticalSection(&g_searchCs);

        if (InterlockedCompareExchange(&g_searchGen, 0, 0) == task->gen) {
            InterlockedExchange(&g_isSearching, 0);
        }
        if (g_hNotifyWnd && IsWindow(g_hNotifyWnd)) {
            PostMessageW(g_hNotifyWnd, WM_APP_SEARCH_DONE, (WPARAM)task->gen, (LPARAM)finalCount);
        }
        if (tp && tp->count > 0) {
            tp->gen = task->gen;
            HANDLE hT = CreateThread(NULL, 0, ThumbBatchThread, tp, 0, NULL);
            if (hT) CloseHandle(hT);
            else free(tp);
        } else if (tp) {
            free(tp);
        }
    } else if (InterlockedCompareExchange(&g_searchGen, 0, 0) == task->gen) {
        InterlockedExchange(&g_isSearching, 0);
        if (g_hNotifyWnd && IsWindow(g_hNotifyWnd)) {
            PostMessageW(g_hNotifyWnd, WM_APP_SEARCH_DONE, (WPARAM)task->gen, 0);
        }
    }

    if (itItems) free(itItems);
    free(task);
    return 0;
}

static void OnEmbeddedDownloadProgress(int pct, void *userData) {
    (void)userData;
    InterlockedExchange(&g_downloadPct, pct);
    if (g_hNotifyWnd && IsWindow(g_hNotifyWnd)) {
        PostMessageW(g_hNotifyWnd, WM_APP_SINGLE_DL_PROGRESS, (WPARAM)pct, 0);
    }
}

static int FindResultIndexByIdLocked(const wchar_t *id) {
    if (!id || !id[0]) return -1;
    for (int i = 0; i < g_resultCount; i++) {
        if (wcscmp(g_results[i].id, id) == 0) return i;
    }
    return -1;
}

static DWORD WINAPI EmbeddedDownloadThread(LPVOID param) {
    (void)param;
    for (;;) {
        if (!g_searchCsReady) break;

        SearchDlQueueItem cur;
        wchar_t nextPrefetchId[64] = {0};

        EnterCriticalSection(&g_searchCs);
        DlState st = DlControl_GetState(&g_dlCtrl);
        if (st == DL_STATE_PAUSED) {
            InterlockedExchange(&g_isDownloading, 0);
            LeaveCriticalSection(&g_searchCs);
            break;
        }
        if (st == DL_STATE_CANCELLED || InterlockedCompareExchange(&g_dlCancelAll, 0, 0) != 0) {
            g_dlQueueCount = 0;
            g_hasActiveItem = FALSE;
            g_activeDlId[0] = L'\0';
            g_activeDlTitle[0] = L'\0';
            InterlockedExchange(&g_downloadingIdx, -1);
            InterlockedExchange(&g_downloadPct, -1);
            InterlockedExchange(&g_isDownloading, 0);
            LeaveCriticalSection(&g_searchCs);
            break;
        }
        if (!g_hasActiveItem) {
            if (g_dlQueueCount <= 0) {
                g_activeDlId[0] = L'\0';
                g_activeDlTitle[0] = L'\0';
                InterlockedExchange(&g_downloadingIdx, -1);
                InterlockedExchange(&g_downloadPct, -1);
                InterlockedExchange(&g_isDownloading, 0);
                DlControl_Complete(&g_dlCtrl);
                LeaveCriticalSection(&g_searchCs);
                break;
            }
            g_activeItem = g_dlQueue[0];
            if (g_dlQueueCount > 1) {
                memmove(&g_dlQueue[0], &g_dlQueue[1], (size_t)(g_dlQueueCount - 1) * sizeof(SearchDlQueueItem));
            }
            g_dlQueueCount--;
            g_hasActiveItem = TRUE;
        }
        cur = g_activeItem;
        if (g_dlQueueCount > 0 && g_dlQueue[0].id[0]) {
            wcsncpy(nextPrefetchId, g_dlQueue[0].id, 63);
            nextPrefetchId[63] = L'\0';
        }
        wcsncpy(g_activeDlId, cur.id, 63);
        g_activeDlId[63] = L'\0';
        wcsncpy(g_activeDlTitle, cur.title, 255);
        g_activeDlTitle[255] = L'\0';
        InterlockedExchange(&g_downloadingIdx, FindResultIndexByIdLocked(cur.id));
        if (InterlockedCompareExchange(&g_downloadPct, 0, 0) < 1) {
            InterlockedExchange(&g_downloadPct, 1);
        }
        SearchDownloadHookFn hookFn = g_dlTestHook;
        LeaveCriticalSection(&g_searchCs);

        if (nextPrefetchId[0] && !hookFn) {
            Innertube_PrefetchAsync(nextPrefetchId);
        }

        if (g_hNotifyWnd && IsWindow(g_hNotifyWnd)) {
            int p = (int)InterlockedCompareExchange(&g_downloadPct, 0, 0);
            PostMessageW(g_hNotifyWnd, WM_APP_SINGLE_DL_PROGRESS, (WPARAM)(p > 0 ? p : 1), 0);
        }

        BOOL ok = hookFn
            ? hookFn(cur.url, cur.folder, &g_dlCtrl, OnEmbeddedDownloadProgress, NULL)
            : Search_RunYtDlpDownloadEx(cur.url, cur.folder, &g_dlCtrl, OnEmbeddedDownloadProgress, NULL);

        if (!g_searchCsReady) break;

        EnterCriticalSection(&g_searchCs);
        DlState afterSt = DlControl_GetState(&g_dlCtrl);
        if (afterSt == DL_STATE_PAUSED) {
            InterlockedExchange(&g_isDownloading, 0);
            LeaveCriticalSection(&g_searchCs);
            break;
        }
        if (afterSt == DL_STATE_CANCELLED || InterlockedCompareExchange(&g_dlCancelAll, 0, 0) != 0) {
            g_dlQueueCount = 0;
            g_hasActiveItem = FALSE;
            g_activeDlId[0] = L'\0';
            g_activeDlTitle[0] = L'\0';
            InterlockedExchange(&g_downloadingIdx, -1);
            InterlockedExchange(&g_downloadPct, -1);
            InterlockedExchange(&g_isDownloading, 0);
            LeaveCriticalSection(&g_searchCs);
            break;
        }
        g_hasActiveItem = FALSE;
        if (ok && cur.id[0]) {
            int idx = FindResultIndexByIdLocked(cur.id);
            if (idx >= 0) g_results[idx].downloaded = TRUE;
        }
        LeaveCriticalSection(&g_searchCs);

        if (g_hNotifyWnd && IsWindow(g_hNotifyWnd)) {
            if (ok) {
                PostMessageW(g_hNotifyWnd, WM_APP_FILE_DOWNLOADED, 0, 0);
            } else {
                PostMessageW(g_hNotifyWnd, WM_APP_SINGLE_DL_PROGRESS, (WPARAM)-1, 0);
            }
        }
    }
    return 0;
}

void SearchEngine_Init(HWND hNotifyWnd, const wchar_t *downloadFolder) {
    g_hNotifyWnd = hNotifyWnd;
    if (!g_searchCsReady) {
        InitializeCriticalSection(&g_searchCs);
        g_searchCsReady = TRUE;
    }
    if (!g_dlCtrl.csReady) {
        DlControl_Init(&g_dlCtrl);
    }
    SearchEngine_SetDownloadFolder(downloadFolder);
}

void SearchEngine_Shutdown(void) {
    InterlockedIncrement(&g_searchGen);
    for (int i = 0; i < 16; i++) InterlockedExchange(&g_searchCancelSlots[i], 1);
    SearchEngine_CancelDownloads();
    DlControl_Destroy(&g_dlCtrl);
    if (g_searchCsReady) {
        EnterCriticalSection(&g_searchCs);
        FreeResultsLocked();
        g_dlTestHook = NULL;
        LeaveCriticalSection(&g_searchCs);
        DeleteCriticalSection(&g_searchCs);
        g_searchCsReady = FALSE;
    }
    g_hNotifyWnd = NULL;
}

void SearchEngine_SetDownloadFolder(const wchar_t *folder) {
    if (folder && folder[0] && GetFileAttributesW(folder) != INVALID_FILE_ATTRIBUTES) {
        wcsncpy(g_downloadFolder, folder, MAX_PATH - 1);
        g_downloadFolder[MAX_PATH - 1] = L'\0';
        return;
    }
    wchar_t myMusic[MAX_PATH] = {0};
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_MYMUSIC, NULL, SHGFP_TYPE_CURRENT, myMusic)) && myMusic[0]) {
        _snwprintf(g_downloadFolder, MAX_PATH - 1, L"%ls\\Aurns", myMusic);
        g_downloadFolder[MAX_PATH - 1] = L'\0';
        SHCreateDirectoryExW(NULL, g_downloadFolder, NULL);
    } else {
        GetModuleFileNameW(NULL, g_downloadFolder, MAX_PATH - 1);
        PathRemoveFileSpecW(g_downloadFolder);
        PathAppendW(g_downloadFolder, L"Müzikler");
        CreateDirectoryW(g_downloadFolder, NULL);
    }
}

LONG SearchEngine_StartSearch(const wchar_t *query) {
    LONG gen = InterlockedIncrement(&g_searchGen);
    for (int i = 0; i < 16; i++) {
        if (i != (gen & 15)) InterlockedExchange(&g_searchCancelSlots[i], 1);
    }
    InterlockedExchange(&g_searchCancelSlots[gen & 15], 0);

    if (!query || !query[0]) {
        InterlockedExchange(&g_isSearching, 0);
        if (g_searchCsReady) {
            EnterCriticalSection(&g_searchCs);
            FreeResultsLocked();
            LeaveCriticalSection(&g_searchCs);
        }
        return gen;
    }

    EmbeddedSearchTask *task = (EmbeddedSearchTask*)calloc(1, sizeof(EmbeddedSearchTask));
    if (!task) return gen;
    task->gen = gen;
    wcsncpy(task->query, query, 255);
    task->query[255] = L'\0';

    InterlockedExchange(&g_isSearching, 1);
    HANDLE hT = CreateThread(NULL, 0, EmbeddedSearchThread, task, 0, NULL);
    if (hT) CloseHandle(hT);
    else {
        InterlockedExchange(&g_isSearching, 0);
        free(task);
    }
    return gen;
}

void SearchEngine_CancelAndClear(void) {
    SearchEngine_StartSearch(L"");
}

BOOL SearchEngine_IsSearching(void) {
    return InterlockedCompareExchange(&g_isSearching, 0, 0) != 0;
}

int SearchEngine_GetCount(void) {
    if (!g_searchCsReady) return 0;
    EnterCriticalSection(&g_searchCs);
    int n = g_resultCount;
    LeaveCriticalSection(&g_searchCs);
    return n;
}

LONG SearchEngine_GetGeneration(void) {
    return InterlockedCompareExchange(&g_searchGen, 0, 0);
}

BOOL SearchEngine_CopyItem(int index, SearchEngineItem *outItem) {
    if (!outItem || !g_searchCsReady || index < 0) return FALSE;
    EnterCriticalSection(&g_searchCs);
    BOOL ok = FALSE;
    if (index < g_resultCount) {
        *outItem = g_results[index];
        outItem->thumbBytes = NULL; // Ham byte sahipliği ConsumeThumbBytes ile aktarılır
        ok = TRUE;
    }
    LeaveCriticalSection(&g_searchCs);
    return ok;
}

BOOL SearchEngine_ConsumeThumbBytes(int index, LONG expectedGen, BYTE **outBytes, DWORD *outSize) {
    if (!outBytes || !outSize || !g_searchCsReady || index < 0) return FALSE;
    *outBytes = NULL;
    *outSize = 0;
    if (InterlockedCompareExchange(&g_searchGen, 0, 0) != expectedGen) return FALSE;

    EnterCriticalSection(&g_searchCs);
    BOOL ok = FALSE;
    if (index < g_resultCount && g_results[index].thumbBytes && g_results[index].thumbSize > 0) {
        *outBytes = g_results[index].thumbBytes;
        *outSize  = g_results[index].thumbSize;
        g_results[index].thumbBytes = NULL;
        g_results[index].thumbSize  = 0;
        ok = TRUE;
    }
    LeaveCriticalSection(&g_searchCs);
    return ok;
}

BOOL SearchEngine_StartDownload(int index, const wchar_t *destFolder) {
    if (!g_searchCsReady || index < 0) return FALSE;

    if (destFolder && destFolder[0]) {
        SearchEngine_SetDownloadFolder(destFolder);
    }

    EnterCriticalSection(&g_searchCs);
    if (index >= g_resultCount || !g_results[index].url[0]) {
        LeaveCriticalSection(&g_searchCs);
        return FALSE;
    }

    if (g_results[index].downloaded) {
        LeaveCriticalSection(&g_searchCs);
        return FALSE;
    }
    const wchar_t *itemId = g_results[index].id;
    const wchar_t *itemUrl = g_results[index].url;
    const wchar_t *itemTitle = g_results[index].cleanTitle[0] ? g_results[index].cleanTitle : g_results[index].rawTitle;

    // Su an aktif iniyor, duraklatilmis veya zaten kuyruktaysa cift ekleme
    BOOL alreadyPending = FALSE;
    if (g_hasActiveItem && itemId[0] && wcscmp(g_activeItem.id, itemId) == 0) {
        alreadyPending = TRUE;
    }
    if (!alreadyPending && InterlockedCompareExchange(&g_isDownloading, 0, 0) != 0 &&
        itemId[0] && wcscmp(g_activeDlId, itemId) == 0) {
        alreadyPending = TRUE;
    }
    for (int i = 0; i < g_dlQueueCount && !alreadyPending; i++) {
        if ((itemId[0] && wcscmp(g_dlQueue[i].id, itemId) == 0) ||
            wcscmp(g_dlQueue[i].url, itemUrl) == 0) {
            alreadyPending = TRUE;
        }
    }
    if (alreadyPending) {
        LeaveCriticalSection(&g_searchCs);
        return TRUE;
    }
    if (g_dlQueueCount >= SEARCH_DL_QUEUE_MAX) {
        LeaveCriticalSection(&g_searchCs);
        return FALSE;
    }

    SearchDlQueueItem *q = &g_dlQueue[g_dlQueueCount++];
    memset(q, 0, sizeof(*q));
    wcsncpy(q->id, itemId, 63);
    wcsncpy(q->url, itemUrl, 511);
    wcsncpy(q->title, itemTitle, 255);
    wcsncpy(q->folder, g_downloadFolder, MAX_PATH - 1);

    DlState curState = DlControl_GetState(&g_dlCtrl);
    BOOL needStart = (curState != DL_STATE_PAUSED && InterlockedCompareExchange(&g_isDownloading, 1, 0) == 0);
    if (needStart) {
        if (g_dlThreadHandle) {
            CloseHandle(g_dlThreadHandle);
            g_dlThreadHandle = NULL;
        }
        InterlockedExchange(&g_dlCancelAll, 0);
        DlControl_Begin(&g_dlCtrl);
        wcsncpy(g_activeDlId, q->id, 63);
        wcsncpy(g_activeDlTitle, q->title, 255);
        InterlockedExchange(&g_downloadingIdx, index);
        InterlockedExchange(&g_downloadPct, 1);

        HANDLE hT = CreateThread(NULL, 0, EmbeddedDownloadThread, NULL, 0, NULL);
        if (!hT) {
            g_dlQueueCount--;
            g_activeDlId[0] = L'\0';
            g_activeDlTitle[0] = L'\0';
            InterlockedExchange(&g_downloadingIdx, -1);
            InterlockedExchange(&g_downloadPct, -1);
            InterlockedExchange(&g_isDownloading, 0);
            DlControl_Complete(&g_dlCtrl);
            LeaveCriticalSection(&g_searchCs);
            return FALSE;
        }
        g_dlThreadHandle = hT;
    } else if (q->id[0] && !g_dlTestHook) {
        Innertube_PrefetchAsync(q->id);
    }
    LeaveCriticalSection(&g_searchCs);

    if (needStart && g_hNotifyWnd && IsWindow(g_hNotifyWnd)) {
        int pct = (int)InterlockedCompareExchange(&g_downloadPct, 0, 0);
        PostMessageW(g_hNotifyWnd, WM_APP_SINGLE_DL_PROGRESS, (WPARAM)(pct > 0 ? pct : 1), 0);
    }
    return TRUE;
}

void SearchEngine_CancelDownloads(void) {
    InterlockedExchange(&g_dlCancelAll, 1);
    if (!g_searchCsReady) {
        DlControl_Cancel(&g_dlCtrl);
        InterlockedExchange(&g_isDownloading, 0);
        return;
    }

    EnterCriticalSection(&g_searchCs);
    DlState st = DlControl_GetState(&g_dlCtrl);
    BOOL hadWork = (st == DL_STATE_DOWNLOADING || st == DL_STATE_PAUSED ||
                    g_hasActiveItem || g_dlQueueCount > 0 || g_dlThreadHandle != NULL);
    DlControl_Cancel(&g_dlCtrl);
    g_dlQueueCount = 0;
    g_hasActiveItem = FALSE;
    memset(&g_activeItem, 0, sizeof(g_activeItem));
    g_activeDlId[0] = L'\0';
    g_activeDlTitle[0] = L'\0';
    InterlockedExchange(&g_downloadingIdx, -1);
    InterlockedExchange(&g_downloadPct, -1);
    InterlockedExchange(&g_isDownloading, 0);
    HANDLE hWait = g_dlThreadHandle;
    g_dlThreadHandle = NULL;
    LeaveCriticalSection(&g_searchCs);

    if (hWait) {
        WaitForSingleObject(hWait, 3000);
        CloseHandle(hWait);
    }
    if (!hadWork) {
        DlControl_Complete(&g_dlCtrl);
    }
}

BOOL SearchEngine_IsDownloading(void) {
    return InterlockedCompareExchange(&g_isDownloading, 0, 0) != 0;
}

int SearchEngine_GetDownloadPercent(void) {
    return (int)InterlockedCompareExchange(&g_downloadPct, 0, 0);
}

int SearchEngine_GetDownloadingIndex(void) {
    if (!g_searchCsReady || !SearchEngine_IsDownloading()) return -1;
    EnterCriticalSection(&g_searchCs);
    int idx = g_activeDlId[0] ? FindResultIndexByIdLocked(g_activeDlId) : -1;
    LeaveCriticalSection(&g_searchCs);
    return idx;
}

DlState SearchEngine_GetDownloadState(void) {
    return DlControl_GetState(&g_dlCtrl);
}

BOOL SearchEngine_IsPaused(void) {
    return (DlControl_GetState(&g_dlCtrl) == DL_STATE_PAUSED);
}

int SearchEngine_GetActiveDownloadIndex(void) {
    if (!g_searchCsReady) return -1;
    DlState st = DlControl_GetState(&g_dlCtrl);
    if (st != DL_STATE_DOWNLOADING && st != DL_STATE_PAUSED) return -1;
    EnterCriticalSection(&g_searchCs);
    int idx = g_activeDlId[0] ? FindResultIndexByIdLocked(g_activeDlId) : -1;
    LeaveCriticalSection(&g_searchCs);
    return idx;
}

BOOL SearchEngine_PauseDownloads(void) {
    if (!g_searchCsReady) return FALSE;
    EnterCriticalSection(&g_searchCs);
    if (DlControl_GetState(&g_dlCtrl) != DL_STATE_DOWNLOADING) {
        LeaveCriticalSection(&g_searchCs);
        return FALSE;
    }
    DlControl_Pause(&g_dlCtrl);
    InterlockedExchange(&g_isDownloading, 0);
    HANDLE hWait = g_dlThreadHandle;
    g_dlThreadHandle = NULL;
    LeaveCriticalSection(&g_searchCs);

    if (hWait) {
        WaitForSingleObject(hWait, 3000);
        CloseHandle(hWait);
    }
    return TRUE;
}

BOOL SearchEngine_ResumeDownloads(void) {
    if (!g_searchCsReady) return FALSE;
    EnterCriticalSection(&g_searchCs);
    if (DlControl_GetState(&g_dlCtrl) != DL_STATE_PAUSED) {
        LeaveCriticalSection(&g_searchCs);
        return FALSE;
    }
    if (!g_hasActiveItem && g_dlQueueCount <= 0) {
        DlControl_Complete(&g_dlCtrl);
        LeaveCriticalSection(&g_searchCs);
        return FALSE;
    }
    HANDLE oldT = g_dlThreadHandle;
    g_dlThreadHandle = NULL;
    LeaveCriticalSection(&g_searchCs);

    if (oldT) {
        WaitForSingleObject(oldT, 3000);
        CloseHandle(oldT);
    }

    EnterCriticalSection(&g_searchCs);
    if (DlControl_GetState(&g_dlCtrl) != DL_STATE_PAUSED || (!g_hasActiveItem && g_dlQueueCount <= 0)) {
        LeaveCriticalSection(&g_searchCs);
        return FALSE;
    }
    InterlockedExchange(&g_dlCancelAll, 0);
    DlControl_Resume(&g_dlCtrl);
    InterlockedExchange(&g_isDownloading, 1);
    HANDLE hT = CreateThread(NULL, 0, EmbeddedDownloadThread, NULL, 0, NULL);
    if (!hT) {
        DlControl_Pause(&g_dlCtrl);
        InterlockedExchange(&g_isDownloading, 0);
        LeaveCriticalSection(&g_searchCs);
        return FALSE;
    }
    g_dlThreadHandle = hT;
    LeaveCriticalSection(&g_searchCs);
    return TRUE;
}

void SearchEngine_SetDownloadHookForTest(SearchDownloadHookFn fn) {
    if (g_searchCsReady) {
        EnterCriticalSection(&g_searchCs);
        g_dlTestHook = fn;
        LeaveCriticalSection(&g_searchCs);
    } else {
        g_dlTestHook = fn;
    }
}

void SearchEngine_SetResultsForTest(const SearchEngineItem *items, int count) {
    if (!g_searchCsReady) return;
    EnterCriticalSection(&g_searchCs);
    FreeResultsLocked();
    if (items && count > 0) {
        for (int i = 0; i < count && g_resultCount < SEARCH_MAX_RESULTS; i++) {
            g_results[g_resultCount] = items[i];
            g_results[g_resultCount].thumbBytes = NULL;
            g_results[g_resultCount].thumbSize = 0;
            g_resultCount++;
        }
    }
    LeaveCriticalSection(&g_searchCs);
}

int SearchEngine_GetQueueCount(void) {
    if (!g_searchCsReady) return 0;
    EnterCriticalSection(&g_searchCs);
    int n = g_dlQueueCount;
    LeaveCriticalSection(&g_searchCs);
    return n;
}

BOOL SearchEngine_IsIndexQueued(int index) {
    if (!g_searchCsReady || index < 0) return FALSE;
    EnterCriticalSection(&g_searchCs);
    BOOL found = FALSE;
    if (index < g_resultCount) {
        const wchar_t *id = g_results[index].id;
        const wchar_t *url = g_results[index].url;
        for (int i = 0; i < g_dlQueueCount; i++) {
            if ((id[0] && wcscmp(g_dlQueue[i].id, id) == 0) ||
                (url[0] && wcscmp(g_dlQueue[i].url, url) == 0)) {
                found = TRUE;
                break;
            }
        }
    }
    LeaveCriticalSection(&g_searchCs);
    return found;
}

typedef struct {
    wchar_t ytId[64];
    HWND    hNotifyWnd;
} SinglePlayThumbParam;

static DWORD WINAPI SinglePlayThumbThread(LPVOID param) {
    SinglePlayThumbParam *sp = (SinglePlayThumbParam*)param;
    if (!sp) return 0;

    BYTE *bytes = NULL;
    DWORD size = 0;
    HINTERNET hSession = WinHttpOpen(L"Aurns/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) {
        hSession = WinHttpOpen(L"Aurns/1.0", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    }
    if (hSession) {
        WinHttpSetTimeouts(hSession, 4000, 4000, 6000, 8000);
        HINTERNET hConnect = WinHttpConnect(hSession, L"i.ytimg.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
        if (hConnect) {
            FetchYouTubeThumbWithSession(hConnect, sp->ytId, &bytes, &size);
            WinHttpCloseHandle(hConnect);
        }
        WinHttpCloseHandle(hSession);
    }

    if (bytes && size > 0 && sp->hNotifyWnd && IsWindow(sp->hNotifyWnd)) {
        wchar_t *idCopy = (wchar_t*)calloc(64, sizeof(wchar_t));
        SearchThumbPayload *payload = (SearchThumbPayload*)calloc(1, sizeof(SearchThumbPayload));
        if (idCopy && payload) {
            wcsncpy(idCopy, sp->ytId, 63);
            payload->bytes = bytes;
            payload->size  = size;
            if (!PostMessageW(sp->hNotifyWnd, WM_APP_PLAYING_THUMB_READY, (WPARAM)idCopy, (LPARAM)payload)) {
                free(idCopy);
                free(payload);
                free(bytes);
            }
        } else {
            if (idCopy) free(idCopy);
            if (payload) free(payload);
            free(bytes);
        }
    } else if (bytes) {
        free(bytes);
    }
    free(sp);
    return 0;
}

void SearchEngine_FetchSingleThumbAsync(const wchar_t *ytId, HWND hNotifyWnd) {
    if (!ytId || !ytId[0] || !hNotifyWnd || !IsWindow(hNotifyWnd)) return;
    SinglePlayThumbParam *sp = (SinglePlayThumbParam*)calloc(1, sizeof(SinglePlayThumbParam));
    if (!sp) return;
    wcsncpy(sp->ytId, ytId, 63);
    sp->hNotifyWnd = hNotifyWnd;
    HANDLE hT = CreateThread(NULL, 0, SinglePlayThumbThread, sp, 0, NULL);
    if (hT) CloseHandle(hT);
    else free(sp);
}
