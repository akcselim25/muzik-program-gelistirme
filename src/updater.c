#include "updater.h"
#include <winhttp.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PRIMARY_VERSION_URL  L"https://aurns.pages.dev/version.txt"
#define FALLBACK_VERSION_URL L"https://aurns.akcselim525.workers.dev/version.txt"
#define DEFAULT_EXE_URL      L"https://aurns.pages.dev/Aurns.exe"
#define FALLBACK_EXE_URL     L"https://aurns.akcselim525.workers.dev/Aurns.exe"

typedef struct {
    HWND hWnd;
    BOOL isManual;
} CheckParam;

typedef struct {
    HWND hWnd;
    wchar_t downloadUrl[1024];
} UpdateDownloadParam;

static volatile LONG g_updateDownloading = 0;

static const wchar_t* SkipVersionPrefix(const wchar_t *v) {
    if (!v) return L"0";
    while (*v == L' ' || *v == L'\t' || *v == L'v' || *v == L'V') {
        v++;
    }
    return v;
}

int Updater_CompareVersions(const wchar_t *v1, const wchar_t *v2) {
    int maj1 = 0, min1 = 0, pat1 = 0;
    int maj2 = 0, min2 = 0, pat2 = 0;
    swscanf(SkipVersionPrefix(v1), L"%d.%d.%d", &maj1, &min1, &pat1);
    swscanf(SkipVersionPrefix(v2), L"%d.%d.%d", &maj2, &min2, &pat2);
    if (maj1 != maj2) return maj1 - maj2;
    if (min1 != min2) return min1 - min2;
    return pat1 - pat2;
}

BOOL Updater_HasValidPeHeader(const wchar_t *filePath) {
    if (!filePath || !filePath[0]) return FALSE;
    HANDLE hFile = CreateFileW(filePath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return FALSE;
    LARGE_INTEGER fileSize;
    fileSize.QuadPart = 0;
    BOOL sizeOk = GetFileSizeEx(hFile, &fileSize) && fileSize.QuadPart >= 50000;
    BYTE hdr[2] = {0};
    DWORD got = 0;
    BOOL hdrOk = sizeOk && ReadFile(hFile, hdr, 2, &got, NULL) && got == 2 && hdr[0] == 'M' && hdr[1] == 'Z';
    CloseHandle(hFile);
    return hdrOk;
}

BOOL Updater_ParseVersionManifest(const char *utf8Text, const wchar_t *localVersion, UpdateInfo *outInfo) {
    if (!utf8Text || !utf8Text[0] || !outInfo) return FALSE;
    const char *src = utf8Text;
    if ((unsigned char)src[0] == 0xEF && (unsigned char)src[1] == 0xBB && (unsigned char)src[2] == 0xBF) {
        src += 3;
    }

    wchar_t wText[4096] = {0};
    MultiByteToWideChar(CP_UTF8, 0, src, -1, wText, 4095);

    wchar_t *ctx = NULL;
    wchar_t *line1 = wcstok(wText, L"\r\n", &ctx);
    if (!line1) return FALSE;
    StrTrimW(line1, L" \t");
    const wchar_t *verStart = SkipVersionPrefix(line1);
    if (verStart[0] < L'0' || verStart[0] > L'9') return FALSE;

    wcsncpy(outInfo->newVersion, verStart, 63);
    outInfo->newVersion[63] = L'\0';
    outInfo->downloadUrl[0] = L'\0';
    outInfo->changelog[0] = L'\0';

    wchar_t *line2 = wcstok(NULL, L"\r\n", &ctx);
    if (line2) {
        StrTrimW(line2, L" \t");
        if (_wcsnicmp(line2, L"http", 4) == 0) {
            wcsncpy(outInfo->downloadUrl, line2, 1023);
            outInfo->downloadUrl[1023] = L'\0';
        } else if (line2[0]) {
            wcsncpy(outInfo->changelog, line2, 1020);
            wcscat(outInfo->changelog, L"\n");
        }
    }

    wchar_t *noteLine;
    while ((noteLine = wcstok(NULL, L"\r\n", &ctx)) != NULL) {
        if (wcslen(outInfo->changelog) + wcslen(noteLine) + 2 < 1020) {
            wcscat(outInfo->changelog, noteLine);
            wcscat(outInfo->changelog, L"\n");
        }
    }

    if (outInfo->downloadUrl[0] == L'\0' || wcsstr(outInfo->downloadUrl, L".apk") != NULL) {
        wcscpy(outInfo->downloadUrl, DEFAULT_EXE_URL);
    }

    outInfo->checkSuccess = TRUE;
    outInfo->hasUpdate = (Updater_CompareVersions(outInfo->newVersion, localVersion ? localVersion : APP_VERSION_STR) > 0);
    return TRUE;
}

static HINTERNET OpenHttpRequest(const wchar_t *url, HINTERNET *pSession, HINTERNET *pConnect) {
    *pSession = NULL;
    *pConnect = NULL;

    URL_COMPONENTS uc;
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);

    wchar_t host[256] = {0};
    wchar_t path[1024] = {0};
    uc.lpszHostName = host;
    uc.dwHostNameLength = 255;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 1023;

    if (!WinHttpCrackUrl(url, 0, 0, &uc)) return NULL;

    HINTERNET hSession = WinHttpOpen(L"Aurns/" APP_VERSION_STR, WINHTTP_ACCESS_TYPE_NO_PROXY,
                                     WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return NULL;

    WinHttpSetTimeouts(hSession, 4000, 4000, 5000, 8000);

    HINTERNET hConnect = WinHttpConnect(hSession, host, uc.nPort, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        return NULL;
    }

    DWORD flags = ((uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0) | WINHTTP_FLAG_REFRESH;
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", path, NULL,
                                            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return NULL;
    }

    if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(hRequest, NULL)) {
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return NULL;
    }

    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);
    if (statusCode != 200) {
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return NULL;
    }

    *pSession = hSession;
    *pConnect = hConnect;
    return hRequest;
}

static BOOL HttpDownloadTextUtf8(const wchar_t *url, char *outBuf, DWORD maxBytes) {
    HINTERNET hSession = NULL, hConnect = NULL;
    HINTERNET hRequest = OpenHttpRequest(url, &hSession, &hConnect);
    if (!hRequest) return FALSE;

    DWORD total = 0;
    DWORD avail = 0;
    while (WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0 && total + 1 < maxBytes) {
        DWORD toRead = avail;
        if (total + toRead >= maxBytes) toRead = maxBytes - 1 - total;
        DWORD got = 0;
        if (!WinHttpReadData(hRequest, outBuf + total, toRead, &got) || got == 0) break;
        total += got;
    }
    outBuf[total] = '\0';

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return (total > 0);
}

static BOOL HttpDownloadToFileWithProgress(const wchar_t *url, const wchar_t *destPath, HWND hNotifyWnd) {
    HINTERNET hSession = NULL, hConnect = NULL;
    HINTERNET hRequest = OpenHttpRequest(url, &hSession, &hConnect);
    if (!hRequest) return FALSE;

    DWORD contentLen = 0;
    DWORD clSize = sizeof(contentLen);
    WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &contentLen, &clSize, WINHTTP_NO_HEADER_INDEX);

    HANDLE hFile = CreateFileW(destPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return FALSE;
    }

    if (IsWindow(hNotifyWnd)) {
        PostMessageW(hNotifyWnd, WM_APP_UPDATE_PROGRESS, 2, 0);
    }

    BYTE chunk[16384];
    DWORD avail = 0;
    DWORD totalDownloaded = 0;
    int lastPct = 2;
    BOOL ok = TRUE;

    while (WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0) {
        while (avail > 0) {
            DWORD toRead = (avail > sizeof(chunk)) ? sizeof(chunk) : avail;
            DWORD got = 0;
            if (!WinHttpReadData(hRequest, chunk, toRead, &got) || got == 0) {
                ok = FALSE;
                break;
            }
            DWORD written = 0;
            if (!WriteFile(hFile, chunk, got, &written, NULL) || written != got) {
                ok = FALSE;
                break;
            }
            avail -= got;
            totalDownloaded += got;

            int pct;
            if (contentLen > 0) {
                pct = (int)(((unsigned long long)totalDownloaded * 99ULL) / (unsigned long long)contentLen);
            } else {
                pct = (int)((totalDownloaded * 95U) / 320000U);
            }
            if (pct > 99) pct = 99;
            if (pct > lastPct && IsWindow(hNotifyWnd)) {
                lastPct = pct;
                PostMessageW(hNotifyWnd, WM_APP_UPDATE_PROGRESS, (WPARAM)pct, 0);
            }
        }
        if (!ok) break;
    }

    CloseHandle(hFile);
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);

    // Sunucu Content-Length bildirdiyse yarim/kesik indirmeyi basarili sayma
    if (ok && contentLen > 0 && totalDownloaded != contentLen) {
        ok = FALSE;
    }

    if (ok && IsWindow(hNotifyWnd)) {
        PostMessageW(hNotifyWnd, WM_APP_UPDATE_PROGRESS, 100, 0);
    }
    return ok;
}

static DWORD WINAPI CheckUpdateThread(LPVOID param) {
    CheckParam *cp = (CheckParam*)param;
    HWND hWnd = cp->hWnd;
    BOOL isManual = cp->isManual;
    free(cp);

    UpdateInfo *info = (UpdateInfo*)calloc(1, sizeof(UpdateInfo));
    if (!info) return 0;
    info->isManual = isManual;

    static const wchar_t *checkUrls[2] = { PRIMARY_VERSION_URL, FALLBACK_VERSION_URL };
    char utf8Buf[4096];
    BOOL fetched = FALSE;
    for (int u = 0; u < 2; u++) {
        wchar_t urlWithTimestamp[1200];
        _snwprintf(urlWithTimestamp, 1199, L"%s?t=%lu", checkUrls[u], (unsigned long)GetTickCount());
        urlWithTimestamp[1199] = L'\0';
        if (HttpDownloadTextUtf8(urlWithTimestamp, utf8Buf, sizeof(utf8Buf))) {
            fetched = TRUE;
            break;
        }
    }

    if (fetched) {
        Updater_ParseVersionManifest(utf8Buf, APP_VERSION_STR, info);
    }

    // Güncelleme yoksa ve otomatik açılış kontrolüyse: sessizce sonlandır, belleği boşalt ve hemen kapan!
    if (!info->hasUpdate && !info->isManual) {
        free(info);
        SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
        return 0;
    }

    if (IsWindow(hWnd)) {
        PostMessageW(hWnd, WM_APP_UPDATE_CHECK_DONE, 0, (LPARAM)info);
    } else {
        free(info);
    }
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
    return 0;
}

static DWORD WINAPI UpdateDownloadThread(LPVOID param) {
    UpdateDownloadParam *up = (UpdateDownloadParam*)param;
    HWND hWnd = up->hWnd;
    wchar_t downloadUrl[1024];
    wcsncpy(downloadUrl, up->downloadUrl, 1023);
    downloadUrl[1023] = L'\0';
    free(up);

    wchar_t szCurrentExe[MAX_PATH];
    GetModuleFileNameW(NULL, szCurrentExe, MAX_PATH);

    wchar_t szDir[MAX_PATH];
    wcscpy(szDir, szCurrentExe);
    PathRemoveFileSpecW(szDir);

    wchar_t szNewExe[MAX_PATH];
    _snwprintf(szNewExe, MAX_PATH - 1, L"%s\\Aurns_new.tmp", szDir);
    szNewExe[MAX_PATH - 1] = L'\0';

    wchar_t szOldExe[MAX_PATH];
    _snwprintf(szOldExe, MAX_PATH - 1, L"%s\\Aurns_old.tmp", szDir);
    szOldExe[MAX_PATH - 1] = L'\0';

    DeleteFileW(szNewExe);

    wchar_t urlWithTs[1200];
    _snwprintf(urlWithTs, 1199, L"%s?t=%lu", downloadUrl, (unsigned long)GetTickCount());
    urlWithTs[1199] = L'\0';

    BOOL dlOk = HttpDownloadToFileWithProgress(urlWithTs, szNewExe, hWnd);
    if (!dlOk && _wcsicmp(downloadUrl, FALLBACK_EXE_URL) != 0) {
        DeleteFileW(szNewExe);
        _snwprintf(urlWithTs, 1199, L"%s?t=%lu", FALLBACK_EXE_URL, (unsigned long)GetTickCount());
        urlWithTs[1199] = L'\0';
        dlOk = HttpDownloadToFileWithProgress(urlWithTs, szNewExe, hWnd);
    }

    if (!dlOk) {
        DeleteFileW(szNewExe);
        InterlockedExchange(&g_updateDownloading, 0);
        if (IsWindow(hWnd)) PostMessageW(hWnd, WM_APP_UPDATE_DONE, 0, 1);
        return 0;
    }

    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExW(szNewExe, GetFileExInfoStandard, &fad) ||
        fad.nFileSizeLow < 50000 ||
        !Updater_HasValidPeHeader(szNewExe)) {
        DeleteFileW(szNewExe);
        InterlockedExchange(&g_updateDownloading, 0);
        if (IsWindow(hWnd)) PostMessageW(hWnd, WM_APP_UPDATE_DONE, 0, 2);
        return 0;
    }

    DeleteFileW(szOldExe);
    if (!MoveFileExW(szCurrentExe, szOldExe, MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(szNewExe);
        InterlockedExchange(&g_updateDownloading, 0);
        if (IsWindow(hWnd)) PostMessageW(hWnd, WM_APP_UPDATE_DONE, 0, 3);
        return 0;
    }

    if (!MoveFileExW(szNewExe, szCurrentExe, MOVEFILE_REPLACE_EXISTING)) {
        MoveFileExW(szOldExe, szCurrentExe, MOVEFILE_REPLACE_EXISTING);
        InterlockedExchange(&g_updateDownloading, 0);
        if (IsWindow(hWnd)) PostMessageW(hWnd, WM_APP_UPDATE_DONE, 0, 4);
        return 0;
    }

    InterlockedExchange(&g_updateDownloading, 0);
    if (IsWindow(hWnd)) {
        PostMessageW(hWnd, WM_APP_UPDATE_DONE, 1, 0);
    }
    ShellExecuteW(NULL, L"open", szCurrentExe, NULL, szDir, SW_SHOWNORMAL);
    ExitProcess(0);
    return 0;
}

void Updater_Init(void) {
    wchar_t szDir[MAX_PATH];
    GetModuleFileNameW(NULL, szDir, MAX_PATH);
    PathRemoveFileSpecW(szDir);

    static const wchar_t *temps[] = {
        L"Aurns_old.tmp", L"Aurns_new.tmp",
        L"SeloPlayer_old.tmp", L"SeloPlayer_new.tmp"
    };
    for (int i = 0; i < 4; i++) {
        wchar_t path[MAX_PATH];
        _snwprintf(path, MAX_PATH - 1, L"%s\\%s", szDir, temps[i]);
        path[MAX_PATH - 1] = L'\0';
        DeleteFileW(path);
    }
}

void Updater_CheckAsync(HWND hWnd, BOOL isManual) {
    CheckParam *cp = (CheckParam*)malloc(sizeof(CheckParam));
    if (!cp) return;
    cp->hWnd = hWnd;
    cp->isManual = isManual;

    HANDLE hThread = CreateThread(NULL, 0, CheckUpdateThread, cp, 0, NULL);
    if (hThread) {
        CloseHandle(hThread);
    } else {
        free(cp);
    }
}

BOOL Updater_StartUpdateAsync(HWND hWnd, const wchar_t *downloadUrl) {
    if (!downloadUrl || !downloadUrl[0]) return FALSE;
    if (InterlockedCompareExchange(&g_updateDownloading, 1, 0) != 0) return FALSE;

    UpdateDownloadParam *up = (UpdateDownloadParam*)calloc(1, sizeof(UpdateDownloadParam));
    if (!up) {
        InterlockedExchange(&g_updateDownloading, 0);
        return FALSE;
    }
    up->hWnd = hWnd;
    wcsncpy(up->downloadUrl, downloadUrl, 1023);

    HANDLE hThread = CreateThread(NULL, 0, UpdateDownloadThread, up, 0, NULL);
    if (hThread) {
        CloseHandle(hThread);
        return TRUE;
    }
    free(up);
    InterlockedExchange(&g_updateDownloading, 0);
    return FALSE;
}
