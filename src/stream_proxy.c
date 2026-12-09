#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "stream_proxy.h"
#include "dl_speed.h"

#define SP_DEFAULT_UA L"Mozilla/5.0 (Macintosh; Intel Mac OS X 15_7_3) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/26.0 Safari/605.1.15"
#define SP_FIRST_CHUNK_BYTES (64 * 1024LL)
#define SP_CHUNK_BYTES       (512 * 1024LL)
#define SP_IO_BUF            (32 * 1024)
#define SP_BLOCK_SIZE        (64 * 1024)
#define SP_MAX_RAM_LEN       (24 * 1024 * 1024LL)
#define SP_MAX_BLOCKS        384

typedef struct {
    volatile LONG refCount;
    LONG          gen;
    LONGLONG      totalLen;
    int           numBlocks;
    BYTE         *data;
    volatile LONG blockState[SP_MAX_BLOCKS]; // 0=bekliyor, 1=indiriliyor, 2=hazir, -1=hata
    wchar_t       url[8192];
    wchar_t       ua[512];
} SpMediaBuffer;

static CRITICAL_SECTION g_spLock;
static volatile LONG    g_spLockInit = 0;
static volatile LONG    g_spRunning = 0;
static volatile LONG    g_spGen = 0;
static SOCKET           g_spListenSock = INVALID_SOCKET;
static unsigned short   g_spPort = 0;
static HANDLE           g_spAcceptThread = NULL;
static BOOL             g_spWsaStarted = FALSE;
static HINTERNET        g_spHttpSession = NULL;
static wchar_t          g_spSessionUa[512] = {0};

static wchar_t          g_spUrl[8192] = {0};
static wchar_t          g_spUa[512] = {0};
static wchar_t          g_spExt[16] = L"m4a";
static LONGLONG         g_spContentLen = 0;
static SpMediaBuffer   *g_spActiveBuf = NULL;

static void SpBuf_AddRef(SpMediaBuffer *mb) {
    if (mb) InterlockedIncrement(&mb->refCount);
}

static void SpBuf_Release(SpMediaBuffer *mb) {
    if (mb && InterlockedDecrement(&mb->refCount) == 0) {
        if (mb->data) free(mb->data);
        free(mb);
    }
}

static void EnsureSpLock(void) {
    if (InterlockedCompareExchange(&g_spLockInit, 1, 0) == 0) {
        InitializeCriticalSection(&g_spLock);
        InterlockedExchange(&g_spLockInit, 2);
    } else {
        while (InterlockedCompareExchange(&g_spLockInit, 2, 2) != 2) Sleep(0);
    }
}

static BOOL SendAll(SOCKET s, const char *buf, int len) {
    int sent = 0;
    while (sent < len) {
        int n = send(s, buf + sent, len - sent, 0);
        if (n <= 0) return FALSE;
        sent += n;
    }
    return TRUE;
}

static const char *CaseStrStr(const char *hay, const char *needle) {
    if (!hay || !needle || !needle[0]) return NULL;
    size_t nlen = strlen(needle);
    for (const char *p = hay; *p; p++) {
        if (_strnicmp(p, needle, nlen) == 0) return p;
    }
    return NULL;
}

BOOL StreamProxy_ParseRangeHeader(const char *httpReq, LONGLONG totalLen, LONGLONG *outStart, LONGLONG *outEnd, BOOL *outHasRange) {
    if (outHasRange) *outHasRange = FALSE;
    if (outStart) *outStart = 0;
    if (outEnd) *outEnd = (totalLen > 0) ? (totalLen - 1) : -1;
    if (!httpReq) return FALSE;

    const char *rp = CaseStrStr(httpReq, "\r\nRange:");
    if (rp) rp += 2;
    else {
        rp = CaseStrStr(httpReq, "\nRange:");
        if (rp) rp += 1;
    }
    if (!rp) return TRUE;

    const char *eq = strstr(rp, "bytes=");
    const char *eol = strchr(rp, '\n');
    if (!eq || (eol && eq > eol)) return TRUE;

    eq += 6;
    while (*eq == ' ' || *eq == '\t') eq++;

    LONGLONG s = -1, e = -1;
    if (*eq == '-') {
        // suffix range: bytes=-N
        LONGLONG suffix = _atoi64(eq + 1);
        if (suffix <= 0 || totalLen <= 0) return FALSE;
        s = (suffix >= totalLen) ? 0 : (totalLen - suffix);
        e = totalLen - 1;
    } else {
        char *dash = NULL;
        s = _strtoi64(eq, &dash, 10);
        if (!dash || *dash != '-') return FALSE;
        dash++;
        if (*dash >= '0' && *dash <= '9') {
            e = _strtoi64(dash, NULL, 10);
        } else {
            e = (totalLen > 0) ? (totalLen - 1) : -1;
        }
    }

    if (s < 0) s = 0;
    if (totalLen > 0) {
        if (s >= totalLen) return FALSE;
        if (e < 0 || e >= totalLen) e = totalLen - 1;
        if (e < s) return FALSE;
    }

    if (outHasRange) *outHasRange = TRUE;
    if (outStart) *outStart = s;
    if (outEnd) *outEnd = e;
    return TRUE;
}

static BOOL CrackUrlParts(const wchar_t *url, wchar_t *host, int hostCap, INTERNET_PORT *port, wchar_t *path, int pathCap, BOOL *isHttps) {
    URL_COMPONENTS uc;
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host;
    uc.dwHostNameLength = (DWORD)hostCap;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = (DWORD)pathCap;
    if (!WinHttpCrackUrl(url, 0, 0, &uc)) return FALSE;
    *port = uc.nPort;
    *isHttps = (uc.nScheme == INTERNET_SCHEME_HTTPS);
    if (uc.lpszExtraInfo && uc.dwExtraInfoLength > 0) {
        size_t plen = wcslen(path);
        if (plen + uc.dwExtraInfoLength + 1 < (size_t)pathCap) {
            wcsncat(path, uc.lpszExtraInfo, uc.dwExtraInfoLength);
        }
    }
    return host[0] != L'\0';
}

static LONGLONG ProbeUpstreamLength(HINTERNET hSession, const wchar_t *url) {
    wchar_t host[256] = {0};
    wchar_t *path = (wchar_t*)malloc(9216 * sizeof(wchar_t));
    if (!path) return 0;
    path[0] = L'\0';
    INTERNET_PORT port = 443;
    BOOL isHttps = TRUE;
    LONGLONG total = 0;

    if (CrackUrlParts(url, host, 256, &port, path, 9216, &isHttps)) {
        HINTERNET hConn = WinHttpConnect(hSession, host, port, 0);
        if (hConn) {
            HINTERNET hReq = WinHttpOpenRequest(hConn, L"HEAD", path, NULL, WINHTTP_NO_REFERER,
                                                WINHTTP_DEFAULT_ACCEPT_TYPES, isHttps ? WINHTTP_FLAG_SECURE : 0);
            if (hReq) {
                WinHttpSetTimeouts(hReq, 5000, 5000, 6000, 6000);
                if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                    WinHttpReceiveResponse(hReq, NULL)) {
                    wchar_t clBuf[64] = {0};
                    DWORD clSz = sizeof(clBuf);
                    if (WinHttpQueryHeaders(hReq, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX,
                                            clBuf, &clSz, WINHTTP_NO_HEADER_INDEX)) {
                        total = _wtoi64(clBuf);
                    }
                }
                WinHttpCloseHandle(hReq);
            }
            WinHttpCloseHandle(hConn);
        }
    }
    free(path);
    return total;
}

static HINTERNET GetSharedHttpSession(const wchar_t *upUa, BOOL *outOwn) {
    if (outOwn) *outOwn = FALSE;
    HINTERNET hSession = NULL;
    EnsureSpLock();
    EnterCriticalSection(&g_spLock);
    if (g_spHttpSession && wcscmp(g_spSessionUa, upUa) == 0) {
        hSession = g_spHttpSession;
    } else if (!g_spHttpSession) {
        g_spHttpSession = WinHttpOpen(upUa, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (g_spHttpSession) {
            DWORD maxConns = 16;
            WinHttpSetOption(g_spHttpSession, 73, &maxConns, sizeof(maxConns));
            wcsncpy(g_spSessionUa, upUa, 511); g_spSessionUa[511] = L'\0';
            hSession = g_spHttpSession;
        }
    }
    LeaveCriticalSection(&g_spLock);
    if (!hSession) {
        hSession = WinHttpOpen(upUa, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (hSession && outOwn) *outOwn = TRUE;
    }
    return hSession;
}

static void NeutralizeDashEdtsBox(BYTE *buf, int len) {
    if (!buf || len < 64) return;
    if (memcmp(buf + 4, "ftypdash", 8) != 0) return;
    int limit = (len < 1024) ? len : 1024;
    for (int i = 24; i + 16 <= limit; i++) {
        if (buf[i] == 0 && buf[i + 1] == 0 && buf[i + 2] == 0 &&
            buf[i + 3] >= 16 && buf[i + 3] <= 128 &&
            memcmp(buf + i + 4, "edts", 4) == 0 &&
            memcmp(buf + i + 12, "elst", 4) == 0) {
            memcpy(buf + i + 4, "free", 4);
            break;
        }
    }
}

static BOOL FetchBlocksIntoRam(SpMediaBuffer *mb, HINTERNET hConn, INTERNET_PORT port, BOOL isHttps,
                               wchar_t *chunkUrl, wchar_t *chunkPath, int startBlk, int endBlk) {
    LONGLONG bStart = (LONGLONG)startBlk * SP_BLOCK_SIZE;
    LONGLONG bEnd = ((LONGLONG)(endBlk + 1) * SP_BLOCK_SIZE) - 1;
    if (bEnd >= mb->totalLen) bEnd = mb->totalLen - 1;
    if (bStart > bEnd) return FALSE;

    if (!DlSpeed_BuildRangeUrlW(mb->url, bStart, bEnd, chunkUrl, 9216)) return FALSE;
    wchar_t cHost[256] = {0};
    INTERNET_PORT cPort = port;
    BOOL cHttps = isHttps;
    chunkPath[0] = L'\0';
    if (!CrackUrlParts(chunkUrl, cHost, 256, &cPort, chunkPath, 9216, &cHttps)) return FALSE;

    HINTERNET hReq = WinHttpOpenRequest(hConn, L"GET", chunkPath, NULL, WINHTTP_NO_REFERER,
                                        WINHTTP_DEFAULT_ACCEPT_TYPES, cHttps ? WINHTTP_FLAG_SECURE : 0);
    if (!hReq) return FALSE;
    WinHttpSetTimeouts(hReq, 3500, 3500, 5000, 7000);

    BOOL ok = FALSE;
    if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(hReq, NULL)) {
        DWORD status = 0, stSz = sizeof(status);
        WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &stSz, WINHTTP_NO_HEADER_INDEX);
        if (status == 200 || status == 206) {
            LONGLONG expected = bEnd - bStart + 1;
            LONGLONG got = 0;
            int curMarkBlk = startBlk;
            while (got < expected && InterlockedCompareExchange(&g_spGen, 0, 0) == mb->gen) {
                DWORD rem = (DWORD)((expected - got) > SP_IO_BUF ? SP_IO_BUF : (expected - got));
                DWORD nRead = 0;
                if (!WinHttpReadData(hReq, mb->data + bStart + got, rem, &nRead) || nRead == 0) break;
                got += (LONGLONG)nRead;

                LONGLONG absPos = bStart + got;
                while (curMarkBlk <= endBlk) {
                    LONGLONG blkEndPos = (LONGLONG)(curMarkBlk + 1) * SP_BLOCK_SIZE;
                    if (blkEndPos > mb->totalLen) blkEndPos = mb->totalLen;
                    if (absPos >= blkEndPos) {
                        if (curMarkBlk == 0) {
                            NeutralizeDashEdtsBox(mb->data, (int)(mb->totalLen < 1024 ? mb->totalLen : 1024));
                        }
                        InterlockedExchange(&mb->blockState[curMarkBlk], 2);
                        curMarkBlk++;
                    } else {
                        break;
                    }
                }
            }
            if (got == expected) {
                if (startBlk == 0) {
                    NeutralizeDashEdtsBox(mb->data, (int)(mb->totalLen < 1024 ? mb->totalLen : 1024));
                }
                for (int b = startBlk; b <= endBlk; b++) InterlockedExchange(&mb->blockState[b], 2);
                ok = TRUE;
            }
        }
    }
    WinHttpCloseHandle(hReq);
    if (!ok) {
        for (int b = startBlk; b <= endBlk; b++) {
            if (InterlockedCompareExchange(&mb->blockState[b], 0, 1) != 2) {
                InterlockedExchange(&mb->blockState[b], -1);
            }
        }
    }
    return ok;
}

typedef struct {
    SpMediaBuffer *mb;
    int            workerIdx;
} PrefetchJob;

static DWORD WINAPI PrefetchWorkerThread(LPVOID param) {
    PrefetchJob *pj = (PrefetchJob*)param;
    SpMediaBuffer *mb = pj->mb;
    int workerIdx = pj->workerIdx;
    free(pj);

    BOOL ownSession = FALSE;
    HINTERNET hSession = GetSharedHttpSession(mb->ua, &ownSession);
    wchar_t host[256] = {0};
    wchar_t *basePath = (wchar_t*)malloc(9216 * sizeof(wchar_t));
    wchar_t *chunkUrl = (wchar_t*)malloc(9216 * sizeof(wchar_t));
    wchar_t *chunkPath = (wchar_t*)malloc(9216 * sizeof(wchar_t));
    INTERNET_PORT port = 443;
    BOOL isHttps = TRUE;

    if (hSession && basePath && chunkUrl && chunkPath &&
        CrackUrlParts(mb->url, host, 256, &port, basePath, 9216, &isHttps)) {
        HINTERNET hConn = WinHttpConnect(hSession, host, port, 0);
        if (hConn) {
            // Kanal 0 ilk 64KB'i (MP4 ftyp+moov+sidx), Kanal 1 son 64KB'i (MP4 kuyrugu) aninda ceker!
            if (workerIdx == 0 && mb->numBlocks > 0) {
                if (InterlockedCompareExchange(&mb->blockState[0], 1, 0) == 0) {
                    FetchBlocksIntoRam(mb, hConn, port, isHttps, chunkUrl, chunkPath, 0, 0);
                }
            } else if (workerIdx == 1 && mb->numBlocks > 1) {
                int lastB = mb->numBlocks - 1;
                if (InterlockedCompareExchange(&mb->blockState[lastB], 1, 0) == 0) {
                    FetchBlocksIntoRam(mb, hConn, port, isHttps, chunkUrl, chunkPath, lastB, lastB);
                }
            }

            // Kalan bloklari 8'erli (512 KB) dilimler halinde 4 paralel kanaldan RAM'e doldur
            while (InterlockedCompareExchange(&g_spGen, 0, 0) == mb->gen) {
                int sBlk = -1, eBlk = -1;
                for (int b = 0; b < mb->numBlocks; b++) {
                    if (InterlockedCompareExchange(&mb->blockState[b], 1, 0) == 0) {
                        sBlk = b;
                        eBlk = b;
                        for (int nb = b + 1; nb < mb->numBlocks && (nb - sBlk) < 8; nb++) {
                            if (InterlockedCompareExchange(&mb->blockState[nb], 1, 0) == 0) {
                                eBlk = nb;
                            } else {
                                break;
                            }
                        }
                        break;
                    }
                }
                if (sBlk < 0) break;
                if (!FetchBlocksIntoRam(mb, hConn, port, isHttps, chunkUrl, chunkPath, sBlk, eBlk)) {
                    break;
                }
            }
            WinHttpCloseHandle(hConn);
        }
    }

    if (chunkPath) free(chunkPath);
    if (chunkUrl) free(chunkUrl);
    if (basePath) free(basePath);
    if (ownSession && hSession) WinHttpCloseHandle(hSession);
    SpBuf_Release(mb);
    return 0;
}

typedef struct {
    SOCKET sock;
} ClientJob;

static DWORD WINAPI ClientWorkerThread(LPVOID param) {
    ClientJob *job = (ClientJob*)param;
    SOCKET client = job->sock;
    free(job);

    DWORD rcvTo = 4000;
    setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, (const char*)&rcvTo, sizeof(rcvTo));
    DWORD sndTo = 12000;
    setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, (const char*)&sndTo, sizeof(sndTo));
    BOOL noDelay = TRUE;
    setsockopt(client, IPPROTO_TCP, TCP_NODELAY, (const char*)&noDelay, sizeof(noDelay));

    char reqBuf[4096];
    int reqLen = 0;
    while (reqLen < (int)sizeof(reqBuf) - 1) {
        int n = recv(client, reqBuf + reqLen, (int)sizeof(reqBuf) - 1 - reqLen, 0);
        if (n <= 0) break;
        reqLen += n;
        reqBuf[reqLen] = '\0';
        if (strstr(reqBuf, "\r\n\r\n") != NULL) break;
    }
    if (reqLen < 12) {
        closesocket(client);
        return 0;
    }

    BOOL isHead = (_strnicmp(reqBuf, "HEAD ", 5) == 0);
    BOOL isGet  = (_strnicmp(reqBuf, "GET ", 4) == 0);
    if (!isHead && !isGet) {
        const char *r405 = "HTTP/1.1 405 Method Not Allowed\r\nConnection: close\r\n\r\n";
        SendAll(client, r405, (int)strlen(r405));
        closesocket(client);
        return 0;
    }

    // URL nesil kontrolü: /s_<gen>.ext
    LONG reqGen = -1;
    const char *sp = strstr(reqBuf, "/s_");
    if (sp) reqGen = (LONG)atol(sp + 3);

    wchar_t *upUrl = (wchar_t*)malloc(8192 * sizeof(wchar_t));
    wchar_t upUa[512] = {0};
    wchar_t upExt[16] = {0};
    LONGLONG totalLen = 0;
    LONG curGen = 0;
    SpMediaBuffer *mb = NULL;

    if (!upUrl) {
        closesocket(client);
        return 0;
    }

    EnsureSpLock();
    EnterCriticalSection(&g_spLock);
    curGen = g_spGen;
    wcsncpy(upUrl, g_spUrl, 8191); upUrl[8191] = L'\0';
    wcsncpy(upUa, g_spUa[0] ? g_spUa : SP_DEFAULT_UA, 511); upUa[511] = L'\0';
    wcsncpy(upExt, g_spExt[0] ? g_spExt : L"m4a", 15); upExt[15] = L'\0';
    totalLen = g_spContentLen;
    if (g_spActiveBuf && g_spActiveBuf->gen == curGen) {
        mb = g_spActiveBuf;
        SpBuf_AddRef(mb);
    }
    LeaveCriticalSection(&g_spLock);

    if (!upUrl[0] || (reqGen >= 0 && reqGen != curGen)) {
        const char *r404 = "HTTP/1.1 404 Not Found\r\nConnection: close\r\n\r\n";
        SendAll(client, r404, (int)strlen(r404));
        if (mb) SpBuf_Release(mb);
        free(upUrl);
        closesocket(client);
        return 0;
    }

    BOOL ownSession = FALSE;
    HINTERNET hSession = GetSharedHttpSession(upUa, &ownSession);
    if (!hSession) {
        if (mb) SpBuf_Release(mb);
        free(upUrl);
        closesocket(client);
        return 0;
    }

    if (totalLen <= 0) {
        totalLen = ProbeUpstreamLength(hSession, upUrl);
        if (totalLen > 0) {
            EnterCriticalSection(&g_spLock);
            if (g_spGen == curGen && g_spContentLen <= 0) g_spContentLen = totalLen;
            LeaveCriticalSection(&g_spLock);
        }
    }

    LONGLONG rangeStart = 0, rangeEnd = (totalLen > 0) ? (totalLen - 1) : -1;
    BOOL hasRange = FALSE;
    if (!StreamProxy_ParseRangeHeader(reqBuf, totalLen, &rangeStart, &rangeEnd, &hasRange)) {
        char r416[160];
        _snprintf(r416, sizeof(r416) - 1,
                  "HTTP/1.1 416 Range Not Satisfiable\r\nContent-Range: bytes */%lld\r\nConnection: close\r\n\r\n",
                  totalLen > 0 ? totalLen : 0LL);
        r416[sizeof(r416) - 1] = '\0';
        SendAll(client, r416, (int)strlen(r416));
        if (mb) SpBuf_Release(mb);
        if (ownSession) WinHttpCloseHandle(hSession);
        free(upUrl);
        closesocket(client);
        return 0;
    }

    const char *mime = (_wcsicmp(upExt, L"webm") == 0) ? "audio/webm" : "audio/mp4";
    char hdr[512];
    if (totalLen > 0 && hasRange) {
        LONGLONG sendLen = rangeEnd - rangeStart + 1;
        _snprintf(hdr, sizeof(hdr) - 1,
                  "HTTP/1.1 206 Partial Content\r\n"
                  "Content-Type: %s\r\n"
                  "Accept-Ranges: bytes\r\n"
                  "Content-Range: bytes %lld-%lld/%lld\r\n"
                  "Content-Length: %lld\r\n"
                  "Cache-Control: no-store\r\n"
                  "Connection: close\r\n\r\n",
                  mime, rangeStart, rangeEnd, totalLen, sendLen);
    } else if (totalLen > 0) {
        _snprintf(hdr, sizeof(hdr) - 1,
                  "HTTP/1.1 200 OK\r\n"
                  "Content-Type: %s\r\n"
                  "Accept-Ranges: bytes\r\n"
                  "Content-Length: %lld\r\n"
                  "Cache-Control: no-store\r\n"
                  "Connection: close\r\n\r\n",
                  mime, totalLen);
    } else {
        _snprintf(hdr, sizeof(hdr) - 1,
                  "HTTP/1.1 200 OK\r\n"
                  "Content-Type: %s\r\n"
                  "Accept-Ranges: bytes\r\n"
                  "Cache-Control: no-store\r\n"
                  "Connection: close\r\n\r\n",
                  mime);
    }
    hdr[sizeof(hdr) - 1] = '\0';

    if (isHead) {
        SendAll(client, hdr, (int)strlen(hdr));
        if (mb) SpBuf_Release(mb);
        if (ownSession) WinHttpCloseHandle(hSession);
        free(upUrl);
        closesocket(client);
        return 0;
    }

    // 1) 4 kanalli paralel RAM tamponu aktifse tum moof/seek/ses okumalarini 0.0ms gecikmeyle RAM'den sun!
    if (mb && mb->data && totalLen > 0 && rangeEnd >= rangeStart && rangeEnd < mb->totalLen) {
        int startBlk = (int)(rangeStart / SP_BLOCK_SIZE);
        int endBlk   = (int)(rangeEnd / SP_BLOCK_SIZE);
        BOOL hdrSent = FALSE;
        LONGLONG curPos = rangeStart;

        for (int b = startBlk; b <= endBlk && InterlockedCompareExchange(&g_spGen, 0, 0) == curGen; b++) {
            DWORD waitT0 = GetTickCount();
            while (InterlockedCompareExchange(&g_spGen, 0, 0) == curGen) {
                LONG st = InterlockedCompareExchange(&mb->blockState[b], 0, 0);
                if (st == 2) break;
                if (st == -1 || (GetTickCount() - waitT0) > 6500) break;
                // Eger mfplay ileri atlayip henuz baslamamis bir blogu istediyse hemen bu thread'de indir!
                if (st == 0 && InterlockedCompareExchange(&mb->blockState[b], 1, 0) == 0) {
                    wchar_t host[256] = {0};
                    wchar_t *bPath = (wchar_t*)malloc(9216 * sizeof(wchar_t));
                    wchar_t *cUrl  = (wchar_t*)malloc(9216 * sizeof(wchar_t));
                    wchar_t *cPath = (wchar_t*)malloc(9216 * sizeof(wchar_t));
                    INTERNET_PORT port = 443;
                    BOOL isHttps = TRUE;
                    if (bPath && cUrl && cPath && CrackUrlParts(mb->url, host, 256, &port, bPath, 9216, &isHttps)) {
                        HINTERNET hConn = WinHttpConnect(hSession, host, port, 0);
                        if (hConn) {
                            FetchBlocksIntoRam(mb, hConn, port, isHttps, cUrl, cPath, b, b);
                            WinHttpCloseHandle(hConn);
                        }
                    }
                    if (cPath) free(cPath);
                    if (cUrl) free(cUrl);
                    if (bPath) free(bPath);
                    break;
                }
                Sleep(2);
            }
            if (InterlockedCompareExchange(&mb->blockState[b], 0, 0) != 2) break;

            if (!hdrSent) {
                if (!SendAll(client, hdr, (int)strlen(hdr))) break;
                hdrSent = TRUE;
            }

            LONGLONG blkEndByte = ((LONGLONG)(b + 1) * SP_BLOCK_SIZE) - 1;
            if (blkEndByte > rangeEnd) blkEndByte = rangeEnd;
            int sendBytes = (int)(blkEndByte - curPos + 1);
            if (sendBytes > 0) {
                if (!SendAll(client, (const char*)(mb->data + curPos), sendBytes)) break;
                curPos += sendBytes;
            }
        }
        if (!hdrSent) {
            const char *r502 = "HTTP/1.1 502 Bad Gateway\r\nConnection: close\r\n\r\n";
            SendAll(client, r502, (int)strlen(r502));
        }
        SpBuf_Release(mb);
        if (ownSession) WinHttpCloseHandle(hSession);
        free(upUrl);
        closesocket(client);
        return 0;
    }
    if (mb) {
        SpBuf_Release(mb);
        mb = NULL;
    }

    // Hızlı YouTube &range=start-end dilimli akış (sıfır hız kısıtlaması, tek TLS bağlantısı!)
    wchar_t host[256] = {0};
    wchar_t *basePath = (wchar_t*)malloc(9216 * sizeof(wchar_t));
    wchar_t *chunkUrl = (wchar_t*)malloc(9216 * sizeof(wchar_t));
    wchar_t *chunkPath = (wchar_t*)malloc(9216 * sizeof(wchar_t));
    char *ioBuf = (char*)malloc(SP_IO_BUF);
    INTERNET_PORT port = 443;
    BOOL isHttps = TRUE;
    BOOL hdrSent = FALSE;

    if (basePath && chunkUrl && chunkPath && ioBuf &&
        CrackUrlParts(upUrl, host, 256, &port, basePath, 9216, &isHttps)) {
        HINTERNET hConn = WinHttpConnect(hSession, host, port, 0);
        if (hConn) {
            if (totalLen > 0) {
                LONGLONG pos = rangeStart;
                BOOL ok = TRUE;
                while (ok && pos <= rangeEnd && InterlockedCompareExchange(&g_spGen, 0, 0) == curGen) {
                    LONGLONG sliceSz = (pos == rangeStart) ? SP_FIRST_CHUNK_BYTES : SP_CHUNK_BYTES;
                    LONGLONG cEnd = pos + sliceSz - 1;
                    if (cEnd > rangeEnd) cEnd = rangeEnd;

                    if (!DlSpeed_BuildRangeUrlW(upUrl, pos, cEnd, chunkUrl, 9216)) { ok = FALSE; break; }
                    wchar_t cHost[256] = {0};
                    INTERNET_PORT cPort = port;
                    BOOL cHttps = isHttps;
                    chunkPath[0] = L'\0';
                    if (!CrackUrlParts(chunkUrl, cHost, 256, &cPort, chunkPath, 9216, &cHttps)) { ok = FALSE; break; }

                    HINTERNET hReq = WinHttpOpenRequest(hConn, L"GET", chunkPath, NULL, WINHTTP_NO_REFERER,
                                                        WINHTTP_DEFAULT_ACCEPT_TYPES, cHttps ? WINHTTP_FLAG_SECURE : 0);
                    if (!hReq) { ok = FALSE; break; }
                    WinHttpSetTimeouts(hReq, 3500, 3500, 5000, 7000);

                    BOOL sent = WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                                WinHttpReceiveResponse(hReq, NULL);
                    DWORD status = 0, stSz = sizeof(status);
                    if (sent) {
                        WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &stSz, WINHTTP_NO_HEADER_INDEX);
                    }
                    // &range= reddedildiyse (403) standart HTTP Range basligiyla 1 kez daha dene
                    if (!sent || (status != 200 && status != 206)) {
                        WinHttpCloseHandle(hReq);
                        hReq = WinHttpOpenRequest(hConn, L"GET", basePath, NULL, WINHTTP_NO_REFERER,
                                                  WINHTTP_DEFAULT_ACCEPT_TYPES, isHttps ? WINHTTP_FLAG_SECURE : 0);
                        if (!hReq) { ok = FALSE; break; }
                        WinHttpSetTimeouts(hReq, 3500, 3500, 5000, 7000);
                        wchar_t rHdr[96];
                        _snwprintf(rHdr, 95, L"Range: bytes=%lld-%lld\r\n", pos, cEnd);
                        rHdr[95] = L'\0';
                        sent = WinHttpSendRequest(hReq, rHdr, (DWORD)-1, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                               WinHttpReceiveResponse(hReq, NULL);
                        status = 0; stSz = sizeof(status);
                        if (sent) {
                            WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                                WINHTTP_HEADER_NAME_BY_INDEX, &status, &stSz, WINHTTP_NO_HEADER_INDEX);
                        }
                    }
                    if (!sent || (status != 200 && status != 206)) {
                        WinHttpCloseHandle(hReq);
                        ok = FALSE;
                        break;
                    }

                    // Ilk ust-akis basariliysa istemciye HTTP 206/200 basligini simdi gonder
                    if (!hdrSent) {
                        if (!SendAll(client, hdr, (int)strlen(hdr))) {
                            WinHttpCloseHandle(hReq);
                            ok = FALSE;
                            break;
                        }
                        hdrSent = TRUE;
                    }

                    LONGLONG expected = cEnd - pos + 1;
                    LONGLONG got = 0;
                    while (got < expected && InterlockedCompareExchange(&g_spGen, 0, 0) == curGen) {
                        DWORD toRead = (DWORD)((expected - got) > SP_IO_BUF ? SP_IO_BUF : (expected - got));
                        DWORD nRead = 0;
                        if (!WinHttpReadData(hReq, ioBuf, toRead, &nRead) || nRead == 0) break;
                        if (!SendAll(client, ioBuf, (int)nRead)) { ok = FALSE; break; }
                        got += (LONGLONG)nRead;
                    }
                    WinHttpCloseHandle(hReq);
                    if (got <= 0) { ok = FALSE; break; }
                    pos += got;
                }
            } else {
                // İçerik uzunluğu bilinmiyorsa düz akış aktar
                HINTERNET hReq = WinHttpOpenRequest(hConn, L"GET", basePath, NULL, WINHTTP_NO_REFERER,
                                                    WINHTTP_DEFAULT_ACCEPT_TYPES, isHttps ? WINHTTP_FLAG_SECURE : 0);
                if (hReq) {
                    WinHttpSetTimeouts(hReq, 6000, 6000, 10000, 10000);
                    if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                        WinHttpReceiveResponse(hReq, NULL)) {
                        DWORD status = 0, stSz = sizeof(status);
                        WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &stSz, WINHTTP_NO_HEADER_INDEX);
                        if ((status == 200 || status == 206) && SendAll(client, hdr, (int)strlen(hdr))) {
                            hdrSent = TRUE;
                            while (InterlockedCompareExchange(&g_spGen, 0, 0) == curGen) {
                                DWORD nRead = 0;
                                if (!WinHttpReadData(hReq, ioBuf, SP_IO_BUF, &nRead) || nRead == 0) break;
                                if (!SendAll(client, ioBuf, (int)nRead)) break;
                            }
                        }
                    }
                    WinHttpCloseHandle(hReq);
                }
            }
            WinHttpCloseHandle(hConn);
        }
    }
    if (!hdrSent) {
        const char *r502 = "HTTP/1.1 502 Bad Gateway\r\nConnection: close\r\n\r\n";
        SendAll(client, r502, (int)strlen(r502));
    }

    if (ioBuf) free(ioBuf);
    if (chunkPath) free(chunkPath);
    if (chunkUrl) free(chunkUrl);
    if (basePath) free(basePath);
    if (ownSession) WinHttpCloseHandle(hSession);
    free(upUrl);
    closesocket(client);
    return 0;
}

static DWORD WINAPI AcceptLoopThread(LPVOID param) {
    (void)param;
    while (InterlockedCompareExchange(&g_spRunning, 0, 0) != 0) {
        SOCKET s = g_spListenSock;
        if (s == INVALID_SOCKET) break;
        SOCKET c = accept(s, NULL, NULL);
        if (c == INVALID_SOCKET) {
            if (InterlockedCompareExchange(&g_spRunning, 0, 0) == 0) break;
            Sleep(10);
            continue;
        }
        ClientJob *job = (ClientJob*)malloc(sizeof(ClientJob));
        if (!job) {
            closesocket(c);
            continue;
        }
        job->sock = c;
        HANDLE hT = CreateThread(NULL, 0, ClientWorkerThread, job, 0, NULL);
        if (hT) CloseHandle(hT);
        else {
            free(job);
            closesocket(c);
        }
    }
    return 0;
}

static BOOL EnsureProxyStarted(void) {
    if (InterlockedCompareExchange(&g_spRunning, 0, 0) != 0 && g_spPort != 0) return TRUE;

    WSADATA wsa;
    if (!g_spWsaStarted) {
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return FALSE;
        g_spWsaStarted = TRUE;
    }

    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return FALSE;

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0; // İşletim sistemi boş port atar (Güvenlik duvarı uyarısı çıkarmaz)

    if (bind(s, (struct sockaddr*)&addr, sizeof(addr)) != 0 || listen(s, 16) != 0) {
        closesocket(s);
        return FALSE;
    }

    int addrLen = sizeof(addr);
    if (getsockname(s, (struct sockaddr*)&addr, &addrLen) != 0) {
        closesocket(s);
        return FALSE;
    }

    g_spListenSock = s;
    g_spPort = ntohs(addr.sin_port);
    InterlockedExchange(&g_spRunning, 1);
    g_spAcceptThread = CreateThread(NULL, 0, AcceptLoopThread, NULL, 0, NULL);
    if (!g_spAcceptThread) {
        InterlockedExchange(&g_spRunning, 0);
        closesocket(g_spListenSock);
        g_spListenSock = INVALID_SOCKET;
        g_spPort = 0;
        return FALSE;
    }
    return TRUE;
}

BOOL StreamProxy_SetTarget(
    const wchar_t *upstreamUrl,
    const wchar_t *userAgent,
    LONGLONG contentLength,
    const wchar_t *ext,
    wchar_t *outLocalUrl,
    int outLocalUrlCap
) {
    if (!upstreamUrl || !upstreamUrl[0] || !outLocalUrl || outLocalUrlCap < 48) return FALSE;
    EnsureSpLock();
    EnterCriticalSection(&g_spLock);

    if (!EnsureProxyStarted()) {
        LeaveCriticalSection(&g_spLock);
        return FALSE;
    }

    LONG newGen = InterlockedIncrement(&g_spGen);
    wcsncpy(g_spUrl, upstreamUrl, 8191);
    g_spUrl[8191] = L'\0';
    wcsncpy(g_spUa, (userAgent && userAgent[0]) ? userAgent : SP_DEFAULT_UA, 511);
    g_spUa[511] = L'\0';
    wcsncpy(g_spExt, (ext && ext[0]) ? ext : L"m4a", 15);
    g_spExt[15] = L'\0';
    g_spContentLen = (contentLength > 0) ? contentLength : 0;

    SpMediaBuffer *oldBuf = g_spActiveBuf;
    g_spActiveBuf = NULL;
    SpMediaBuffer *newBuf = NULL;

    if (g_spContentLen > 0 && g_spContentLen <= SP_MAX_RAM_LEN) {
        int nb = (int)((g_spContentLen + SP_BLOCK_SIZE - 1) / SP_BLOCK_SIZE);
        if (nb > 0 && nb <= SP_MAX_BLOCKS) {
            newBuf = (SpMediaBuffer*)calloc(1, sizeof(SpMediaBuffer));
            if (newBuf) {
                newBuf->data = (BYTE*)malloc((size_t)g_spContentLen);
                if (newBuf->data) {
                    newBuf->refCount = 1;
                    newBuf->gen = newGen;
                    newBuf->totalLen = g_spContentLen;
                    newBuf->numBlocks = nb;
                    wcsncpy(newBuf->url, g_spUrl, 8191); newBuf->url[8191] = L'\0';
                    wcsncpy(newBuf->ua, g_spUa, 511); newBuf->ua[511] = L'\0';
                    g_spActiveBuf = newBuf;
                } else {
                    free(newBuf);
                    newBuf = NULL;
                }
            }
        }
    }

    unsigned short port = g_spPort;
    wchar_t extCopy[16];
    wcscpy(extCopy, g_spExt);
    LeaveCriticalSection(&g_spLock);

    if (oldBuf) SpBuf_Release(oldBuf);

    if (newBuf) {
        int workers = (newBuf->numBlocks >= 4) ? 4 : newBuf->numBlocks;
        for (int w = 0; w < workers; w++) {
            PrefetchJob *pj = (PrefetchJob*)malloc(sizeof(PrefetchJob));
            if (pj) {
                SpBuf_AddRef(newBuf);
                pj->mb = newBuf;
                pj->workerIdx = w;
                HANDLE hT = CreateThread(NULL, 0, PrefetchWorkerThread, pj, 0, NULL);
                if (hT) CloseHandle(hT);
                else {
                    free(pj);
                    SpBuf_Release(newBuf);
                }
            }
        }
    }

    _snwprintf(outLocalUrl, outLocalUrlCap - 1, L"http://127.0.0.1:%u/s_%ld.%ls", (unsigned)port, (long)newGen, extCopy);
    outLocalUrl[outLocalUrlCap - 1] = L'\0';
    return TRUE;
}

void StreamProxy_CancelActive(void) {
    InterlockedIncrement(&g_spGen);
    EnsureSpLock();
    EnterCriticalSection(&g_spLock);
    SpMediaBuffer *oldBuf = g_spActiveBuf;
    g_spActiveBuf = NULL;
    LeaveCriticalSection(&g_spLock);
    if (oldBuf) SpBuf_Release(oldBuf);
}

void StreamProxy_Shutdown(void) {
    StreamProxy_CancelActive();
    InterlockedExchange(&g_spRunning, 0);
    if (g_spListenSock != INVALID_SOCKET) {
        closesocket(g_spListenSock);
        g_spListenSock = INVALID_SOCKET;
    }
    if (g_spAcceptThread) {
        WaitForSingleObject(g_spAcceptThread, 500);
        CloseHandle(g_spAcceptThread);
        g_spAcceptThread = NULL;
    }
    if (g_spHttpSession) {
        WinHttpCloseHandle(g_spHttpSession);
        g_spHttpSession = NULL;
        g_spSessionUa[0] = L'\0';
    }
    g_spPort = 0;
}
