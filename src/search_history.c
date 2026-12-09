#include "search_history.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static wchar_t g_items[SEARCH_HISTORY_MAX][SEARCH_HISTORY_QUERY_MAX];
static int     g_count = 0;
static wchar_t g_customPath[MAX_PATH] = {0};

static BOOL GetAppDataSearchHistoryPath(wchar_t *outPath, int maxLen) {
    if (!outPath || maxLen < MAX_PATH) return FALSE;
    wchar_t appData[MAX_PATH] = {0};
    if (!GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH - 1) || !appData[0]) {
        return FALSE;
    }
    wchar_t dirPath[MAX_PATH];
    _snwprintf(dirPath, MAX_PATH - 1, L"%ls\\Aurns", appData);
    dirPath[MAX_PATH - 1] = L'\0';
    CreateDirectoryW(dirPath, NULL);
    _snwprintf(outPath, maxLen - 1, L"%ls\\Aurns\\search_history.json", appData);
    outPath[maxLen - 1] = L'\0';
    return TRUE;
}

static void TrimWhitespaceW(wchar_t *s) {
    if (!s) return;
    int len = (int)wcslen(s);
    int start = 0;
    while (start < len && (s[start] == L' ' || s[start] == L'\t' || s[start] == L'\r' || s[start] == L'\n')) {
        start++;
    }
    if (start > 0) {
        memmove(s, s + start, (size_t)(len - start + 1) * sizeof(wchar_t));
        len -= start;
    }
    while (len > 0 && (s[len - 1] == L' ' || s[len - 1] == L'\t' || s[len - 1] == L'\r' || s[len - 1] == L'\n')) {
        s[--len] = L'\0';
    }
}

static wchar_t TurkishToLowerChar(wchar_t ch) {
    if (ch == 0x0130) return L'i';    // İ -> i
    if (ch == L'I') return 0x0131;    // I -> ı
    if (ch >= L'A' && ch <= L'Z') return (wchar_t)(ch - L'A' + L'a');
    if (ch < 128) return ch;
    switch (ch) {
        case 0x015E: return 0x015F; // Ş -> ş
        case 0x011E: return 0x011F; // Ğ -> ğ
        case 0x00DC: return 0x00FC; // Ü -> ü
        case 0x00D6: return 0x00F6; // Ö -> ö
        case 0x00C7: return 0x00E7; // Ç -> ç
        default: break;
    }
    wchar_t out = ch;
    if (LCMapStringW(0x041F, LCMAP_LOWERCASE | LCMAP_LINGUISTIC_CASING, &ch, 1, &out, 1) > 0) {
        return out;
    }
    CharLowerBuffW(&out, 1);
    return out;
}

static BOOL EqualsTurkishIgnoreCaseW(const wchar_t *a, const wchar_t *b) {
    if (!a || !b) return FALSE;
    while (*a && *b) {
        if (TurkishToLowerChar(*a) != TurkishToLowerChar(*b)) return FALSE;
        a++;
        b++;
    }
    return (*a == L'\0' && *b == L'\0');
}

void SearchHistory_Init(void) {
    g_count = 0;
    memset(g_items, 0, sizeof(g_items));
}

void SearchHistory_SetPath(const wchar_t *filePath) {
    if (filePath && filePath[0]) {
        wcsncpy(g_customPath, filePath, MAX_PATH - 1);
        g_customPath[MAX_PATH - 1] = L'\0';
    } else {
        g_customPath[0] = L'\0';
    }
}

int SearchHistory_GetCount(void) {
    return g_count;
}

const wchar_t* SearchHistory_GetItem(int index) {
    if (index >= 0 && index < g_count) {
        return g_items[index];
    }
    return NULL;
}

BOOL SearchHistory_Add(const wchar_t *query) {
    if (!query) return FALSE;
    wchar_t clean[SEARCH_HISTORY_QUERY_MAX] = {0};
    wcsncpy(clean, query, SEARCH_HISTORY_QUERY_MAX - 1);
    clean[SEARCH_HISTORY_QUERY_MAX - 1] = L'\0';
    TrimWhitespaceW(clean);
    if (!clean[0]) return FALSE;

    int matchIdx = -1;
    for (int i = 0; i < g_count; i++) {
        if (EqualsTurkishIgnoreCaseW(g_items[i], clean)) {
            matchIdx = i;
            break;
        }
    }

    if (matchIdx >= 0) {
        if (matchIdx > 0) {
            memmove(&g_items[1], &g_items[0], (size_t)matchIdx * sizeof(g_items[0]));
        }
        wcscpy(g_items[0], clean);
        return TRUE;
    }

    int moveCnt = (g_count < SEARCH_HISTORY_MAX) ? g_count : (SEARCH_HISTORY_MAX - 1);
    if (moveCnt > 0) {
        memmove(&g_items[1], &g_items[0], (size_t)moveCnt * sizeof(g_items[0]));
    }
    wcscpy(g_items[0], clean);
    if (g_count < SEARCH_HISTORY_MAX) {
        g_count++;
    }
    return TRUE;
}

BOOL SearchHistory_RemoveAt(int index) {
    if (index < 0 || index >= g_count) return FALSE;
    if (index + 1 < g_count) {
        memmove(&g_items[index], &g_items[index + 1], (size_t)(g_count - 1 - index) * sizeof(g_items[0]));
    }
    g_count--;
    memset(g_items[g_count], 0, sizeof(g_items[0]));
    return TRUE;
}

void SearchHistory_Clear(void) {
    g_count = 0;
    memset(g_items, 0, sizeof(g_items));
}

static void WriteJsonEscapedW(FILE *f, const wchar_t *wstr) {
    char utf8[SEARCH_HISTORY_QUERY_MAX * 4] = {0};
    WideCharToMultiByte(CP_UTF8, 0, wstr ? wstr : L"", -1, utf8, sizeof(utf8) - 1, NULL, NULL);
    fputc('\"', f);
    for (const unsigned char *p = (const unsigned char*)utf8; *p; p++) {
        unsigned char c = *p;
        if (c == '\"') fputs("\\\"", f);
        else if (c == '\\') fputs("\\\\", f);
        else if (c == '\b') fputs("\\b", f);
        else if (c == '\f') fputs("\\f", f);
        else if (c == '\n') fputs("\\n", f);
        else if (c == '\r') fputs("\\r", f);
        else if (c == '\t') fputs("\\t", f);
        else if (c < 0x20) fprintf(f, "\\u%04x", (unsigned int)c);
        else fputc((int)c, f);
    }
    fputc('\"', f);
}

BOOL SearchHistory_Save(const wchar_t *filePath) {
    wchar_t fallbackPath[MAX_PATH] = {0};
    const wchar_t *savePath = NULL;
    BOOL explicitArg = (filePath && filePath[0]);

    if (explicitArg) {
        savePath = filePath;
    } else if (g_customPath[0]) {
        savePath = g_customPath;
    } else {
        savePath = L"search_history.json";
    }

    FILE *f = _wfopen(savePath, L"wb");
    if (!f && !explicitArg && GetAppDataSearchHistoryPath(fallbackPath, MAX_PATH)) {
        savePath = fallbackPath;
        f = _wfopen(savePath, L"wb");
    }
    if (!f) return FALSE;

    fputs("{\"history\":[", f);
    for (int i = 0; i < g_count; i++) {
        if (i > 0) fputc(',', f);
        WriteJsonEscapedW(f, g_items[i]);
    }
    fputs("],\"items\":[", f);
    for (int i = 0; i < g_count; i++) {
        if (i > 0) fputc(',', f);
        WriteJsonEscapedW(f, g_items[i]);
    }
    fputs("]}", f);
    fclose(f);

    // Eger lokal dosyaya yazdiysak AppData'ya da senkron kopyala
    if (!explicitArg && GetAppDataSearchHistoryPath(fallbackPath, MAX_PATH) && _wcsicmp(savePath, fallbackPath) != 0) {
        CopyFileW(savePath, fallbackPath, FALSE);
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

    int cap = (maxW > 0 ? maxW : SEARCH_HISTORY_QUERY_MAX) * 4 + 16;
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

BOOL SearchHistory_Load(const wchar_t *filePath) {
    SearchHistory_Init();

    wchar_t appDataPath[MAX_PATH] = {0};
    FILE *f = NULL;

    if (filePath && filePath[0]) {
        f = _wfopen(filePath, L"rb");
        if (!f && g_customPath[0] == L'\0' && GetAppDataSearchHistoryPath(appDataPath, MAX_PATH)) {
            f = _wfopen(appDataPath, L"rb");
            if (f) {
                CopyFileW(appDataPath, filePath, FALSE);
            }
        }
    } else if (g_customPath[0]) {
        f = _wfopen(g_customPath, L"rb");
    } else {
        f = _wfopen(L"search_history.json", L"rb");
        if (!f && GetAppDataSearchHistoryPath(appDataPath, MAX_PATH)) {
            f = _wfopen(appDataPath, L"rb");
        }
    }

    if (!f) return FALSE;

    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 256 * 1024) {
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

    const char *p = buf;
    const char *end = buf + got;
    if (got >= 3 && (unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) {
        p += 3;
    }
    p = SkipWs(p, end);

    const char *arrStart = NULL;
    if (p < end && *p == '[') {
        arrStart = p;
    } else {
        const char *k = strstr(p, "\"history\"");
        if (!k) k = strstr(p, "\"items\"");
        if (k) {
            arrStart = strchr(k + 7, '[');
        } else {
            arrStart = strchr(p, '[');
        }
    }

    if (!arrStart) {
        free(buf);
        return FALSE;
    }

    p = arrStart + 1;
    while (p < end && g_count < SEARCH_HISTORY_MAX) {
        p = SkipWs(p, end);
        if (p >= end || *p == ']') break;
        if (*p == ',') { p++; continue; }

        wchar_t item[SEARCH_HISTORY_QUERY_MAX] = {0};
        if (!ReadJsonStringW(&p, end, item, SEARCH_HISTORY_QUERY_MAX)) break;
        TrimWhitespaceW(item);
        if (!item[0]) continue;

        BOOL dup = FALSE;
        for (int i = 0; i < g_count; i++) {
            if (EqualsTurkishIgnoreCaseW(g_items[i], item)) {
                dup = TRUE;
                break;
            }
        }
        if (!dup) {
            wcscpy(g_items[g_count++], item);
        }
    }

    free(buf);
    return TRUE;
}
