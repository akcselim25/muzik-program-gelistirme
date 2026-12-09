#ifndef PLAYLIST_H
#define PLAYLIST_H

#include <windows.h>

typedef struct {
    wchar_t filePath[MAX_PATH];
    wchar_t title[MAX_PATH];
} PlaylistItem;

typedef struct {
    wchar_t title[256];
    wchar_t ytId[16];
} MissingPlaylistTrack;

void Playlist_Init(void);
void Playlist_Free(void);
int  Playlist_Count(void);
const PlaylistItem* Playlist_Get(int index);
int  Playlist_Add(const wchar_t *filePath);
void Playlist_Remove(int index);
void Playlist_Move(int fromIndex, int toIndex);
void Playlist_Clear(void);
int  Playlist_FindNext(int currentIndex, int shuffle, int repeat);
int  Playlist_FindPrev(int currentIndex);
int  Playlist_ScanFolder(const wchar_t *folderPath);
int  Playlist_ImportSmart(const wchar_t *filePath, MissingPlaylistTrack *outMissing, int maxMissing, int *outMissingCount);
int  Playlist_ImportSmartEx(const wchar_t *filePath,
                            wchar_t *outPlaylistName, int nameCap,
                            int *outMatchedIndices, int maxMatched, int *outMatchedCount,
                            MissingPlaylistTrack *outMissing, int maxMissing, int *outMissingCount);
int  Playlist_ExportSmart(const wchar_t *filePath);
int  Playlist_ExportSmartEx(const wchar_t *filePath, const wchar_t *playlistName, const int *indices, int indexCount);
int  Playlist_FindByPrefix(wchar_t prefixChar, int startIndex);
void Playlist_CleanTitle(const wchar_t *path, wchar_t *outTitle, int maxLen);

void Playlist_SplitArtistSong(const wchar_t *fullTitle, wchar_t *outArtist, int artistMax, wchar_t *outSong, int songMax);
void Playlist_ExtractYouTubeId(const wchar_t *filePath, wchar_t *outId, int maxLen);
int  Playlist_FindBestMatch(const wchar_t *targetTitle, const wchar_t *targetYtId);
int  Playlist_FindExactForYoutube(const wchar_t *targetTitle, const wchar_t *targetYtId);
BOOL Playlist_IsSameTrack(int index, const wchar_t *targetTitle, const wchar_t *targetYtId);
BOOL Playlist_MatchesQuery(int index, const wchar_t *query);

// Indirmeden calma listesine eklenen cevrimici parca anahtarlari (aurns://yt/... & aurns://sp/...)
BOOL Playlist_IsOnlineKey(const wchar_t *path);
void Playlist_FormatOnlineYtKey(const wchar_t *ytId, const wchar_t *title, wchar_t *outKey, int maxLen);
void Playlist_FormatOnlineSpKey(const wchar_t *artist, const wchar_t *title, wchar_t *outKey, int maxLen);
BOOL Playlist_ParseOnlineKey(const wchar_t *key, wchar_t *outYtId, int ytIdCap, wchar_t *outTitle, int titleCap);
int  Playlist_EnsureOnlineItem(const wchar_t *onlineKey);

// Ice aktarilan parca girdisini yerelde cozumler veya AKIS (aurns://...) anahtarina donusturur.
// Donus: 1 = yerelde bulundu/var (outResolvedPath yerel yol),
//        2 = AKIS anahtari korundu/uretildi (outResolvedPath aurns://...),
//        0 = cozumlenemedi (convertMissingToOnline == FALSE iken outMissing doldurulur)
int  Playlist_ResolveImportedEntry(const wchar_t *rawEntry,
                                   BOOL convertMissingToOnline,
                                   wchar_t *outResolvedPath, int resolvedCap,
                                   MissingPlaylistTrack *outMissing);

#endif // PLAYLIST_H
