#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include <time.h>
#include "device_sync.h"
#include "network.h"
#include "friends.h"

typedef struct {
    LONGLONG ts;
    wchar_t  ytId[16];
    wchar_t  title[96];
} SyncTrackEntry;

static wchar_t        g_syncCode[16] = {0};
static char           g_syncTopicSub[128] = {0};
static char           g_syncFullTopicSub[128] = {0};
static int            g_syncAutoDl = 1;
static int            g_syncInitialEnabled = 0;
static int            g_publishedFullChunks = 0;
static LONGLONG       g_syncPairedAt = 0;

static wchar_t        g_partnerLabel[96] = {0};
static SyncTrackEntry g_outLog[DEVICE_SYNC_MAX_OUT];
static int            g_outCount = 0;

static wchar_t        g_seenYtIds[DEVICE_SYNC_MAX_SEEN][16];
static int            g_seenCount = 0;

static char           g_lastPeerTopic[128] = {0};
static char           g_lastPeerPayload[1024] = {0};

LONGLONG DeviceSync_NowUnixSec(void) {
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER ui;
    ui.LowPart = ft.dwLowDateTime;
    ui.HighPart = ft.dwHighDateTime;
    if (ui.QuadPart < 116444736000000000ULL) return 0;
    return (LONGLONG)((ui.QuadPart - 116444736000000000ULL) / 10000000ULL);
}

static BOOL GetSyncStatePath(wchar_t *outPath, int maxLen) {
    if (!outPath || maxLen < MAX_PATH) return FALSE;
    wchar_t appData[MAX_PATH] = {0};
    if (!GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH - 1) || !appData[0]) {
        wcsncpy(outPath, L"device_sync.dat", maxLen - 1);
        outPath[maxLen - 1] = L'\0';
        return TRUE;
    }
    wchar_t dir[MAX_PATH];
    _snwprintf(dir, MAX_PATH - 1, L"%ls\\Aurns", appData);
    dir[MAX_PATH - 1] = L'\0';
    CreateDirectoryW(dir, NULL);
    _snwprintf(outPath, maxLen - 1, L"%ls\\Aurns\\device_sync.dat", appData);
    outPath[maxLen - 1] = L'\0';
    return TRUE;
}

static void SanitizeSyncFieldUtf8(const char *in, char *out, int outCap) {
    if (!out || outCap <= 0) return;
    out[0] = '\0';
    if (!in) return;
    int pos = 0;
    for (int i = 0; in[i] && pos < outCap - 1; i++) {
        unsigned char c = (unsigned char)in[i];
        if (c == '|' || c == '~' || c == ';' || c == '\r' || c == '\n' || c == '\t') {
            out[pos++] = ' ';
        } else {
            out[pos++] = (char)c;
        }
    }
    while (pos > 0 && out[pos - 1] == ' ') pos--;
    out[pos] = '\0';
}

static void SanitizeSyncFieldW(const wchar_t *in, wchar_t *out, int outCap) {
    if (!out || outCap <= 0) return;
    out[0] = L'\0';
    if (!in) return;
    int pos = 0;
    for (int i = 0; in[i] && pos < outCap - 1; i++) {
        wchar_t c = in[i];
        if (c == L'|' || c == L'~' || c == L';' || c == L'\r' || c == L'\n' || c == L'\t') {
            out[pos++] = L' ';
        } else {
            out[pos++] = c;
        }
    }
    while (pos > 0 && out[pos - 1] == L' ') pos--;
    out[pos] = L'\0';
}

static BOOL IsSeenYtId(const wchar_t *ytId) {
    if (!ytId || wcslen(ytId) != 11) return FALSE;
    for (int i = 0; i < g_seenCount; i++) {
        if (_wcsicmp(g_seenYtIds[i], ytId) == 0) return TRUE;
    }
    return FALSE;
}

static void MarkSeenYtId(const wchar_t *ytId) {
    if (!ytId || wcslen(ytId) != 11 || IsSeenYtId(ytId)) return;
    if (g_seenCount >= DEVICE_SYNC_MAX_SEEN) {
        memmove(&g_seenYtIds[0], &g_seenYtIds[1], (DEVICE_SYNC_MAX_SEEN - 1) * sizeof(g_seenYtIds[0]));
        g_seenCount = DEVICE_SYNC_MAX_SEEN - 1;
    }
    wcsncpy(g_seenYtIds[g_seenCount], ytId, 15);
    g_seenYtIds[g_seenCount][15] = L'\0';
    g_seenCount++;
}

static void SaveSyncStateDisk(void) {
    wchar_t path[MAX_PATH] = {0};
    if (!GetSyncStatePath(path, MAX_PATH)) return;
    FILE *f = _wfopen(path, L"wb");
    if (!f) return;

    char codeUtf8[32] = {0};
    WideCharToMultiByte(CP_UTF8, 0, g_syncCode, -1, codeUtf8, sizeof(codeUtf8) - 1, NULL, NULL);
    fprintf(f, "CODE|%s\n", codeUtf8);

    char pUtf8[192] = {0};
    WideCharToMultiByte(CP_UTF8, 0, g_partnerLabel, -1, pUtf8, sizeof(pUtf8) - 1, NULL, NULL);
    fprintf(f, "PEER|%s\n", pUtf8);
    fprintf(f, "INIT|%d\n", g_syncInitialEnabled ? 1 : 0);
    fprintf(f, "FULLCHUNKS|%d\n", g_publishedFullChunks);

    for (int i = 0; i < g_outCount; i++) {
        char idA[24] = {0}, tA[256] = {0};
        WideCharToMultiByte(CP_UTF8, 0, g_outLog[i].ytId, -1, idA, sizeof(idA) - 1, NULL, NULL);
        WideCharToMultiByte(CP_UTF8, 0, g_outLog[i].title, -1, tA, sizeof(tA) - 1, NULL, NULL);
        fprintf(f, "OUT|%lld|%s|%s\n", (long long)g_outLog[i].ts, idA, tA);
    }
    for (int i = 0; i < g_seenCount; i++) {
        char idA[24] = {0};
        WideCharToMultiByte(CP_UTF8, 0, g_seenYtIds[i], -1, idA, sizeof(idA) - 1, NULL, NULL);
        fprintf(f, "SEEN|%s\n", idA);
    }
    fclose(f);
}

static void LoadSyncStateDisk(const wchar_t *expectedCode) {
    g_outCount = 0;
    g_seenCount = 0;
    g_syncInitialEnabled = 0;
    g_publishedFullChunks = 0;
    g_partnerLabel[0] = L'\0';
    if (!expectedCode || !expectedCode[0]) return;

    wchar_t path[MAX_PATH] = {0};
    if (!GetSyncStatePath(path, MAX_PATH)) return;
    FILE *f = _wfopen(path, L"rb");
    if (!f) return;

    char expectedA[32] = {0};
    WideCharToMultiByte(CP_UTF8, 0, expectedCode, -1, expectedA, sizeof(expectedA) - 1, NULL, NULL);

    char line[512];
    BOOL codeMatches = FALSE;
    while (fgets(line, sizeof(line), f)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n')) line[--len] = '\0';
        if (strncmp(line, "CODE|", 5) == 0) {
            codeMatches = (_stricmp(line + 5, expectedA) == 0);
            if (!codeMatches) break;
        } else if (!codeMatches) {
            continue;
        } else if (strncmp(line, "PEER|", 5) == 0) {
            MultiByteToWideChar(CP_UTF8, 0, line + 5, -1, g_partnerLabel, 95);
            g_partnerLabel[95] = L'\0';
        } else if (strncmp(line, "INIT|", 5) == 0) {
            g_syncInitialEnabled = (atoi(line + 5) != 0) ? 1 : 0;
        } else if (strncmp(line, "FULLCHUNKS|", 11) == 0) {
            g_publishedFullChunks = atoi(line + 11);
            if (g_publishedFullChunks < 0) g_publishedFullChunks = 0;
            if (g_publishedFullChunks > 32) g_publishedFullChunks = 32;
        } else if (strncmp(line, "OUT|", 4) == 0 && g_outCount < DEVICE_SYNC_MAX_OUT) {
            char *p1 = strchr(line + 4, '|');
            if (!p1) continue;
            *p1 = '\0';
            char *p2 = strchr(p1 + 1, '|');
            if (!p2) continue;
            *p2 = '\0';
            LONGLONG ts = _atoi64(line + 4);
            if (strlen(p1 + 1) == 11) {
                g_outLog[g_outCount].ts = ts;
                MultiByteToWideChar(CP_UTF8, 0, p1 + 1, -1, g_outLog[g_outCount].ytId, 16);
                g_outLog[g_outCount].ytId[15] = L'\0';
                MultiByteToWideChar(CP_UTF8, 0, p2 + 1, -1, g_outLog[g_outCount].title, 95);
                g_outLog[g_outCount].title[95] = L'\0';
                g_outCount++;
            }
        } else if (strncmp(line, "SEEN|", 5) == 0) {
            wchar_t idW[16] = {0};
            MultiByteToWideChar(CP_UTF8, 0, line + 5, -1, idW, 15);
            MarkSeenYtId(idW);
        }
    }
    fclose(f);
}

BOOL DeviceSync_NormalizeCode(const wchar_t *rawInput, wchar_t *outCode, int outCap) {
    if (!outCode || outCap < 9) return FALSE;
    outCode[0] = L'\0';
    if (!rawInput) return FALSE;

    int pos = 0;
    for (const wchar_t *p = rawInput; *p && pos < 12 && pos < outCap - 1; p++) {
        wchar_t c = *p;
        if (c >= L'a' && c <= L'z') c = (wchar_t)(c - L'a' + L'A');
        if ((c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9')) {
            outCode[pos++] = c;
        }
    }
    outCode[pos] = L'\0';
    return (pos >= 6);
}

void DeviceSync_GenerateCode(wchar_t *outCode, int outCap) {
    if (!outCode || outCap < 9) return;
    static const wchar_t alphabet[] = L"ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    unsigned int seed = (unsigned int)(GetTickCount64() ^ GetCurrentProcessId() ^ (uintptr_t)outCode);
    for (int i = 0; i < 8; i++) {
        seed = seed * 1664525u + 1013904223u;
        outCode[i] = alphabet[(seed >> 16) % 32];
    }
    outCode[8] = L'\0';
}

static void GetMyDeviceIdA(char *outDevId, int outCap) {
    wchar_t myTag[32] = {0};
    Friends_GetMyTag(myTag, 32);
    char idPart[32] = {0};
    Network_ExtractTagIdW(myTag, idPart, sizeof(idPart));
    if (!idPart[0]) strcpy(idPart, "0001");
    _snprintf(outDevId, outCap - 1, "pc_%s", idPart);
    outDevId[outCap - 1] = '\0';
}

static void BuildCodeLowerA(char *outLower, int outCap) {
    int pos = 0;
    for (int i = 0; g_syncCode[i] && pos < outCap - 1; i++) {
        wchar_t c = g_syncCode[i];
        if (c >= L'A' && c <= L'Z') outLower[pos++] = (char)(c - L'A' + 'a');
        else if (c >= L'0' && c <= L'9') outLower[pos++] = (char)c;
    }
    outLower[pos] = '\0';
}

int DeviceSync_BuildPayloadForTest(
    const char *devId,
    const char *platform,
    const char *nameUtf8,
    const MissingPlaylistTrack *items,
    const LONGLONG *timestamps,
    int count,
    char *outPayload,
    int outCap
) {
    if (!outPayload || outCap < 64) return 0;
    char safeName[48] = {0};
    SanitizeSyncFieldUtf8(nameUtf8 ? nameUtf8 : "PC", safeName, sizeof(safeName));
    if (!safeName[0]) strcpy(safeName, "PC");

    // En güncel kayıtları sığdır (maks ~880 byte -> 1024 byte NetEvent.payload sınırında güvenli!)
    int startIdx = 0;
    if (count > DEVICE_SYNC_MAX_OUT) startIdx = count - DEVICE_SYNC_MAX_OUT;
    int usable = count - startIdx;
    if (usable < 0) usable = 0;

    char entries[820];
    entries[0] = '\0';
    int actualCount = 0;
    int ePos = 0;

    for (int i = startIdx; i < count; i++) {
        if (!items || wcslen(items[i].ytId) != 11) continue;
        char idA[16] = {0};
        WideCharToMultiByte(CP_UTF8, 0, items[i].ytId, -1, idA, sizeof(idA) - 1, NULL, NULL);

        wchar_t shortW[40] = {0};
        wcsncpy(shortW, items[i].title, 36);
        shortW[36] = L'\0';
        char rawTitle[120] = {0}, safeTitle[48] = {0};
        WideCharToMultiByte(CP_UTF8, 0, shortW, -1, rawTitle, sizeof(rawTitle) - 1, NULL, NULL);
        SanitizeSyncFieldUtf8(rawTitle, safeTitle, sizeof(safeTitle));
        // UTF-8 çok baytlı kesilme koruması: en fazla 42 byte
        int sLen = (int)strlen(safeTitle);
        while (sLen > 40 && ((unsigned char)safeTitle[sLen - 1] & 0xC0) == 0x80) sLen--;
        if (sLen > 40) sLen = 40;
        while (sLen > 0 && ((unsigned char)safeTitle[sLen - 1] & 0xC0) == 0xC0) sLen--;
        safeTitle[sLen] = '\0';

        char one[96];
        LONGLONG ts = timestamps ? timestamps[i] : 0;
        int n = _snprintf(one, sizeof(one) - 1, "%s%lld~%s~%s",
                          (actualCount > 0) ? ";" : "", (long long)ts, idA, safeTitle);
        if (n <= 0 || ePos + n >= (int)sizeof(entries) - 1) break;
        memcpy(entries + ePos, one, (size_t)n);
        ePos += n;
        entries[ePos] = '\0';
        actualCount++;
    }

    int written = _snprintf(outPayload, outCap - 1, "DSYNC1|%s|%s|%s|%d|%s",
                            devId ? devId : "pc_0",
                            platform ? platform : "PC",
                            safeName,
                            actualCount,
                            entries);
    if (written < 0) written = 0;
    if (written >= outCap) written = outCap - 1;
    outPayload[written] = '\0';
    return written;
}

static void PublishMyRetainedFeed(void) {
    if (!g_syncCode[0]) return;
    char codeLower[16] = {0};
    BuildCodeLowerA(codeLower, sizeof(codeLower));
    if (!codeLower[0]) return;

    char devId[32] = {0};
    GetMyDeviceIdA(devId, sizeof(devId));

    wchar_t myNameW[64] = {0};
    Friends_GetMyName(myNameW, 64);
    char myNameA[96] = {0};
    WideCharToMultiByte(CP_UTF8, 0, myNameW[0] ? myNameW : L"PC", -1, myNameA, sizeof(myNameA) - 1, NULL, NULL);

    MissingPlaylistTrack items[DEVICE_SYNC_MAX_OUT];
    LONGLONG tsList[DEVICE_SYNC_MAX_OUT];
    for (int i = 0; i < g_outCount; i++) {
        memset(&items[i], 0, sizeof(items[i]));
        wcsncpy(items[i].ytId, g_outLog[i].ytId, 15);
        wcsncpy(items[i].title, g_outLog[i].title, 255);
        tsList[i] = g_outLog[i].ts;
    }

    char payload[960];
    DeviceSync_BuildPayloadForTest(devId, "PC", myNameA, items, tsList, g_outCount, payload, sizeof(payload));

    char pubTopic[128];
    _snprintf(pubTopic, sizeof(pubTopic) - 1, "aurns/sync/%s/dev/%s", codeLower, devId);
    pubTopic[sizeof(pubTopic) - 1] = '\0';
    Network_PublishEx(pubTopic, payload, TRUE);
}

static void SubscribeCurrentSyncTopic(void) {
    if (!g_syncCode[0]) return;
    char codeLower[16] = {0};
    BuildCodeLowerA(codeLower, sizeof(codeLower));
    if (!codeLower[0]) return;
    _snprintf(g_syncTopicSub, sizeof(g_syncTopicSub) - 1, "aurns/sync/%s/dev/+", codeLower);
    g_syncTopicSub[sizeof(g_syncTopicSub) - 1] = '\0';
    Network_Subscribe(g_syncTopicSub);

    if (g_syncInitialEnabled) {
        _snprintf(g_syncFullTopicSub, sizeof(g_syncFullTopicSub) - 1, "aurns/sync/%s/full/+/+", codeLower);
        g_syncFullTopicSub[sizeof(g_syncFullTopicSub) - 1] = '\0';
        Network_Subscribe(g_syncFullTopicSub);
    }
}

static void ClearPublishedFullChunks(void) {
    if (!g_syncCode[0] || g_publishedFullChunks <= 0) {
        g_publishedFullChunks = 0;
        return;
    }
    char codeLower[16] = {0};
    BuildCodeLowerA(codeLower, sizeof(codeLower));
    char devId[32] = {0};
    GetMyDeviceIdA(devId, sizeof(devId));
    if (codeLower[0] && devId[0]) {
        for (int c = 0; c < g_publishedFullChunks && c < 32; c++) {
            char t[128];
            _snprintf(t, sizeof(t) - 1, "aurns/sync/%s/full/%s/%d", codeLower, devId, c);
            t[sizeof(t) - 1] = '\0';
            Network_PublishEx(t, "", TRUE);
        }
    }
    g_publishedFullChunks = 0;
}

static int PublishMyFullLibraryChunks(void) {
    if (!g_syncCode[0] || !g_syncInitialEnabled) return 0;
    char codeLower[16] = {0};
    BuildCodeLowerA(codeLower, sizeof(codeLower));
    if (!codeLower[0]) return 0;

    char devId[32] = {0};
    GetMyDeviceIdA(devId, sizeof(devId));

    wchar_t myNameW[64] = {0};
    Friends_GetMyName(myNameW, 64);
    char myNameRaw[96] = {0}, safeName[48] = {0};
    WideCharToMultiByte(CP_UTF8, 0, myNameW[0] ? myNameW : L"PC", -1, myNameRaw, sizeof(myNameRaw) - 1, NULL, NULL);
    SanitizeSyncFieldUtf8(myNameRaw, safeName, sizeof(safeName));
    if (!safeName[0]) strcpy(safeName, "PC");

    int totalTracks = Playlist_Count();
    if (totalTracks <= 0) return 0;

    // 1. Parça listesini <= 740 byte dilimlere paketle (maks 32 dilim -> ~550 parça, 1024B NetEvent güvenli!)
    char chunks[32][780];
    int chunkCount = 0;
    int publishedTracks = 0;
    int curPos = 0;
    chunks[0][0] = '\0';

    for (int i = 0; i < totalTracks && chunkCount < 32; i++) {
        const PlaylistItem *it = Playlist_Get(i);
        if (!it || !it->title[0]) continue;

        wchar_t ytW[16] = {0};
        Playlist_ExtractYouTubeId(it->filePath, ytW, 16);
        char idA[16] = "-";
        if (wcslen(ytW) == 11) {
            WideCharToMultiByte(CP_UTF8, 0, ytW, -1, idA, sizeof(idA) - 1, NULL, NULL);
        }

        wchar_t shortW[40] = {0};
        wcsncpy(shortW, it->title, 34);
        shortW[34] = L'\0';
        char rawTitle[120] = {0}, safeTitle[48] = {0};
        WideCharToMultiByte(CP_UTF8, 0, shortW, -1, rawTitle, sizeof(rawTitle) - 1, NULL, NULL);
        SanitizeSyncFieldUtf8(rawTitle, safeTitle, sizeof(safeTitle));
        int sLen = (int)strlen(safeTitle);
        while (sLen > 38 && ((unsigned char)safeTitle[sLen - 1] & 0xC0) == 0x80) sLen--;
        if (sLen > 38) sLen = 38;
        while (sLen > 0 && ((unsigned char)safeTitle[sLen - 1] & 0xC0) == 0xC0) sLen--;
        safeTitle[sLen] = '\0';
        if (!safeTitle[0]) continue;

        char one[72];
        int n = _snprintf(one, sizeof(one) - 1, "%s%s~%s", (curPos > 0) ? ";" : "", idA, safeTitle);
        if (n <= 0) continue;

        if (curPos > 0 && curPos + n >= 740) {
            chunkCount++;
            if (chunkCount >= 32) break;
            curPos = 0;
            chunks[chunkCount][0] = '\0';
            n = _snprintf(one, sizeof(one) - 1, "%s~%s", idA, safeTitle);
            if (n <= 0 || n >= 740) continue;
        }
        memcpy(chunks[chunkCount] + curPos, one, (size_t)n);
        curPos += n;
        chunks[chunkCount][curPos] = '\0';
        publishedTracks++;
    }
    if (curPos > 0 && chunkCount < 32) chunkCount++;

    int prevChunks = g_publishedFullChunks;
    for (int c = 0; c < chunkCount; c++) {
        char payload[960];
        _snprintf(payload, sizeof(payload) - 1, "DFULL1|%s|PC|%s|%d|%d|%s",
                  devId, safeName, c, chunkCount, chunks[c]);
        payload[sizeof(payload) - 1] = '\0';
        char pubTopic[128];
        _snprintf(pubTopic, sizeof(pubTopic) - 1, "aurns/sync/%s/full/%s/%d", codeLower, devId, c);
        pubTopic[sizeof(pubTopic) - 1] = '\0';
        Network_PublishEx(pubTopic, payload, TRUE);
    }
    for (int c = chunkCount; c < prevChunks && c < 32; c++) {
        char pubTopic[128];
        _snprintf(pubTopic, sizeof(pubTopic) - 1, "aurns/sync/%s/full/%s/%d", codeLower, devId, c);
        pubTopic[sizeof(pubTopic) - 1] = '\0';
        Network_PublishEx(pubTopic, "", TRUE);
    }
    g_publishedFullChunks = chunkCount;
    SaveSyncStateDisk();
    return publishedTracks;
}

void DeviceSync_Init(const wchar_t *syncCode, int autoDownload, LONGLONG pairedAtSec) {
    g_syncCode[0] = L'\0';
    g_syncTopicSub[0] = '\0';
    g_syncFullTopicSub[0] = '\0';
    g_syncAutoDl = autoDownload ? 1 : 0;
    g_syncInitialEnabled = 0;
    g_publishedFullChunks = 0;
    g_syncPairedAt = pairedAtSec;
    g_lastPeerTopic[0] = '\0';
    g_lastPeerPayload[0] = '\0';

    wchar_t norm[16] = {0};
    if (syncCode && DeviceSync_NormalizeCode(syncCode, norm, 16)) {
        wcscpy(g_syncCode, norm);
        LoadSyncStateDisk(g_syncCode);
    } else {
        g_outCount = 0;
        g_seenCount = 0;
        g_partnerLabel[0] = L'\0';
    }
}

BOOL DeviceSync_Pair(const wchar_t *code, int autoDownload, LONGLONG pairedAtSec) {
    wchar_t norm[16] = {0};
    if (!DeviceSync_NormalizeCode(code, norm, 16)) return FALSE;

    BOOL sameCode = (g_syncCode[0] && _wcsicmp(g_syncCode, norm) == 0);
    if (!sameCode) {
        ClearPublishedFullChunks();
    }
    if (g_syncTopicSub[0]) {
        Network_Unsubscribe(g_syncTopicSub);
        g_syncTopicSub[0] = '\0';
    }
    if (g_syncFullTopicSub[0]) {
        Network_Unsubscribe(g_syncFullTopicSub);
        g_syncFullTopicSub[0] = '\0';
    }
    wcscpy(g_syncCode, norm);
    g_syncAutoDl = autoDownload ? 1 : 0;
    g_syncPairedAt = (pairedAtSec > 0) ? pairedAtSec : DeviceSync_NowUnixSec();

    if (!sameCode) {
        g_outCount = 0;
        g_seenCount = 0;
        g_syncInitialEnabled = 0;
        g_publishedFullChunks = 0;
        g_partnerLabel[0] = L'\0';
        g_lastPeerTopic[0] = '\0';
        g_lastPeerPayload[0] = '\0';
        SaveSyncStateDisk();
    }

    SubscribeCurrentSyncTopic();
    PublishMyRetainedFeed();
    return TRUE;
}

int DeviceSync_EnableInitialLibrarySync(void) {
    if (!g_syncCode[0]) return 0;
    g_syncInitialEnabled = 1;
    SaveSyncStateDisk();
    SubscribeCurrentSyncTopic();
    return PublishMyFullLibraryChunks();
}

void DeviceSync_Unpair(void) {
    ClearPublishedFullChunks();
    if (g_syncTopicSub[0]) {
        Network_Unsubscribe(g_syncTopicSub);
        g_syncTopicSub[0] = '\0';
    }
    if (g_syncFullTopicSub[0]) {
        Network_Unsubscribe(g_syncFullTopicSub);
        g_syncFullTopicSub[0] = '\0';
    }
    g_syncCode[0] = L'\0';
    g_syncPairedAt = 0;
    g_syncInitialEnabled = 0;
    g_publishedFullChunks = 0;
    g_partnerLabel[0] = L'\0';
    g_outCount = 0;
    g_seenCount = 0;
    g_lastPeerTopic[0] = '\0';
    g_lastPeerPayload[0] = '\0';
    SaveSyncStateDisk();
}

void DeviceSync_SetAutoDownload(int enabled) {
    g_syncAutoDl = enabled ? 1 : 0;
}

BOOL DeviceSync_IsPaired(void) { return g_syncCode[0] != L'\0'; }
BOOL DeviceSync_IsAutoDownloadEnabled(void) { return g_syncAutoDl != 0; }
BOOL DeviceSync_IsInitialSyncEnabled(void) { return g_syncInitialEnabled != 0; }

void DeviceSync_GetCode(wchar_t *outCode, int outCap) {
    if (!outCode || outCap <= 0) return;
    wcsncpy(outCode, g_syncCode, outCap - 1);
    outCode[outCap - 1] = L'\0';
}

void DeviceSync_GetPartnerLabel(wchar_t *outLabel, int outCap) {
    if (!outLabel || outCap <= 0) return;
    wcsncpy(outLabel, g_partnerLabel, outCap - 1);
    outLabel[outCap - 1] = L'\0';
}

void DeviceSync_OnNetworkConnected(void) {
    if (!g_syncCode[0]) return;
    SubscribeCurrentSyncTopic();
    PublishMyRetainedFeed();
    if (g_syncInitialEnabled) {
        PublishMyFullLibraryChunks();
    }
}

void DeviceSync_NotifyLocalDownload(const wchar_t *ytId, const wchar_t *title) {
    if (!g_syncCode[0] || !ytId || wcslen(ytId) != 11) return;

    // Eşli cihazdan zaten gelmiş bir şarkıyı geri yansıtma (ping-pong koruması)
    if (IsSeenYtId(ytId)) return;

    // Aynı ytId zaten OUT günlüğündeyse en sona (en güncel) taşı
    for (int i = 0; i < g_outCount; i++) {
        if (_wcsicmp(g_outLog[i].ytId, ytId) == 0) {
            for (int j = i; j < g_outCount - 1; j++) g_outLog[j] = g_outLog[j + 1];
            g_outCount--;
            break;
        }
    }
    if (g_outCount >= DEVICE_SYNC_MAX_OUT) {
        memmove(&g_outLog[0], &g_outLog[1], (DEVICE_SYNC_MAX_OUT - 1) * sizeof(g_outLog[0]));
        g_outCount = DEVICE_SYNC_MAX_OUT - 1;
    }

    g_outLog[g_outCount].ts = DeviceSync_NowUnixSec();
    wcsncpy(g_outLog[g_outCount].ytId, ytId, 15);
    g_outLog[g_outCount].ytId[15] = L'\0';
    SanitizeSyncFieldW(title && title[0] ? title : ytId, g_outLog[g_outCount].title, 95);
    g_outCount++;

    SaveSyncStateDisk();
    PublishMyRetainedFeed();
}

int DeviceSync_HandleNetworkMessage(
    const char *topic,
    const char *payload,
    MissingPlaylistTrack *outMissing,
    int maxMissing,
    BOOL *outStateChanged
) {
    if (outStateChanged) *outStateChanged = FALSE;
    if (!g_syncCode[0] || !topic || !payload) return 0;

    char devPrefix[48], fullPrefix[48];
    char codeLower[16] = {0};
    BuildCodeLowerA(codeLower, sizeof(codeLower));
    _snprintf(devPrefix, sizeof(devPrefix) - 1, "aurns/sync/%s/dev/", codeLower);
    devPrefix[sizeof(devPrefix) - 1] = '\0';
    _snprintf(fullPrefix, sizeof(fullPrefix) - 1, "aurns/sync/%s/full/", codeLower);
    fullPrefix[sizeof(fullPrefix) - 1] = '\0';

    BOOL isDev  = (strncmp(topic, devPrefix, strlen(devPrefix)) == 0 && strncmp(payload, "DSYNC1|", 7) == 0);
    BOOL isFull = (strncmp(topic, fullPrefix, strlen(fullPrefix)) == 0 && strncmp(payload, "DFULL1|", 7) == 0);
    if (!isDev && !isFull) return 0;
    if (isFull && !g_syncInitialEnabled) return 0;

    char copy[1024];
    strncpy(copy, payload, sizeof(copy) - 1);
    copy[sizeof(copy) - 1] = '\0';

    char *pDev = copy + 7;
    char *pPlat = strchr(pDev, '|'); if (!pPlat) return 0; *pPlat++ = '\0';
    char *pName = strchr(pPlat, '|'); if (!pName) return 0; *pName++ = '\0';
    char *pList = NULL;
    if (isDev) {
        char *pCnt = strchr(pName, '|'); if (!pCnt) return 0; *pCnt++ = '\0';
        pList = strchr(pCnt, '|');       if (!pList) return 0; *pList++ = '\0';
    } else {
        char *pChunk = strchr(pName, '|'); if (!pChunk) return 0; *pChunk++ = '\0';
        char *pTotal = strchr(pChunk, '|'); if (!pTotal) return 0; *pTotal++ = '\0';
        pList = strchr(pTotal, '|');       if (!pList) return 0; *pList++ = '\0';
    }

    char myDevId[32] = {0};
    GetMyDeviceIdA(myDevId, sizeof(myDevId));
    if (strcmp(pDev, myDevId) == 0) return 0; // Kendi retained yayınımız -> yoksay

    if (isDev) {
        // Eşli cihazın son paketini önbellekle (otomatik indirme sonradan açılırsa kullanılabilsin)
        strncpy(g_lastPeerTopic, topic, sizeof(g_lastPeerTopic) - 1);
        g_lastPeerTopic[sizeof(g_lastPeerTopic) - 1] = '\0';
        strncpy(g_lastPeerPayload, payload, sizeof(g_lastPeerPayload) - 1);
        g_lastPeerPayload[sizeof(g_lastPeerPayload) - 1] = '\0';
    }

    // Partner etiketini güncelle ("Telefon (İsim)" veya "PC (İsim)")
    wchar_t nameW[64] = {0};
    MultiByteToWideChar(CP_UTF8, 0, pName, -1, nameW, 63);
    const wchar_t *platLabel = (_stricmp(pPlat, "MOB") == 0) ? L"Telefon" : L"PC";
    wchar_t newLbl[96];
    if (nameW[0]) _snwprintf(newLbl, 95, L"%ls (%ls)", platLabel, nameW);
    else _snwprintf(newLbl, 95, L"%ls", platLabel);
    newLbl[95] = L'\0';
    if (wcscmp(g_partnerLabel, newLbl) != 0) {
        wcscpy(g_partnerLabel, newLbl);
        SaveSyncStateDisk();
        if (outStateChanged) *outStateChanged = TRUE;
    }

    if (!g_syncAutoDl || !outMissing || maxMissing <= 0) return 0;

    int added = 0;
    BOOL seenDirty = FALSE;
    char *cur = pList;
    while (cur && *cur && added < maxMissing) {
        char *semi = strchr(cur, ';');
        if (semi) *semi = '\0';

        if (isDev) {
            char *t1 = strchr(cur, '~');
            if (t1) {
                *t1 = '\0';
                char *t2 = strchr(t1 + 1, '~');
                if (t2) {
                    *t2 = '\0';
                    LONGLONG entryTs = _atoi64(cur);
                    const char *ytA = t1 + 1;
                    const char *titleA = t2 + 1;

                    if (strlen(ytA) == 11 && (g_syncPairedAt <= 0 || entryTs >= g_syncPairedAt - 120)) {
                        wchar_t ytW[16] = {0}, titleW[256] = {0};
                        MultiByteToWideChar(CP_UTF8, 0, ytA, -1, ytW, 15);
                        MultiByteToWideChar(CP_UTF8, 0, titleA, -1, titleW, 255);

                        if (!IsSeenYtId(ytW)) {
                            MarkSeenYtId(ytW);
                            seenDirty = TRUE;
                            if (Playlist_FindExactForYoutube(titleW, ytW) < 0) {
                                memset(&outMissing[added], 0, sizeof(outMissing[added]));
                                wcsncpy(outMissing[added].ytId, ytW, 15);
                                wcsncpy(outMissing[added].title, titleW[0] ? titleW : ytW, 255);
                                added++;
                            }
                        }
                    }
                }
            }
        } else {
            // DFULL1: <ytIdOrDash>~<title>
            char *t1 = strchr(cur, '~');
            if (t1) {
                *t1 = '\0';
                const char *ytA = cur;
                const char *titleA = t1 + 1;
                BOOL hasYtId = (strlen(ytA) == 11);
                wchar_t ytW[16] = {0}, titleW[256] = {0};
                if (hasYtId) MultiByteToWideChar(CP_UTF8, 0, ytA, -1, ytW, 15);
                MultiByteToWideChar(CP_UTF8, 0, titleA, -1, titleW, 255);

                if (hasYtId) {
                    if (!IsSeenYtId(ytW)) {
                        MarkSeenYtId(ytW);
                        seenDirty = TRUE;
                        if (Playlist_FindExactForYoutube(titleW, ytW) < 0) {
                            memset(&outMissing[added], 0, sizeof(outMissing[added]));
                            wcsncpy(outMissing[added].ytId, ytW, 15);
                            wcsncpy(outMissing[added].title, titleW[0] ? titleW : ytW, 255);
                            added++;
                        }
                    }
                } else if (titleW[0]) {
                    if (Playlist_FindExactForYoutube(titleW, NULL) < 0) {
                        memset(&outMissing[added], 0, sizeof(outMissing[added]));
                        wcsncpy(outMissing[added].title, titleW, 255);
                        added++;
                    }
                }
            }
        }
        cur = semi ? (semi + 1) : NULL;
    }

    if (seenDirty) SaveSyncStateDisk();
    return added;
}

int DeviceSync_CollectPendingFromLastPeer(MissingPlaylistTrack *outMissing, int maxMissing) {
    if (!g_lastPeerTopic[0] || !g_lastPeerPayload[0]) return 0;
    return DeviceSync_HandleNetworkMessage(g_lastPeerTopic, g_lastPeerPayload, outMissing, maxMissing, NULL);
}
