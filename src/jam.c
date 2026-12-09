#include "jam.h"
#include "friends.h"
#include "network.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    JamState  state;
    char      jamId[64];

    JamMember members[MAX_JAM_MEMBERS];
    int       memberCount;

    wchar_t   lastInvitedTag[32];
    wchar_t   lastInvitedName[64];
    int       outgoingInviteCount;
    DWORD     inviteSentTick;
    wchar_t   lastStateSenderTag[32];

    wchar_t   syncStatus[128];
    BOOL      isDownloading;
    BOOL      isHost;
    wchar_t   missingTrack[256];

    BOOL      hasPendingInvite;
    char      pendingJamId[64];
    wchar_t   pendingTag[32];
    wchar_t   pendingName[64];
    DWORD     pendingTick;

    JamRemoteSync pendingRemoteSync;
    wchar_t       askTargets[8][32];
    int           askTargetCount;

    int           joinRetryCount;
    DWORD         nextJoinRetryTick;
} JamSession;

static JamSession g_jam;

static void SanitizeFieldUtf8(char *s) {
    if (!s) return;
    for (int i = 0; s[i]; i++) {
        if (s[i] == '|' || s[i] == '\r' || s[i] == '\n') s[i] = '-';
    }
}

static void GenerateRoomCode(char *outLower, int maxLen) {
    static const char kAlphabet[] = "abcdefghjklmnpqrstuvwxyz23456789"; // 32 net karakter (0/o/1/i yok)
    static DWORD s_rng = 0;
    if (!outLower || maxLen < 7) return;
    LARGE_INTEGER perf = {0};
    QueryPerformanceCounter(&perf);
    s_rng ^= GetTickCount() ^ GetCurrentProcessId() ^ (DWORD)perf.LowPart ^ ((DWORD)perf.HighPart << 7);
    if (s_rng == 0) s_rng = 0x5A17C39Du;
    for (int i = 0; i < 6; i++) {
        s_rng ^= s_rng << 13;
        s_rng ^= s_rng >> 17;
        s_rng ^= s_rng << 5;
        outLower[i] = kAlphabet[s_rng & 31u];
    }
    outLower[6] = '\0';
}

BOOL Jam_NormalizeRoomCode(const wchar_t *rawInput, char *outId, int maxLen) {
    if (!outId || maxLen <= 0) return FALSE;
    outId[0] = '\0';
    if (!rawInput || !rawInput[0]) return FALSE;

    int outLen = 0;
    int limit = maxLen - 1;
    if (limit > 32) limit = 32;

    for (int i = 0; rawInput[i] && outLen < limit; i++) {
        wchar_t ch = rawInput[i];
        char mapped = '\0';
        if (ch >= L'a' && ch <= L'z') {
            mapped = (char)ch;
        } else if (ch >= L'A' && ch <= L'Z') {
            mapped = (char)(ch - L'A' + L'a');
        } else if (ch >= L'0' && ch <= L'9') {
            mapped = (char)ch;
        } else if (ch == L'-' || ch == L'_') {
            mapped = (char)ch;
        } else if (ch == 0x00E7 || ch == 0x00C7) {
            mapped = 'c';
        } else if (ch == 0x011F || ch == 0x011E) {
            mapped = 'g';
        } else if (ch == 0x0131 || ch == 0x0130) {
            mapped = 'i';
        } else if (ch == 0x00F6 || ch == 0x00D6) {
            mapped = 'o';
        } else if (ch == 0x015F || ch == 0x015E) {
            mapped = 's';
        } else if (ch == 0x00FC || ch == 0x00DC) {
            mapped = 'u';
        }
        if (mapped != '\0') {
            outId[outLen++] = mapped;
        }
    }
    outId[outLen] = '\0';
    if (outLen < 2) {
        outId[0] = '\0';
        return FALSE;
    }
    return TRUE;
}

static void FormatRoomTopic(const char *jamId, char *outTopic, int maxLen) {
    if (!outTopic || maxLen <= 0) return;
    if (!jamId || !jamId[0]) {
        outTopic[0] = '\0';
        return;
    }
    snprintf(outTopic, maxLen, "seloplayer/jam/%s", jamId);
}

static void PublishToPeerInbox(const wchar_t *peerTag, const char *payload) {
    if (!peerTag || !peerTag[0] || !payload) return;
    Friends_PublishToPeer(peerTag, payload);
}

static void PublishToRoom(const char *payload) {
    if (!g_jam.jamId[0] || !payload) return;
    char roomTopic[160];
    FormatRoomTopic(g_jam.jamId, roomTopic, sizeof(roomTopic));
    Network_Publish(roomTopic, payload);
}

static int FindMemberIndex(const wchar_t *tag) {
    if (!tag || !tag[0]) return -1;
    for (int i = 0; i < g_jam.memberCount; i++) {
        if (Friends_SameUserTag(g_jam.members[i].tag, tag)) return i;
    }
    return -1;
}

// Yeni uye eklendiyse TRUE, zaten listede varsa FALSE doner
static BOOL UpsertMember(const wchar_t *tag, const wchar_t *name) {
    if (!tag || !tag[0]) return FALSE;
    wchar_t myTag[32] = {0};
    Friends_GetMyTag(myTag, 32);
    if (myTag[0] && Friends_SameUserTag(tag, myTag)) return FALSE;

    int idx = FindMemberIndex(tag);
    if (idx >= 0) {
        wcsncpy(g_jam.members[idx].tag, tag, 31);
        g_jam.members[idx].tag[31] = L'\0';
        if (name && name[0]) {
            wcsncpy(g_jam.members[idx].name, name, 63);
            g_jam.members[idx].name[63] = L'\0';
        }
        return FALSE;
    }
    if (g_jam.memberCount >= MAX_JAM_MEMBERS) return FALSE;
    idx = g_jam.memberCount++;
    wcsncpy(g_jam.members[idx].tag, tag, 31);
    g_jam.members[idx].tag[31] = L'\0';
    wcsncpy(g_jam.members[idx].name, (name && name[0]) ? name : tag, 63);
    g_jam.members[idx].name[63] = L'\0';
    return TRUE;
}

static void RemoveMember(const wchar_t *tag) {
    int idx = FindMemberIndex(tag);
    if (idx < 0) return;
    for (int i = idx; i < g_jam.memberCount - 1; i++) {
        g_jam.members[i] = g_jam.members[i + 1];
    }
    g_jam.memberCount--;
    if (_wcsicmp(g_jam.lastStateSenderTag, tag) == 0) {
        g_jam.lastStateSenderTag[0] = L'\0';
    }
}

static void EnqueueAskTarget(const wchar_t *targetTag) {
    if (!targetTag || !targetTag[0]) return;
    for (int i = 0; i < g_jam.askTargetCount; i++) {
        if (_wcsicmp(g_jam.askTargets[i], targetTag) == 0) return;
    }
    if (g_jam.askTargetCount < 8) {
        wcsncpy(g_jam.askTargets[g_jam.askTargetCount], targetTag, 31);
        g_jam.askTargets[g_jam.askTargetCount][31] = L'\0';
        g_jam.askTargetCount++;
    }
}

static void ResetRoomInternal(BOOL unsubRoom) {
    if (unsubRoom && g_jam.jamId[0]) {
        char roomTopic[160];
        FormatRoomTopic(g_jam.jamId, roomTopic, sizeof(roomTopic));
        Network_Unsubscribe(roomTopic);
    }
    g_jam.state = JAM_STATE_NONE;
    g_jam.jamId[0] = '\0';
    g_jam.memberCount = 0;
    g_jam.lastInvitedTag[0] = L'\0';
    g_jam.lastInvitedName[0] = L'\0';
    g_jam.outgoingInviteCount = 0;
    g_jam.lastStateSenderTag[0] = L'\0';
    g_jam.syncStatus[0] = L'\0';
    g_jam.isDownloading = FALSE;
    g_jam.isHost = FALSE;
    g_jam.missingTrack[0] = L'\0';
    g_jam.pendingRemoteSync.valid = FALSE;
    g_jam.askTargetCount = 0;
    g_jam.joinRetryCount = 0;
    g_jam.nextJoinRetryTick = 0;
}

void Jam_Init(void) {
    memset(&g_jam, 0, sizeof(g_jam));
}

JamState Jam_GetState(void) {
    Jam_CheckTimeouts();
    return g_jam.state;
}

BOOL Jam_IsActive(void) {
    return (Jam_GetState() == JAM_STATE_ACTIVE);
}

BOOL Jam_IsHost(void) {
    return (Jam_IsActive() && g_jam.isHost);
}

const char* Jam_GetRoomId(void) {
    return g_jam.jamId;
}

void Jam_GetRoomDisplayCode(wchar_t *outBuf, int maxLen) {
    if (!outBuf || maxLen <= 0) return;
    int i = 0;
    for (; g_jam.jamId[i] && i < maxLen - 1; i++) {
        char c = g_jam.jamId[i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        outBuf[i] = (wchar_t)(unsigned char)c;
    }
    outBuf[i] = L'\0';
}

static void BuildMyIdentityUtf8(char *uMyTag, int tagMax, char *uMyName, int nameMax) {
    wchar_t myTag[32] = {0};
    wchar_t myName[64] = {0};
    Friends_GetMyTag(myTag, 32);
    Friends_GetMyName(myName, 64);
    WideCharToMultiByte(CP_UTF8, 0, myTag, -1, uMyTag, tagMax - 1, NULL, NULL);
    uMyTag[tagMax - 1] = '\0';
    WideCharToMultiByte(CP_UTF8, 0, myName, -1, uMyName, nameMax - 1, NULL, NULL);
    uMyName[nameMax - 1] = '\0';
    SanitizeFieldUtf8(uMyTag);
    SanitizeFieldUtf8(uMyName);
}

static void AnnounceRoomMembership(BOOL includeAsk) {
    if (g_jam.state == JAM_STATE_NONE || !g_jam.jamId[0]) return;
    char roomTopic[160];
    FormatRoomTopic(g_jam.jamId, roomTopic, sizeof(roomTopic));
    Network_Subscribe(roomTopic);

    char uMyTag[128] = {0}, uMyName[128] = {0};
    BuildMyIdentityUtf8(uMyTag, sizeof(uMyTag), uMyName, sizeof(uMyName));

    char joinPayload[320];
    snprintf(joinPayload, sizeof(joinPayload), "JAM_JOIN|%s|%s|%s", uMyTag, uMyName, g_jam.jamId);
    Network_Publish(roomTopic, joinPayload);

    if (includeAsk && !g_jam.isHost && !g_jam.isDownloading) {
        char askPayload[256];
        snprintf(askPayload, sizeof(askPayload), "JAM_ASK|%s|%s", uMyTag, g_jam.jamId);
        Network_Publish(roomTopic, askPayload);
    }
}

void Jam_OnNetworkConnected(void) {
    if (g_jam.state == JAM_STATE_NONE || !g_jam.jamId[0]) return;
    AnnounceRoomMembership(!g_jam.isHost);
}

void Jam_CheckTimeouts(void) {
    DWORD now = GetTickCount();
    if (g_jam.state == JAM_STATE_INVITING) {
        if (now - g_jam.inviteSentTick > 180000) {
            ResetRoomInternal(TRUE);
        }
    }
    if (g_jam.hasPendingInvite) {
        if (now - g_jam.pendingTick > 180000) {
            g_jam.hasPendingInvite = FALSE;
        }
    }
    if (g_jam.state == JAM_STATE_ACTIVE && !g_jam.isHost && g_jam.memberCount == 0 &&
        g_jam.joinRetryCount > 0 && g_jam.jamId[0]) {
        if ((int)(now - g_jam.nextJoinRetryTick) >= 0) {
            g_jam.joinRetryCount--;
            g_jam.nextJoinRetryTick = now + 1100;
            AnnounceRoomMembership(TRUE);
        }
    }
}

int Jam_GetMemberCount(void) {
    return g_jam.memberCount;
}

BOOL Jam_IsFriendInJam(const wchar_t *friendTag) {
    if (g_jam.state == JAM_STATE_NONE || !friendTag || !friendTag[0]) return FALSE;
    if (FindMemberIndex(friendTag) >= 0) return TRUE;
    if (g_jam.state == JAM_STATE_INVITING && Friends_SameUserTag(g_jam.lastInvitedTag, friendTag)) return TRUE;
    return FALSE;
}

void Jam_FormatBannerHeadline(wchar_t *buf, int maxLen) {
    if (!buf || maxLen <= 0) return;
    wchar_t codeW[40] = {0};
    Jam_GetRoomDisplayCode(codeW, 40);

    if (g_jam.state == JAM_STATE_INVITING) {
        if (g_jam.outgoingInviteCount > 1) {
            _snwprintf(buf, maxLen - 1, L"JAM [%s] KURULUYOR  •  %d kişiye davet gönderildi", codeW, g_jam.outgoingInviteCount);
        } else {
            _snwprintf(buf, maxLen - 1, L"JAM [%s] DAVETİ BEKLENİYOR  •  %s", codeW,
                       g_jam.lastInvitedName[0] ? g_jam.lastInvitedName : g_jam.lastInvitedTag);
        }
        buf[maxLen - 1] = L'\0';
        return;
    }

    int totalPeople = g_jam.memberCount + 1; // Sen + katilimcilar
    wchar_t names[192] = L"Sen";
    int showMax = (g_jam.memberCount < 3) ? g_jam.memberCount : 3;
    for (int i = 0; i < showMax; i++) {
        wcsncat(names, L", ", 191 - wcslen(names));
        const wchar_t *nm = g_jam.members[i].name[0] ? g_jam.members[i].name : g_jam.members[i].tag;
        wcsncat(names, nm, 191 - wcslen(names));
    }
    if (g_jam.memberCount > 3) {
        wchar_t extra[32];
        _snwprintf(extra, 31, L" +%d", g_jam.memberCount - 3);
        extra[31] = L'\0';
        wcsncat(names, extra, 191 - wcslen(names));
    }
    _snwprintf(buf, maxLen - 1, L"CANLI JAM [%s] (%d Kişi)  •  %s", codeW, totalPeople, names);
    buf[maxLen - 1] = L'\0';
}

void Jam_SetSyncStatus(const wchar_t *statusText, BOOL isDownloading, const wchar_t *missingTrack) {
    if (statusText) {
        wcsncpy(g_jam.syncStatus, statusText, 127);
        g_jam.syncStatus[127] = L'\0';
    } else {
        g_jam.syncStatus[0] = L'\0';
    }
    g_jam.isDownloading = isDownloading;
    if (missingTrack && missingTrack[0]) {
        wcsncpy(g_jam.missingTrack, missingTrack, 255);
        g_jam.missingTrack[255] = L'\0';
    } else {
        g_jam.missingTrack[0] = L'\0';
    }
}

void Jam_GetSyncStatus(wchar_t *buf, int maxLen) {
    if (!buf || maxLen <= 0) return;
    if (g_jam.state == JAM_STATE_INVITING) {
        wcsncpy(buf, L"Davet gönderildi • Katılımcıların kabul etmesi bekleniyor...", maxLen - 1);
    } else if (g_jam.syncStatus[0]) {
        wcsncpy(buf, g_jam.syncStatus, maxLen - 1);
    } else {
        wcsncpy(buf, L"Canlı milisaniye senkronizasyonu aktif", maxLen - 1);
    }
    buf[maxLen - 1] = L'\0';
}

BOOL Jam_IsDownloadingTrack(void) {
    return g_jam.isDownloading;
}

void Jam_GetMissingTrack(wchar_t *buf, int maxLen) {
    if (buf && maxLen > 0) {
        wcsncpy(buf, g_jam.missingTrack, maxLen - 1);
        buf[maxLen - 1] = L'\0';
    }
}

BOOL Jam_HasPendingInvite(void) {
    Jam_CheckTimeouts();
    return g_jam.hasPendingInvite;
}

void Jam_GetPendingInviteInfo(wchar_t *nameBuf, wchar_t *tagBuf) {
    if (nameBuf) {
        wcsncpy(nameBuf, g_jam.pendingName, 63);
        nameBuf[63] = L'\0';
    }
    if (tagBuf) {
        wcsncpy(tagBuf, g_jam.pendingTag, 31);
        tagBuf[31] = L'\0';
    }
}

void Jam_CreateRoom(void) {
    if (g_jam.state != JAM_STATE_NONE && g_jam.jamId[0]) {
        return; // Zaten bir odadayiz
    }

    ResetRoomInternal(FALSE);
    GenerateRoomCode(g_jam.jamId, sizeof(g_jam.jamId));
    g_jam.state = JAM_STATE_ACTIVE;
    g_jam.isHost = TRUE;
    g_jam.memberCount = 0;

    wchar_t codeW[40] = {0};
    Jam_GetRoomDisplayCode(codeW, 40);
    _snwprintf(g_jam.syncStatus, 127, L"Oda oluşturuldu (%s) • Kodu arkadaşınla paylaş", codeW);
    g_jam.syncStatus[127] = L'\0';

    AnnounceRoomMembership(FALSE);
}

BOOL Jam_JoinRoomByCode(const wchar_t *rawCode) {
    char normId[64] = {0};
    if (!Jam_NormalizeRoomCode(rawCode, normId, sizeof(normId))) {
        return FALSE;
    }

    if (g_jam.state != JAM_STATE_NONE && strcmp(g_jam.jamId, normId) == 0) {
        g_jam.joinRetryCount = 2;
        g_jam.nextJoinRetryTick = GetTickCount() + 900;
        AnnounceRoomMembership(TRUE);
        return TRUE;
    }

    if (g_jam.state != JAM_STATE_NONE) {
        Jam_Leave();
    }

    ResetRoomInternal(FALSE);
    strncpy(g_jam.jamId, normId, sizeof(g_jam.jamId) - 1);
    g_jam.jamId[sizeof(g_jam.jamId) - 1] = '\0';
    g_jam.state = JAM_STATE_ACTIVE;
    g_jam.isHost = FALSE;
    g_jam.memberCount = 0;
    g_jam.hasPendingInvite = FALSE;
    g_jam.joinRetryCount = 2;
    g_jam.nextJoinRetryTick = GetTickCount() + 900;

    wchar_t codeW[40] = {0};
    Jam_GetRoomDisplayCode(codeW, 40);
    _snwprintf(g_jam.syncStatus, 127, L"%s odasına bağlanılıyor...", codeW);
    g_jam.syncStatus[127] = L'\0';

    AnnounceRoomMembership(TRUE);
    return TRUE;
}

void Jam_InviteFriend(const wchar_t *friendTag, const wchar_t *friendName) {
    if (!friendTag || !friendTag[0]) return;
    if (FindMemberIndex(friendTag) >= 0) return; // Zaten odada!

    wchar_t myTag[32] = {0};
    Friends_GetMyTag(myTag, 32);
    if (_wcsicmp(friendTag, myTag) == 0) return;

    char uMyTag[128] = {0};
    char uMyName[128] = {0};
    BuildMyIdentityUtf8(uMyTag, sizeof(uMyTag), uMyName, sizeof(uMyName));

    // Henuz oda yoksa kodlu yeni oda ac ve abone ol; aktif/bekleyen oda varsa MEVCUT ODAYA ek davet gonder!
    if (g_jam.state == JAM_STATE_NONE || !g_jam.jamId[0]) {
        ResetRoomInternal(FALSE);
        GenerateRoomCode(g_jam.jamId, sizeof(g_jam.jamId));
        g_jam.state = JAM_STATE_INVITING;
        g_jam.isHost = TRUE;

        char roomTopic[160];
        FormatRoomTopic(g_jam.jamId, roomTopic, sizeof(roomTopic));
        Network_Subscribe(roomTopic);
    }

    g_jam.inviteSentTick = GetTickCount();
    g_jam.outgoingInviteCount++;
    wcsncpy(g_jam.lastInvitedTag, friendTag, 31);
    g_jam.lastInvitedTag[31] = L'\0';
    wcsncpy(g_jam.lastInvitedName, (friendName && friendName[0]) ? friendName : friendTag, 63);
    g_jam.lastInvitedName[63] = L'\0';

    if (g_jam.state == JAM_STATE_INVITING) {
        Jam_SetSyncStatus(L"Davet gönderildi • Katılımcıların kabul etmesi bekleniyor...", FALSE, NULL);
    } else if (!g_jam.isDownloading) {
        wchar_t msg[128];
        _snwprintf(msg, 127, L"%s odaya davet edildi • Canlı senkron aktif", g_jam.lastInvitedName);
        msg[127] = L'\0';
        Jam_SetSyncStatus(msg, FALSE, NULL);
    }

    char payload[320];
    snprintf(payload, sizeof(payload), "JAM_INV|%s|%s|%s", uMyTag, uMyName, g_jam.jamId);
    PublishToPeerInbox(friendTag, payload);
}

void Jam_AcceptInvite(void) {
    if (!g_jam.hasPendingInvite) return;

    char targetJamId[64] = {0};
    wchar_t inviterTag[32] = {0};
    wchar_t inviterName[64] = {0};
    strncpy(targetJamId, g_jam.pendingJamId, 63);
    wcsncpy(inviterTag, g_jam.pendingTag, 31);
    wcsncpy(inviterName, g_jam.pendingName[0] ? g_jam.pendingName : g_jam.pendingTag, 63);
    g_jam.hasPendingInvite = FALSE;

    // Baska bir odadaysak once ondan temizce cik
    if (g_jam.state != JAM_STATE_NONE && strcmp(g_jam.jamId, targetJamId) != 0) {
        Jam_Leave();
    }

    g_jam.state = JAM_STATE_ACTIVE;
    g_jam.isHost = FALSE;
    strncpy(g_jam.jamId, targetJamId, sizeof(g_jam.jamId) - 1);
    UpsertMember(inviterTag, inviterName);
    wcsncpy(g_jam.lastStateSenderTag, inviterTag, 31);

    char roomTopic[160];
    FormatRoomTopic(g_jam.jamId, roomTopic, sizeof(roomTopic));
    Network_Subscribe(roomTopic);

    Jam_SetSyncStatus(L"Odaya bağlanıldı • Canlı yayın senkronize ediliyor...", FALSE, NULL);

    wchar_t myTag[32] = {0};
    wchar_t myName[64] = {0};
    Friends_GetMyTag(myTag, 32);
    Friends_GetMyName(myName, 64);
    char uMyTag[128] = {0};
    char uMyName[128] = {0};
    WideCharToMultiByte(CP_UTF8, 0, myTag, -1, uMyTag, 127, NULL, NULL);
    WideCharToMultiByte(CP_UTF8, 0, myName, -1, uMyName, 127, NULL, NULL);
    SanitizeFieldUtf8(uMyTag);
    SanitizeFieldUtf8(uMyName);

    // Hem oda konusuna (tum uyeler gorsun) hem davet edenin kutusuna gonder
    char joinPayload[320];
    snprintf(joinPayload, sizeof(joinPayload), "JAM_JOIN|%s|%s|%s", uMyTag, uMyName, g_jam.jamId);
    PublishToPeerInbox(inviterTag, joinPayload);
    PublishToRoom(joinPayload);

    char askPayload[256];
    snprintf(askPayload, sizeof(askPayload), "JAM_ASK|%s|%s", uMyTag, g_jam.jamId);
    PublishToPeerInbox(inviterTag, askPayload);
    PublishToRoom(askPayload);
}

void Jam_RejectInvite(void) {
    if (!g_jam.hasPendingInvite) return;

    wchar_t myTag[32] = {0};
    Friends_GetMyTag(myTag, 32);
    char uMyTag[128] = {0};
    WideCharToMultiByte(CP_UTF8, 0, myTag, -1, uMyTag, 127, NULL, NULL);
    SanitizeFieldUtf8(uMyTag);

    char payload[256];
    snprintf(payload, sizeof(payload), "JAM_REJ|%s|%s", uMyTag, g_jam.pendingJamId);
    PublishToPeerInbox(g_jam.pendingTag, payload);

    g_jam.hasPendingInvite = FALSE;
}

void Jam_Leave(void) {
    if (g_jam.state == JAM_STATE_NONE) return;

    wchar_t myTag[32] = {0};
    Friends_GetMyTag(myTag, 32);
    char uMyTag[128] = {0};
    WideCharToMultiByte(CP_UTF8, 0, myTag, -1, uMyTag, 127, NULL, NULL);
    SanitizeFieldUtf8(uMyTag);

    char payload[256];
    snprintf(payload, sizeof(payload), "JAM_LEAVE|%s|%s", uMyTag, g_jam.jamId);
    PublishToRoom(payload);
    for (int i = 0; i < g_jam.memberCount; i++) {
        PublishToPeerInbox(g_jam.members[i].tag, payload);
    }
    if (g_jam.state == JAM_STATE_INVITING && g_jam.lastInvitedTag[0]) {
        PublishToPeerInbox(g_jam.lastInvitedTag, payload);
    }

    ResetRoomInternal(TRUE);
}

static void BuildStatePayload(char *outPayload, int maxLen, BOOL isPlaying, const wchar_t *trackTitle, const wchar_t *ytId, int posMs) {
    wchar_t myTag[32] = {0};
    Friends_GetMyTag(myTag, 32);
    char uMyTag[128] = {0};
    WideCharToMultiByte(CP_UTF8, 0, myTag, -1, uMyTag, 127, NULL, NULL);
    SanitizeFieldUtf8(uMyTag);

    char uYtId[32] = {0};
    if (ytId && ytId[0]) {
        WideCharToMultiByte(CP_UTF8, 0, ytId, -1, uYtId, 31, NULL, NULL);
        SanitizeFieldUtf8(uYtId);
    }

    char uTrack[320] = {0};
    if (trackTitle && trackTitle[0]) {
        WideCharToMultiByte(CP_UTF8, 0, trackTitle, -1, uTrack, 319, NULL, NULL);
        SanitizeFieldUtf8(uTrack);
    }

    snprintf(outPayload, maxLen, "JAM_STATE|%s|%s|%d|%d|%s|%s",
             uMyTag, g_jam.jamId, isPlaying ? 1 : 0, posMs < 0 ? 0 : posMs, uYtId, uTrack);
}

void Jam_BroadcastState(BOOL isPlaying, const wchar_t *trackTitle, const wchar_t *ytId, int posMs) {
    if (g_jam.state == JAM_STATE_NONE || !g_jam.jamId[0]) return;
    char payload[640];
    BuildStatePayload(payload, sizeof(payload), isPlaying, trackTitle, ytId, posMs);
    PublishToRoom(payload);
    for (int i = 0; i < g_jam.memberCount; i++) {
        PublishToPeerInbox(g_jam.members[i].tag, payload);
    }
}

void Jam_SendStateToPeer(const wchar_t *targetTag, BOOL isPlaying, const wchar_t *trackTitle, const wchar_t *ytId, int posMs) {
    if (g_jam.state == JAM_STATE_NONE || !g_jam.jamId[0] || !targetTag || !targetTag[0]) return;
    char payload[640];
    BuildStatePayload(payload, sizeof(payload), isPlaying, trackTitle, ytId, posMs);
    PublishToPeerInbox(targetTag, payload);
    PublishToRoom(payload);
}

static void BroadcastPosFlag(int playFlag, int posMs) {
    if (g_jam.state == JAM_STATE_NONE || !g_jam.jamId[0]) return;

    wchar_t myTag[32] = {0};
    Friends_GetMyTag(myTag, 32);
    char uMyTag[128] = {0};
    WideCharToMultiByte(CP_UTF8, 0, myTag, -1, uMyTag, 127, NULL, NULL);
    SanitizeFieldUtf8(uMyTag);

    char payload[256];
    snprintf(payload, sizeof(payload), "JAM_POS|%s|%s|%d|%d",
             uMyTag, g_jam.jamId, playFlag, posMs < 0 ? 0 : posMs);
    PublishToRoom(payload);
    for (int i = 0; i < g_jam.memberCount; i++) {
        PublishToPeerInbox(g_jam.members[i].tag, payload);
    }
}

void Jam_BroadcastPause(int posMs) {
    BroadcastPosFlag(0, posMs);
}

void Jam_BroadcastResume(int posMs) {
    BroadcastPosFlag(1, posMs);
}

void Jam_BroadcastSeek(int posMs) {
    BroadcastPosFlag(-1, posMs);
}

void Jam_RequestPartnerStateNow(void) {
    if (g_jam.state == JAM_STATE_NONE || !g_jam.jamId[0]) return;

    wchar_t myTag[32] = {0};
    Friends_GetMyTag(myTag, 32);
    char uMyTag[128] = {0};
    WideCharToMultiByte(CP_UTF8, 0, myTag, -1, uMyTag, 127, NULL, NULL);
    SanitizeFieldUtf8(uMyTag);

    char payload[256];
    snprintf(payload, sizeof(payload), "JAM_ASK|%s|%s", uMyTag, g_jam.jamId);

    // Hem oda konusuna hem son aktif uyeye/uyelere sor (cift kanal guvencesi)
    if (g_jam.lastStateSenderTag[0] && FindMemberIndex(g_jam.lastStateSenderTag) >= 0) {
        PublishToPeerInbox(g_jam.lastStateSenderTag, payload);
    } else if (g_jam.memberCount > 0) {
        PublishToPeerInbox(g_jam.members[0].tag, payload);
    }
    PublishToRoom(payload);
}

BOOL Jam_PollRemoteSync(JamRemoteSync *outSync) {
    if (!g_jam.pendingRemoteSync.valid || !outSync) return FALSE;
    *outSync = g_jam.pendingRemoteSync;
    g_jam.pendingRemoteSync.valid = FALSE;
    return TRUE;
}

BOOL Jam_PollStateRequestTarget(wchar_t *outTargetTag, int maxLen) {
    if (g_jam.askTargetCount <= 0 || !outTargetTag || maxLen <= 0) return FALSE;
    wcsncpy(outTargetTag, g_jam.askTargets[0], maxLen - 1);
    outTargetTag[maxLen - 1] = L'\0';
    for (int i = 0; i < g_jam.askTargetCount - 1; i++) {
        wcscpy(g_jam.askTargets[i], g_jam.askTargets[i + 1]);
    }
    g_jam.askTargetCount--;
    return TRUE;
}

static BOOL NextPipeToken(const char **cursor, char *out, int maxOut) {
    if (!cursor || !*cursor || !out || maxOut <= 0) return FALSE;
    const char *start = *cursor;
    const char *bar = strchr(start, '|');
    if (bar) {
        int len = (int)(bar - start);
        if (len >= maxOut) len = maxOut - 1;
        memcpy(out, start, len);
        out[len] = '\0';
        *cursor = bar + 1;
    } else {
        strncpy(out, start, maxOut - 1);
        out[maxOut - 1] = '\0';
        *cursor = NULL;
    }
    return TRUE;
}

void Jam_HandleNetworkMessage(const char *topic, const char *payload) {
    if (!topic || !payload) return;

    wchar_t myTag[32] = {0};
    wchar_t myName[64] = {0};
    Friends_GetMyTag(myTag, 32);
    Friends_GetMyName(myName, 64);

    char roomTopic[160] = {0};
    if (g_jam.jamId[0]) {
        FormatRoomTopic(g_jam.jamId, roomTopic, sizeof(roomTopic));
    }

    BOOL isInbox = Friends_IsMyInboxTopic(topic);
    BOOL isRoom  = (roomTopic[0] && _stricmp(topic, roomTopic) == 0);
    if (!isInbox && !isRoom) return;

    // 1. JAM_INV|fromTag|fromName|jamId (yalnizca gelen kutusu)
    if (isInbox && strncmp(payload, "JAM_INV|", 8) == 0) {
        const char *cur = payload + 8;
        char fTag[64] = {0}, fName[64] = {0}, jamId[64] = {0};
        if (NextPipeToken(&cur, fTag, sizeof(fTag)) &&
            NextPipeToken(&cur, fName, sizeof(fName)) &&
            cur != NULL) {
            strncpy(jamId, cur, sizeof(jamId) - 1);
            wchar_t wTag[32] = {0};
            MultiByteToWideChar(CP_UTF8, 0, fTag, -1, wTag, 31);
            if (!wTag[0] || !jamId[0] || Friends_SameUserTag(wTag, myTag)) return;
            // Zaten bu odadaysak tekrar bildirim cikarma
            if (g_jam.state != JAM_STATE_NONE && strcmp(g_jam.jamId, jamId) == 0) return;

            g_jam.hasPendingInvite = TRUE;
            g_jam.pendingTick = GetTickCount();
            strncpy(g_jam.pendingJamId, jamId, 63);
            wcsncpy(g_jam.pendingTag, wTag, 31);
            MultiByteToWideChar(CP_UTF8, 0, fName, -1, g_jam.pendingName, 63);
        }
        return;
    }

    // 2. JAM_JOIN|fromTag|fromName|jamId
    if (strncmp(payload, "JAM_JOIN|", 9) == 0) {
        const char *cur = payload + 9;
        char fTag[64] = {0}, fName[64] = {0}, jamId[64] = {0};
        if (NextPipeToken(&cur, fTag, sizeof(fTag)) &&
            NextPipeToken(&cur, fName, sizeof(fName)) &&
            cur != NULL) {
            strncpy(jamId, cur, sizeof(jamId) - 1);
            if (g_jam.state == JAM_STATE_NONE || strcmp(g_jam.jamId, jamId) != 0) return;

            wchar_t wTag[32] = {0}, wName[64] = {0};
            MultiByteToWideChar(CP_UTF8, 0, fTag, -1, wTag, 31);
            MultiByteToWideChar(CP_UTF8, 0, fName, -1, wName, 63);
            if (!wTag[0] || Friends_SameUserTag(wTag, myTag)) return;

            BOOL isNew = UpsertMember(wTag, wName);
            g_jam.state = JAM_STATE_ACTIVE;
            if (g_jam.outgoingInviteCount > 0) g_jam.outgoingInviteCount--;

            if (!g_jam.isDownloading) {
                Jam_SetSyncStatus(L"Canlı milisaniye senkronizasyonu aktif", FALSE, NULL);
            }
            if (isNew) {
                // Yeni katilan kisiye kendimizi tanit (odadaki TUM katilimcilari gormesi icin)
                char uMyTag[128] = {0}, uMyName[128] = {0};
                WideCharToMultiByte(CP_UTF8, 0, myTag, -1, uMyTag, 127, NULL, NULL);
                WideCharToMultiByte(CP_UTF8, 0, myName, -1, uMyName, 127, NULL, NULL);
                SanitizeFieldUtf8(uMyTag);
                SanitizeFieldUtf8(uMyName);
                char herePayload[320];
                snprintf(herePayload, sizeof(herePayload), "JAM_HERE|%s|%s|%s", uMyTag, uMyName, g_jam.jamId);
                PublishToPeerInbox(wTag, herePayload);
                PublishToRoom(herePayload);
            }
            // Calan bir sarkimiz varsa yeni katilana / yeniden baglanana anlik konumu tekil gonder
            if (!g_jam.isDownloading) {
                EnqueueAskTarget(wTag);
            }
        }
        return;
    }

    // 3. JAM_HERE|fromTag|fromName|jamId (odadaki mevcut uyelerin kendisini tanitmasi)
    if (strncmp(payload, "JAM_HERE|", 9) == 0) {
        const char *cur = payload + 9;
        char fTag[64] = {0}, fName[64] = {0}, jamId[64] = {0};
        if (NextPipeToken(&cur, fTag, sizeof(fTag)) &&
            NextPipeToken(&cur, fName, sizeof(fName)) &&
            cur != NULL) {
            strncpy(jamId, cur, sizeof(jamId) - 1);
            if (g_jam.state == JAM_STATE_NONE || strcmp(g_jam.jamId, jamId) != 0) return;

            wchar_t wTag[32] = {0}, wName[64] = {0};
            MultiByteToWideChar(CP_UTF8, 0, fTag, -1, wTag, 31);
            MultiByteToWideChar(CP_UTF8, 0, fName, -1, wName, 63);
            if (!wTag[0] || Friends_SameUserTag(wTag, myTag)) return;

            if (UpsertMember(wTag, wName) && !g_jam.isDownloading && !g_jam.lastStateSenderTag[0]) {
                Jam_SetSyncStatus(L"Odaya bağlanıldı • Canlı senkron hazır", FALSE, NULL);
            }
            g_jam.state = JAM_STATE_ACTIVE;
        }
        return;
    }

    // 4. JAM_REJ|fromTag|jamId
    if (strncmp(payload, "JAM_REJ|", 8) == 0) {
        const char *cur = payload + 8;
        char fTag[64] = {0};
        if (NextPipeToken(&cur, fTag, sizeof(fTag)) && cur != NULL) {
            if (g_jam.state != JAM_STATE_NONE && strcmp(g_jam.jamId, cur) == 0) {
                if (g_jam.outgoingInviteCount > 0) g_jam.outgoingInviteCount--;
                if (g_jam.memberCount == 0 && g_jam.outgoingInviteCount == 0 &&
                    (g_jam.state == JAM_STATE_INVITING || !g_jam.isHost)) {
                    ResetRoomInternal(TRUE);
                }
            }
        }
        return;
    }

    // 5. JAM_LEAVE|fromTag|jamId
    if (strncmp(payload, "JAM_LEAVE|", 10) == 0) {
        const char *cur = payload + 10;
        char fTag[64] = {0};
        if (NextPipeToken(&cur, fTag, sizeof(fTag)) && cur != NULL) {
            if (g_jam.state != JAM_STATE_NONE && strcmp(g_jam.jamId, cur) == 0) {
                wchar_t wTag[32] = {0};
                MultiByteToWideChar(CP_UTF8, 0, fTag, -1, wTag, 31);
                if (!wTag[0] || Friends_SameUserTag(wTag, myTag)) return;

                RemoveMember(wTag);
                // Misafir odada yalniz kalirsa otomatik cikar; kurucu odasini koduyla acik tutar
                if (g_jam.memberCount == 0 && g_jam.outgoingInviteCount == 0 && !g_jam.isHost) {
                    ResetRoomInternal(TRUE);
                } else if (g_jam.memberCount == 0 && g_jam.isHost && !g_jam.isDownloading) {
                    wchar_t codeW[40] = {0};
                    Jam_GetRoomDisplayCode(codeW, 40);
                    _snwprintf(g_jam.syncStatus, 127, L"Katılımcı ayrıldı • Oda (%s) açık, kodla katılınabilir", codeW);
                    g_jam.syncStatus[127] = L'\0';
                }
            }
        }
        return;
    }

    // 6. JAM_ASK|fromTag|jamId
    if (strncmp(payload, "JAM_ASK|", 8) == 0) {
        const char *cur = payload + 8;
        char fTag[64] = {0};
        if (NextPipeToken(&cur, fTag, sizeof(fTag)) && cur != NULL) {
            if (g_jam.state != JAM_STATE_NONE && strcmp(g_jam.jamId, cur) == 0) {
                wchar_t wTag[32] = {0};
                MultiByteToWideChar(CP_UTF8, 0, fTag, -1, wTag, 31);
                if (!wTag[0] || Friends_SameUserTag(wTag, myTag)) return;
                UpsertMember(wTag, NULL);
                g_jam.state = JAM_STATE_ACTIVE;
                if (!g_jam.isDownloading) {
                    EnqueueAskTarget(wTag);
                }
            }
        }
        return;
    }

    // 7. JAM_STATE|fromTag|jamId|isPlaying|posMs|ytId|trackTitle
    if (strncmp(payload, "JAM_STATE|", 10) == 0) {
        const char *cur = payload + 10;
        char fTag[64] = {0}, jamId[64] = {0}, sPlay[16] = {0}, sPos[24] = {0}, sYt[32] = {0};
        if (NextPipeToken(&cur, fTag, sizeof(fTag)) &&
            NextPipeToken(&cur, jamId, sizeof(jamId)) &&
            NextPipeToken(&cur, sPlay, sizeof(sPlay)) &&
            NextPipeToken(&cur, sPos, sizeof(sPos)) &&
            NextPipeToken(&cur, sYt, sizeof(sYt))) {
            const char *uTrack = cur ? cur : "";
            if (g_jam.state != JAM_STATE_NONE && strcmp(g_jam.jamId, jamId) == 0) {
                wchar_t wTag[32] = {0};
                MultiByteToWideChar(CP_UTF8, 0, fTag, -1, wTag, 31);
                if (!wTag[0] || Friends_SameUserTag(wTag, myTag)) return;

                UpsertMember(wTag, NULL);
                g_jam.state = JAM_STATE_ACTIVE;
                wcsncpy(g_jam.lastStateSenderTag, wTag, 31);

                JamRemoteSync rs = {0};
                rs.valid = TRUE;
                rs.posOnly = FALSE;
                rs.isPlaying = (atoi(sPlay) != 0);
                rs.playFlag = rs.isPlaying ? 1 : 0;
                rs.posMs = atoi(sPos);
                if (rs.posMs < 0) rs.posMs = 0;
                rs.recvTick = GetTickCount();
                wcsncpy(rs.senderTag, wTag, 31);
                MultiByteToWideChar(CP_UTF8, 0, sYt, -1, rs.ytId, 15);
                MultiByteToWideChar(CP_UTF8, 0, uTrack, -1, rs.trackTitle, 255);
                g_jam.pendingRemoteSync = rs;
            }
        }
        return;
    }

    // 8. JAM_POS|fromTag|jamId|playFlag(-1=seekOnly,0=pause,1=play)|posMs
    if (strncmp(payload, "JAM_POS|", 8) == 0) {
        const char *cur = payload + 8;
        char fTag[64] = {0}, jamId[64] = {0}, sFlag[16] = {0};
        if (NextPipeToken(&cur, fTag, sizeof(fTag)) &&
            NextPipeToken(&cur, jamId, sizeof(jamId)) &&
            NextPipeToken(&cur, sFlag, sizeof(sFlag)) &&
            cur != NULL) {
            if (g_jam.state != JAM_STATE_NONE && strcmp(g_jam.jamId, jamId) == 0) {
                wchar_t wTag[32] = {0};
                MultiByteToWideChar(CP_UTF8, 0, fTag, -1, wTag, 31);
                if (!wTag[0] || Friends_SameUserTag(wTag, myTag)) return;

                UpsertMember(wTag, NULL);
                g_jam.state = JAM_STATE_ACTIVE;
                wcsncpy(g_jam.lastStateSenderTag, wTag, 31);

                int flag = atoi(sFlag);
                JamRemoteSync rs = {0};
                rs.valid = TRUE;
                rs.posOnly = TRUE;
                rs.playFlag = flag;
                rs.isPlaying = (flag == 1);
                rs.posMs = atoi(cur);
                if (rs.posMs < 0) rs.posMs = 0;
                rs.recvTick = GetTickCount();
                wcsncpy(rs.senderTag, wTag, 31);
                g_jam.pendingRemoteSync = rs;
            }
        }
    }
}
