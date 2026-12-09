#ifndef USER_PLAYLISTS_H
#define USER_PLAYLISTS_H

#include <windows.h>

typedef struct {
    wchar_t path[MAX_PATH];
} UserPlaylistTrack;

typedef struct {
    wchar_t            id[48];
    wchar_t            name[96];
    UserPlaylistTrack *tracks;
    int                trackCount;
    int                trackCap;
} UserPlaylist;

void UserPlaylists_Init(void);
void UserPlaylists_Free(void);
BOOL UserPlaylists_Load(const wchar_t *filePath);
BOOL UserPlaylists_Save(const wchar_t *filePath);

int  UserPlaylists_Count(void);
const UserPlaylist* UserPlaylists_Get(int listIndex);
int  UserPlaylists_FindById(const wchar_t *id);

int  UserPlaylists_Create(const wchar_t *name, wchar_t *outId, int outIdMax);
BOOL UserPlaylists_Rename(int listIndex, const wchar_t *newName);
BOOL UserPlaylists_Delete(int listIndex);

BOOL UserPlaylists_ContainsTrack(int listIndex, const wchar_t *trackPath);
BOOL UserPlaylists_AddTrack(int listIndex, const wchar_t *trackPath);
BOOL UserPlaylists_RemoveTrackByPath(int listIndex, const wchar_t *trackPath);
void UserPlaylists_MoveTrack(int listIndex, int fromPos, int toPos);
void UserPlaylists_RemovePathEverywhere(const wchar_t *trackPath);

BOOL UserPlaylists_ParseJsonFile(const wchar_t *filePath, UserPlaylist *outLists, int maxLists, int *outListCount);
void UserPlaylists_FreeParsedArray(UserPlaylist *lists, int count);
int  UserPlaylists_ImportJsonFile(const wchar_t *filePath, BOOL convertMissingToOnline, wchar_t *outFirstPlId, int outIdMax);

BOOL UserPlaylists_ReplaceTrackAt(int listIndex, int trackPos, const wchar_t *newPath);
BOOL UserPlaylists_ReplaceTrackPath(int listIndex, const wchar_t *oldKey, const wchar_t *newPath);

#endif // USER_PLAYLISTS_H
