#ifndef FRIENDS_H
#define FRIENDS_H

#include <winsock2.h>
#include <windows.h>

#define MAX_FRIENDS  32
#define MAX_REQUESTS 16

#define FRIEND_JAM_PREF_ASK           0 // Her Jam Basladiginda Bana Sor
#define FRIEND_JAM_PREF_STREAM        1 // Indirmeden Akistan Cal
#define FRIEND_JAM_PREF_DOWNLOAD_KEEP 2 // Indir ve Kutuphanede Kalsin
#define FRIEND_JAM_PREF_DOWNLOAD_TEMP 3 // Indir ama Jam Bitince Sil

typedef struct {
    wchar_t tag[32];
    wchar_t name[64];
    BOOL    isOnline;
    BOOL    isPlaying;
    wchar_t currentTrack[128];
    DWORD   lastSeenTick;
    int     jamPref; // 0..3 (varsayilan 0)
} FriendItem;

typedef struct {
    wchar_t tag[32];
    wchar_t name[64];
} FriendRequest;

void Friends_Init(void);

void Friends_GetMyTag(wchar_t *buf, int maxLen);
void Friends_GetMyName(wchar_t *buf, int maxLen);
void Friends_SetMyName(const wchar_t *newName);

BOOL Friends_SameUserTag(const wchar_t *tagA, const wchar_t *tagB);
BOOL Friends_IsMyInboxTopic(const char *topic);
void Friends_PublishToPeer(const wchar_t *peerTag, const char *payload);
void Friends_SubscribeMyChannels(void);
void Friends_OnNetworkConnected(void);

int  Friends_GetFriendCount(void);
const FriendItem* Friends_GetFriend(int index);

int  Friends_GetPendingCount(void);
const FriendRequest* Friends_GetPending(int index);

// Kullanici arama / varlik kontrolu (canli PING + kalici REG kaydi)
void Friends_ProbeUser(const wchar_t *targetTag);
BOOL Friends_CheckUserFound(const wchar_t *targetTag);
void Friends_CancelProbe(void);

BOOL Friends_SendRequest(const wchar_t *targetTag);
BOOL Friends_AcceptRequest(const wchar_t *targetTag);
BOOL Friends_RejectRequest(const wchar_t *targetTag);
BOOL Friends_Remove(const wchar_t *targetTag);

BOOL Friends_SetJamPref(const wchar_t *targetTag, int jamPref);
int  Friends_GetJamPref(const wchar_t *targetTag);
void Friends_SetPendingJamPref(const wchar_t *targetTag, int jamPref);

void Friends_SetLocalTrackState(BOOL isPlaying, const wchar_t *trackTitle);

void Friends_RequestAllStatuses(void);
void Friends_NotifyOffline(void);
void Friends_CheckTimeouts(void);

void Friends_HandleNetworkMessage(const char *topic, const char *payload);

#endif // FRIENDS_H
