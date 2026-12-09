#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "config.h"

static BOOL GetAppDataConfigPath(wchar_t *outPath, int maxLen) {
    if (!outPath || maxLen < MAX_PATH) return FALSE;
    wchar_t appData[MAX_PATH] = {0};
    if (!GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH - 1) || !appData[0]) {
        return FALSE;
    }
    wchar_t dirPath[MAX_PATH];
    _snwprintf(dirPath, MAX_PATH - 1, L"%s\\Aurns", appData);
    dirPath[MAX_PATH - 1] = L'\0';
    CreateDirectoryW(dirPath, NULL);
    _snwprintf(outPath, maxLen - 1, L"%s\\Aurns\\config.json", appData);
    outPath[maxLen - 1] = L'\0';
    return TRUE;
}

void Config_Load(AppConfig *cfg, const wchar_t *configPath) {
    if (!cfg) return;
    cfg->lastFolder[0] = L'\0';
    cfg->volume = 80;
    cfg->shuffle = 0;
    cfg->repeat = 0;
    cfg->jamKeepDownloads = 1;
    cfg->lightTheme = 0;
    cfg->sidebarCollapsed = 0;
    cfg->syncCode[0] = L'\0';
    cfg->syncAutoDownload = 1;
    cfg->syncPairedAt = 0;

    FILE *f = _wfopen(configPath, L"rb");
    if (!f) {
        wchar_t appDataPath[MAX_PATH] = {0};
        if (GetAppDataConfigPath(appDataPath, MAX_PATH)) {
            f = _wfopen(appDataPath, L"rb");
            if (f) {
                CopyFileW(appDataPath, configPath, FALSE);
            }
        }
    }
    if (!f) return;

    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (sz <= 0 || sz > 65536) {
        fclose(f);
        return;
    }

    char *buf = (char*)malloc(sz + 1);
    if (!buf) {
        fclose(f);
        return;
    }

    fread(buf, 1, sz, f);
    buf[sz] = '\0';
    fclose(f);

    // "last_folder": "..."
    char *key = strstr(buf, "\"last_folder\"");
    if (key) {
        char *colon = strchr(key, ':');
        if (colon) {
            char *quote1 = strchr(colon, '\"');
            if (quote1) {
                char *quote2 = strchr(quote1 + 1, '\"');
                if (quote2) {
                    char rawPath[MAX_PATH * 2] = {0};
                    char *srcPtr = quote1 + 1;
                    char *dstPtr = rawPath;
                    while (srcPtr < quote2 && (dstPtr - rawPath < (int)sizeof(rawPath) - 1)) {
                        if (*srcPtr == '\\' && (srcPtr + 1 < quote2) && *(srcPtr + 1) == '\\') {
                            *dstPtr++ = '\\';
                            srcPtr += 2;
                        } else {
                            *dstPtr++ = *srcPtr++;
                        }
                    }
                    *dstPtr = '\0';
                    MultiByteToWideChar(CP_UTF8, 0, rawPath, -1, cfg->lastFolder, MAX_PATH);
                }
            }
        }
    }

    // "volume": 80
    char *volKey = strstr(buf, "\"volume\"");
    if (volKey) {
        char *colon = strchr(volKey, ':');
        if (colon) {
            int v = atoi(colon + 1);
            if (v >= 0 && v <= 100) cfg->volume = v;
        }
    }

    // "shuffle": 0 or 1
    char *shufKey = strstr(buf, "\"shuffle\"");
    if (shufKey) {
        char *colon = strchr(shufKey, ':');
        if (colon) {
            cfg->shuffle = atoi(colon + 1);
        }
    }

    // "repeat": 0, 1, 2
    char *repKey = strstr(buf, "\"repeat\"");
    if (repKey) {
        char *colon = strchr(repKey, ':');
        if (colon) {
            cfg->repeat = atoi(colon + 1);
        }
    }

    // "jam_keep_downloads": 0 or 1
    char *jamKey = strstr(buf, "\"jam_keep_downloads\"");
    if (jamKey) {
        char *colon = strchr(jamKey, ':');
        if (colon) {
            cfg->jamKeepDownloads = atoi(colon + 1);
        }
    }

    // "light_theme": 0 or 1
    char *themeKey = strstr(buf, "\"light_theme\"");
    if (themeKey) {
        char *colon = strchr(themeKey, ':');
        if (colon) {
            cfg->lightTheme = atoi(colon + 1) ? 1 : 0;
        }
    }

    // "sidebar_collapsed": 0 or 1
    char *sideKey = strstr(buf, "\"sidebar_collapsed\"");
    if (sideKey) {
        char *colon = strchr(sideKey, ':');
        if (colon) {
            cfg->sidebarCollapsed = atoi(colon + 1) ? 1 : 0;
        }
    }

    // "sync_code": "..."
    char *syncKey = strstr(buf, "\"sync_code\"");
    if (syncKey) {
        char *colon = strchr(syncKey, ':');
        if (colon) {
            char *q1 = strchr(colon, '\"');
            if (q1) {
                char *q2 = strchr(q1 + 1, '\"');
                if (q2 && q2 > q1 + 1) {
                    char tmp[32] = {0};
                    size_t n = (size_t)(q2 - (q1 + 1));
                    if (n >= sizeof(tmp)) n = sizeof(tmp) - 1;
                    memcpy(tmp, q1 + 1, n);
                    tmp[n] = '\0';
                    MultiByteToWideChar(CP_UTF8, 0, tmp, -1, cfg->syncCode, 16);
                    cfg->syncCode[15] = L'\0';
                }
            }
        }
    }

    // "sync_auto_download": 0 or 1
    char *syncAutoKey = strstr(buf, "\"sync_auto_download\"");
    if (syncAutoKey) {
        char *colon = strchr(syncAutoKey, ':');
        if (colon) {
            cfg->syncAutoDownload = atoi(colon + 1) ? 1 : 0;
        }
    }

    // "sync_paired_at": unix_seconds
    char *syncAtKey = strstr(buf, "\"sync_paired_at\"");
    if (syncAtKey) {
        char *colon = strchr(syncAtKey, ':');
        if (colon) {
            cfg->syncPairedAt = _atoi64(colon + 1);
        }
    }

    free(buf);
}

void Config_Save(const AppConfig *cfg, const wchar_t *configPath) {
    if (!cfg) return;

    FILE *f = _wfopen(configPath, L"wb");
    if (!f) return;

    char utf8Folder[MAX_PATH * 3] = {0};
    WideCharToMultiByte(CP_UTF8, 0, cfg->lastFolder, -1, utf8Folder, sizeof(utf8Folder), NULL, NULL);

    // Escape backslashes for JSON
    char escapedFolder[MAX_PATH * 4] = {0};
    char *src = utf8Folder;
    char *dst = escapedFolder;
    while (*src && (dst - escapedFolder < (int)sizeof(escapedFolder) - 2)) {
        if (*src == '\\') {
            *dst++ = '\\';
            *dst++ = '\\';
            src++;
        } else {
            *dst++ = *src++;
        }
    }
    *dst = '\0';

    char utf8Sync[32] = {0};
    WideCharToMultiByte(CP_UTF8, 0, cfg->syncCode, -1, utf8Sync, sizeof(utf8Sync) - 1, NULL, NULL);

    fprintf(f, "{\n");
    fprintf(f, "  \"last_folder\": \"%s\",\n", escapedFolder);
    fprintf(f, "  \"volume\": %d,\n", cfg->volume);
    fprintf(f, "  \"shuffle\": %d,\n", cfg->shuffle);
    fprintf(f, "  \"repeat\": %d,\n", cfg->repeat);
    fprintf(f, "  \"jam_keep_downloads\": %d,\n", cfg->jamKeepDownloads);
    fprintf(f, "  \"light_theme\": %d,\n", cfg->lightTheme);
    fprintf(f, "  \"sidebar_collapsed\": %d,\n", cfg->sidebarCollapsed);
    fprintf(f, "  \"sync_code\": \"%s\",\n", utf8Sync);
    fprintf(f, "  \"sync_auto_download\": %d,\n", cfg->syncAutoDownload ? 1 : 0);
    fprintf(f, "  \"sync_paired_at\": %lld\n", (long long)cfg->syncPairedAt);
    fprintf(f, "}\n");

    fclose(f);

    wchar_t appDataConfig[MAX_PATH] = {0};
    if (GetAppDataConfigPath(appDataConfig, MAX_PATH)) {
        CopyFileW(configPath, appDataConfig, FALSE);
    }
}
