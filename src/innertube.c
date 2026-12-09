#include "innertube.h"
#include "playlist.h"
#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define INNERTUBE_MAX_HTTP_BYTES (4 * 1024 * 1024)
#define INNERTUBE_STREAM_CACHE_CAP 24
#define INNERTUBE_STREAM_CACHE_TTL_MS 180000ULL
#define INNERTUBE_SEARCH_ID_CACHE_CAP 64

typedef struct {
    wchar_t videoId[16];
    ULONGLONG expiresAtMs;
    InnertubeStreamInfo stream;
} InnertubeCachedStreamEntry;

typedef struct {
    wchar_t query[260];
    wchar_t videoId[16];
} InnertubeSearchIdEntry;

static CRITICAL_SECTION g_visLock;
static volatile LONG g_visLockInit = 0;
static volatile LONG g_lastGoodClientMode = 0; // 0=VISIONOS (tum byte araliklarinda 403'suz tek kararli istemci!)
static char g_cachedVisitorId[256] = {0};
static ULONGLONG g_visitorTimestampMs = 0ULL;
static HINTERNET g_ytApiSession = NULL;
static InnertubeCachedStreamEntry g_streamCache[INNERTUBE_STREAM_CACHE_CAP];
static int g_streamCacheNext = 0;
static InnertubeSearchIdEntry g_searchIdCache[INNERTUBE_SEARCH_ID_CACHE_CAP];
static int g_searchIdCacheNext = 0;

static void EnsureVisitorLockInit(void) {
    if (InterlockedCompareExchange(&g_visLockInit, 1, 0) == 0) {
        InitializeCriticalSection(&g_visLock);
        memset(g_streamCache, 0, sizeof(g_streamCache));
        memset(g_searchIdCache, 0, sizeof(g_searchIdCache));
        InterlockedExchange(&g_visLockInit, 2);
    } else {
        while (InterlockedCompareExchange(&g_visLockInit, 2, 2) != 2) {
            Sleep(1);
        }
    }
}

static HINTERNET GetPersistentYtNoProxySession(void) {
    EnsureVisitorLockInit();
    EnterCriticalSection(&g_visLock);
    if (!g_ytApiSession) {
        g_ytApiSession = WinHttpOpen(L"Mozilla/5.0", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (g_ytApiSession) {
            WinHttpSetTimeouts(g_ytApiSession, 3500, 3500, 8000, 12000);
            DWORD maxConns = 12;
            WinHttpSetOption(g_ytApiSession, WINHTTP_OPTION_MAX_CONNS_PER_SERVER, &maxConns, sizeof(maxConns));
        }
    }
    HINTERNET res = g_ytApiSession;
    LeaveCriticalSection(&g_visLock);
    return res;
}

static BOOL IsSafeVideoIdChar(wchar_t c) {
    return (c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'z') ||
           (c >= L'A' && c <= L'Z') || c == L'-' || c == L'_';
}

static BOOL CopyValidatedYtIdW(const wchar_t *src, wchar_t *outId, int maxLen) {
    if (!src || !outId || maxLen < 12) return FALSE;
    for (int i = 0; i < 11; i++) {
        if (!IsSafeVideoIdChar(src[i])) return FALSE;
    }
    if (src[11] != L'\0' && IsSafeVideoIdChar(src[11])) return FALSE;
    wcsncpy(outId, src, 11);
    outId[11] = L'\0';
    return TRUE;
}

BOOL Innertube_ExtractVideoIdW(const wchar_t *inputSpec, wchar_t *outId, int maxLen) {
    if (!inputSpec || !inputSpec[0] || !outId || maxLen < 12) return FALSE;
    outId[0] = L'\0';

    if (wcslen(inputSpec) == 11 && CopyValidatedYtIdW(inputSpec, outId, maxLen)) {
        return TRUE;
    }

    const wchar_t *p = wcsstr(inputSpec, L"v=");
    if (p && (p == inputSpec || p[-1] == L'?' || p[-1] == L'&')) {
        if (CopyValidatedYtIdW(p + 2, outId, maxLen)) return TRUE;
    }

    const wchar_t *markers[] = { L"youtu.be/", L"/shorts/", L"/embed/", L"/live/" };
    for (size_t i = 0; i < sizeof(markers) / sizeof(markers[0]); i++) {
        const wchar_t *m = wcsstr(inputSpec, markers[i]);
        if (m) {
            const wchar_t *idStart = m + wcslen(markers[i]);
            if (CopyValidatedYtIdW(idStart, outId, maxLen)) return TRUE;
        }
    }
    return FALSE;
}

int Innertube_ParseDurationSeconds(const char *durText) {
    if (!durText || !durText[0]) return 0;
    int parts[4] = {0};
    int count = 0;
    int cur = -1;
    for (const char *p = durText; *p; p++) {
        if (*p >= '0' && *p <= '9') {
            if (cur < 0) cur = 0;
            cur = cur * 10 + (*p - '0');
        } else if (*p == ':') {
            if (cur >= 0 && count < 4) parts[count++] = cur;
            cur = -1;
        }
    }
    if (cur >= 0 && count < 4) parts[count++] = cur;

    if (count == 1) return parts[0];
    if (count == 2) return parts[0] * 60 + parts[1];
    if (count == 3) return parts[0] * 3600 + parts[1] * 60 + parts[2];
    return 0;
}

// =============================================================================
// HAFIF VE GUVENLI JSON AYRISTIRICI (C99)
// =============================================================================

static const char* SkipWs(const char *p, const char *end) {
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
    return p;
}

static const char* SkipJsonString(const char *p, const char *end) {
    if (p >= end || *p != '"') return p;
    p++;
    while (p < end) {
        if (*p == '\\') {
            p += 2;
            continue;
        }
        if (*p == '"') {
            return p + 1;
        }
        p++;
    }
    return end;
}

static const char* SkipJsonValue(const char *p, const char *end) {
    p = SkipWs(p, end);
    if (p >= end) return end;
    if (*p == '"') return SkipJsonString(p, end);
    if (*p == '{' || *p == '[') {
        char openCh = *p;
        char closeCh = (openCh == '{') ? '}' : ']';
        int depth = 1;
        p++;
        while (p < end && depth > 0) {
            if (*p == '"') {
                p = SkipJsonString(p, end);
            } else {
                if (*p == openCh) depth++;
                else if (*p == closeCh) depth--;
                p++;
            }
        }
        return p;
    }
    while (p < end && *p != ',' && *p != '}' && *p != ']' &&
           *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
        p++;
    }
    return p;
}

static int HexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static void AppendCodepointUtf8(unsigned int cp, char *out, int outMax, int *ioPos) {
    char tmp[4];
    int n = 0;
    if (cp < 0x80) {
        tmp[0] = (char)cp;
        n = 1;
    } else if (cp < 0x800) {
        tmp[0] = (char)(0xC0 | (cp >> 6));
        tmp[1] = (char)(0x80 | (cp & 0x3F));
        n = 2;
    } else if (cp < 0x10000) {
        tmp[0] = (char)(0xE0 | (cp >> 12));
        tmp[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        tmp[2] = (char)(0x80 | (cp & 0x3F));
        n = 3;
    } else if (cp <= 0x10FFFF) {
        tmp[0] = (char)(0xF0 | (cp >> 18));
        tmp[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
        tmp[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
        tmp[3] = (char)(0x80 | (cp & 0x3F));
        n = 4;
    }
    if (*ioPos + n < outMax) {
        memcpy(out + *ioPos, tmp, (size_t)n);
        *ioPos += n;
    }
}

static BOOL ParseHex4(const char *p, const char *end, unsigned int *outVal) {
    if (p + 4 > end) return FALSE;
    unsigned int v = 0;
    for (int i = 0; i < 4; i++) {
        int h = HexVal(p[i]);
        if (h < 0) return FALSE;
        v = (v << 4) | (unsigned int)h;
    }
    *outVal = v;
    return TRUE;
}

static BOOL DecodeJsonStringVal(const char *valStart, const char *valEnd, char *outUtf8, int outMax) {
    if (!valStart || !valEnd || !outUtf8 || outMax <= 0) return FALSE;
    outUtf8[0] = '\0';
    valStart = SkipWs(valStart, valEnd);
    if (valStart >= valEnd || *valStart != '"') return FALSE;

    const char *p = valStart + 1;
    int pos = 0;
    while (p < valEnd && *p != '"') {
        if (*p == '\\' && p + 1 < valEnd) {
            char esc = p[1];
            p += 2;
            if (esc == '"' || esc == '\\' || esc == '/') {
                if (pos + 1 < outMax) outUtf8[pos++] = esc;
            } else if (esc == 'n' || esc == 'r' || esc == 't') {
                if (pos + 1 < outMax) outUtf8[pos++] = ' ';
            } else if (esc == 'b' || esc == 'f') {
                // Kontrol karakterlerini atla
            } else if (esc == 'u') {
                unsigned int u1 = 0;
                if (ParseHex4(p, valEnd, &u1)) {
                    p += 4;
                    if (u1 >= 0xD800 && u1 <= 0xDBFF && p + 6 <= valEnd && p[0] == '\\' && p[1] == 'u') {
                        unsigned int u2 = 0;
                        if (ParseHex4(p + 2, valEnd, &u2) && u2 >= 0xDC00 && u2 <= 0xDFFF) {
                            unsigned int cp = 0x10000U + (((u1 - 0xD800U) << 10) | (u2 - 0xDC00U));
                            AppendCodepointUtf8(cp, outUtf8, outMax, &pos);
                            p += 6;
                            continue;
                        }
                    }
                    AppendCodepointUtf8(u1, outUtf8, outMax, &pos);
                }
            }
        } else {
            if (pos + 1 < outMax) outUtf8[pos++] = *p;
            p++;
        }
    }
    outUtf8[pos] = '\0';
    return TRUE;
}

static BOOL DecodeJsonInt64Val(const char *valStart, const char *valEnd, LONGLONG *outVal) {
    if (!valStart || !valEnd || !outVal) return FALSE;
    valStart = SkipWs(valStart, valEnd);
    if (valStart >= valEnd) return FALSE;

    if (*valStart == '"') {
        char buf[64];
        if (!DecodeJsonStringVal(valStart, valEnd, buf, sizeof(buf))) return FALSE;
        if (buf[0] < '0' || buf[0] > '9') return FALSE;
        *outVal = _atoi64(buf);
        return TRUE;
    }
    if (*valStart >= '0' && *valStart <= '9') {
        char buf[64];
        int n = 0;
        const char *p = valStart;
        while (p < valEnd && *p >= '0' && *p <= '9' && n < 63) {
            buf[n++] = *p++;
        }
        buf[n] = '\0';
        *outVal = _atoi64(buf);
        return TRUE;
    }
    return FALSE;
}

// Yalnizca bir JSON nesnesinin dogrudan anahtarlarinda arar (alt nesnelerin icine dalmaz)
static BOOL FindJsonObjectKey(const char *objStart, const char *objEnd, const char *keyName,
                              const char **outValStart, const char **outValEnd) {
    if (!objStart || !objEnd || !keyName) return FALSE;
    const char *p = SkipWs(objStart, objEnd);
    if (p >= objEnd || *p != '{') return FALSE;
    p++;

    while (p < objEnd) {
        p = SkipWs(p, objEnd);
        if (p >= objEnd || *p == '}') break;
        if (*p == ',') { p++; continue; }
        if (*p != '"') {
            p = SkipJsonValue(p, objEnd);
            continue;
        }

        const char *keyTokEnd = SkipJsonString(p, objEnd);
        char curKey[128];
        BOOL keyOk = DecodeJsonStringVal(p, keyTokEnd, curKey, sizeof(curKey));
        p = SkipWs(keyTokEnd, objEnd);
        if (p >= objEnd || *p != ':') break;
        p = SkipWs(p + 1, objEnd);
        const char *valStart = p;
        const char *valEnd = SkipJsonValue(valStart, objEnd);

        if (keyOk && strcmp(curKey, keyName) == 0) {
            if (outValStart) *outValStart = valStart;
            if (outValEnd) *outValEnd = valEnd;
            return TRUE;
        }
        p = valEnd;
    }
    return FALSE;
}

static BOOL ExtractYouTubeTextField(const char *objStart, const char *objEnd, const char *fieldKey,
                                    char *outUtf8, int outMax) {
    const char *fieldStart = NULL, *fieldEnd = NULL;
    if (!FindJsonObjectKey(objStart, objEnd, fieldKey, &fieldStart, &fieldEnd)) return FALSE;

    // 1) "simpleText"
    const char *sStart = NULL, *sEnd = NULL;
    if (FindJsonObjectKey(fieldStart, fieldEnd, "simpleText", &sStart, &sEnd)) {
        if (DecodeJsonStringVal(sStart, sEnd, outUtf8, outMax) && outUtf8[0]) return TRUE;
    }

    // 2) "runs": [ { "text": "..." } ]
    const char *runsStart = NULL, *runsEnd = NULL;
    if (FindJsonObjectKey(fieldStart, fieldEnd, "runs", &runsStart, &runsEnd)) {
        const char *ap = SkipWs(runsStart, runsEnd);
        if (ap < runsEnd && *ap == '[') {
            ap = SkipWs(ap + 1, runsEnd);
            if (ap < runsEnd && *ap == '{') {
                const char *itemEnd = SkipJsonValue(ap, runsEnd);
                const char *tStart = NULL, *tEnd = NULL;
                if (FindJsonObjectKey(ap, itemEnd, "text", &tStart, &tEnd)) {
                    if (DecodeJsonStringVal(tStart, tEnd, outUtf8, outMax) && outUtf8[0]) return TRUE;
                }
            }
        }
    }
    return FALSE;
}

int Innertube_ParseSearchJson(const char *jsonText, int jsonLen, InnertubeSearchItem *outItems, int maxItems) {
    if (!jsonText || jsonLen <= 0 || !outItems || maxItems <= 0) return 0;
    const char *end = jsonText + jsonLen;
    const char *cursor = jsonText;
    int count = 0;

    while (cursor < end && count < maxItems) {
        const char *hit = strstr(cursor, "\"videoRenderer\"");
        if (!hit || hit >= end) break;
        const char *p = SkipWs(hit + 15, end);
        if (p >= end || *p != ':') {
            cursor = hit + 15;
            continue;
        }
        p = SkipWs(p + 1, end);
        if (p >= end || *p != '{') {
            cursor = p;
            continue;
        }
        const char *vrStart = p;
        const char *vrEnd = SkipJsonValue(vrStart, end);
        cursor = vrEnd;

        const char *idS = NULL, *idE = NULL;
        if (!FindJsonObjectKey(vrStart, vrEnd, "videoId", &idS, &idE)) continue;
        char idUtf8[64] = {0};
        if (!DecodeJsonStringVal(idS, idE, idUtf8, sizeof(idUtf8)) || strlen(idUtf8) != 11) continue;

        wchar_t wId[64] = {0};
        MultiByteToWideChar(CP_UTF8, 0, idUtf8, -1, wId, 63);

        BOOL dup = FALSE;
        for (int i = 0; i < count; i++) {
            if (wcscmp(outItems[i].id, wId) == 0) {
                dup = TRUE;
                break;
            }
        }
        if (dup) continue;

        char titleUtf8[512] = {0};
        if (!ExtractYouTubeTextField(vrStart, vrEnd, "title", titleUtf8, sizeof(titleUtf8))) continue;

        char artistUtf8[256] = "YouTube";
        if (!ExtractYouTubeTextField(vrStart, vrEnd, "ownerText", artistUtf8, sizeof(artistUtf8))) {
            if (!ExtractYouTubeTextField(vrStart, vrEnd, "shortBylineText", artistUtf8, sizeof(artistUtf8))) {
                ExtractYouTubeTextField(vrStart, vrEnd, "longBylineText", artistUtf8, sizeof(artistUtf8));
            }
        }

        char durUtf8[64] = {0};
        ExtractYouTubeTextField(vrStart, vrEnd, "lengthText", durUtf8, sizeof(durUtf8));
        int parsedDur = Innertube_ParseDurationSeconds(durUtf8);
        if (parsedDur <= 0) continue; // Canli yayin / suresiz duyurulari ele

        InnertubeSearchItem *item = &outItems[count];
        memset(item, 0, sizeof(*item));
        wcsncpy(item->id, wId, 63);
        MultiByteToWideChar(CP_UTF8, 0, titleUtf8, -1, item->title, 255);
        MultiByteToWideChar(CP_UTF8, 0, artistUtf8, -1, item->uploader, 127);
        item->duration = parsedDur;
        _snwprintf(item->url, 511, L"https://www.youtube.com/watch?v=%ls", item->id);
        item->url[511] = L'\0';
        count++;
    }
    return count;
}

static void ScanAudioFormatArray(const char *arrStart, const char *arrEnd,
                                 const wchar_t *ua, const wchar_t *videoTitle,
                                 InnertubeStreamInfo *bestMp4,
                                 InnertubeStreamInfo *bestAny) {
    const char *p = SkipWs(arrStart, arrEnd);
    if (p >= arrEnd || *p != '[') return;
    p++;

    while (p < arrEnd) {
        p = SkipWs(p, arrEnd);
        if (p >= arrEnd || *p == ']') break;
        if (*p == ',') { p++; continue; }
        if (*p != '{') {
            p = SkipJsonValue(p, arrEnd);
            continue;
        }
        const char *objEnd = SkipJsonValue(p, arrEnd);

        const char *mimeS = NULL, *mimeE = NULL;
        const char *urlS = NULL, *urlE = NULL;
        if (FindJsonObjectKey(p, objEnd, "mimeType", &mimeS, &mimeE) &&
            FindJsonObjectKey(p, objEnd, "url", &urlS, &urlE)) {
            char mimeUtf8[128] = {0};
            if (DecodeJsonStringVal(mimeS, mimeE, mimeUtf8, sizeof(mimeUtf8)) &&
                strncmp(mimeUtf8, "audio/", 6) == 0) {
                char *urlUtf8 = (char*)malloc(16384);
                if (urlUtf8) {
                    if (DecodeJsonStringVal(urlS, urlE, urlUtf8, 16384) &&
                        strncmp(urlUtf8, "http", 4) == 0) {
                        LONGLONG br = 0;
                        LONGLONG clen = 0;
                        const char *brS = NULL, *brE = NULL;
                        const char *clS = NULL, *clE = NULL;
                        if (FindJsonObjectKey(p, objEnd, "bitrate", &brS, &brE)) {
                            DecodeJsonInt64Val(brS, brE, &br);
                        }
                        if (FindJsonObjectKey(p, objEnd, "contentLength", &clS, &clE)) {
                            DecodeJsonInt64Val(clS, clE, &clen);
                        }

                        BOOL isMp4 = (strncmp(mimeUtf8, "audio/mp4", 9) == 0);
                        if (isMp4 && (!bestMp4->url[0] || (int)br > bestMp4->bitrate)) {
                            MultiByteToWideChar(CP_UTF8, 0, urlUtf8, -1, bestMp4->url, 8191);
                            wcscpy(bestMp4->ext, L"m4a");
                            wcsncpy(bestMp4->title, videoTitle, 255);
                            bestMp4->title[255] = L'\0';
                            wcsncpy(bestMp4->userAgent, ua ? ua : L"", 511);
                            bestMp4->userAgent[511] = L'\0';
                            bestMp4->bitrate = (int)br;
                            bestMp4->contentLength = clen;
                        }
                        if (!bestAny->url[0] || (int)br > bestAny->bitrate) {
                            MultiByteToWideChar(CP_UTF8, 0, urlUtf8, -1, bestAny->url, 8191);
                            wcscpy(bestAny->ext, isMp4 ? L"m4a" : L"webm");
                            wcsncpy(bestAny->title, videoTitle, 255);
                            bestAny->title[255] = L'\0';
                            wcsncpy(bestAny->userAgent, ua ? ua : L"", 511);
                            bestAny->userAgent[511] = L'\0';
                            bestAny->bitrate = (int)br;
                            bestAny->contentLength = clen;
                        }
                    }
                    free(urlUtf8);
                }
            }
        }
        p = objEnd;
    }
}

BOOL Innertube_ParsePlayerJson(const char *jsonText, int jsonLen, const wchar_t *ua, InnertubeStreamInfo *outStream) {
    if (!jsonText || jsonLen <= 0 || !outStream) return FALSE;
    memset(outStream, 0, sizeof(*outStream));

    const char *rootStart = SkipWs(jsonText, jsonText + jsonLen);
    const char *rootEnd = jsonText + jsonLen;
    if (rootStart >= rootEnd || *rootStart != '{') return FALSE;

    // 1) playabilityStatus kontrolu
    const char *psStart = NULL, *psEnd = NULL;
    if (FindJsonObjectKey(rootStart, rootEnd, "playabilityStatus", &psStart, &psEnd)) {
        const char *stStart = NULL, *stEnd = NULL;
        if (FindJsonObjectKey(psStart, psEnd, "status", &stStart, &stEnd)) {
            char stUtf8[64] = {0};
            if (DecodeJsonStringVal(stStart, stEnd, stUtf8, sizeof(stUtf8))) {
                if (_stricmp(stUtf8, "ERROR") == 0 || _stricmp(stUtf8, "LOGIN_REQUIRED") == 0 ||
                    _stricmp(stUtf8, "UNPLAYABLE") == 0) {
                    return FALSE;
                }
            }
        }
    }

    // 2) videoDetails.title varsa al
    wchar_t videoTitle[256] = {0};
    const char *vdStart = NULL, *vdEnd = NULL;
    if (FindJsonObjectKey(rootStart, rootEnd, "videoDetails", &vdStart, &vdEnd)) {
        const char *tStart = NULL, *tEnd = NULL;
        if (FindJsonObjectKey(vdStart, vdEnd, "title", &tStart, &tEnd)) {
            char titleUtf8[512] = {0};
            if (DecodeJsonStringVal(tStart, tEnd, titleUtf8, sizeof(titleUtf8))) {
                MultiByteToWideChar(CP_UTF8, 0, titleUtf8, -1, videoTitle, 255);
            }
        }
    }

    // 3) streamingData icinden adaptiveFormats / formats tara
    const char *sdStart = NULL, *sdEnd = NULL;
    if (!FindJsonObjectKey(rootStart, rootEnd, "streamingData", &sdStart, &sdEnd)) return FALSE;

    InnertubeStreamInfo *bestMp4 = (InnertubeStreamInfo*)calloc(1, sizeof(InnertubeStreamInfo));
    InnertubeStreamInfo *bestAny = (InnertubeStreamInfo*)calloc(1, sizeof(InnertubeStreamInfo));
    if (!bestMp4 || !bestAny) {
        free(bestMp4);
        free(bestAny);
        return FALSE;
    }

    const char *afStart = NULL, *afEnd = NULL;
    if (FindJsonObjectKey(sdStart, sdEnd, "adaptiveFormats", &afStart, &afEnd)) {
        ScanAudioFormatArray(afStart, afEnd, ua, videoTitle, bestMp4, bestAny);
    }
    if (!bestMp4->url[0]) {
        const char *fStart = NULL, *fEnd = NULL;
        if (FindJsonObjectKey(sdStart, sdEnd, "formats", &fStart, &fEnd)) {
            ScanAudioFormatArray(fStart, fEnd, ua, videoTitle, bestMp4, bestAny);
        }
    }

    BOOL found = FALSE;
    if (bestMp4->url[0]) {
        *outStream = *bestMp4;
        found = TRUE;
    } else if (bestAny->url[0]) {
        *outStream = *bestAny;
        found = TRUE;
    }

    free(bestMp4);
    free(bestAny);
    return found;
}

// =============================================================================
// WINHTTP AG ISTEKLERI
// =============================================================================

static void EscapeJsonUtf8(const char *src, char *out, int outMax) {
    int pos = 0;
    for (const unsigned char *p = (const unsigned char*)src; *p && pos + 6 < outMax; p++) {
        unsigned char ch = *p;
        if (ch == '"' || ch == '\\') {
            out[pos++] = '\\';
            out[pos++] = (char)ch;
        } else if (ch < 0x20) {
            out[pos++] = ' ';
        } else {
            out[pos++] = (char)ch;
        }
    }
    out[pos] = '\0';
}

static char* HttpPostYouTubeJsonOnSession(HINTERNET hSession,
                                          const wchar_t *apiPath,
                                          const wchar_t *ua,
                                          const wchar_t *extraHeaders,
                                          const char *jsonBody,
                                          volatile LONG *pCancelFlag,
                                          int *outLen,
                                          BOOL *outTransportOk) {
    if (outLen) *outLen = 0;
    if (outTransportOk) *outTransportOk = FALSE;
    if (!hSession || !apiPath || !jsonBody) return NULL;
    if (pCancelFlag && *pCancelFlag != 0) return NULL;

    HINTERNET hConnect = WinHttpConnect(hSession, L"www.youtube.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) return NULL;

    HINTERNET hReq = WinHttpOpenRequest(hConnect, L"POST", apiPath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!hReq) {
        WinHttpCloseHandle(hConnect);
        return NULL;
    }

    wchar_t *uaHeader = (wchar_t*)malloc(768 * sizeof(wchar_t));
    wchar_t *headers = (wchar_t*)malloc(1536 * sizeof(wchar_t));
    if (!uaHeader || !headers) {
        free(uaHeader);
        free(headers);
        WinHttpCloseHandle(hReq);
        WinHttpCloseHandle(hConnect);
        return NULL;
    }
    _snwprintf(uaHeader, 767, L"User-Agent: %ls\r\n", ua);
    uaHeader[767] = L'\0';
    WinHttpAddRequestHeaders(hReq, uaHeader, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);

    _snwprintf(headers, 1535, L"Content-Type: application/json\r\n%ls", extraHeaders ? extraHeaders : L"");
    headers[1535] = L'\0';
    WinHttpAddRequestHeaders(hReq, headers, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD);
    free(uaHeader);
    free(headers);

    DWORD bodyLen = (DWORD)strlen(jsonBody);
    char *respBuf = NULL;
    if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, (LPVOID)jsonBody, bodyLen, bodyLen, 0) &&
        WinHttpReceiveResponse(hReq, NULL)) {
        if (outTransportOk) *outTransportOk = TRUE;
        DWORD statusCode = 0, scSize = sizeof(statusCode);
        WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &statusCode, &scSize, NULL);

        if (statusCode >= 200 && statusCode < 300) {
            int cap = 65536;
            int total = 0;
            respBuf = (char*)malloc((size_t)cap);
            char *chunk = (char*)malloc(16384);
            if (respBuf && chunk) {
                DWORD got = 0;
                while ((!pCancelFlag || *pCancelFlag == 0) &&
                       WinHttpReadData(hReq, chunk, 16384, &got) && got > 0) {
                    if (total + (int)got + 1 > INNERTUBE_MAX_HTTP_BYTES) {
                        break;
                    }
                    if (total + (int)got + 1 > cap) {
                        int newCap = cap * 2;
                        while (newCap < total + (int)got + 1) newCap *= 2;
                        char *nb = (char*)realloc(respBuf, (size_t)newCap);
                        if (!nb) {
                            free(respBuf);
                            respBuf = NULL;
                            total = 0;
                            break;
                        }
                        respBuf = nb;
                        cap = newCap;
                    }
                    memcpy(respBuf + total, chunk, got);
                    total += (int)got;
                }
                if (respBuf) {
                    respBuf[total] = '\0';
                    if (outLen) *outLen = total;
                }
            } else {
                free(respBuf);
                respBuf = NULL;
            }
            free(chunk);
        }
    }

    WinHttpCloseHandle(hReq);
    WinHttpCloseHandle(hConnect);
    return respBuf;
}

static char* HttpPostYouTubeJson(const wchar_t *apiPath,
                                 const wchar_t *uaHeader,
                                 const wchar_t *extraHeaders,
                                 const char *jsonBody,
                                 volatile LONG *pCancelFlag,
                                 int *outLen) {
    if (outLen) *outLen = 0;
    if (!apiPath || !jsonBody) return NULL;
    if (pCancelFlag && *pCancelFlag != 0) return NULL;

    const wchar_t *ua = (uaHeader && uaHeader[0]) ? uaHeader : INNERTUBE_UA_DESKTOP;
    BOOL transportOk = FALSE;
    HINTERNET hFast = GetPersistentYtNoProxySession();
    char *resp = HttpPostYouTubeJsonOnSession(hFast, apiPath, ua, extraHeaders, jsonBody, pCancelFlag, outLen, &transportOk);
    if (transportOk || (pCancelFlag && *pCancelFlag != 0)) {
        return resp;
    }

    // NO_PROXY basarisiz olduysa kurumsal proxy ihtimaline karsi yedek oturumla dene
    HINTERNET hProxySession = WinHttpOpen(ua, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hProxySession) return NULL;
    WinHttpSetTimeouts(hProxySession, 8000, 8000, 15000, 20000);
    resp = HttpPostYouTubeJsonOnSession(hProxySession, apiPath, ua, extraHeaders, jsonBody, pCancelFlag, outLen, &transportOk);
    WinHttpCloseHandle(hProxySession);
    return resp;
}

static BOOL GetFastVisitorId(char *outVisitor, int maxLen, volatile LONG *pCancelFlag) {
    if (!outVisitor || maxLen <= 1) return FALSE;
    outVisitor[0] = '\0';
    EnsureVisitorLockInit();

    ULONGLONG now = GetTickCount64();
    EnterCriticalSection(&g_visLock);
    if (g_cachedVisitorId[0] && (now - g_visitorTimestampMs) < (6ULL * 3600ULL * 1000ULL)) {
        strncpy(outVisitor, g_cachedVisitorId, (size_t)(maxLen - 1));
        outVisitor[maxLen - 1] = '\0';
        LeaveCriticalSection(&g_visLock);
        return TRUE;
    }
    LeaveCriticalSection(&g_visLock);

    const char *reqJson = "{\"context\":{\"client\":{\"clientName\":\"WEB\",\"clientVersion\":\"2.20250101.00.00\",\"hl\":\"tr\",\"gl\":\"TR\"}}}";
    int respLen = 0;
    char *resp = HttpPostYouTubeJson(L"/youtubei/v1/visitor_id", INNERTUBE_UA_DESKTOP, NULL, reqJson, pCancelFlag, &respLen);
    if (resp && respLen > 0) {
        const char *rcS = NULL, *rcE = NULL;
        if (FindJsonObjectKey(resp, resp + respLen, "responseContext", &rcS, &rcE)) {
            const char *vdS = NULL, *vdE = NULL;
            if (FindJsonObjectKey(rcS, rcE, "visitorData", &vdS, &vdE)) {
                char vis[256] = {0};
                if (DecodeJsonStringVal(vdS, vdE, vis, sizeof(vis)) && vis[0]) {
                    EnterCriticalSection(&g_visLock);
                    strncpy(g_cachedVisitorId, vis, sizeof(g_cachedVisitorId) - 1);
                    g_cachedVisitorId[sizeof(g_cachedVisitorId) - 1] = '\0';
                    g_visitorTimestampMs = GetTickCount64();
                    LeaveCriticalSection(&g_visLock);

                    strncpy(outVisitor, vis, (size_t)(maxLen - 1));
                    outVisitor[maxLen - 1] = '\0';
                    free(resp);
                    return TRUE;
                }
            }
        }
    }
    free(resp);
    return FALSE;
}

static DWORD WINAPI WarmUpThreadProc(LPVOID param) {
    (void)param;
    char vis[256];
    GetFastVisitorId(vis, sizeof(vis), NULL);
    return 0;
}

void Innertube_WarmUpAsync(void) {
    HANDLE hT = CreateThread(NULL, 0, WarmUpThreadProc, NULL, 0, NULL);
    if (hT) CloseHandle(hT);
}

int Innertube_Search(const wchar_t *query, InnertubeSearchItem *outItems, int maxItems, volatile LONG *pCancelFlag) {
    if (!query || !query[0] || !outItems || maxItems <= 0) return 0;

    wchar_t directId[64] = {0};
    const wchar_t *effectiveQuery = Innertube_ExtractVideoIdW(query, directId, 64) ? directId : query;

    char *queryUtf8 = (char*)calloc(1, 1024);
    char *escaped = (char*)calloc(1, 2048);
    char *body = (char*)calloc(1, 3072);
    if (!queryUtf8 || !escaped || !body) {
        free(queryUtf8);
        free(escaped);
        free(body);
        return 0;
    }

    WideCharToMultiByte(CP_UTF8, 0, effectiveQuery, -1, queryUtf8, 1023, NULL, NULL);
    EscapeJsonUtf8(queryUtf8, escaped, 2048);
    // "params":"EgIQAQ==" -> Yalnizca video sonuclari (Shorts/Karisim/Kanal kalabaligi olmadan ~2x hizli ve dogru arama)
    _snprintf(body, 3071,
              "{\"query\":\"%s\",\"params\":\"EgIQAQ==\",\"context\":{\"client\":{\"clientName\":\"WEB\",\"clientVersion\":\"2.20250101.00.00\",\"hl\":\"tr\",\"gl\":\"TR\"}}}",
              escaped);
    body[3071] = '\0';

    int respLen = 0;
    char *resp = HttpPostYouTubeJson(
        L"/youtubei/v1/search?prettyPrint=false",
        INNERTUBE_UA_DESKTOP,
        L"Origin: https://www.youtube.com\r\n",
        body,
        pCancelFlag,
        &respLen
    );
    free(queryUtf8);
    free(escaped);
    free(body);
    if (!resp) return 0;

    int found = Innertube_ParseSearchJson(resp, respLen, outItems, maxItems);
    free(resp);
    return found;
}

static BOOL TryResolveWithClient(const wchar_t *videoId, int clientMode, const char *visitorId,
                                 InnertubeStreamInfo *outStream, volatile LONG *pCancelFlag) {
    char idUtf8[64] = {0};
    WideCharToMultiByte(CP_UTF8, 0, videoId, -1, idUtf8, sizeof(idUtf8) - 1, NULL, NULL);

    char body[2048];
    const wchar_t *ua;
    wchar_t extraHeaders[1024];

    if (clientMode == 0) {
        ua = INNERTUBE_UA_VISIONOS;
        if (visitorId && visitorId[0]) {
            char visEsc[512];
            EscapeJsonUtf8(visitorId, visEsc, sizeof(visEsc));
            _snprintf(body, sizeof(body) - 1,
                      "{\"videoId\":\"%s\",\"contentCheckOk\":true,\"racyCheckOk\":true,"
                      "\"playbackContext\":{\"contentPlaybackContext\":{\"html5Preference\":\"HTML5_PREF_WANTS\",\"signatureTimestamp\":20753}},"
                      "\"context\":{\"client\":{\"clientName\":\"VISIONOS\",\"clientVersion\":\"1.02\",\"deviceMake\":\"Apple\","
                      "\"deviceModel\":\"RealityDevice17,1\",\"userAgent\":\"Mozilla/5.0 (Macintosh; Intel Mac OS X 15_7_3) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/26.0 Safari/605.1.15\","
                      "\"osName\":\"visionOS\",\"osVersion\":\"26.5.23O471\",\"hl\":\"en\",\"gl\":\"US\",\"visitorData\":\"%s\"}}}",
                      idUtf8, visEsc);
            wchar_t wVis[512] = {0};
            MultiByteToWideChar(CP_UTF8, 0, visitorId, -1, wVis, 511);
            _snwprintf(extraHeaders, 1023,
                       L"X-YouTube-Client-Name: 101\r\nX-YouTube-Client-Version: 1.02\r\nX-Goog-Visitor-Id: %ls\r\n",
                       wVis);
        } else {
            _snprintf(body, sizeof(body) - 1,
                      "{\"videoId\":\"%s\",\"contentCheckOk\":true,\"racyCheckOk\":true,"
                      "\"playbackContext\":{\"contentPlaybackContext\":{\"html5Preference\":\"HTML5_PREF_WANTS\",\"signatureTimestamp\":20753}},"
                      "\"context\":{\"client\":{\"clientName\":\"VISIONOS\",\"clientVersion\":\"1.02\",\"deviceMake\":\"Apple\","
                      "\"deviceModel\":\"RealityDevice17,1\",\"userAgent\":\"Mozilla/5.0 (Macintosh; Intel Mac OS X 15_7_3) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/26.0 Safari/605.1.15\","
                      "\"osName\":\"visionOS\",\"osVersion\":\"26.5.23O471\",\"hl\":\"en\",\"gl\":\"US\"}}}",
                      idUtf8);
            wcscpy(extraHeaders, L"X-YouTube-Client-Name: 101\r\nX-YouTube-Client-Version: 1.02\r\n");
        }
    } else if (clientMode == 1) {
        ua = INNERTUBE_UA_ANDROID_VR;
        _snprintf(body, sizeof(body) - 1,
                  "{\"videoId\":\"%s\",\"contentCheckOk\":true,\"racyCheckOk\":true,"
                  "\"context\":{\"client\":{\"clientName\":\"ANDROID_VR\",\"clientVersion\":\"1.56.21\","
                  "\"deviceMake\":\"Oculus\",\"deviceModel\":\"Quest 3\","
                  "\"osName\":\"Android\",\"osVersion\":\"12L\",\"androidSdkVersion\":32,\"hl\":\"en\",\"gl\":\"US\"}}}",
                  idUtf8);
        wcscpy(extraHeaders, L"X-YouTube-Client-Name: 28\r\nX-YouTube-Client-Version: 1.56.21\r\n");
    } else {
        ua = INNERTUBE_UA_IOS;
        _snprintf(body, sizeof(body) - 1,
                  "{\"videoId\":\"%s\",\"contentCheckOk\":true,\"racyCheckOk\":true,"
                  "\"context\":{\"client\":{\"clientName\":\"IOS\",\"clientVersion\":\"20.03.02\",\"deviceMake\":\"Apple\","
                  "\"deviceModel\":\"iPhone16,2\",\"userAgent\":\"com.google.ios.youtube/20.03.02 (iPhone16,2; U; CPU iOS 18_2_1 like Mac OS X;)\","
                  "\"osName\":\"iPhone\",\"osVersion\":\"18.2.1.22C161\",\"hl\":\"en\",\"gl\":\"US\"}}}",
                  idUtf8);
        wcscpy(extraHeaders, L"X-YouTube-Client-Name: 5\r\nX-YouTube-Client-Version: 20.03.02\r\n");
    }
    body[sizeof(body) - 1] = '\0';
    extraHeaders[1023] = L'\0';

    int respLen = 0;
    char *resp = HttpPostYouTubeJson(L"/youtubei/v1/player?prettyPrint=false", ua, extraHeaders, body, pCancelFlag, &respLen);
    if (!resp) return FALSE;

    BOOL ok = Innertube_ParsePlayerJson(resp, respLen, ua, outStream);
    free(resp);
    return ok;
}

void Innertube_InvalidateCachedStream(const wchar_t *videoId) {
    if (!videoId || wcslen(videoId) != 11) return;
    EnsureVisitorLockInit();
    EnterCriticalSection(&g_visLock);
    for (int i = 0; i < INNERTUBE_STREAM_CACHE_CAP; i++) {
        if (wcscmp(g_streamCache[i].videoId, videoId) == 0) {
            memset(&g_streamCache[i], 0, sizeof(g_streamCache[i]));
        }
    }
    LeaveCriticalSection(&g_visLock);
}

BOOL Innertube_ResolveAudioStream(const wchar_t *videoId, InnertubeStreamInfo *outStream, volatile LONG *pCancelFlag) {
    if (!videoId || wcslen(videoId) != 11 || !outStream) return FALSE;
    EnsureVisitorLockInit();

    ULONGLONG now = GetTickCount64();
    EnterCriticalSection(&g_visLock);
    for (int i = 0; i < INNERTUBE_STREAM_CACHE_CAP; i++) {
        if (g_streamCache[i].videoId[0] &&
            now < g_streamCache[i].expiresAtMs &&
            wcscmp(g_streamCache[i].videoId, videoId) == 0 &&
            g_streamCache[i].stream.url[0]) {
            *outStream = g_streamCache[i].stream;
            LeaveCriticalSection(&g_visLock);
            return TRUE;
        }
    }
    LeaveCriticalSection(&g_visLock);

    // VISIONOS + visitorData tum byte araliklarinda 403'suz tek kararli istemci!
    // IOS / ANDROID_VR yalnizca VISIONOS basarisiz olursa son yedek olarak denenir
    // ve g_lastGoodClientMode'u asla VISIONOS'un onune gecirmez.
    char visitor[256] = {0};
    BOOL hadCachedVisitor = FALSE;
    EnterCriticalSection(&g_visLock);
    hadCachedVisitor = (g_cachedVisitorId[0] != '\0');
    LeaveCriticalSection(&g_visLock);

    BOOL ok = FALSE;
    if (!pCancelFlag || *pCancelFlag == 0) {
        GetFastVisitorId(visitor, sizeof(visitor), pCancelFlag);
        ok = TryResolveWithClient(videoId, 0, visitor, outStream, pCancelFlag);
        if (!ok && hadCachedVisitor && (!pCancelFlag || *pCancelFlag == 0)) {
            EnterCriticalSection(&g_visLock);
            g_cachedVisitorId[0] = '\0';
            g_visitorTimestampMs = 0ULL;
            LeaveCriticalSection(&g_visLock);
            visitor[0] = '\0';
            GetFastVisitorId(visitor, sizeof(visitor), pCancelFlag);
            ok = TryResolveWithClient(videoId, 0, visitor, outStream, pCancelFlag);
        }
    }
    if (!ok && (!pCancelFlag || *pCancelFlag == 0)) {
        ok = TryResolveWithClient(videoId, 1, visitor, outStream, pCancelFlag);
    }
    if (!ok && (!pCancelFlag || *pCancelFlag == 0)) {
        ok = TryResolveWithClient(videoId, 2, visitor, outStream, pCancelFlag);
    }
    (void)g_lastGoodClientMode;

    if (ok && outStream->url[0]) {
        EnterCriticalSection(&g_visLock);
        int slot = -1;
        ULONGLONG putNow = GetTickCount64();
        for (int i = 0; i < INNERTUBE_STREAM_CACHE_CAP; i++) {
            if (wcscmp(g_streamCache[i].videoId, videoId) == 0) {
                slot = i;
                break;
            }
            if (slot < 0 && (!g_streamCache[i].videoId[0] || putNow >= g_streamCache[i].expiresAtMs)) {
                slot = i;
            }
        }
        if (slot < 0) {
            slot = g_streamCacheNext % INNERTUBE_STREAM_CACHE_CAP;
            g_streamCacheNext = (g_streamCacheNext + 1) % INNERTUBE_STREAM_CACHE_CAP;
        }
        wcsncpy(g_streamCache[slot].videoId, videoId, 11);
        g_streamCache[slot].videoId[11] = L'\0';
        g_streamCache[slot].expiresAtMs = putNow + INNERTUBE_STREAM_CACHE_TTL_MS;
        g_streamCache[slot].stream = *outStream;
        LeaveCriticalSection(&g_visLock);
    }
    return ok;
}

static DWORD WINAPI PrefetchThreadProc(LPVOID param) {
    wchar_t *vid = (wchar_t*)param;
    if (vid) {
        InnertubeStreamInfo *tmp = (InnertubeStreamInfo*)calloc(1, sizeof(InnertubeStreamInfo));
        if (tmp) {
            Innertube_ResolveAudioStream(vid, tmp, NULL);
            free(tmp);
        }
        free(vid);
    }
    return 0;
}

void Innertube_PrefetchAsync(const wchar_t *videoId) {
    if (!videoId || wcslen(videoId) != 11) return;
    wchar_t *copy = _wcsdup(videoId);
    if (!copy) return;
    HANDLE hT = CreateThread(NULL, 0, PrefetchThreadProc, copy, 0, NULL);
    if (hT) CloseHandle(hT);
    else free(copy);
}

static void BuildCleanSpotifyQueryW(const wchar_t *raw, wchar_t *outPrimary, int primaryCap, wchar_t *outSongOnly, int songCap) {
    if (outPrimary && primaryCap > 0) outPrimary[0] = L'\0';
    if (outSongOnly && songCap > 0) outSongOnly[0] = L'\0';
    if (!raw || !raw[0]) return;

    wchar_t artist[128] = {0}, song[256] = {0};
    const wchar_t *dash = wcsstr(raw, L" - ");
    if (dash) {
        int aLen = (int)(dash - raw);
        if (aLen > 127) aLen = 127;
        wcsncpy(artist, raw, (size_t)aLen);
        artist[aLen] = L'\0';
        wcsncpy(song, dash + 3, 255);
        song[255] = L'\0';
    } else {
        wcsncpy(song, raw, 255);
        song[255] = L'\0';
    }

    // Coklu Spotify sanatcilarinda ("Justice, Tame Impala, SZA...") yalnizca ilk ana sanatciyi tut
    wchar_t *comma = wcschr(artist, L',');
    if (comma) *comma = L'\0';

    // Parantez / koseli parantez icindeki uzun feat/soundtrack eklerini temizle
    wchar_t cleanSong[256] = {0};
    int w = 0, depthP = 0, depthB = 0;
    for (int i = 0; song[i] && w < 254; i++) {
        wchar_t c = song[i];
        if (c == L'(') { depthP++; continue; }
        if (c == L')') { if (depthP > 0) depthP--; continue; }
        if (c == L'[') { depthB++; continue; }
        if (c == L']') { if (depthB > 0) depthB--; continue; }
        if (depthP == 0 && depthB == 0) cleanSong[w++] = c;
    }
    cleanSong[w] = L'\0';
    if (!cleanSong[0]) wcsncpy(cleanSong, song, 255);

    if (outSongOnly && songCap > 1) {
        wcsncpy(outSongOnly, cleanSong, (size_t)(songCap - 1));
        outSongOnly[songCap - 1] = L'\0';
    }
    if (outPrimary && primaryCap > 1) {
        if (artist[0]) _snwprintf(outPrimary, primaryCap - 1, L"%ls %ls", artist, cleanSong);
        else _snwprintf(outPrimary, primaryCap - 1, L"%ls", cleanSong);
        outPrimary[primaryCap - 1] = L'\0';
    }
}


BOOL Innertube_ResolvePlayableStreamForQuery(const wchar_t *query, wchar_t *outVideoId, int idCap,
                                             InnertubeStreamInfo *outStream, volatile LONG *pCancelFlag) {
    if (!query || !query[0] || !outStream) return FALSE;
    if (outVideoId && idCap > 0) outVideoId[0] = L'\0';
    EnsureVisitorLockInit();

    // 1) Onbellekteki ID varsa dogrudan dene (0ms arama!)
    wchar_t cachedId[16] = {0};
    EnterCriticalSection(&g_visLock);
    for (int i = 0; i < INNERTUBE_SEARCH_ID_CACHE_CAP; i++) {
        if (g_searchIdCache[i].query[0] && _wcsicmp(g_searchIdCache[i].query, query) == 0 && g_searchIdCache[i].videoId[0]) {
            wcsncpy(cachedId, g_searchIdCache[i].videoId, 11);
            cachedId[11] = L'\0';
            break;
        }
    }
    LeaveCriticalSection(&g_visLock);

    if (cachedId[0] && Innertube_ResolveAudioStream(cachedId, outStream, pCancelFlag) && _wcsicmp(outStream->ext, L"m4a") == 0) {
        if (outVideoId && idCap >= 12) wcscpy(outVideoId, cachedId);
        return TRUE;
    }

    // 2) Temiz Spotify sorgusuyla ilk 5 YouTube adayindan Windows Media Foundation (M4A) uyumlu olani sec
    wchar_t qPrimary[300] = {0}, qSong[256] = {0};
    BuildCleanSpotifyQueryW(query, qPrimary, 300, qSong, 256);

    InnertubeSearchItem hits[5];
    memset(hits, 0, sizeof(hits));
    int n = Innertube_Search(qPrimary[0] ? qPrimary : query, hits, 5, pCancelFlag);
    if (n <= 0 && qSong[0] && _wcsicmp(qSong, qPrimary) != 0) {
        n = Innertube_Search(qSong, hits, 5, pCancelFlag);
    }
    if (n <= 0) return FALSE;

    // Once tam uzunluklu (45s..900s) parcalari, sonra digerlerini dene
    int order[5];
    int ordCnt = 0;
    for (int i = 0; i < n; i++) {
        if (wcslen(hits[i].id) == 11 && hits[i].duration >= 45 && hits[i].duration <= 900) order[ordCnt++] = i;
    }
    for (int i = 0; i < n; i++) {
        if (wcslen(hits[i].id) == 11 && (hits[i].duration < 45 || hits[i].duration > 900)) order[ordCnt++] = i;
    }

    for (int k = 0; k < ordCnt && k < 4; k++) {
        if (pCancelFlag && *pCancelFlag != 0) return FALSE;
        const wchar_t *candId = hits[order[k]].id;
        if (Innertube_ResolveAudioStream(candId, outStream, pCancelFlag) && outStream->url[0] &&
            _wcsicmp(outStream->ext, L"m4a") == 0) {
            if (outVideoId && idCap >= 12) wcscpy(outVideoId, candId);
            EnterCriticalSection(&g_visLock);
            int slot = g_searchIdCacheNext % INNERTUBE_SEARCH_ID_CACHE_CAP;
            g_searchIdCacheNext = (g_searchIdCacheNext + 1) % INNERTUBE_SEARCH_ID_CACHE_CAP;
            wcsncpy(g_searchIdCache[slot].query, query, 259);
            g_searchIdCache[slot].query[259] = L'\0';
            wcsncpy(g_searchIdCache[slot].videoId, candId, 11);
            g_searchIdCache[slot].videoId[11] = L'\0';
            LeaveCriticalSection(&g_visLock);
            return TRUE;
        }
    }
    return FALSE;
}

static DWORD WINAPI PrefetchSearchTitleThreadProc(LPVOID param) {
    wchar_t *q = (wchar_t*)param;
    if (q) {
        wchar_t ytId[16] = {0};
        InnertubeStreamInfo *tmp = (InnertubeStreamInfo*)calloc(1, sizeof(InnertubeStreamInfo));
        if (tmp) {
            Innertube_ResolvePlayableStreamForQuery(q, ytId, 16, tmp, NULL);
            free(tmp);
        }
        free(q);
    }
    return 0;
}

void Innertube_PrefetchSearchTitleAsync(const wchar_t *query) {
    if (!query || !query[0]) return;
    wchar_t *copy = _wcsdup(query);
    if (!copy) return;
    HANDLE hT = CreateThread(NULL, 0, PrefetchSearchTitleThreadProc, copy, 0, NULL);
    if (hT) CloseHandle(hT);
    else free(copy);
}

// =============================================================================
// SPOTIFY PUBLIC EMBED CALMA LISTESI ICE AKTARICI (API ANAHTARSIZ, SIFIR EK DLL)
// =============================================================================

static BOOL IsSpotifyIdCharW(wchar_t c) {
    return (c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z');
}

BOOL Innertube_ParseSpotifyUrl(const wchar_t *rawUrl, wchar_t *outType, int typeCap, wchar_t *outId, int idCap) {
    if (!rawUrl || !outType || typeCap < 10 || !outId || idCap < 24) return FALSE;
    outType[0] = L'\0';
    outId[0] = L'\0';

    const wchar_t *types[3] = { L"playlist", L"album", L"track" };
    for (int i = 0; i < 3; i++) {
        wchar_t uriPat[24], webPat[24];
        _snwprintf(uriPat, 23, L"spotify:%ls:", types[i]);
        _snwprintf(webPat, 23, L"/%ls/", types[i]);
        uriPat[23] = L'\0';
        webPat[23] = L'\0';

        const wchar_t *hit = wcsstr(rawUrl, uriPat);
        int patLen = (int)wcslen(uriPat);
        if (!hit) {
            hit = wcsstr(rawUrl, webPat);
            patLen = (int)wcslen(webPat);
        }
        if (hit) {
            const wchar_t *idP = hit + patLen;
            int n = 0;
            while (idP[n] && IsSpotifyIdCharW(idP[n]) && n < idCap - 1) {
                outId[n] = idP[n];
                n++;
            }
            outId[n] = L'\0';
            if (n >= 16) {
                wcsncpy(outType, types[i], (size_t)(typeCap - 1));
                outType[typeCap - 1] = L'\0';
                return TRUE;
            }
            outId[0] = L'\0';
        }
    }
    return FALSE;
}

static void NormalizeSpotifyUtf8Spaces(char *utf8) {
    if (!utf8) return;
    unsigned char *r = (unsigned char*)utf8;
    unsigned char *w = (unsigned char*)utf8;
    while (*r) {
        // UTF-8 NBSP (0xC2 0xA0) -> normal ASCII space
        if (r[0] == 0xC2 && r[1] == 0xA0) {
            *w++ = ' ';
            r += 2;
            continue;
        }
        *w++ = *r++;
    }
    *w = '\0';
}

int Innertube_ParseSpotifyEmbedHtml(const char *html, int htmlLen, wchar_t *outPlaylistName, int nameCap,
                                    SpotifyTrackItem *outTracks, int maxTracks) {
    if (outPlaylistName && nameCap > 0) outPlaylistName[0] = L'\0';
    if (!html || htmlLen <= 0 || !outTracks || maxTracks <= 0) return 0;

    const char *end = html + htmlLen;
    const char *tag = strstr(html, "__NEXT_DATA__");
    if (!tag || tag >= end) return 0;
    const char *gt = strchr(tag, '>');
    if (!gt || gt >= end) return 0;
    const char *jsonStart = SkipWs(gt + 1, end);
    const char *scriptEnd = strstr(jsonStart, "</script>");
    const char *jsonEnd = (scriptEnd && scriptEnd < end) ? scriptEnd : end;

    const char *propsS = NULL, *propsE = NULL;
    const char *pageS = NULL, *pageE = NULL;
    const char *stateS = NULL, *stateE = NULL;
    const char *dataS = NULL, *dataE = NULL;
    const char *entS = NULL, *entE = NULL;

    if (!FindJsonObjectKey(jsonStart, jsonEnd, "props", &propsS, &propsE)) return 0;
    if (!FindJsonObjectKey(propsS, propsE, "pageProps", &pageS, &pageE)) return 0;
    if (!FindJsonObjectKey(pageS, pageE, "state", &stateS, &stateE)) return 0;
    if (!FindJsonObjectKey(stateS, stateE, "data", &dataS, &dataE)) return 0;
    if (!FindJsonObjectKey(dataS, dataE, "entity", &entS, &entE)) return 0;

    const char *nameS = NULL, *nameE = NULL;
    if (outPlaylistName && nameCap > 1 && FindJsonObjectKey(entS, entE, "name", &nameS, &nameE)) {
        char nameUtf8[256] = {0};
        if (DecodeJsonStringVal(nameS, nameE, nameUtf8, sizeof(nameUtf8))) {
            NormalizeSpotifyUtf8Spaces(nameUtf8);
            MultiByteToWideChar(CP_UTF8, 0, nameUtf8, -1, outPlaylistName, nameCap - 1);
            outPlaylistName[nameCap - 1] = L'\0';
        }
    }

    int count = 0;
    const char *tlS = NULL, *tlE = NULL;
    if (FindJsonObjectKey(entS, entE, "trackList", &tlS, &tlE)) {
        const char *p = SkipWs(tlS, tlE);
        if (p < tlE && *p == '[') {
            p++;
            while (p < tlE && count < maxTracks) {
                p = SkipWs(p, tlE);
                if (p >= tlE || *p == ']') break;
                if (*p == ',') { p++; continue; }
                const char *objS = p;
                const char *objE = SkipJsonValue(objS, tlE);
                p = objE;
                if (*objS != '{') continue;

                char titleU8[512] = {0}, artistU8[256] = {0};
                const char *tS = NULL, *tE = NULL;
                if (!FindJsonObjectKey(objS, objE, "title", &tS, &tE)) continue;
                if (!DecodeJsonStringVal(tS, tE, titleU8, sizeof(titleU8)) || !titleU8[0]) continue;
                NormalizeSpotifyUtf8Spaces(titleU8);

                const char *aS = NULL, *aE = NULL;
                if (FindJsonObjectKey(objS, objE, "subtitle", &aS, &aE)) {
                    if (DecodeJsonStringVal(aS, aE, artistU8, sizeof(artistU8))) {
                        NormalizeSpotifyUtf8Spaces(artistU8);
                    }
                }

                LONGLONG durMs = 0;
                const char *dS = NULL, *dE = NULL;
                if (FindJsonObjectKey(objS, objE, "duration", &dS, &dE)) {
                    DecodeJsonInt64Val(dS, dE, &durMs);
                }

                memset(&outTracks[count], 0, sizeof(SpotifyTrackItem));
                MultiByteToWideChar(CP_UTF8, 0, titleU8, -1, outTracks[count].title, 255);
                MultiByteToWideChar(CP_UTF8, 0, artistU8, -1, outTracks[count].artist, 127);
                outTracks[count].durationSec = (durMs > 0) ? (int)(durMs / 1000LL) : 0;
                count++;
            }
        }
    }

    // Tekil /track/ embed durumunda trackList olmayabilir; entity.name + subtitle/artists kullan
    if (count == 0 && outPlaylistName && outPlaylistName[0]) {
        memset(&outTracks[0], 0, sizeof(SpotifyTrackItem));
        wcsncpy(outTracks[0].title, outPlaylistName, 255);
        const char *subS = NULL, *subE = NULL;
        if (FindJsonObjectKey(entS, entE, "subtitle", &subS, &subE)) {
            char subU8[256] = {0};
            if (DecodeJsonStringVal(subS, subE, subU8, sizeof(subU8))) {
                NormalizeSpotifyUtf8Spaces(subU8);
                MultiByteToWideChar(CP_UTF8, 0, subU8, -1, outTracks[0].artist, 127);
            }
        }
        count = 1;
    }

    return count;
}

static char* HttpGetSimpleUtf8(const wchar_t *host, const wchar_t *path, wchar_t *outFinalUrl, int finalUrlCap, int *outLen) {
    if (outLen) *outLen = 0;
    if (outFinalUrl && finalUrlCap > 0) outFinalUrl[0] = L'\0';
    HINTERNET hSess = WinHttpOpen(INNERTUBE_UA_DESKTOP, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSess) return NULL;
    WinHttpSetTimeouts(hSess, 5000, 5000, 8000, 12000);

    HINTERNET hConn = WinHttpConnect(hSess, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConn) { WinHttpCloseHandle(hSess); return NULL; }

    HINTERNET hReq = WinHttpOpenRequest(hConn, L"GET", path, NULL, WINHTTP_NO_REFERER,
                                        WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    char *buf = NULL;
    if (hReq) {
        if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
            WinHttpReceiveResponse(hReq, NULL)) {
            if (outFinalUrl && finalUrlCap > 1) {
                DWORD uLen = (DWORD)(finalUrlCap - 1) * sizeof(wchar_t);
                WinHttpQueryOption(hReq, WINHTTP_OPTION_URL, outFinalUrl, &uLen);
                outFinalUrl[finalUrlCap - 1] = L'\0';
            }
            int cap = 65536, total = 0;
            buf = (char*)malloc((size_t)cap + 1);
            char *chunk = (char*)malloc(16384);
            if (buf && chunk) {
                for (;;) {
                    DWORD avail = 0, got = 0;
                    if (!WinHttpQueryDataAvailable(hReq, &avail) || avail == 0) break;
                    DWORD toRead = avail > 16384 ? 16384 : avail;
                    if (!WinHttpReadData(hReq, chunk, toRead, &got) || got == 0) break;
                    if (total + (int)got > 2 * 1024 * 1024) break;
                    if (total + (int)got + 1 > cap) {
                        int nCap = cap * 2;
                        while (nCap < total + (int)got + 1) nCap *= 2;
                        char *nb = (char*)realloc(buf, (size_t)nCap + 1);
                        if (!nb) break;
                        buf = nb;
                        cap = nCap;
                    }
                    memcpy(buf + total, chunk, got);
                    total += (int)got;
                }
                buf[total] = '\0';
                if (outLen) *outLen = total;
            } else {
                free(buf);
                buf = NULL;
            }
            free(chunk);
        }
        WinHttpCloseHandle(hReq);
    }
    WinHttpCloseHandle(hConn);
    WinHttpCloseHandle(hSess);
    return buf;
}

int Innertube_FetchSpotifyPlaylist(const wchar_t *rawUrl, wchar_t *outPlaylistName, int nameCap,
                                   SpotifyTrackItem *outTracks, int maxTracks) {
    if (!rawUrl || !rawUrl[0] || !outTracks || maxTracks <= 0) return 0;

    wchar_t spType[16] = {0}, spId[64] = {0};
    if (!Innertube_ParseSpotifyUrl(rawUrl, spType, 16, spId, 64)) {
        // Kisa link (spotify.link / spoti.fi) ise yonlendirmeyi takip et
        if (wcsstr(rawUrl, L"spotify.link") || wcsstr(rawUrl, L"spoti.fi")) {
            URL_COMPONENTS uc;
            memset(&uc, 0, sizeof(uc));
            uc.dwStructSize = sizeof(uc);
            wchar_t host[128] = {0}, path[512] = {0};
            uc.lpszHostName = host; uc.dwHostNameLength = 128;
            uc.lpszUrlPath = path;  uc.dwUrlPathLength = 512;
            if (WinHttpCrackUrl(rawUrl, 0, 0, &uc) && host[0]) {
                wchar_t finalUrl[1024] = {0};
                int tmpLen = 0;
                char *tmp = HttpGetSimpleUtf8(host, path[0] ? path : L"/", finalUrl, 1024, &tmpLen);
                free(tmp);
                if (!finalUrl[0] || !Innertube_ParseSpotifyUrl(finalUrl, spType, 16, spId, 64)) {
                    return 0;
                }
            } else {
                return 0;
            }
        } else {
            return 0;
        }
    }

    wchar_t embedPath[128];
    _snwprintf(embedPath, 127, L"/embed/%ls/%ls", spType, spId);
    embedPath[127] = L'\0';

    int htmlLen = 0;
    char *html = HttpGetSimpleUtf8(L"open.spotify.com", embedPath, NULL, 0, &htmlLen);
    if (!html || htmlLen <= 0) {
        free(html);
        return 0;
    }
    int count = Innertube_ParseSpotifyEmbedHtml(html, htmlLen, outPlaylistName, nameCap, outTracks, maxTracks);
    free(html);
    return count;
}
