#include "user_playlists.h"
#include "playlist.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static UserPlaylist *g_lists = NULL;
static int g_listCount = 0;
static int g_listCap = 0;
static unsigned int g_idSeq = 1;

static BOOL GetAppDataPlaylistsPath(wchar_t *outPath, int maxLen) {
    if (!outPath || maxLen < MAX_PATH) return FALSE;
    wchar_t appData[MAX_PATH] = {0};
    if (!GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH - 1) || !appData[0]) {
        return FALSE;
    }
    wchar_t dirPath[MAX_PATH];
    _snwprintf(dirPath, MAX_PATH - 1, L"%ls\\Aurns", appData);
    dirPath[MAX_PATH - 1] = L'\0';
    CreateDirectoryW(dirPath, NULL);
    _snwprintf(outPath, maxLen - 1, L"%ls\\Aurns\\user_playlists.json", appData);
    outPath[maxLen - 1] = L'\0';
    return TRUE;
}

static void TrimWhitespaceW(wchar_t *s) {
    if (!s) return;
    int len = (int)wcslen(s);
    int start = 0;
    while (start < len && (s[start] == L' ' || s[start] == L'\t' || s[start] == L'\r' || s[start] == L'\n')) start++;
    if (start > 0) {
        memmove(s, s + start, (size_t)(len - start + 1) * sizeof(wchar_t));
        len -= start;
    }
    while (len > 0 && (s[len - 1] == L' ' || s[len - 1] == L'\t' || s[len - 1] == L'\r' || s[len - 1] == L'\n')) {
        s[--len] = L'\0';
    }
}

static const wchar_t* FindFileNameAnySlashW(const wchar_t *path) {
    if (!path) return L"";
    const wchar_t *p1 = wcsrchr(path, L'\\');
    const wchar_t *p2 = wcsrchr(path, L'/');
    const wchar_t *slash = (p1 && p2) ? ((p1 > p2) ? p1 : p2) : (p1 ? p1 : p2);
    return slash ? (slash + 1) : path;
}

static void DerivePlaylistNameFromPathW(const wchar_t *filePath, wchar_t *outName, int maxLen) {
    if (!outName || maxLen <= 0) return;
    outName[0] = L'\0';
    if (!filePath || !filePath[0]) return;
    const wchar_t *fn = FindFileNameAnySlashW(filePath);
    if (!fn || !fn[0]) return;
    wcsncpy(outName, fn, (size_t)(maxLen - 1));
    outName[maxLen - 1] = L'\0';
    wchar_t *dot = wcsrchr(outName, L'.');
    if (dot && dot > outName) *dot = L'\0';
    TrimWhitespaceW(outName);
}

static BOOL EnsureListCapacity(int needed) {
    if (needed <= g_listCap) return TRUE;
    int newCap = (g_listCap > 0) ? g_listCap * 2 : 8;
    while (newCap < needed) newCap *= 2;
    UserPlaylist *grown = (UserPlaylist*)realloc(g_lists, (size_t)newCap * sizeof(UserPlaylist));
    if (!grown) return FALSE;
    g_lists = grown;
    g_listCap = newCap;
    return TRUE;
}

static BOOL EnsureTrackCapacity(UserPlaylist *pl, int needed) {
    if (!pl) return FALSE;
    if (needed <= pl->trackCap) return TRUE;
    int newCap = (pl->trackCap > 0) ? pl->trackCap * 2 : 16;
    while (newCap < needed) newCap *= 2;
    UserPlaylistTrack *grown = (UserPlaylistTrack*)realloc(pl->tracks, (size_t)newCap * sizeof(UserPlaylistTrack));
    if (!grown) return FALSE;
    pl->tracks = grown;
    pl->trackCap = newCap;
    return TRUE;
}

static BOOL AddTrackToStruct(UserPlaylist *pl, const wchar_t *trackPath) {
    if (!pl || !trackPath || !trackPath[0]) return FALSE;
    for (int i = 0; i < pl->trackCount; i++) {
        if (_wcsicmp(pl->tracks[i].path, trackPath) == 0) return FALSE;
    }
    if (!EnsureTrackCapacity(pl, pl->trackCount + 1)) return FALSE;
    wcsncpy(pl->tracks[pl->trackCount].path, trackPath, MAX_PATH - 1);
    pl->tracks[pl->trackCount].path[MAX_PATH - 1] = L'\0';
    pl->trackCount++;
    return TRUE;
}

void UserPlaylists_Init(void) {
    UserPlaylists_Free();
    g_idSeq = 1;
}

void UserPlaylists_Free(void) {
    if (g_lists) {
        for (int i = 0; i < g_listCount; i++) {
            if (g_lists[i].tracks) free(g_lists[i].tracks);
        }
        free(g_lists);
        g_lists = NULL;
    }
    g_listCount = 0;
    g_listCap = 0;
}

void UserPlaylists_FreeParsedArray(UserPlaylist *lists, int count) {
    if (!lists || count <= 0) return;
    for (int i = 0; i < count; i++) {
        if (lists[i].tracks) {
            free(lists[i].tracks);
            lists[i].tracks = NULL;
        }
        lists[i].trackCount = 0;
        lists[i].trackCap = 0;
    }
}

int UserPlaylists_Count(void) {
    return g_listCount;
}

const UserPlaylist* UserPlaylists_Get(int listIndex) {
    if (listIndex >= 0 && listIndex < g_listCount) {
        return &g_lists[listIndex];
    }
    return NULL;
}

int UserPlaylists_FindById(const wchar_t *id) {
    if (!id || !id[0]) return -1;
    for (int i = 0; i < g_listCount; i++) {
        if (wcscmp(g_lists[i].id, id) == 0) return i;
    }
    return -1;
}

static int InsertPlaylistInternal(const wchar_t *explicitId, const wchar_t *rawName, wchar_t *outId, int outIdMax) {
    wchar_t cleanName[96] = {0};
    if (rawName) {
        wcsncpy(cleanName, rawName, 95);
        cleanName[95] = L'\0';
        TrimWhitespaceW(cleanName);
    }
    if (!cleanName[0]) return -1;
    if (!EnsureListCapacity(g_listCount + 1)) return -1;

    UserPlaylist *pl = &g_lists[g_listCount];
    memset(pl, 0, sizeof(*pl));

    BOOL useExplicit = FALSE;
    if (explicitId && explicitId[0]) {
        wchar_t trimmedId[48] = {0};
        wcsncpy(trimmedId, explicitId, 47);
        trimmedId[47] = L'\0';
        if (UserPlaylists_FindById(trimmedId) < 0) {
            wcscpy(pl->id, trimmedId);
            useExplicit = TRUE;
        }
    }
    if (!useExplicit) {
        for (;;) {
            wchar_t cand[48];
            _snwprintf(cand, 47, L"pl_%u_%u", (unsigned int)GetTickCount(), g_idSeq++);
            cand[47] = L'\0';
            if (UserPlaylists_FindById(cand) < 0) {
                wcscpy(pl->id, cand);
                break;
            }
        }
    }
    wcsncpy(pl->name, cleanName, 95);
    pl->name[95] = L'\0';

    if (outId && outIdMax > 0) {
        wcsncpy(outId, pl->id, outIdMax - 1);
        outId[outIdMax - 1] = L'\0';
    }
    int idx = g_listCount;
    g_listCount++;
    return idx;
}

int UserPlaylists_Create(const wchar_t *name, wchar_t *outId, int outIdMax) {
    return InsertPlaylistInternal(NULL, name, outId, outIdMax);
}

BOOL UserPlaylists_Rename(int listIndex, const wchar_t *newName) {
    if (listIndex < 0 || listIndex >= g_listCount || !newName) return FALSE;
    wchar_t clean[96] = {0};
    wcsncpy(clean, newName, 95);
    clean[95] = L'\0';
    TrimWhitespaceW(clean);
    if (!clean[0]) return FALSE;
    wcscpy(g_lists[listIndex].name, clean);
    return TRUE;
}

BOOL UserPlaylists_Delete(int listIndex) {
    if (listIndex < 0 || listIndex >= g_listCount) return FALSE;
    if (g_lists[listIndex].tracks) {
        free(g_lists[listIndex].tracks);
    }
    if (listIndex + 1 < g_listCount) {
        memmove(&g_lists[listIndex], &g_lists[listIndex + 1],
                (size_t)(g_listCount - 1 - listIndex) * sizeof(UserPlaylist));
    }
    g_listCount--;
    return TRUE;
}

BOOL UserPlaylists_ContainsTrack(int listIndex, const wchar_t *trackPath) {
    if (listIndex < 0 || listIndex >= g_listCount || !trackPath || !trackPath[0]) return FALSE;
    const UserPlaylist *pl = &g_lists[listIndex];
    for (int i = 0; i < pl->trackCount; i++) {
        if (_wcsicmp(pl->tracks[i].path, trackPath) == 0) return TRUE;
    }
    return FALSE;
}

BOOL UserPlaylists_AddTrack(int listIndex, const wchar_t *trackPath) {
    if (listIndex < 0 || listIndex >= g_listCount || !trackPath || !trackPath[0]) return FALSE;
    if (UserPlaylists_ContainsTrack(listIndex, trackPath)) return FALSE;
    UserPlaylist *pl = &g_lists[listIndex];
    if (!EnsureTrackCapacity(pl, pl->trackCount + 1)) return FALSE;
    wcsncpy(pl->tracks[pl->trackCount].path, trackPath, MAX_PATH - 1);
    pl->tracks[pl->trackCount].path[MAX_PATH - 1] = L'\0';
    pl->trackCount++;
    return TRUE;
}

static BOOL UserPlaylists_RemoveTrackAt(int listIndex, int trackPos) {
    if (listIndex < 0 || listIndex >= g_listCount) return FALSE;
    UserPlaylist *pl = &g_lists[listIndex];
    if (trackPos < 0 || trackPos >= pl->trackCount) return FALSE;
    if (trackPos + 1 < pl->trackCount) {
        memmove(&pl->tracks[trackPos], &pl->tracks[trackPos + 1],
                (size_t)(pl->trackCount - 1 - trackPos) * sizeof(UserPlaylistTrack));
    }
    pl->trackCount--;
    return TRUE;
}

BOOL UserPlaylists_RemoveTrackByPath(int listIndex, const wchar_t *trackPath) {
    if (listIndex < 0 || listIndex >= g_listCount || !trackPath || !trackPath[0]) return FALSE;
    UserPlaylist *pl = &g_lists[listIndex];
    for (int i = 0; i < pl->trackCount; i++) {
        if (_wcsicmp(pl->tracks[i].path, trackPath) == 0) {
            return UserPlaylists_RemoveTrackAt(listIndex, i);
        }
    }
    return FALSE;
}

void UserPlaylists_MoveTrack(int listIndex, int fromPos, int toPos) {
    if (listIndex < 0 || listIndex >= g_listCount) return;
    UserPlaylist *pl = &g_lists[listIndex];
    if (fromPos < 0 || fromPos >= pl->trackCount || toPos < 0 || toPos >= pl->trackCount || fromPos == toPos) return;
    UserPlaylistTrack tmp = pl->tracks[fromPos];
    if (fromPos < toPos) {
        memmove(&pl->tracks[fromPos], &pl->tracks[fromPos + 1], (size_t)(toPos - fromPos) * sizeof(UserPlaylistTrack));
    } else {
        memmove(&pl->tracks[toPos + 1], &pl->tracks[toPos], (size_t)(fromPos - toPos) * sizeof(UserPlaylistTrack));
    }
    pl->tracks[toPos] = tmp;
}

void UserPlaylists_RemovePathEverywhere(const wchar_t *trackPath) {
    if (!trackPath || !trackPath[0]) return;
    for (int i = 0; i < g_listCount; i++) {
        UserPlaylists_RemoveTrackByPath(i, trackPath);
    }
}

BOOL UserPlaylists_ReplaceTrackAt(int listIndex, int trackPos, const wchar_t *newPath) {
    if (listIndex < 0 || listIndex >= g_listCount || !newPath || !newPath[0]) return FALSE;
    UserPlaylist *pl = &g_lists[listIndex];
    if (trackPos < 0 || trackPos >= pl->trackCount) return FALSE;
    if (_wcsicmp(pl->tracks[trackPos].path, newPath) == 0) return TRUE;

    for (int i = 0; i < pl->trackCount; i++) {
        if (i != trackPos && _wcsicmp(pl->tracks[i].path, newPath) == 0) {
            return UserPlaylists_RemoveTrackAt(listIndex, trackPos);
        }
    }

    wcsncpy(pl->tracks[trackPos].path, newPath, MAX_PATH - 1);
    pl->tracks[trackPos].path[MAX_PATH - 1] = L'\0';
    return TRUE;
}

BOOL UserPlaylists_ReplaceTrackPath(int listIndex, const wchar_t *oldKey, const wchar_t *newPath) {
    if (!oldKey || !oldKey[0] || !newPath || !newPath[0]) return FALSE;

    if (listIndex >= 0) {
        if (listIndex >= g_listCount) return FALSE;
        UserPlaylist *pl = &g_lists[listIndex];
        for (int i = 0; i < pl->trackCount; i++) {
            if (_wcsicmp(pl->tracks[i].path, oldKey) == 0) {
                return UserPlaylists_ReplaceTrackAt(listIndex, i, newPath);
            }
        }
        return FALSE;
    }

    BOOL anyReplaced = FALSE;
    for (int i = 0; i < g_listCount; i++) {
        UserPlaylist *pl = &g_lists[i];
        for (int t = 0; t < pl->trackCount; t++) {
            if (_wcsicmp(pl->tracks[t].path, oldKey) == 0) {
                if (UserPlaylists_ReplaceTrackAt(i, t, newPath)) {
                    anyReplaced = TRUE;
                }
                break;
            }
        }
    }
    return anyReplaced;
}

static void WriteJsonEscapedW(FILE *f, const wchar_t *wstr) {
    char utf8[MAX_PATH * 4] = {0};
    WideCharToMultiByte(CP_UTF8, 0, wstr ? wstr : L"", -1, utf8, sizeof(utf8) - 1, NULL, NULL);
    fputc('\"', f);
    for (const unsigned char *p = (const unsigned char*)utf8; *p; p++) {
        unsigned char c = *p;
        if (c == '\"') fputs("\\\"", f);
        else if (c == '\\') fputs("\\\\", f);
        else if (c == '\n') fputs("\\n", f);
        else if (c == '\r') fputs("\\r", f);
        else if (c == '\t') fputs("\\t", f);
        else if (c < 0x20) fprintf(f, "\\u%04x", (unsigned int)c);
        else fputc((int)c, f);
    }
    fputc('\"', f);
}

BOOL UserPlaylists_Save(const wchar_t *filePath) {
    wchar_t fallbackPath[MAX_PATH] = {0};
    const wchar_t *savePath = (filePath && filePath[0]) ? filePath : NULL;
    if (!savePath) {
        if (!GetAppDataPlaylistsPath(fallbackPath, MAX_PATH)) return FALSE;
        savePath = fallbackPath;
    }

    FILE *f = _wfopen(savePath, L"wb");
    if (!f) return FALSE;

    fputs("{\"playlists\":[", f);
    for (int i = 0; i < g_listCount; i++) {
        if (i > 0) fputc(',', f);
        fputs("{\"id\":", f);
        WriteJsonEscapedW(f, g_lists[i].id);
        fputs(",\"name\":", f);
        WriteJsonEscapedW(f, g_lists[i].name);
        fputs(",\"tracks\":[", f);
        for (int t = 0; t < g_lists[i].trackCount; t++) {
            if (t > 0) fputc(',', f);
            WriteJsonEscapedW(f, g_lists[i].tracks[t].path);
        }
        fputs("]}", f);
    }
    fputs("]}", f);
    fclose(f);

    if (filePath && filePath[0]) {
        wchar_t appPath[MAX_PATH] = {0};
        if (GetAppDataPlaylistsPath(appPath, MAX_PATH) && _wcsicmp(appPath, filePath) != 0) {
            CopyFileW(filePath, appPath, FALSE);
        }
    }
    return TRUE;
}

static const char* SkipWs(const char *p, const char *end) {
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
    return p;
}

static BOOL ParseHex4(const char *p, unsigned int *outVal) {
    unsigned int v = 0;
    for (int k = 0; k < 4; k++) {
        char h = p[k];
        v <<= 4;
        if (h >= '0' && h <= '9') v |= (unsigned int)(h - '0');
        else if (h >= 'a' && h <= 'f') v |= (unsigned int)(h - 'a' + 10);
        else if (h >= 'A' && h <= 'F') v |= (unsigned int)(h - 'A' + 10);
        else return FALSE;
    }
    *outVal = v;
    return TRUE;
}

static BOOL ReadJsonStringW(const char **ioP, const char *end, wchar_t *outW, int maxW) {
    const char *p = SkipWs(*ioP, end);
    if (p >= end || *p != '\"') return FALSE;
    p++;

    int cap = (maxW > 0 ? maxW : MAX_PATH) * 4 + 16;
    char *utf8 = (char*)malloc((size_t)cap);
    if (!utf8) return FALSE;
    int pos = 0;

    while (p < end && *p != '\"') {
        if (*p == '\\' && p + 1 < end) {
            p++;
            char esc = *p++;
            if (esc == 'n') { if (pos < cap - 2) utf8[pos++] = '\n'; }
            else if (esc == 'r') { if (pos < cap - 2) utf8[pos++] = '\r'; }
            else if (esc == 't') { if (pos < cap - 2) utf8[pos++] = '\t'; }
            else if (esc == 'b') { if (pos < cap - 2) utf8[pos++] = '\b'; }
            else if (esc == 'f') { if (pos < cap - 2) utf8[pos++] = '\f'; }
            else if (esc == 'u' && p + 4 <= end) {
                unsigned int cp = 0;
                if (ParseHex4(p, &cp)) {
                    p += 4;
                    if (cp >= 0xD800 && cp <= 0xDBFF && p + 6 <= end && p[0] == '\\' && p[1] == 'u') {
                        unsigned int low = 0;
                        if (ParseHex4(p + 2, &low) && low >= 0xDC00 && low <= 0xDFFF) {
                            cp = 0x10000U + (((cp - 0xD800U) << 10) | (low - 0xDC00U));
                            p += 6;
                        }
                    }
                    if (cp < 0x80) {
                        if (pos < cap - 2) utf8[pos++] = (char)cp;
                    } else if (cp < 0x800) {
                        if (pos < cap - 3) {
                            utf8[pos++] = (char)(0xC0 | (cp >> 6));
                            utf8[pos++] = (char)(0x80 | (cp & 0x3F));
                        }
                    } else if (cp < 0x10000) {
                        if (pos < cap - 4) {
                            utf8[pos++] = (char)(0xE0 | (cp >> 12));
                            utf8[pos++] = (char)(0x80 | ((cp >> 6) & 0x3F));
                            utf8[pos++] = (char)(0x80 | (cp & 0x3F));
                        }
                    } else {
                        if (pos < cap - 5) {
                            utf8[pos++] = (char)(0xF0 | (cp >> 18));
                            utf8[pos++] = (char)(0x80 | ((cp >> 12) & 0x3F));
                            utf8[pos++] = (char)(0x80 | ((cp >> 6) & 0x3F));
                            utf8[pos++] = (char)(0x80 | (cp & 0x3F));
                        }
                    }
                } else {
                    if (pos < cap - 2) utf8[pos++] = esc;
                }
            } else {
                if (pos < cap - 2) utf8[pos++] = esc;
            }
        } else {
            if (pos < cap - 2) utf8[pos++] = *p;
            p++;
        }
    }
    if (p >= end || *p != '\"') {
        free(utf8);
        return FALSE;
    }
    p++;
    utf8[pos] = '\0';
    *ioP = p;

    if (outW && maxW > 0) {
        MultiByteToWideChar(CP_UTF8, 0, utf8, -1, outW, maxW - 1);
        outW[maxW - 1] = L'\0';
    }
    free(utf8);
    return TRUE;
}

static const char* SkipAnyJsonValue(const char *p, const char *end) {
    p = SkipWs(p, end);
    if (p >= end) return end;
    if (*p == '\"') {
        if (!ReadJsonStringW(&p, end, NULL, 0)) return end;
        return p;
    }
    if (*p == '{' || *p == '[') {
        int depth = 0;
        BOOL inStr = FALSE;
        while (p < end) {
            char c = *p++;
            if (inStr) {
                if (c == '\\' && p < end) p++;
                else if (c == '\"') inStr = FALSE;
            } else {
                if (c == '\"') inStr = TRUE;
                else if (c == '{' || c == '[') depth++;
                else if (c == '}' || c == ']') {
                    depth--;
                    if (depth <= 0) break;
                }
            }
        }
        return (depth == 0 && !inStr) ? p : end;
    }
    while (p < end && *p != ',' && *p != '}' && *p != ']') p++;
    return p;
}

static BOOL ParseTrackStringArray(const char **ioP, const char *end, UserPlaylist *pl) {
    const char *p = SkipWs(*ioP, end);
    if (p >= end || *p != '[') return FALSE;
    p++;
    BOOL closed = FALSE;
    while (p < end) {
        p = SkipWs(p, end);
        if (p >= end) break;
        if (*p == ']') { p++; closed = TRUE; break; }
        if (*p == ',') { p++; continue; }
        if (*p != '\"') return FALSE;
        wchar_t tpath[MAX_PATH] = {0};
        if (!ReadJsonStringW(&p, end, tpath, MAX_PATH)) return FALSE;
        if (tpath[0]) AddTrackToStruct(pl, tpath);
    }
    if (!closed) return FALSE;
    *ioP = p;
    return TRUE;
}

static BOOL ParseSinglePlaylistJsonObject(const char **ioP, const char *end, const wchar_t *fallbackName, UserPlaylist *outPl, BOOL *outValid) {
    if (outValid) *outValid = FALSE;
    const char *p = SkipWs(*ioP, end);
    if (p >= end || *p != '{') return FALSE;
    p++;

    UserPlaylist tmp;
    memset(&tmp, 0, sizeof(tmp));
    BOOL sawTracks = FALSE;
    BOOL closed = FALSE;

    while (p < end) {
        p = SkipWs(p, end);
        if (p >= end) break;
        if (*p == '}') { p++; closed = TRUE; break; }
        if (*p == ',') { p++; continue; }

        wchar_t key[64] = {0};
        if (!ReadJsonStringW(&p, end, key, 64)) {
            free(tmp.tracks);
            return FALSE;
        }
        p = SkipWs(p, end);
        if (p >= end || *p != ':') {
            free(tmp.tracks);
            return FALSE;
        }
        p++;
        p = SkipWs(p, end);

        if (wcscmp(key, L"id") == 0) {
            if (!ReadJsonStringW(&p, end, tmp.id, 48)) {
                free(tmp.tracks);
                return FALSE;
            }
        } else if (wcscmp(key, L"name") == 0) {
            if (!ReadJsonStringW(&p, end, tmp.name, 96)) {
                free(tmp.tracks);
                return FALSE;
            }
        } else if (wcscmp(key, L"tracks") == 0) {
            if (!ParseTrackStringArray(&p, end, &tmp)) {
                free(tmp.tracks);
                return FALSE;
            }
            sawTracks = TRUE;
        } else {
            p = SkipAnyJsonValue(p, end);
        }
    }

    if (!closed) {
        free(tmp.tracks);
        return FALSE;
    }

    TrimWhitespaceW(tmp.name);
    if (!tmp.name[0] && fallbackName && fallbackName[0]) {
        wcsncpy(tmp.name, fallbackName, 95);
        tmp.name[95] = L'\0';
        TrimWhitespaceW(tmp.name);
    }

    *ioP = p;
    if (!tmp.name[0] && !sawTracks) {
        free(tmp.tracks);
        return TRUE;
    }

    if (!tmp.name[0]) {
        wcscpy(tmp.name, L"\x0130\x00E7" L"e Aktar\x0131lan Liste");
    }

    *outPl = tmp;
    if (outValid) *outValid = TRUE;
    return TRUE;
}

static BOOL ParsePlaylistsFromJsonBuffer(const char *buf, size_t len, const wchar_t *fallbackName,
                                         UserPlaylist *outLists, int maxLists, int *outCount,
                                         BOOL allowEmptyPlaylists) {
    if (outCount) *outCount = 0;
    if (!buf || len == 0 || !outLists || maxLists <= 0 || !outCount) return FALSE;

    const char *p = buf;
    const char *end = buf + len;
    if (len >= 3 && (unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) {
        p += 3;
    }
    p = SkipWs(p, end);
    if (p >= end) return FALSE;

    int count = 0;

    // 1. Duz dizi modu: ["yol1", "yol2", ...]
    if (*p == '[') {
        UserPlaylist tmp;
        memset(&tmp, 0, sizeof(tmp));
        if (!ParseTrackStringArray(&p, end, &tmp)) {
            free(tmp.tracks);
            return FALSE;
        }
        if (tmp.trackCount == 0 && !allowEmptyPlaylists) {
            free(tmp.tracks);
            return FALSE;
        }
        if (fallbackName && fallbackName[0]) {
            wcsncpy(tmp.name, fallbackName, 95);
            tmp.name[95] = L'\0';
            TrimWhitespaceW(tmp.name);
        }
        if (!tmp.name[0]) {
            wcscpy(tmp.name, L"\x0130\x00E7" L"e Aktar\x0131lan Liste");
        }
        outLists[count++] = tmp;
        *outCount = count;
        return TRUE;
    }

    if (*p != '{') return FALSE;
    p++;

    UserPlaylist single;
    memset(&single, 0, sizeof(single));
    BOOL sawPlaylistsArr = FALSE;
    BOOL sawSingleTracks = FALSE;
    BOOL closedRoot = FALSE;

    while (p < end) {
        p = SkipWs(p, end);
        if (p >= end) break;
        if (*p == '}') { p++; closedRoot = TRUE; break; }
        if (*p == ',') { p++; continue; }

        wchar_t key[64] = {0};
        if (!ReadJsonStringW(&p, end, key, 64)) {
            free(single.tracks);
            UserPlaylists_FreeParsedArray(outLists, count);
            return FALSE;
        }
        p = SkipWs(p, end);
        if (p >= end || *p != ':') {
            free(single.tracks);
            UserPlaylists_FreeParsedArray(outLists, count);
            return FALSE;
        }
        p++;
        p = SkipWs(p, end);

        if (wcscmp(key, L"playlists") == 0) {
            if (p >= end || *p != '[') {
                free(single.tracks);
                UserPlaylists_FreeParsedArray(outLists, count);
                return FALSE;
            }
            sawPlaylistsArr = TRUE;
            p++;
            BOOL arrClosed = FALSE;
            while (p < end) {
                p = SkipWs(p, end);
                if (p >= end) break;
                if (*p == ']') { p++; arrClosed = TRUE; break; }
                if (*p == ',') { p++; continue; }
                if (*p == '{') {
                    UserPlaylist item;
                    BOOL valid = FALSE;
                    if (!ParseSinglePlaylistJsonObject(&p, end, NULL, &item, &valid)) {
                        free(single.tracks);
                        UserPlaylists_FreeParsedArray(outLists, count);
                        return FALSE;
                    }
                    if (valid) {
                        if (count < maxLists) {
                            outLists[count++] = item;
                        } else {
                            free(item.tracks);
                        }
                    }
                } else {
                    p = SkipAnyJsonValue(p, end);
                }
            }
            if (!arrClosed) {
                free(single.tracks);
                UserPlaylists_FreeParsedArray(outLists, count);
                return FALSE;
            }
        } else if (wcscmp(key, L"id") == 0) {
            if (!ReadJsonStringW(&p, end, single.id, 48)) {
                free(single.tracks);
                UserPlaylists_FreeParsedArray(outLists, count);
                return FALSE;
            }
        } else if (wcscmp(key, L"name") == 0) {
            if (!ReadJsonStringW(&p, end, single.name, 96)) {
                free(single.tracks);
                UserPlaylists_FreeParsedArray(outLists, count);
                return FALSE;
            }
        } else if (wcscmp(key, L"tracks") == 0) {
            if (!ParseTrackStringArray(&p, end, &single)) {
                free(single.tracks);
                UserPlaylists_FreeParsedArray(outLists, count);
                return FALSE;
            }
            sawSingleTracks = TRUE;
        } else {
            p = SkipAnyJsonValue(p, end);
        }
    }

    if (!closedRoot) {
        free(single.tracks);
        UserPlaylists_FreeParsedArray(outLists, count);
        return FALSE;
    }

    if (sawPlaylistsArr) {
        free(single.tracks);
        if (count == 0 && !allowEmptyPlaylists) {
            return FALSE;
        }
        *outCount = count;
        return TRUE;
    }

    if (sawSingleTracks) {
        TrimWhitespaceW(single.name);
        if (!single.name[0] && fallbackName && fallbackName[0]) {
            wcsncpy(single.name, fallbackName, 95);
            single.name[95] = L'\0';
            TrimWhitespaceW(single.name);
        }
        if (!single.name[0]) {
            wcscpy(single.name, L"\x0130\x00E7" L"e Aktar\x0131lan Liste");
        }
        if (count < maxLists) {
            outLists[count++] = single;
        } else {
            free(single.tracks);
        }
        *outCount = count;
        return TRUE;
    }

    free(single.tracks);
    UserPlaylists_FreeParsedArray(outLists, count);
    return FALSE;
}

static char* ReadJsonFileBytes(const wchar_t *path, size_t *outLen) {
    if (outLen) *outLen = 0;
    if (!path || !path[0]) return NULL;
    FILE *f = _wfopen(path, L"rb");
    if (!f) return NULL;

    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 4 * 1024 * 1024) {
        fclose(f);
        return NULL;
    }

    char *buf = (char*)malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    size_t got = fread(buf, 1, (size_t)sz, f);
    buf[got] = '\0';
    fclose(f);
    if (outLen) *outLen = got;
    return buf;
}

BOOL UserPlaylists_ParseJsonFile(const wchar_t *filePath, UserPlaylist *outLists, int maxLists, int *outListCount) {
    if (outListCount) *outListCount = 0;
    if (!filePath || !filePath[0] || !outLists || maxLists <= 0 || !outListCount) return FALSE;

    size_t got = 0;
    char *buf = ReadJsonFileBytes(filePath, &got);
    if (!buf) return FALSE;

    wchar_t fallbackName[96] = {0};
    DerivePlaylistNameFromPathW(filePath, fallbackName, 96);

    BOOL ok = ParsePlaylistsFromJsonBuffer(buf, got, fallbackName, outLists, maxLists, outListCount, FALSE);
    free(buf);
    return ok && (*outListCount > 0);
}

static void MakeUniquePlaylistNameW(const wchar_t *baseName, wchar_t *outUnique, int maxLen) {
    if (!outUnique || maxLen <= 0) return;
    wchar_t base[96] = {0};
    if (baseName && baseName[0]) {
        wcsncpy(base, baseName, 95);
        base[95] = L'\0';
        TrimWhitespaceW(base);
    }
    if (!base[0]) wcscpy(base, L"\x0130\x00E7" L"e Aktar\x0131lan Liste");

    wcsncpy(outUnique, base, (size_t)(maxLen - 1));
    outUnique[maxLen - 1] = L'\0';

    for (int suffix = 2; suffix < 1000; suffix++) {
        BOOL conflict = FALSE;
        for (int i = 0; i < g_listCount; i++) {
            if (_wcsicmp(g_lists[i].name, outUnique) == 0) {
                conflict = TRUE;
                break;
            }
        }
        if (!conflict) return;

        wchar_t numBuf[16];
        _snwprintf(numBuf, 15, L" (%d)", suffix);
        numBuf[15] = L'\0';
        int nLen = (int)wcslen(numBuf);
        int keep = maxLen - 1 - nLen;
        if (keep < 1) keep = 1;
        _snwprintf(outUnique, (size_t)(maxLen - 1), L"%.*ls%ls", keep, base, numBuf);
        outUnique[maxLen - 1] = L'\0';
    }
}

int UserPlaylists_ImportJsonFile(const wchar_t *filePath, BOOL convertMissingToOnline, wchar_t *outFirstPlId, int outIdMax) {
    if (outFirstPlId && outIdMax > 0) outFirstPlId[0] = L'\0';
    if (!filePath || !filePath[0]) return -1;

    const int maxParsed = 64;
    UserPlaylist *parsed = (UserPlaylist*)calloc((size_t)maxParsed, sizeof(UserPlaylist));
    if (!parsed) return -1;

    int parsedCount = 0;
    if (!UserPlaylists_ParseJsonFile(filePath, parsed, maxParsed, &parsedCount) || parsedCount <= 0) {
        UserPlaylists_FreeParsedArray(parsed, parsedCount);
        free(parsed);
        return -1;
    }

    int importedCount = 0;
    for (int i = 0; i < parsedCount; i++) {
        wchar_t uniqueName[96] = {0};
        MakeUniquePlaylistNameW(parsed[i].name, uniqueName, 96);

        wchar_t createdId[48] = {0};
        int plIdx = InsertPlaylistInternal(parsed[i].id[0] ? parsed[i].id : NULL, uniqueName, createdId, 48);
        if (plIdx < 0) continue;

        if (importedCount == 0 && outFirstPlId && outIdMax > 0) {
            wcsncpy(outFirstPlId, createdId, (size_t)(outIdMax - 1));
            outFirstPlId[outIdMax - 1] = L'\0';
        }
        importedCount++;

        for (int t = 0; t < parsed[i].trackCount; t++) {
            const wchar_t *rawPath = parsed[i].tracks[t].path;
            if (!rawPath[0]) continue;
            wchar_t resolved[MAX_PATH] = {0};
            int res = Playlist_ResolveImportedEntry(rawPath, convertMissingToOnline, resolved, MAX_PATH, NULL);
            if ((res == 1 || res == 2) && resolved[0]) {
                UserPlaylists_AddTrack(plIdx, resolved);
            } else if (!convertMissingToOnline) {
                UserPlaylists_AddTrack(plIdx, rawPath);
            }
        }
    }

    UserPlaylists_FreeParsedArray(parsed, parsedCount);
    free(parsed);
    return importedCount;
}

BOOL UserPlaylists_Load(const wchar_t *filePath) {
    UserPlaylists_Free();

    wchar_t appDataPath[MAX_PATH] = {0};
    FILE *f = (filePath && filePath[0]) ? _wfopen(filePath, L"rb") : NULL;
    if (!f && GetAppDataPlaylistsPath(appDataPath, MAX_PATH)) {
        f = _wfopen(appDataPath, L"rb");
        if (f && filePath && filePath[0]) {
            CopyFileW(appDataPath, filePath, FALSE);
        }
    }
    if (!f) return FALSE;

    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 4 * 1024 * 1024) {
        fclose(f);
        return FALSE;
    }

    char *buf = (char*)malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        return FALSE;
    }
    size_t got = fread(buf, 1, (size_t)sz, f);
    buf[got] = '\0';
    fclose(f);

    const int maxLoaded = 256;
    UserPlaylist *parsed = (UserPlaylist*)calloc((size_t)maxLoaded, sizeof(UserPlaylist));
    if (!parsed) {
        free(buf);
        return FALSE;
    }

    wchar_t fallbackName[96] = {0};
    if (filePath && filePath[0]) {
        DerivePlaylistNameFromPathW(filePath, fallbackName, 96);
    }

    int parsedCount = 0;
    BOOL ok = ParsePlaylistsFromJsonBuffer(buf, got, fallbackName, parsed, maxLoaded, &parsedCount, TRUE);
    free(buf);

    if (ok) {
        for (int i = 0; i < parsedCount; i++) {
            int plIdx = InsertPlaylistInternal(parsed[i].id[0] ? parsed[i].id : NULL, parsed[i].name, NULL, 0);
            if (plIdx >= 0) {
                for (int t = 0; t < parsed[i].trackCount; t++) {
                    UserPlaylists_AddTrack(plIdx, parsed[i].tracks[t].path);
                }
            }
        }
    }

    UserPlaylists_FreeParsedArray(parsed, parsedCount);
    free(parsed);
    return ok;
}
