#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "../src/playlist.h"
#include "../src/config.h"
#include "../src/search_history.h"
#include "../src/network.h"
#include "../src/friends.h"
#include "../src/jam.h"
#include "../src/updater.h"
#include "../src/dl_speed.h"
#include "../src/innertube.h"
#include "../src/user_playlists.h"
#include "../src/search.h"
#include "../src/stream_proxy.h"
#include "../src/device_sync.h"

static int g_totalTests = 0;
static int g_failedTests = 0;
static wchar_t g_testDir[MAX_PATH] = {0};

#define ASSERT_TRUE(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "  [FAIL] %s:%d: beklenen kosul saglanamadi -> %s\n", __FILE__, __LINE__, #cond); \
        g_failedTests++; \
        return; \
    } \
} while (0)

#define ASSERT_FALSE(cond) ASSERT_TRUE(!(cond))

#define ASSERT_EQ_INT(expected, actual) do { \
    int _e = (int)(expected); \
    int _a = (int)(actual); \
    if (_e != _a) { \
        fprintf(stderr, "  [FAIL] %s:%d: beklenen=%d, gercek=%d (%s)\n", __FILE__, __LINE__, _e, _a, #actual); \
        g_failedTests++; \
        return; \
    } \
} while (0)

#define ASSERT_EQ_STR(expected, actual) do { \
    const char *_e = (expected); \
    const char *_a = (actual); \
    if (!_e || !_a || strcmp(_e, _a) != 0) { \
        fprintf(stderr, "  [FAIL] %s:%d: beklenen=\"%s\", gercek=\"%s\" (%s)\n", __FILE__, __LINE__, _e ? _e : "(null)", _a ? _a : "(null)", #actual); \
        g_failedTests++; \
        return; \
    } \
} while (0)

#define ASSERT_EQ_WSTR(expected, actual) do { \
    const wchar_t *_e = (expected); \
    const wchar_t *_a = (actual); \
    if (!_e || !_a || wcscmp(_e, _a) != 0) { \
        fprintf(stderr, "  [FAIL] %s:%d: WSTR eslesmedi (%ls != %ls)\n", __FILE__, __LINE__, _e ? _e : L"(null)", _a ? _a : L"(null)"); \
        g_failedTests++; \
        return; \
    } \
} while (0)

#define RUN_TEST(fn) do { \
    int beforeFail = g_failedTests; \
    g_totalTests++; \
    fn(); \
    if (g_failedTests == beforeFail) { \
        printf("  [PASS] %s\n", #fn); \
    } \
} while (0)

static void BuildTestFilePath(const wchar_t *name, wchar_t *outPath, int maxLen) {
    _snwprintf(outPath, maxLen - 1, L"%s\\%s", g_testDir, name);
    outPath[maxLen - 1] = L'\0';
}

static void SetupIsolatedTestEnv(void) {
    wchar_t tmpRoot[MAX_PATH] = {0};
    GetTempPathW(MAX_PATH - 1, tmpRoot);
    _snwprintf(g_testDir, MAX_PATH - 1, L"%saurns_c_tests_%lu", tmpRoot, (unsigned long)GetCurrentProcessId());
    g_testDir[MAX_PATH - 1] = L'\0';
    CreateDirectoryW(g_testDir, NULL);
    SetEnvironmentVariableW(L"APPDATA", g_testDir);
    SetCurrentDirectoryW(g_testDir);
}

static void CleanupDirectoryRecursive(const wchar_t *dirPath) {
    wchar_t pattern[MAX_PATH] = {0};
    _snwprintf(pattern, MAX_PATH - 1, L"%s\\*", dirPath);
    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW(pattern, &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            wchar_t sub[MAX_PATH] = {0};
            _snwprintf(sub, MAX_PATH - 1, L"%s\\%s", dirPath, fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                CleanupDirectoryRecursive(sub);
            } else {
                DeleteFileW(sub);
            }
        } while (FindNextFileW(hFind, &fd));
        FindClose(hFind);
    }
    RemoveDirectoryW(dirPath);
}

static void test_playlist_cleaning_and_matching(void) {
    Playlist_Init();
    Playlist_Clear();

    wchar_t titleBuf[256] = {0};
    Playlist_CleanTitle(L"C:\\Muzik\\tarkan - simarik (Official Video) [dQw4w9WgXcQ].m4a", titleBuf, 256);
    ASSERT_EQ_WSTR(L"Tarkan - Simarik", titleBuf);

    Playlist_CleanTitle(L"C:\\Muzik\\Sezen Aksu - Gulumse _ kanaladi [dQw4w9WgXcQ].mp3", titleBuf, 256);
    ASSERT_EQ_WSTR(L"Sezen Aksu - Gulumse", titleBuf);

    wchar_t ytId[16] = {0};
    Playlist_ExtractYouTubeId(L"C:\\Muzik\\A - B [_9bZkp7q19f0_].opus", ytId, 16);
    ASSERT_EQ_WSTR(L"9bZkp7q19f0", ytId);

    Playlist_ExtractYouTubeId(L"C:\\Muzik\\Tarkan - Dudu (Celebration).mp3", ytId, 16);
    ASSERT_EQ_WSTR(L"", ytId);

    wchar_t artist[128] = {0}, song[128] = {0};
    Playlist_SplitArtistSong(L"Mor ve Ötesi - Bir Derdim Var", artist, 128, song, 128);
    ASSERT_EQ_WSTR(L"Mor ve Ötesi", artist);
    ASSERT_EQ_WSTR(L"Bir Derdim Var", song);

    ASSERT_EQ_INT(0, Playlist_Add(L"C:\\Music\\Sezen Aksu - Gülümse [abcDEF12345].m4a"));
    ASSERT_EQ_INT(1, Playlist_Add(L"C:\\Music\\Taylor Swift - Love Story [xyz98765432].mp3"));
    ASSERT_EQ_INT(2, Playlist_Add(L"C:\\Music\\Tarkan - Dudu.wav"));
    ASSERT_EQ_INT(3, Playlist_Count());

    // Eslesme katmanlari: 1) YouTube ID 2) Turkce katlama 3) Ters Artist/Song 4) Yanlis substring reddi
    ASSERT_EQ_INT(0, Playlist_FindBestMatch(L"Tamamen Baska Baslik", L"abcDEF12345"));
    ASSERT_EQ_INT(0, Playlist_FindBestMatch(L"SEZEN AKSU - GULUMSE (Official Video)", L""));
    ASSERT_EQ_INT(2, Playlist_FindBestMatch(L"Dudu - Tarkan", L""));
    ASSERT_EQ_INT(-1, Playlist_FindBestMatch(L"Storyteller - Unknown", L""));

    ASSERT_TRUE(Playlist_IsSameTrack(0, L"Sezen Aksu - Gulumse", L""));
    ASSERT_FALSE(Playlist_IsSameTrack(0, L"Tarkan - Dudu", L""));
    ASSERT_TRUE(Playlist_MatchesQuery(0, L"gulumse"));
    ASSERT_TRUE(Playlist_MatchesQuery(0, L"gülümse sezen"));
    ASSERT_TRUE(Playlist_MatchesQuery(2, L"dudu tarkan"));
    ASSERT_FALSE(Playlist_MatchesQuery(0, L"sezen dudu"));
    ASSERT_FALSE(Playlist_MatchesQuery(0, L"kuzu"));

    // Move & Remove & Nav
    Playlist_Move(2, 0); // Tarkan -> 0, Sezen -> 1, Taylor -> 2
    const PlaylistItem *it0 = Playlist_Get(0);
    ASSERT_TRUE(it0 != NULL && wcsstr(it0->title, L"Dudu") != NULL);

    ASSERT_EQ_INT(1, Playlist_FindNext(0, 0, 0));
    ASSERT_EQ_INT(-1, Playlist_FindNext(2, 0, 0)); // repeat=0 durur
    ASSERT_EQ_INT(0, Playlist_FindNext(2, 0, 1));  // repeat=1 basa doner
    ASSERT_EQ_INT(2, Playlist_FindNext(2, 0, 2));  // repeat=2 ayni sarki
    ASSERT_EQ_INT(2, Playlist_FindPrev(0));

    int shufNext = Playlist_FindNext(0, 1, 0);
    ASSERT_TRUE(shufNext >= 0 && shufNext < 3 && shufNext != 0);

    Playlist_Remove(1);
    ASSERT_EQ_INT(2, Playlist_Count());
    Playlist_Free();
}

static void test_playlist_smart_import_export(void) {
    Playlist_Init();
    Playlist_Clear();

    Playlist_Add(L"C:\\Music\\Barış Manço - Dağlar Dağlar [abcDEF12345].m4a");
    Playlist_Add(L"C:\\Music\\Sertab Erener - Rengarenk [xYz98765432].mp3");

    wchar_t m3uPath[MAX_PATH] = {0};
    BuildTestFilePath(L"smart_list.m3u8", m3uPath, MAX_PATH);
    ASSERT_TRUE(Playlist_ExportSmart(m3uPath));

    // Sadece ilk parcayi birak, ikinci parca eksik listesinden cikmali
    Playlist_Clear();
    Playlist_Add(L"D:\\Archive\\Daglar Daglar [abcDEF12345].m4a");

    MissingPlaylistTrack missing[8];
    memset(missing, 0, sizeof(missing));
    int missingCount = 0;
    int matched = Playlist_ImportSmart(m3uPath, missing, 8, &missingCount);

    ASSERT_EQ_INT(1, matched);
    ASSERT_EQ_INT(1, missingCount);
    ASSERT_EQ_WSTR(L"xYz98765432", missing[0].ytId);

    // Isimli secili liste disa/ice aktarma (#PLAYLIST: etiketi ve eslesen indeksler)
    Playlist_Clear();
    Playlist_Add(L"C:\\Music\\Barış Manço - Dağlar Dağlar [abcDEF12345].m4a");
    Playlist_Add(L"C:\\Music\\Sertab Erener - Rengarenk [xYz98765432].mp3");
    int subset[1] = { 1 };
    wchar_t namedPath[MAX_PATH] = {0};
    BuildTestFilePath(L"gece.m3u8", namedPath, MAX_PATH);
    ASSERT_TRUE(Playlist_ExportSmartEx(namedPath, L"Gece Yolculuğu", subset, 1));

    wchar_t parsedName[96] = {0};
    int matchedIdx[8] = {0};
    int matchedCnt = 0;
    missingCount = 0;
    int gotNamed = Playlist_ImportSmartEx(namedPath, parsedName, 96, matchedIdx, 8, &matchedCnt, missing, 8, &missingCount);
    ASSERT_EQ_INT(1, gotNamed);
    ASSERT_EQ_INT(0, missingCount);
    ASSERT_EQ_WSTR(L"Gece Yolculuğu", parsedName);
    ASSERT_EQ_INT(1, matchedCnt);
    ASSERT_EQ_INT(1, matchedIdx[0]);

    Playlist_Free();
}

static void test_config_save_and_load_roundtrip(void) {
    wchar_t cfgPath[MAX_PATH] = {0};
    BuildTestFilePath(L"test_config.json", cfgPath, MAX_PATH);
    DeleteFileW(cfgPath);

    AppConfig defCfg;
    Config_Load(&defCfg, cfgPath);
    ASSERT_EQ_INT(80, defCfg.volume);
    ASSERT_EQ_INT(1, defCfg.jamKeepDownloads);

    AppConfig outCfg;
    memset(&outCfg, 0, sizeof(outCfg));
    wcscpy(outCfg.lastFolder, L"C:\\Muzik\\Favoriler");
    outCfg.volume = 67;
    outCfg.shuffle = 1;
    outCfg.repeat = 2;
    outCfg.jamKeepDownloads = 0;
    Config_Save(&outCfg, cfgPath);

    AppConfig inCfg;
    Config_Load(&inCfg, cfgPath);
    ASSERT_EQ_WSTR(L"C:\\Muzik\\Favoriler", inCfg.lastFolder);
    ASSERT_EQ_INT(67, inCfg.volume);
    ASSERT_EQ_INT(1, inCfg.shuffle);
    ASSERT_EQ_INT(2, inCfg.repeat);
    ASSERT_EQ_INT(0, inCfg.jamKeepDownloads);
}

static void test_network_tag_encoding_and_id_extraction(void) {
    char keyW[64] = {0};
    Network_TagToTopicKeyW(L"Şelim#1234", keyW, sizeof(keyW));
    ASSERT_EQ_STR("selim_1234", keyW);

    Network_TagToTopicKeyW(L"ÇİĞDEM ÖZGÜR#0077", keyW, sizeof(keyW));
    ASSERT_EQ_STR("cigdem_ozgur_0077", keyW);

    char keyA[64] = {0};
    Network_TagToTopicKeyA("\xC5\x9E" "elim#1234", keyA, sizeof(keyA));
    ASSERT_EQ_STR("selim_1234", keyA);

    char idW[32] = {0}, idA[32] = {0};
    Network_ExtractTagIdW(L"Selim#4829", idW, sizeof(idW));
    ASSERT_EQ_STR("4829", idW);
    Network_ExtractTagIdA("Kullanici#90125", idA, sizeof(idA));
    ASSERT_EQ_STR("90125", idA);
}

static void test_friends_requests_rename_and_status(void) {
    Friends_Init();

    wchar_t myTag[32] = {0};
    Friends_GetMyTag(myTag, 32);
    ASSERT_TRUE(wcschr(myTag, L'#') != NULL);

    char myId[32] = {0};
    Network_ExtractTagIdW(myTag, myId, sizeof(myId));
    ASSERT_TRUE(strlen(myId) >= 3);

    char myInbox[128] = {0};
    snprintf(myInbox, sizeof(myInbox), "seloplayer/id/%s", myId);
    ASSERT_TRUE(Friends_IsMyInboxTopic(myInbox));
    ASSERT_FALSE(Friends_IsMyInboxTopic("seloplayer/id/00000"));
    ASSERT_FALSE(Friends_IsMyInboxTopic("seloplayer/id/1234/sub"));

    ASSERT_TRUE(Friends_SameUserTag(L"Ali#1234", L"YeniAli#1234"));
    ASSERT_FALSE(Friends_SameUserTag(L"Ali#1234", L"Ali#1235"));

    // Arkadaslik istegi kabul -> yeniden adlandirma -> PONG durum -> BYE -> silme
    Friends_HandleNetworkMessage(myInbox, "REQ|Arkadas#9001|Arkadas");
    ASSERT_EQ_INT(1, Friends_GetPendingCount());
    ASSERT_TRUE(Friends_AcceptRequest(L"Arkadas#9001"));
    ASSERT_EQ_INT(0, Friends_GetPendingCount());
    ASSERT_EQ_INT(1, Friends_GetFriendCount());

    Friends_HandleNetworkMessage(myInbox, "NAME_CHG|YeniArkadas#9001|Yeni Arkadas");
    const FriendItem *f = Friends_GetFriend(0);
    ASSERT_TRUE(f != NULL);
    ASSERT_EQ_WSTR(L"Yeni Arkadas", f->name);

    Friends_HandleNetworkMessage(myInbox, "PONG|YeniArkadas#9001|Yeni Arkadas|1|Tarkan - Dudu");
    f = Friends_GetFriend(0);
    ASSERT_TRUE(f != NULL && f->isOnline && f->isPlaying);
    ASSERT_EQ_WSTR(L"Tarkan - Dudu", f->currentTrack);

    Friends_HandleNetworkMessage(myInbox, "BYE|YeniArkadas#9001");
    f = Friends_GetFriend(0);
    ASSERT_TRUE(f != NULL && !f->isOnline && !f->isPlaying);

    // Ret senaryosu
    Friends_HandleNetworkMessage(myInbox, "REQ|Misafir#8002|Misafir");
    ASSERT_EQ_INT(1, Friends_GetPendingCount());
    ASSERT_TRUE(Friends_RejectRequest(L"Misafir#8002"));
    ASSERT_EQ_INT(0, Friends_GetPendingCount());

    ASSERT_TRUE(Friends_Remove(L"YeniArkadas#9001"));
    ASSERT_EQ_INT(0, Friends_GetFriendCount());
}

static void test_jam_host_and_guest_lifecycle(void) {
    Friends_Init();
    Jam_Init();

    wchar_t myTag[32] = {0};
    Friends_GetMyTag(myTag, 32);
    char myId[32] = {0};
    Network_ExtractTagIdW(myTag, myId, sizeof(myId));
    char myInbox[128] = {0};
    snprintf(myInbox, sizeof(myInbox), "seloplayer/id/%s", myId);

    // 1. Host akisi
    Jam_CreateRoom();
    ASSERT_EQ_INT(JAM_STATE_ACTIVE, Jam_GetState());
    ASSERT_TRUE(Jam_IsActive());
    ASSERT_TRUE(Jam_IsHost());
    ASSERT_EQ_INT(0, Jam_GetMemberCount());

    const char *roomId = Jam_GetRoomId();
    ASSERT_TRUE(roomId != NULL && roomId[0] != '\0');
    char roomTopic[160] = {0};
    snprintf(roomTopic, sizeof(roomTopic), "seloplayer/jam/%s", roomId);

    char joinMsg[256] = {0};
    snprintf(joinMsg, sizeof(joinMsg), "JAM_JOIN|Misafir#5555|Misafir|%s", roomId);
    Jam_HandleNetworkMessage(roomTopic, joinMsg);
    ASSERT_EQ_INT(1, Jam_GetMemberCount());
    ASSERT_TRUE(Jam_IsFriendInJam(L"Misafir#5555"));

    wchar_t askTarget[32] = {0};
    ASSERT_TRUE(Jam_PollStateRequestTarget(askTarget, 32));
    ASSERT_EQ_WSTR(L"Misafir#5555", askTarget);

    char posMsg[256] = {0};
    snprintf(posMsg, sizeof(posMsg), "JAM_POS|Misafir#5555|%s|0|45123", roomId);
    Jam_HandleNetworkMessage(roomTopic, posMsg);
    JamRemoteSync sync;
    ASSERT_TRUE(Jam_PollRemoteSync(&sync));
    ASSERT_TRUE(sync.valid && sync.posOnly);
    ASSERT_EQ_INT(0, sync.playFlag);
    ASSERT_EQ_INT(45123, sync.posMs);

    char leaveMsg[256] = {0};
    snprintf(leaveMsg, sizeof(leaveMsg), "JAM_LEAVE|Misafir#5555|%s", roomId);
    Jam_HandleNetworkMessage(roomTopic, leaveMsg);
    // Kurucu (Host) misafir cikinca odasini koduyla acik tutar; kendisi cikana kadar oda kapanmaz
    ASSERT_EQ_INT(JAM_STATE_ACTIVE, Jam_GetState());
    ASSERT_TRUE(Jam_IsHost());
    ASSERT_EQ_INT(0, Jam_GetMemberCount());
    Jam_Leave();
    ASSERT_EQ_INT(JAM_STATE_NONE, Jam_GetState());
    ASSERT_FALSE(Jam_IsHost());

    // 2. Guest (katilimci) akisi
    Jam_HandleNetworkMessage(myInbox, "JAM_INV|HostKisi#7777|HostKisi|jam_host_777");
    ASSERT_TRUE(Jam_HasPendingInvite());
    Jam_AcceptInvite();
    ASSERT_FALSE(Jam_HasPendingInvite());
    ASSERT_TRUE(Jam_IsActive());
    ASSERT_FALSE(Jam_IsHost());
    ASSERT_EQ_INT(1, Jam_GetMemberCount());

    Jam_HandleNetworkMessage(
        "seloplayer/jam/jam_host_777",
        "JAM_STATE|HostKisi#7777|jam_host_777|1|12500|dQw4w9WgXcQ|Rick Astley - Never Gonna Give You Up"
    );
    ASSERT_TRUE(Jam_PollRemoteSync(&sync));
    ASSERT_TRUE(sync.valid && !sync.posOnly && sync.isPlaying);
    ASSERT_EQ_INT(12500, sync.posMs);
    ASSERT_EQ_WSTR(L"dQw4w9WgXcQ", sync.ytId);

    // Ret ve cikis testi
    Jam_HandleNetworkMessage(myInbox, "JAM_INV|Baska#8888|Baska|jam_baska_888");
    ASSERT_TRUE(Jam_HasPendingInvite());
    Jam_RejectInvite();
    ASSERT_FALSE(Jam_HasPendingInvite());

    Jam_Leave();
    ASSERT_EQ_INT(JAM_STATE_NONE, Jam_GetState());
    ASSERT_FALSE(Jam_IsActive());
}

static void test_updater_versions_manifest_and_pe_header(void) {
    ASSERT_TRUE(Updater_CompareVersions(L"1.4.5", L"1.4.4") > 0);
    ASSERT_TRUE(Updater_CompareVersions(L"v1.4.10", L"1.4.4") > 0);
    ASSERT_EQ_INT(0, Updater_CompareVersions(L"V1.4.4", L"1.4.4"));
    ASSERT_TRUE(Updater_CompareVersions(L"1.4.3", L"1.4.4") < 0);

    UpdateInfo info;
    const char *validManifest = "\xEF\xBB\xBFv1.4.5\nhttps://aurns.pages.dev/Aurns.exe\n- Jam host korumasi\n- Otomatik testler";
    ASSERT_TRUE(Updater_ParseVersionManifest(validManifest, L"1.4.4", &info));
    ASSERT_TRUE(info.hasUpdate);
    ASSERT_EQ_WSTR(L"1.4.5", info.newVersion);
    ASSERT_EQ_WSTR(L"https://aurns.pages.dev/Aurns.exe", info.downloadUrl);

    ASSERT_FALSE(Updater_ParseVersionManifest("<!DOCTYPE html><html><body>Cloudflare</body></html>", L"1.4.4", &info));

    // PE baslik testi
    wchar_t pePath[MAX_PATH] = {0}, badPath[MAX_PATH] = {0}, tinyPath[MAX_PATH] = {0};
    BuildTestFilePath(L"valid.exe", pePath, MAX_PATH);
    BuildTestFilePath(L"html_portal.exe", badPath, MAX_PATH);
    BuildTestFilePath(L"tiny.exe", tinyPath, MAX_PATH);

    BYTE buf[60000];
    memset(buf, 0, sizeof(buf));
    buf[0] = 'M';
    buf[1] = 'Z';
    FILE *fp = _wfopen(pePath, L"wb");
    ASSERT_TRUE(fp != NULL);
    fwrite(buf, 1, sizeof(buf), fp);
    fclose(fp);
    ASSERT_TRUE(Updater_HasValidPeHeader(pePath));

    memcpy(buf, "<!DO", 4);
    fp = _wfopen(badPath, L"wb");
    ASSERT_TRUE(fp != NULL);
    fwrite(buf, 1, sizeof(buf), fp);
    fclose(fp);
    ASSERT_FALSE(Updater_HasValidPeHeader(badPath));

    fp = _wfopen(tinyPath, L"wb");
    ASSERT_TRUE(fp != NULL);
    fwrite("MZ\x90\x00", 1, 4, fp);
    fclose(fp);
    ASSERT_FALSE(Updater_HasValidPeHeader(tinyPath));
}

static void test_jam_room_code_normalization_and_join_by_code(void) {
    Friends_Init();
    Jam_Init();

    char norm[64] = {0};
    ASSERT_TRUE(Jam_NormalizeRoomCode(L" K7M 9P2 ", norm, sizeof(norm)));
    ASSERT_EQ_STR("k7m9p2", norm);

    ASSERT_TRUE(Jam_NormalizeRoomCode(L"\x015E" "ark\x0131_Odas\x0131-1", norm, sizeof(norm))); // Şarkı_Odası-1
    ASSERT_EQ_STR("sarki_odasi-1", norm);

    ASSERT_TRUE(Jam_NormalizeRoomCode(L"\x00C7\x011E\x0130\x00D6\x015E\x00DC", norm, sizeof(norm))); // ÇĞİÖŞÜ
    ASSERT_EQ_STR("cgiosu", norm);

    ASSERT_FALSE(Jam_NormalizeRoomCode(L"A", norm, sizeof(norm)));
    ASSERT_FALSE(Jam_NormalizeRoomCode(L"   #  ", norm, sizeof(norm)));

    // 1. Oda olustur -> 6 haneli okunabilir kod uretmeli ve buyuk harf gosterilmeli
    Jam_CreateRoom();
    ASSERT_EQ_INT(JAM_STATE_ACTIVE, Jam_GetState());
    ASSERT_TRUE(Jam_IsHost());
    const char *createdId = Jam_GetRoomId();
    ASSERT_EQ_INT(6, (int)strlen(createdId));
    wchar_t dispCode[40] = {0};
    Jam_GetRoomDisplayCode(dispCode, 40);
    ASSERT_EQ_INT(6, (int)wcslen(dispCode));
    wchar_t banner[256] = {0};
    Jam_FormatBannerHeadline(banner, 256);
    ASSERT_TRUE(wcsstr(banner, dispCode) != NULL);
    Jam_Leave();

    // 2. Kod ile katil (arkadas ekli olmasa bile!)
    ASSERT_FALSE(Jam_JoinRoomByCode(L"X"));
    ASSERT_TRUE(Jam_JoinRoomByCode(L"  ODA-77  "));
    ASSERT_EQ_INT(JAM_STATE_ACTIVE, Jam_GetState());
    ASSERT_FALSE(Jam_IsHost());
    ASSERT_EQ_STR("oda-77", Jam_GetRoomId());
    Jam_GetRoomDisplayCode(dispCode, 40);
    ASSERT_EQ_WSTR(L"ODA-77", dispCode);

    // Kurucu odada kendini tanitir (JAM_HERE) ve sonra ayrilir -> misafir otomatik cikar
    Jam_HandleNetworkMessage("seloplayer/jam/oda-77", "JAM_HERE|Kurucu#3333|Kurucu|oda-77");
    ASSERT_EQ_INT(1, Jam_GetMemberCount());
    ASSERT_TRUE(Jam_IsFriendInJam(L"Kurucu#3333"));

    // Misafir baskasini davet etse bile host rolunu gaspetmez
    Jam_InviteFriend(L"Diger#4444", L"Diger");
    ASSERT_FALSE(Jam_IsHost());

    Jam_HandleNetworkMessage("seloplayer/jam/oda-77", "JAM_LEAVE|Kurucu#3333|oda-77");
    // Bekleyen davet varken oda acik kalir; davet de reddedilince misafir yalniz kalir ve cikar
    ASSERT_EQ_INT(JAM_STATE_ACTIVE, Jam_GetState());
    Jam_HandleNetworkMessage("seloplayer/jam/oda-77", "JAM_REJ|Diger#4444|oda-77");
    ASSERT_EQ_INT(JAM_STATE_NONE, Jam_GetState());
}

typedef struct {
    SOCKET listenSock;
    const unsigned char *payload;
    int payloadLen;
    volatile LONG stop;
    int chunkSize;
    int chunkDelayMs;
    volatile LONG bytesSent;
} LocalRangeServerCtx;

static DWORD WINAPI LocalRangeServerThread(LPVOID param) {
    LocalRangeServerCtx *srv = (LocalRangeServerCtx*)param;
    while (!srv->stop) {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(srv->listenSock, &rfds);
        struct timeval tv = { 0, 50000 };
        int sel = select(0, &rfds, NULL, NULL, &tv);
        if (sel <= 0) continue;

        SOCKET cli = accept(srv->listenSock, NULL, NULL);
        if (cli == INVALID_SOCKET) continue;

        char req[2048] = {0};
        int n = recv(cli, req, sizeof(req) - 1, 0);
        if (n > 0) {
            req[n] = '\0';
            if (strncmp(req, "HEAD ", 5) == 0) {
                char hdr[256];
                int hlen = _snprintf(hdr, sizeof(hdr),
                    "HTTP/1.1 200 OK\r\nContent-Length: %d\r\nAccept-Ranges: bytes\r\nConnection: close\r\n\r\n",
                    srv->payloadLen);
                send(cli, hdr, hlen, 0);
            } else {
                long start = 0, end = srv->payloadLen - 1;
                const char *rHdr = strstr(req, "Range: bytes=");
                if (!rHdr) rHdr = strstr(req, "range: bytes=");
                BOOL isPartial = FALSE;
                if (rHdr) {
                    if (sscanf(rHdr + 13, "%ld-%ld", &start, &end) == 2) {
                        isPartial = TRUE;
                    }
                }
                if (start < 0) start = 0;
                if (end >= srv->payloadLen) end = srv->payloadLen - 1;
                int bodyLen = (end >= start) ? (int)(end - start + 1) : 0;

                char hdr[256];
                int hlen = _snprintf(hdr, sizeof(hdr),
                    "HTTP/1.1 %s\r\nContent-Length: %d\r\nContent-Range: bytes %ld-%ld/%d\r\nConnection: close\r\n\r\n",
                    isPartial ? "206 Partial Content" : "200 OK",
                    bodyLen, start, end, srv->payloadLen);
                send(cli, hdr, hlen, 0);
                if (bodyLen > 0) {
                    if (srv->chunkSize <= 0) {
                        int sent = send(cli, (const char*)(srv->payload + start), bodyLen, 0);
                        if (sent > 0) InterlockedExchangeAdd(&srv->bytesSent, sent);
                    } else {
                        int off = 0;
                        while (off < bodyLen && !srv->stop) {
                            int piece = bodyLen - off;
                            if (piece > srv->chunkSize) piece = srv->chunkSize;
                            int sent = send(cli, (const char*)(srv->payload + start + off), piece, 0);
                            if (sent <= 0) break;
                            InterlockedExchangeAdd(&srv->bytesSent, sent);
                            off += sent;
                            if (srv->chunkDelayMs > 0 && off < bodyLen) {
                                Sleep((DWORD)srv->chunkDelayMs);
                            }
                        }
                    }
                }
            }
        }
        closesocket(cli);
    }
    return 0;
}

static void AssertContiguousRanges(LONGLONG totalBytes, int maxCh, int expectedCount) {
    DlByteRange ranges[16];
    int count = DlSpeed_ComputeByteRanges(totalBytes, maxCh, ranges, 16);
    ASSERT_EQ_INT(expectedCount, count);
    LONGLONG cursor = 0;
    for (int i = 0; i < count; i++) {
        ASSERT_TRUE(ranges[i].start == cursor);
        ASSERT_TRUE(ranges[i].end >= ranges[i].start);
        cursor = ranges[i].end + 1;
    }
    ASSERT_TRUE(cursor == totalBytes);
}

static void test_dl_speed_helpers_and_parallel_http_engine(void) {
    // 1. Kanal ve byte araligi hesabi
    DlByteRange dummy[4];
    ASSERT_EQ_INT(0, DlSpeed_ComputeByteRanges(0, 8, dummy, 4));
    AssertContiguousRanges(50000LL, 8, 1);
    AssertContiguousRanges(150000LL, 8, 2);
    AssertContiguousRanges(500000LL, 8, 6);
    AssertContiguousRanges(5242880LL, 8, 8);
    AssertContiguousRanges(5242880LL, 4, 4);

    // 2. Dosya adi temizleme
    wchar_t fnBuf[256] = {0};
    ASSERT_TRUE(DlSpeed_SanitizeFilenameW(L"  Tarkan: Simarik? /Live*  ...", fnBuf, 256));
    ASSERT_EQ_WSTR(L"Tarkan Simarik Live", fnBuf);
    ASSERT_TRUE(DlSpeed_SanitizeFilenameW(L"///:::***", fnBuf, 256));
    ASSERT_EQ_WSTR(L"Aurns_Track", fnBuf);

    // 3. Range URL olusturma
    wchar_t urlBuf[512] = {0};
    ASSERT_TRUE(DlSpeed_BuildRangeUrlW(L"https://rr1.googlevideo.com/videoplayback", 0, 999, urlBuf, 512));
    ASSERT_EQ_WSTR(L"https://rr1.googlevideo.com/videoplayback?range=0-999", urlBuf);
    ASSERT_TRUE(DlSpeed_BuildRangeUrlW(L"https://rr1.googlevideo.com/videoplayback?itag=140", 100, 499, urlBuf, 512));
    ASSERT_EQ_WSTR(L"https://rr1.googlevideo.com/videoplayback?itag=140&range=100-499", urlBuf);
    ASSERT_TRUE(DlSpeed_BuildRangeUrlW(L"https://rr1.googlevideo.com/videoplayback?range=0-10", 50, 60, urlBuf, 512));
    ASSERT_EQ_WSTR(L"https://rr1.googlevideo.com/videoplayback?range=0-10", urlBuf);

    // 4. yt-dlp --print ciktisi cozumleme
    DlResolvedMedia parsed;
    ASSERT_TRUE(DlSpeed_ParseYtDlpPrintLine(
        "jNQXAC9IVRw\tm4a\thttps\t309288\thttps://rr2.googlevideo.com/videoplayback?itag=140\tMe at the zoo",
        &parsed
    ));
    ASSERT_EQ_WSTR(L"jNQXAC9IVRw", parsed.id);
    ASSERT_EQ_WSTR(L"m4a", parsed.ext);
    ASSERT_EQ_WSTR(L"https", parsed.protocol);
    ASSERT_TRUE(parsed.fileSize == 309288LL);
    ASSERT_EQ_WSTR(L"Me at the zoo", parsed.title);

    ASSERT_TRUE(DlSpeed_ParseYtDlpPrintLine(
        "abcDEF12345\twebm\thttps\tNA\thttps://example.com/a\tBaslik",
        &parsed
    ));
    ASSERT_TRUE(parsed.fileSize == 0LL);
    ASSERT_FALSE(DlSpeed_ParseYtDlpPrintLine("invalid\tline\tno_url", &parsed));

    // 5. Gercek WinHTTP 6-kanalli yerel HTTP Range indirme butunlugu testi (internet gerektirmez)
    WSADATA wsa;
    ASSERT_EQ_INT(0, WSAStartup(MAKEWORD(2, 2), &wsa));

    SOCKET ls = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    ASSERT_TRUE(ls != INVALID_SOCKET);

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;
    ASSERT_EQ_INT(0, bind(ls, (struct sockaddr*)&addr, sizeof(addr)));
    ASSERT_EQ_INT(0, listen(ls, 16));

    int addrLen = sizeof(addr);
    ASSERT_EQ_INT(0, getsockname(ls, (struct sockaddr*)&addr, &addrLen));
    unsigned short port = ntohs(addr.sin_port);

    const int PAYLOAD_LEN = 320 * 1024; // >250KB -> 6 paralel kanal + HEAD probe testi
    unsigned char *expectedBytes = (unsigned char*)malloc((size_t)PAYLOAD_LEN);
    ASSERT_TRUE(expectedBytes != NULL);
    for (int i = 0; i < PAYLOAD_LEN; i++) {
        expectedBytes[i] = (unsigned char)((i * 31 + 17) & 0xFF);
    }

    LocalRangeServerCtx srvCtx = { ls, expectedBytes, PAYLOAD_LEN, 0, 0, 0, 0 };
    HANDLE hSrvThread = CreateThread(NULL, 0, LocalRangeServerThread, &srvCtx, 0, NULL);
    ASSERT_TRUE(hSrvThread != NULL);

    wchar_t localUrl[128] = {0};
    _snwprintf(localUrl, 127, L"http://127.0.0.1:%u/test_track.m4a", (unsigned)port);
    wchar_t outPath[MAX_PATH] = {0};
    BuildTestFilePath(L"parallel_test_out.m4a", outPath, MAX_PATH);
    DeleteFileW(outPath);

    DlSpeedRequest dlReq;
    memset(&dlReq, 0, sizeof(dlReq));
    dlReq.url = localUrl;
    dlReq.destPath = outPath;
    dlReq.knownTotalBytes = 0; // HEAD istegiyle boyutu kendi bulsun
    dlReq.maxChannels = 8;

    volatile LONG cancelFlag = 0;
    BOOL dlOk = DlSpeed_RunParallelHttpDownload(&dlReq, &cancelFlag, NULL, NULL);

    srvCtx.stop = 1;
    WaitForSingleObject(hSrvThread, 3000);
    CloseHandle(hSrvThread);
    closesocket(ls);
    WSACleanup();

    ASSERT_TRUE(dlOk);

    FILE *fp = _wfopen(outPath, L"rb");
    ASSERT_TRUE(fp != NULL);
    unsigned char *actualBytes = (unsigned char*)malloc((size_t)PAYLOAD_LEN);
    ASSERT_TRUE(actualBytes != NULL);
    size_t got = fread(actualBytes, 1, (size_t)PAYLOAD_LEN, fp);
    fclose(fp);

    ASSERT_EQ_INT(PAYLOAD_LEN, (int)got);
    ASSERT_EQ_INT(0, memcmp(expectedBytes, actualBytes, (size_t)PAYLOAD_LEN));

    free(actualBytes);
    free(expectedBytes);
}

static void test_innertube_parsers_and_video_id_extraction(void) {
    // 1. Video ID ayiklama
    wchar_t vid[64] = {0};
    ASSERT_TRUE(Innertube_ExtractVideoIdW(L"jNQXAC9IVRw", vid, 64));
    ASSERT_EQ_WSTR(L"jNQXAC9IVRw", vid);
    ASSERT_TRUE(Innertube_ExtractVideoIdW(L"https://www.youtube.com/watch?v=dQw4w9WgXcQ&list=PL1", vid, 64));
    ASSERT_EQ_WSTR(L"dQw4w9WgXcQ", vid);
    ASSERT_TRUE(Innertube_ExtractVideoIdW(L"https://youtu.be/9bZkp7q19f0?si=test", vid, 64));
    ASSERT_EQ_WSTR(L"9bZkp7q19f0", vid);
    ASSERT_TRUE(Innertube_ExtractVideoIdW(L"https://youtube.com/shorts/kJQP7kiw5Fk?feature=share", vid, 64));
    ASSERT_EQ_WSTR(L"kJQP7kiw5Fk", vid);
    ASSERT_FALSE(Innertube_ExtractVideoIdW(L"ytsearch1:Tarkan Simarik", vid, 64));

    // 2. Sure ayristirma
    ASSERT_EQ_INT(225, Innertube_ParseDurationSeconds("3:45"));
    ASSERT_EQ_INT(3725, Innertube_ParseDurationSeconds("1:02:05"));
    ASSERT_EQ_INT(0, Innertube_ParseDurationSeconds("Canli"));

    // 3. Innertube Search JSON parse + Turkce \uXXXX decode
    const char *searchJson =
        "{\"contents\":{\"itemSectionRenderer\":{\"contents\":[{\"videoRenderer\":{"
        "\"videoId\":\"dQw4w9WgXcQ\","
        "\"title\":{\"runs\":[{\"text\":\"Tarkan - \\u015e\\u0131mar\\u0131k\"}]},"
        "\"ownerText\":{\"runs\":[{\"text\":\"TarkanVEVO\"}]},"
        "\"lengthText\":{\"simpleText\":\"3:54\"}"
        "}},{\"videoRenderer\":{"
        "\"videoId\":\"liveStream1\","
        "\"title\":{\"simpleText\":\"Tarkan Canli Yayin\"},"
        "\"lengthText\":{\"simpleText\":\"CANLI\"}"
        "}},{\"videoRenderer\":{"
        "\"videoId\":\"dQw4w9WgXcQ\","
        "\"title\":{\"simpleText\":\"Tekrar\"},"
        "\"lengthText\":{\"simpleText\":\"1:00\"}"
        "}}]}}";
    InnertubeSearchItem items[4];
    int n = Innertube_ParseSearchJson(searchJson, (int)strlen(searchJson), items, 4);
    ASSERT_EQ_INT(1, n);
    ASSERT_EQ_WSTR(L"dQw4w9WgXcQ", items[0].id);
    ASSERT_EQ_WSTR(L"Tarkan - \x015E\x0131mar\x0131k", items[0].title);
    ASSERT_EQ_WSTR(L"TarkanVEVO", items[0].uploader);
    ASSERT_EQ_INT(234, items[0].duration);

    // 4. Innertube Player JSON parse (en yuksek bitrate M4A ve string contentLength)
    const char *playerJson =
        "{\"playabilityStatus\":{\"status\":\"OK\"},"
        "\"videoDetails\":{\"title\":\"Test \\u015eark\\u0131\"},"
        "\"streamingData\":{\"adaptiveFormats\":["
        "{\"mimeType\":\"video/mp4; codecs=avc1\",\"bitrate\":800000,\"url\":\"https://cdn/vid\"},"
        "{\"mimeType\":\"audio/webm; codecs=opus\",\"bitrate\":140000,\"contentLength\":\"410000\",\"url\":\"https://cdn/webm\"},"
        "{\"mimeType\":\"audio/mp4; codecs=mp4a.40.2\",\"bitrate\":129000,\"contentLength\":\"309288\",\"url\":\"https://rr1.googlevideo.com/videoplayback\\u0026itag=140\"}"
        "]}}";
    InnertubeStreamInfo stream;
    ASSERT_TRUE(Innertube_ParsePlayerJson(playerJson, (int)strlen(playerJson), INNERTUBE_UA_VISIONOS, &stream));
    ASSERT_EQ_WSTR(L"m4a", stream.ext);
    ASSERT_EQ_INT(129000, stream.bitrate);
    ASSERT_TRUE(stream.contentLength == 309288LL);
    ASSERT_TRUE(wcsstr(stream.url, L"&itag=140") != NULL);
    ASSERT_EQ_WSTR(L"Test \x015E" L"ark\x0131", stream.title);

    const char *blockedJson = "{\"playabilityStatus\":{\"status\":\"LOGIN_REQUIRED\"},\"streamingData\":{}}";
    ASSERT_FALSE(Innertube_ParsePlayerJson(blockedJson, (int)strlen(blockedJson), INNERTUBE_UA_IOS, &stream));
}

static void test_user_playlists_unlimited_crud_and_persistence(void) {
    UserPlaylists_Init();
    ASSERT_EQ_INT(0, UserPlaylists_Count());

    // 1. Dinamik sinirsiz liste olusturma (20+ liste olcekleme testi)
    wchar_t firstId[48] = {0}, secondId[48] = {0}, lastId[48] = {0};
    for (int i = 0; i < 20; i++) {
        wchar_t name[64], outId[48] = {0};
        _snwprintf(name, 63, L"Gece Listesi #%d \"Test\"", i + 1);
        int idx = UserPlaylists_Create(name, outId, 48);
        ASSERT_EQ_INT(i, idx);
        ASSERT_TRUE(outId[0] != L'\0');
        if (i == 0) wcscpy(firstId, outId);
        if (i == 1) wcscpy(secondId, outId);
        if (i == 19) wcscpy(lastId, outId);
    }
    ASSERT_EQ_INT(20, UserPlaylists_Count());
    ASSERT_EQ_INT(0, UserPlaylists_FindById(firstId));
    ASSERT_EQ_INT(19, UserPlaylists_FindById(lastId));

    // 2. Bos ad engelleme ve yeniden adlandirma
    ASSERT_EQ_INT(-1, UserPlaylists_Create(L"   ", NULL, 0));
    ASSERT_TRUE(UserPlaylists_Rename(0, L"Gece S\x00FCr\x00FC\x015F\x00FC \x2014 Remix"));
    const UserPlaylist *pl0 = UserPlaylists_Get(0);
    ASSERT_TRUE(pl0 != NULL);
    ASSERT_EQ_WSTR(L"Gece S\x00FCr\x00FC\x015F\x00FC \x2014 Remix", pl0->name);

    // 3. Parca ekleme (tekrar korumasi), tasima ve silme
    const wchar_t *pA = L"C:\\Music\\Sezen Aksu - G\x00FCl\x00FCnce.m4a";
    const wchar_t *pB = L"C:\\Music\\Tarkan - \x015E\x0131mar\x0131k.mp3";
    const wchar_t *pC = L"C:\\Music\\Duman - Senden Daha G\x00FCzel.m4a";

    ASSERT_TRUE(UserPlaylists_AddTrack(0, pA));
    ASSERT_TRUE(UserPlaylists_AddTrack(0, pB));
    ASSERT_TRUE(UserPlaylists_AddTrack(0, pC));
    ASSERT_FALSE(UserPlaylists_AddTrack(0, pB)); // mukerrer engeli
    ASSERT_EQ_INT(3, UserPlaylists_Get(0)->trackCount);
    ASSERT_TRUE(UserPlaylists_ContainsTrack(0, pB));

    // Tasima: pC'yi (2) basa (0) al -> pC, pA, pB
    UserPlaylists_MoveTrack(0, 2, 0);
    ASSERT_EQ_WSTR(pC, UserPlaylists_Get(0)->tracks[0].path);
    ASSERT_EQ_WSTR(pA, UserPlaylists_Get(0)->tracks[1].path);
    ASSERT_EQ_WSTR(pB, UserPlaylists_Get(0)->tracks[2].path);

    // Ikinci listeye de pB ekle, sonra RemovePathEverywhere testi yap
    ASSERT_TRUE(UserPlaylists_AddTrack(1, pB));
    ASSERT_TRUE(UserPlaylists_ContainsTrack(1, pB));
    UserPlaylists_RemovePathEverywhere(pB);
    ASSERT_FALSE(UserPlaylists_ContainsTrack(0, pB));
    ASSERT_FALSE(UserPlaylists_ContainsTrack(1, pB));
    ASSERT_EQ_INT(2, UserPlaylists_Get(0)->trackCount);

    // 4. Liste silme
    ASSERT_TRUE(UserPlaylists_Delete(19));
    ASSERT_EQ_INT(19, UserPlaylists_Count());
    ASSERT_EQ_INT(-1, UserPlaylists_FindById(lastId));

    // 5. UTF-8 JSON Save -> Free -> Init -> Load round-trip
    wchar_t jsonPath[MAX_PATH] = {0};
    _snwprintf(jsonPath, MAX_PATH - 1, L"%ls\\test_user_playlists.json", g_testDir);
    ASSERT_TRUE(UserPlaylists_Save(jsonPath));

    UserPlaylists_Free();
    ASSERT_EQ_INT(0, UserPlaylists_Count());

    UserPlaylists_Init();
    ASSERT_TRUE(UserPlaylists_Load(jsonPath));
    ASSERT_EQ_INT(19, UserPlaylists_Count());
    const UserPlaylist *reloaded0 = UserPlaylists_Get(0);
    ASSERT_TRUE(reloaded0 != NULL);
    ASSERT_EQ_WSTR(firstId, reloaded0->id);
    ASSERT_EQ_WSTR(L"Gece S\x00FCr\x00FC\x015F\x00FC \x2014 Remix", reloaded0->name);
    ASSERT_EQ_INT(2, reloaded0->trackCount);
    ASSERT_EQ_WSTR(pC, reloaded0->tracks[0].path);
    ASSERT_EQ_WSTR(pA, reloaded0->tracks[1].path);

    UserPlaylists_Free();
}

static void test_search_queue_api(void) {
    ASSERT_EQ_INT(0, SearchEngine_GetQueueCount());
    ASSERT_FALSE(SearchEngine_IsDownloading());
    ASSERT_FALSE(SearchEngine_IsIndexQueued(0));
    ASSERT_FALSE(SearchEngine_IsIndexQueued(5));
    SearchEngine_CancelDownloads();
    ASSERT_EQ_INT(0, SearchEngine_GetQueueCount());
}

static void test_stream_proxy_range_parsing(void) {
    LONGLONG s = -1, e = -1;
    BOOL hasRange = FALSE;

    // 1. Acik uclu Range: bytes=1024-
    ASSERT_TRUE(StreamProxy_ParseRangeHeader("GET /s_1.m4a HTTP/1.1\r\nHost: 127.0.0.1\r\nRange: bytes=1024-\r\n\r\n", 5000, &s, &e, &hasRange));
    ASSERT_TRUE(hasRange);
    ASSERT_EQ_INT(1024, (int)s);
    ASSERT_EQ_INT(4999, (int)e);

    // 2. Kapali Range: bytes=0-4095
    ASSERT_TRUE(StreamProxy_ParseRangeHeader("GET /s_1.m4a HTTP/1.1\r\nRange: bytes=0-4095\r\n\r\n", 5000, &s, &e, &hasRange));
    ASSERT_TRUE(hasRange);
    ASSERT_EQ_INT(0, (int)s);
    ASSERT_EQ_INT(4095, (int)e);

    // 3. Suffix Range: bytes=-500
    ASSERT_TRUE(StreamProxy_ParseRangeHeader("GET /s_1.m4a HTTP/1.1\r\nRange: bytes=-500\r\n\r\n", 5000, &s, &e, &hasRange));
    ASSERT_TRUE(hasRange);
    ASSERT_EQ_INT(4500, (int)s);
    ASSERT_EQ_INT(4999, (int)e);

    // 4. Range yok -> 200 OK tam dosya
    ASSERT_TRUE(StreamProxy_ParseRangeHeader("GET /s_1.m4a HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n", 5000, &s, &e, &hasRange));
    ASSERT_FALSE(hasRange);
    ASSERT_EQ_INT(0, (int)s);
    ASSERT_EQ_INT(4999, (int)e);

    // 5. Gecersiz aralik (baslangic >= toplam)
    ASSERT_FALSE(StreamProxy_ParseRangeHeader("GET /s_1.m4a HTTP/1.1\r\nRange: bytes=9000-\r\n\r\n", 5000, &s, &e, &hasRange));
}

static void test_exact_youtube_matching_and_device_sync(void) {
    Playlist_Clear();
    wchar_t f1[MAX_PATH], f2[MAX_PATH];
    _snwprintf(f1, MAX_PATH - 1, L"%ls\\Yalin - Halbuki [aBcDeF12345].m4a", g_testDir);
    _snwprintf(f2, MAX_PATH - 1, L"%ls\\Tarkan - Kuzu Kuzu.mp3", g_testDir);
    FILE *fp1 = _wfopen(f1, L"wb"); if (fp1) { fputs("audio", fp1); fclose(fp1); }
    FILE *fp2 = _wfopen(f2, L"wb"); if (fp2) { fputs("audio", fp2); fclose(fp2); }
    Playlist_Add(f1);
    Playlist_Add(f2);

    // 1) Ayni sarki adini iceren farkli remix/mashup/milli surumler ASLA "Indirildi" sayilmamali!
    ASSERT_EQ_INT(0, Playlist_FindExactForYoutube(L"Yalın - Halbuki", L"aBcDeF12345"));
    ASSERT_EQ_INT(-1, Playlist_FindExactForYoutube(L"Yalın x Yung Ouzo - HALBUKİ X GODBLESS", L"bCdEfG23456"));
    ASSERT_EQ_INT(-1, Playlist_FindExactForYoutube(L"Motive x Yalın - YÜCE AŞK X HALBUKİ", L"cDeFgH34567"));
    ASSERT_EQ_INT(-1, Playlist_FindExactForYoutube(L"Yalın - Halbuki (Milli Versiyon)", L"dEfGhI45678"));
    ASSERT_EQ_INT(-1, Playlist_FindExactForYoutube(L"Yalın - Halbuki", L"eFgHiJ56789")); // farkli YT video ID!

    // 2) ytId etiketi olmayan eski yerel MP3 dosyasi birebir ayni baslikla eslesmeli ama remixle eslesmemeli
    ASSERT_EQ_INT(1, Playlist_FindExactForYoutube(L"Tarkan - Kuzu Kuzu (Official Video)", L"fGhIjK67890"));
    ASSERT_EQ_INT(-1, Playlist_FindExactForYoutube(L"Tarkan - Kuzu Kuzu Remix", L"gHiJkL78901"));

    // 3) Kalici Cihaz Senkronizasyonu (PC <-> Telefon) kod, paketleme ve cevrimdisi otomatik indirme testi
    wchar_t norm[16] = {0};
    ASSERT_TRUE(DeviceSync_NormalizeCode(L"k7m9-x2p4", norm, 16));
    ASSERT_EQ_WSTR(L"K7M9X2P4", norm);
    ASSERT_FALSE(DeviceSync_NormalizeCode(L"ab", norm, 16));

    LONGLONG baseTs = 1795000000LL;
    ASSERT_TRUE(DeviceSync_Pair(L"K7M9X2P4", 0, baseTs)); // Auto-download baslangicta KAPALI
    ASSERT_TRUE(DeviceSync_IsPaired());
    ASSERT_FALSE(DeviceSync_IsAutoDownloadEnabled());

    MissingPlaylistTrack peerItems[2];
    memset(peerItems, 0, sizeof(peerItems));
    wcscpy(peerItems[0].ytId, L"aBcDeF12345"); // zaten yerel kutuphanede var!
    wcscpy(peerItems[0].title, L"Yalin - Halbuki");
    wcscpy(peerItems[1].ytId, L"zYxWvU98765"); // bu cihazda YOK -> otomatik inmeli!
    wcscpy(peerItems[1].title, L"Semicenk - Pisman Degilim");
    LONGLONG tsArr[2] = { baseTs + 10, baseTs + 20 };

    char payload[960] = {0};
    int plen = DeviceSync_BuildPayloadForTest("mob_9988", "MOB", "SelimTel", peerItems, tsArr, 2, payload, sizeof(payload));
    ASSERT_TRUE(plen > 20);

    // Auto-download KAPALI iken partneri tanir ama indirmez
    MissingPlaylistTrack outMiss[4];
    BOOL stateChanged = FALSE;
    int cntOff = DeviceSync_HandleNetworkMessage("aurns/sync/k7m9x2p4/dev/mob_9988", payload, outMiss, 4, &stateChanged);
    ASSERT_EQ_INT(0, cntOff);
    ASSERT_TRUE(stateChanged);
    wchar_t peerLbl[96] = {0};
    DeviceSync_GetPartnerLabel(peerLbl, 96);
    ASSERT_EQ_WSTR(L"Telefon (SelimTel)", peerLbl);

    // Auto-download AYARLARDAN ACILINCA bekleyen eksik parca aninda yakalanir (yerelde olan aBcDeF12345 atlanir!)
    DeviceSync_SetAutoDownload(1);
    int cntOn = DeviceSync_CollectPendingFromLastPeer(outMiss, 4);
    ASSERT_EQ_INT(1, cntOn);
    ASSERT_EQ_WSTR(L"zYxWvU98765", outMiss[0].ytId);

    // Ayni paket tekrar gelince SEEN korumasi sayesinde ikinci kez indirilmez!
    int cntDup = DeviceSync_HandleNetworkMessage("aurns/sync/k7m9x2p4/dev/mob_9988", payload, outMiss, 4, NULL);
    ASSERT_EQ_INT(0, cntDup);

    // 4) Ilk eslestirme mevcut liste esitleme (DFULL1) testi
    const char *fullTopic = "aurns/sync/k7m9x2p4/full/mob_9988/0";
    const char *fullPayload = "DFULL1|mob_9988|MOB|SelimTel|0|1|aBcDeF12345~Yalin - Halbuki;qWeRtY12345~Mabel Matiz - Antidepresan;-~Sezen Aksu - Gulumse";
    // Ilk liste esitleme henuz onaylanmadiysa DFULL1 islenmez
    ASSERT_FALSE(DeviceSync_IsInitialSyncEnabled());
    ASSERT_EQ_INT(0, DeviceSync_HandleNetworkMessage(fullTopic, fullPayload, outMiss, 4, NULL));

    // Kullanici "Evet, Esitle" dediginde yerel parcalari yayinlar ve karsidan gelen eksikleri yakalar
    int pubCnt = DeviceSync_EnableInitialLibrarySync();
    ASSERT_EQ_INT(2, pubCnt);
    ASSERT_TRUE(DeviceSync_IsInitialSyncEnabled());
    int cntFull = DeviceSync_HandleNetworkMessage(fullTopic, fullPayload, outMiss, 4, NULL);
    ASSERT_EQ_INT(2, cntFull);
    ASSERT_EQ_WSTR(L"qWeRtY12345", outMiss[0].ytId);
    ASSERT_EQ_WSTR(L"", outMiss[1].ytId);
    ASSERT_EQ_WSTR(L"Sezen Aksu - Gulumse", outMiss[1].title);

    DeviceSync_Unpair();
    ASSERT_FALSE(DeviceSync_IsPaired());
    ASSERT_FALSE(DeviceSync_IsInitialSyncEnabled());
    Playlist_Clear();
}

static void test_spotify_embed_and_online_playlist_keys(void) {
    // 1) Spotify URL/URI ayristirma
    wchar_t spType[16] = {0}, spId[64] = {0};
    ASSERT_TRUE(Innertube_ParseSpotifyUrl(L"https://open.spotify.com/playlist/37i9dQZF1DXcBWIGoYBM5M?si=abc123", spType, 16, spId, 64));
    ASSERT_EQ_WSTR(L"playlist", spType);
    ASSERT_EQ_WSTR(L"37i9dQZF1DXcBWIGoYBM5M", spId);

    ASSERT_TRUE(Innertube_ParseSpotifyUrl(L"https://open.spotify.com/intl-tr/album/4aawyAB9vmqN3uQ7FjRGTy", spType, 16, spId, 64));
    ASSERT_EQ_WSTR(L"album", spType);
    ASSERT_EQ_WSTR(L"4aawyAB9vmqN3uQ7FjRGTy", spId);

    ASSERT_TRUE(Innertube_ParseSpotifyUrl(L"spotify:playlist:37i9dQZF1DXcBWIGoYBM5M", spType, 16, spId, 64));
    ASSERT_EQ_WSTR(L"playlist", spType);
    ASSERT_FALSE(Innertube_ParseSpotifyUrl(L"https://example.com/not-spotify", spType, 16, spId, 64));

    // 2) Spotify public embed HTML (__NEXT_DATA__) ayristirma
    const char *sampleHtml =
        "<html><body><script id=\"__NEXT_DATA__\" type=\"application/json\">"
        "{\"props\":{\"pageProps\":{\"state\":{\"data\":{\"entity\":{\"name\":\"Gece Modu\","
        "\"trackList\":[{\"title\":\"I\\u015f\\u0131kl\\u0131 Yol\",\"subtitle\":\"\\u0130zel,\xC2\xA0" "Ercan\",\"duration\":259000},"
        "{\"title\":\"Halbuki\",\"subtitle\":\"Yal\\u0131n\",\"duration\":203000}]}}}}}}"
        "</script></body></html>";
    wchar_t plName[128] = {0};
    SpotifyTrackItem items[8];
    int cnt = Innertube_ParseSpotifyEmbedHtml(sampleHtml, (int)strlen(sampleHtml), plName, 128, items, 8);
    ASSERT_EQ_INT(2, cnt);
    ASSERT_EQ_WSTR(L"Gece Modu", plName);
    ASSERT_EQ_INT(259, items[0].durationSec);
    ASSERT_EQ_WSTR(L"Halbuki", items[1].title);

    // 3) Indirmeden calma listesi cevrimici parca anahtarlari
    Playlist_Clear();
    wchar_t ytKey[MAX_PATH] = {0}, spKey[MAX_PATH] = {0};
    Playlist_FormatOnlineYtKey(L"dQw4w9WgXcQ", L"Yalin - Halbuki", ytKey, MAX_PATH);
    Playlist_FormatOnlineSpKey(L"Tate McRae", L"Housewife", spKey, MAX_PATH);
    ASSERT_TRUE(Playlist_IsOnlineKey(ytKey));
    ASSERT_TRUE(Playlist_IsOnlineKey(spKey));
    ASSERT_FALSE(Playlist_IsOnlineKey(L"C:\\Music\\song.m4a"));

    wchar_t parsedId[16] = {0}, parsedTitle[256] = {0};
    ASSERT_TRUE(Playlist_ParseOnlineKey(ytKey, parsedId, 16, parsedTitle, 256));
    ASSERT_EQ_WSTR(L"dQw4w9WgXcQ", parsedId);
    ASSERT_EQ_WSTR(L"Yalin - Halbuki", parsedTitle);

    ASSERT_TRUE(Playlist_ParseOnlineKey(spKey, parsedId, 16, parsedTitle, 256));
    ASSERT_EQ_WSTR(L"", parsedId);
    ASSERT_EQ_WSTR(L"Tate McRae - Housewife", parsedTitle);

    int onIdx = Playlist_EnsureOnlineItem(ytKey);
    ASSERT_TRUE(onIdx >= 0);
    // Cevrimici parca ASLA yerelde indirilmis olarak sayilmaz!
    ASSERT_EQ_INT(-1, Playlist_FindExactForYoutube(L"Yalin - Halbuki", L"dQw4w9WgXcQ"));
    Playlist_Clear();
}

static void RemoveTestFriendsArtifacts(void) {
    wchar_t exeFriends[MAX_PATH] = {0};
    GetModuleFileNameW(NULL, exeFriends, MAX_PATH - 1);
    wchar_t *sl = wcsrchr(exeFriends, L'\\');
    if (sl) {
        wcscpy(sl + 1, L"friends.json");
        DeleteFileW(exeFriends);
    }
    wchar_t appFriends[MAX_PATH] = {0};
    _snwprintf(appFriends, MAX_PATH - 1, L"%ls\\Aurns\\friends.json", g_testDir);
    DeleteFileW(appFriends);
    DeleteFileW(L"friends.json");
}

static void test_friends_jam_pref_and_backwards_compat(void) {
    RemoveTestFriendsArtifacts();
    Friends_Init();

    wchar_t myTag[32] = {0};
    Friends_GetMyTag(myTag, 32);
    char myId[32] = {0};
    Network_ExtractTagIdW(myTag, myId, sizeof(myId));
    char myInbox[128] = {0};
    snprintf(myInbox, sizeof(myInbox), "seloplayer/id/%s", myId);

    // 1. Yeni eklenen arkadasta varsayilan jamPref == 0
    Friends_HandleNetworkMessage(myInbox, "REQ|Kanka#9001|Kanka");
    ASSERT_TRUE(Friends_AcceptRequest(L"Kanka#9001"));
    ASSERT_EQ_INT(0, Friends_GetJamPref(L"Kanka#9001"));

    // 2. Sinir degerleri reddedilmeli
    ASSERT_FALSE(Friends_SetJamPref(L"Kanka#9001", -1));
    ASSERT_FALSE(Friends_SetJamPref(L"Kanka#9001", 4));
    ASSERT_FALSE(Friends_SetJamPref(L"Yok#9999", 2));
    ASSERT_FALSE(Friends_SetJamPref(NULL, 1));
    ASSERT_EQ_INT(0, Friends_GetJamPref(L"Yok#9999"));
    ASSERT_EQ_INT(0, Friends_GetJamPref(NULL));

    // 3. Gecerli degerler ve farkli isimle ayni ID erisimi + kalicilik
    ASSERT_TRUE(Friends_SetJamPref(L"Kanka#9001", FRIEND_JAM_PREF_STREAM));
    ASSERT_EQ_INT(1, Friends_GetJamPref(L"BaskaAd#9001"));
    ASSERT_TRUE(Friends_SetJamPref(L"Kanka#9001", FRIEND_JAM_PREF_DOWNLOAD_KEEP));
    ASSERT_EQ_INT(2, Friends_GetJamPref(L"Kanka#9001"));
    ASSERT_TRUE(Friends_SetJamPref(L"Kanka#9001", FRIEND_JAM_PREF_DOWNLOAD_TEMP));
    ASSERT_EQ_INT(3, Friends_GetJamPref(L"Kanka#9001"));

    // friends.json icerigini ve yeniden yuklemeyi dogrula
    Friends_Init();
    ASSERT_EQ_INT(1, Friends_GetFriendCount());
    ASSERT_EQ_INT(3, Friends_GetJamPref(L"Kanka#9001"));

    wchar_t appFriends[MAX_PATH] = {0};
    _snwprintf(appFriends, MAX_PATH - 1, L"%ls\\Aurns\\friends.json", g_testDir);
    FILE *fj = _wfopen(appFriends, L"rb");
    ASSERT_TRUE(fj != NULL);
    char jsonBuf[2048] = {0};
    size_t jr = fread(jsonBuf, 1, sizeof(jsonBuf) - 1, fj);
    fclose(fj);
    jsonBuf[jr] = '\0';
    ASSERT_TRUE(strstr(jsonBuf, "\"jam_pref\": 3") != NULL);

    // 4. Silme sonrasi slot sizintisi olmamali (eski jamPref=3 yeni arkadasa gecmemeli)
    ASSERT_TRUE(Friends_Remove(L"Kanka#9001"));
    ASSERT_EQ_INT(0, Friends_GetFriendCount());
    Friends_HandleNetworkMessage(myInbox, "REQ|Yeni#9002|Yeni");
    ASSERT_TRUE(Friends_AcceptRequest(L"Yeni#9002"));
    ASSERT_EQ_INT(0, Friends_GetJamPref(L"Yeni#9002"));

    // 5. Eski format friends.json ("jam_pref" alani olmayan) geriye donuk uyumluluk
    RemoveTestFriendsArtifacts();
    const char *legacyJson =
        "{\n  \"my_tag\": \"Test#1111\",\n  \"my_name\": \"Test\",\n"
        "  \"friends\": [\n    { \"tag\": \"Eski#2222\", \"name\": \"Eski\" }\n  ],\n  \"pending\": []\n}\n";
    wchar_t exeFriends[MAX_PATH] = {0};
    GetModuleFileNameW(NULL, exeFriends, MAX_PATH - 1);
    wchar_t *sl = wcsrchr(exeFriends, L'\\');
    if (sl) {
        wcscpy(sl + 1, L"friends.json");
        FILE *lf = _wfopen(exeFriends, L"wb");
        ASSERT_TRUE(lf != NULL);
        fwrite(legacyJson, 1, strlen(legacyJson), lf);
        fclose(lf);
    }
    Friends_Init();
    ASSERT_EQ_INT(1, Friends_GetFriendCount());
    ASSERT_EQ_WSTR(L"Eski#2222", Friends_GetFriend(0)->tag);
    ASSERT_EQ_INT(0, Friends_GetJamPref(L"Eski#2222"));

    RemoveTestFriendsArtifacts();
}

static void test_search_history_store_and_utf8_json(void) {
    wchar_t histPath[MAX_PATH] = {0};
    BuildTestFilePath(L"test_search_history.json", histPath, MAX_PATH);
    DeleteFileW(histPath);

    SearchHistory_SetPath(histPath);
    SearchHistory_Init();
    ASSERT_EQ_INT(0, SearchHistory_GetCount());

    // 1. Bos ve sadece bosluk reddi
    ASSERT_FALSE(SearchHistory_Add(NULL));
    ASSERT_FALSE(SearchHistory_Add(L""));
    ASSERT_FALSE(SearchHistory_Add(L"   \t\r\n  "));
    ASSERT_EQ_INT(0, SearchHistory_GetCount());

    // 2. Trim ve ekleme
    ASSERT_TRUE(SearchHistory_Add(L"  Tarkan - Dudu  "));
    ASSERT_EQ_INT(1, SearchHistory_GetCount());
    ASSERT_EQ_WSTR(L"Tarkan - Dudu", SearchHistory_GetItem(0));

    // 3. Turkce case-insensitive tekillestirme ve en uste tasima
    SearchHistory_Clear();
    ASSERT_TRUE(SearchHistory_Add(L"\x015E" L"ebnem Ferah"));      // Şebnem Ferah
    ASSERT_TRUE(SearchHistory_Add(L"\x0130zel"));                   // İzel
    ASSERT_TRUE(SearchHistory_Add(L"I\x015F\x0131n Karaca"));       // Işın Karaca
    ASSERT_TRUE(SearchHistory_Add(L"\x015F" L"ebnem ferah"));       // şebnem ferah -> en uste!
    ASSERT_EQ_INT(3, SearchHistory_GetCount());
    ASSERT_EQ_WSTR(L"\x015F" L"ebnem ferah", SearchHistory_GetItem(0));
    ASSERT_EQ_WSTR(L"I\x015F\x0131n Karaca", SearchHistory_GetItem(1));
    ASSERT_EQ_WSTR(L"\x0130zel", SearchHistory_GetItem(2));

    ASSERT_TRUE(SearchHistory_Add(L"izel")); // İzel ile eslesip en uste tasinmali
    ASSERT_EQ_INT(3, SearchHistory_GetCount());
    ASSERT_EQ_WSTR(L"izel", SearchHistory_GetItem(0));

    ASSERT_TRUE(SearchHistory_Add(L"\x0131\x015F\x0131n karaca")); // ışın karaca -> Işın Karaca
    ASSERT_EQ_INT(3, SearchHistory_GetCount());
    ASSERT_EQ_WSTR(L"\x0131\x015F\x0131n karaca", SearchHistory_GetItem(0));

    // 4. Maksimum 15 oge siniri
    SearchHistory_Clear();
    for (int i = 1; i <= 18; i++) {
        wchar_t q[64];
        _snwprintf(q, 63, L"Sorgu %d", i);
        ASSERT_TRUE(SearchHistory_Add(q));
    }
    ASSERT_EQ_INT(15, SearchHistory_GetCount());
    ASSERT_EQ_WSTR(L"Sorgu 18", SearchHistory_GetItem(0));
    ASSERT_EQ_WSTR(L"Sorgu 4", SearchHistory_GetItem(14));

    // 5. Tekil silme
    ASSERT_FALSE(SearchHistory_RemoveAt(-1));
    ASSERT_FALSE(SearchHistory_RemoveAt(15));
    ASSERT_TRUE(SearchHistory_RemoveAt(0));
    ASSERT_EQ_INT(14, SearchHistory_GetCount());
    ASSERT_EQ_WSTR(L"Sorgu 17", SearchHistory_GetItem(0));
    ASSERT_TRUE(SearchHistory_GetItem(14) == NULL);

    // 6. JSON escape ve Turkce UTF-8 kalicilik round-trip
    const wchar_t *trQuery = L"T\x0131rnak \" \\ \t \x00E7\x011F\x0131\x00F6\x015F\x00FC\x00C7\x011E\x0130\x00D6\x015E\x00DC";
    ASSERT_TRUE(SearchHistory_Add(trQuery));
    ASSERT_TRUE(SearchHistory_Save(NULL));

    SearchHistory_Init();
    ASSERT_EQ_INT(0, SearchHistory_GetCount());
    ASSERT_TRUE(SearchHistory_Load(NULL));
    ASSERT_EQ_INT(15, SearchHistory_GetCount());
    ASSERT_EQ_WSTR(trQuery, SearchHistory_GetItem(0));

    // 7. Tumunu temizle ve kalicilik
    SearchHistory_Clear();
    ASSERT_EQ_INT(0, SearchHistory_GetCount());
    ASSERT_TRUE(SearchHistory_GetItem(0) == NULL);
    ASSERT_TRUE(SearchHistory_Save(NULL));
    SearchHistory_Init();
    ASSERT_TRUE(SearchHistory_Load(NULL));
    ASSERT_EQ_INT(0, SearchHistory_GetCount());

    SearchHistory_SetPath(NULL);
    DeleteFileW(histPath);
}

static void WriteUtf8TestFile(const wchar_t *path, const char *utf8Bytes, size_t len) {
    FILE *f = _wfopen(path, L"wb");
    if (f) {
        if (utf8Bytes && len > 0) fwrite(utf8Bytes, 1, len, f);
        fclose(f);
    }
}

static void test_user_playlists_json_import_and_inplace_replace(void) {
    Playlist_Init();
    Playlist_Clear();
    UserPlaylists_Init();

    // Kutuphanede 2 yerel parca olsun
    wchar_t localTrack1[MAX_PATH] = {0}, localTrack2[MAX_PATH] = {0};
    BuildTestFilePath(L"Sezen Aksu - Gulumse [abcDEF12345].mp3", localTrack1, MAX_PATH);
    BuildTestFilePath(L"Diskte Var - Parca.m4a", localTrack2, MAX_PATH);
    WriteUtf8TestFile(localTrack1, "audio1", 6);
    WriteUtf8TestFile(localTrack2, "audio2", 6);
    Playlist_Add(localTrack1);
    Playlist_Add(localTrack2);

    // 1. Coklu JSON + UTF-8 BOM + ters anahtar sirasi (tracks -> name -> id)
    wchar_t multiPath[MAX_PATH] = {0};
    BuildTestFilePath(L"multi_bom.json", multiPath, MAX_PATH);
    const char *multiJson =
        "\xEF\xBB\xBF{\"playlists\":[{\"tracks\":[\"aurns://sp/Tarkan - Dudu\",\"aurns://yt/dQw4w9WgXcQ|Rick Astley\"],"
        "\"name\":\"Ters S\xC4\xB1ra\",\"id\":\"pl_custom_1\"}]}";
    WriteUtf8TestFile(multiPath, multiJson, strlen(multiJson));

    wchar_t firstId[48] = {0};
    int impCnt = UserPlaylists_ImportJsonFile(multiPath, TRUE, firstId, 48);
    ASSERT_EQ_INT(1, impCnt);
    ASSERT_EQ_WSTR(L"pl_custom_1", firstId);
    ASSERT_EQ_INT(1, UserPlaylists_Count());
    const UserPlaylist *p0 = UserPlaylists_Get(0);
    ASSERT_TRUE(p0 != NULL);
    ASSERT_EQ_WSTR(L"Ters S\x0131ra", p0->name);
    ASSERT_EQ_INT(2, p0->trackCount);
    ASSERT_EQ_WSTR(L"aurns://sp/Tarkan - Dudu", p0->tracks[0].path);

    // 2. Tekil JSON (id yok) -> benzersiz pl_... ID uretmeli
    wchar_t singlePath[MAX_PATH] = {0};
    BuildTestFilePath(L"tekil.json", singlePath, MAX_PATH);
    const char *singleJson = "{\"name\":\"Tekil Liste\",\"tracks\":[\"aurns://sp/Tarkan - Dudu\"]}";
    WriteUtf8TestFile(singlePath, singleJson, strlen(singleJson));
    wchar_t singleId[48] = {0};
    ASSERT_EQ_INT(1, UserPlaylists_ImportJsonFile(singlePath, TRUE, singleId, 48));
    ASSERT_TRUE(wcsncmp(singleId, L"pl_", 3) == 0);
    ASSERT_EQ_INT(2, UserPlaylists_Count());

    // 3. Duz dizi JSON -> dosya adindan liste adi ("duz_liste")
    wchar_t flatPath[MAX_PATH] = {0};
    BuildTestFilePath(L"duz_liste.json", flatPath, MAX_PATH);
    const char *flatJson = "[\"aurns://yt/dQw4w9WgXcQ|Rick Astley - Never Gonna Give You Up\"]";
    WriteUtf8TestFile(flatPath, flatJson, strlen(flatJson));
    ASSERT_EQ_INT(1, UserPlaylists_ImportJsonFile(flatPath, TRUE, NULL, 0));
    ASSERT_EQ_INT(3, UserPlaylists_Count());
    ASSERT_EQ_WSTR(L"duz_liste", UserPlaylists_Get(2)->name);

    // 4. Cakisan liste adi ve ID -> ikinci kez multiPath import edilince ezmemeli, "Ters Sıra (2)" ve farkli ID
    wchar_t dupId[48] = {0};
    ASSERT_EQ_INT(1, UserPlaylists_ImportJsonFile(multiPath, TRUE, dupId, 48));
    ASSERT_EQ_INT(4, UserPlaylists_Count());
    ASSERT_TRUE(wcscmp(dupId, L"pl_custom_1") != 0);
    ASSERT_EQ_WSTR(L"Ters S\x0131ra (2)", UserPlaylists_Get(3)->name);

    // 5. Bozuk / 0-bayt / ilgisiz JSON reddedilmeli ve UserPlaylists_Count() degismemeli
    wchar_t badEmpty[MAX_PATH] = {0}, badBroken[MAX_PATH] = {0}, badUnrel[MAX_PATH] = {0};
    BuildTestFilePath(L"empty.json", badEmpty, MAX_PATH);
    BuildTestFilePath(L"broken.json", badBroken, MAX_PATH);
    BuildTestFilePath(L"unrelated.json", badUnrel, MAX_PATH);
    WriteUtf8TestFile(badEmpty, "", 0);
    WriteUtf8TestFile(badBroken, "{\"name\":\"X\",\"tracks\":[", 22);
    WriteUtf8TestFile(badUnrel, "{\"volume\":80}", 13);

    UserPlaylist parsedArr[4];
    int parsedCnt = 0;
    ASSERT_FALSE(UserPlaylists_ParseJsonFile(badEmpty, parsedArr, 4, &parsedCnt));
    ASSERT_FALSE(UserPlaylists_ParseJsonFile(badBroken, parsedArr, 4, &parsedCnt));
    ASSERT_FALSE(UserPlaylists_ParseJsonFile(badUnrel, parsedArr, 4, &parsedCnt));
    ASSERT_EQ_INT(-1, UserPlaylists_ImportJsonFile(badEmpty, TRUE, NULL, 0));
    ASSERT_EQ_INT(-1, UserPlaylists_ImportJsonFile(badBroken, TRUE, NULL, 0));
    ASSERT_EQ_INT(-1, UserPlaylists_ImportJsonFile(badUnrel, TRUE, NULL, 0));
    ASSERT_EQ_INT(4, UserPlaylists_Count());

    // 6. Android & var olmayan yerel yol -> yerel eslesme veya AKIS donusumu
    wchar_t crossPath[MAX_PATH] = {0};
    BuildTestFilePath(L"cross_platform.json", crossPath, MAX_PATH);
    char utf8Local2[MAX_PATH * 3] = {0};
    WideCharToMultiByte(CP_UTF8, 0, localTrack2, -1, utf8Local2, sizeof(utf8Local2) - 1, NULL, NULL);
    char escLocal2[MAX_PATH * 4] = {0};
    int ew = 0;
    for (int i = 0; utf8Local2[i]; i++) {
        if (utf8Local2[i] == '\\') { escLocal2[ew++] = '\\'; escLocal2[ew++] = '\\'; }
        else escLocal2[ew++] = utf8Local2[i];
    }
    escLocal2[ew] = '\0';

    char crossJson[2048];
    _snprintf(crossJson, sizeof(crossJson) - 1,
        "{\"name\":\"Cross\",\"tracks\":["
        "\"%s\","
        "\"/storage/emulated/0/Music/Sezen Aksu - Gulumse [abcDEF12345].mp3\","
        "\"/storage/emulated/0/Music/Yalin - Halbuki [zYxWvUt9876].m4a\","
        "\"D:\\\\Muzik\\\\Mabel Matiz - Antidepresan.mp3\","
        "\"aurns://sp/Tarkan - Dudu\""
        "]}", escLocal2);
    crossJson[sizeof(crossJson) - 1] = '\0';
    WriteUtf8TestFile(crossPath, crossJson, strlen(crossJson));

    ASSERT_EQ_INT(1, UserPlaylists_ImportJsonFile(crossPath, TRUE, NULL, 0));
    const UserPlaylist *cp = UserPlaylists_Get(4);
    ASSERT_TRUE(cp != NULL);
    ASSERT_EQ_INT(5, cp->trackCount);
    ASSERT_EQ_WSTR(localTrack2, cp->tracks[0].path);
    ASSERT_EQ_WSTR(localTrack1, cp->tracks[1].path);
    ASSERT_EQ_WSTR(L"aurns://yt/zYxWvUt9876|Yalin - Halbuki", cp->tracks[2].path);
    ASSERT_EQ_WSTR(L"aurns://sp/Mabel Matiz - Antidepresan", cp->tracks[3].path);
    ASSERT_EQ_WSTR(L"aurns://sp/Tarkan - Dudu", cp->tracks[4].path);

    // 7. Yerinde donusum sira koruma: [A, key, C] -> [A, newPath, C]
    int repIdx = UserPlaylists_Create(L"Yerinde", NULL, 0);
    ASSERT_TRUE(repIdx >= 0);
    const wchar_t *pA = L"C:\\Music\\A.mp3";
    const wchar_t *pKey = L"aurns://sp/Tarkan - Dudu";
    const wchar_t *pC = L"C:\\Music\\C.mp3";
    const wchar_t *pNew = L"C:\\Music\\Tarkan - Dudu [k1k2k3k4k5k].m4a";
    ASSERT_TRUE(UserPlaylists_AddTrack(repIdx, pA));
    ASSERT_TRUE(UserPlaylists_AddTrack(repIdx, pKey));
    ASSERT_TRUE(UserPlaylists_AddTrack(repIdx, pC));
    ASSERT_TRUE(UserPlaylists_ReplaceTrackAt(repIdx, 1, pNew));
    ASSERT_EQ_INT(3, UserPlaylists_Get(repIdx)->trackCount);
    ASSERT_EQ_WSTR(pA, UserPlaylists_Get(repIdx)->tracks[0].path);
    ASSERT_EQ_WSTR(pNew, UserPlaylists_Get(repIdx)->tracks[1].path);
    ASSERT_EQ_WSTR(pC, UserPlaylists_Get(repIdx)->tracks[2].path);

    // 8. Yerinde donusum yineleme korumasi: [newPath, key, C] -> trackCount == 2
    int dupRepIdx = UserPlaylists_Create(L"Yineleme", NULL, 0);
    ASSERT_TRUE(dupRepIdx >= 0);
    ASSERT_TRUE(UserPlaylists_AddTrack(dupRepIdx, pNew));
    ASSERT_TRUE(UserPlaylists_AddTrack(dupRepIdx, pKey));
    ASSERT_TRUE(UserPlaylists_AddTrack(dupRepIdx, pC));
    ASSERT_TRUE(UserPlaylists_ReplaceTrackAt(dupRepIdx, 1, pNew));
    ASSERT_EQ_INT(2, UserPlaylists_Get(dupRepIdx)->trackCount);
    ASSERT_EQ_WSTR(pNew, UserPlaylists_Get(dupRepIdx)->tracks[0].path);
    ASSERT_EQ_WSTR(pC, UserPlaylists_Get(dupRepIdx)->tracks[1].path);

    // 9. Tum listelerde ReplaceTrackPath(-1, ...) + Save/Load round-trip
    const wchar_t *oldAll = L"aurns://yt/dQw4w9WgXcQ|Rick Astley";
    const wchar_t *newAll = L"C:\\Music\\Rick Astley [dQw4w9WgXcQ].m4a";
    ASSERT_TRUE(UserPlaylists_ReplaceTrackPath(-1, oldAll, newAll));
    wchar_t savePath[MAX_PATH] = {0};
    BuildTestFilePath(L"saved_all_playlists.json", savePath, MAX_PATH);
    ASSERT_TRUE(UserPlaylists_Save(savePath));

    UserPlaylists_Free();
    UserPlaylists_Init();
    ASSERT_TRUE(UserPlaylists_Load(savePath));
    ASSERT_EQ_WSTR(newAll, UserPlaylists_Get(0)->tracks[1].path);
    ASSERT_EQ_WSTR(newAll, UserPlaylists_Get(3)->tracks[1].path);

    // 10. Geriye donuk uyumluluk: eski user_playlists.json formatini kayipsiz yukle
    wchar_t legacyPath[MAX_PATH] = {0};
    BuildTestFilePath(L"legacy_user_playlists.json", legacyPath, MAX_PATH);
    const char *legacyJson =
        "{\"playlists\":[{\"id\":\"pl_old_1\",\"name\":\"Eski Liste\",\"tracks\":[\"C:\\\\Muzik\\\\eski.mp3\"]}]}";
    WriteUtf8TestFile(legacyPath, legacyJson, strlen(legacyJson));
    UserPlaylists_Init();
    ASSERT_TRUE(UserPlaylists_Load(legacyPath));
    ASSERT_EQ_INT(1, UserPlaylists_Count());
    ASSERT_EQ_WSTR(L"pl_old_1", UserPlaylists_Get(0)->id);
    ASSERT_EQ_WSTR(L"Eski Liste", UserPlaylists_Get(0)->name);
    ASSERT_EQ_WSTR(L"C:\\Muzik\\eski.mp3", UserPlaylists_Get(0)->tracks[0].path);

    UserPlaylists_Free();
    Playlist_Free();
}

typedef struct {
    DlControl *ctrl;
    volatile LONG pausedOnce;
    volatile LONG lastPct;
} PauseTestProgressCtx;

static void OnPauseAt20Pct(int pct, void *userData) {
    PauseTestProgressCtx *pc = (PauseTestProgressCtx*)userData;
    InterlockedExchange(&pc->lastPct, pct);
    if (pct >= 20 && InterlockedCompareExchange(&pc->pausedOnce, 1, 0) == 0) {
        DlControl_Pause(pc->ctrl);
    }
}

typedef struct {
    DlSpeedRequest req;
    DlControl *ctrl;
    DlSpeedProgressFn fn;
    void *userData;
    BOOL result;
} RunDlThreadArg;

static DWORD WINAPI RunParallelExThread(LPVOID param) {
    RunDlThreadArg *a = (RunDlThreadArg*)param;
    a->result = DlSpeed_RunParallelHttpDownloadEx(&a->req, a->ctrl, a->fn, a->userData);
    return a->result ? 0 : 1;
}

static void test_dl_speed_pause_resume_and_cancel_cleanup(void) {
    WSADATA wsa;
    ASSERT_EQ_INT(0, WSAStartup(MAKEWORD(2, 2), &wsa));

    SOCKET ls = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    ASSERT_TRUE(ls != INVALID_SOCKET);
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;
    ASSERT_EQ_INT(0, bind(ls, (struct sockaddr*)&addr, sizeof(addr)));
    ASSERT_EQ_INT(0, listen(ls, 16));
    int addrLen = sizeof(addr);
    ASSERT_EQ_INT(0, getsockname(ls, (struct sockaddr*)&addr, &addrLen));
    unsigned short port = ntohs(addr.sin_port);

    const int PAYLOAD_LEN = 384 * 1024;
    unsigned char *expectedBytes = (unsigned char*)malloc((size_t)PAYLOAD_LEN);
    ASSERT_TRUE(expectedBytes != NULL);
    for (int i = 0; i < PAYLOAD_LEN; i++) {
        expectedBytes[i] = (unsigned char)((i * 29 + 7) & 0xFF);
    }

    LocalRangeServerCtx srvCtx = { ls, expectedBytes, PAYLOAD_LEN, 0, 16384, 10, 0 };
    HANDLE hSrvThread = CreateThread(NULL, 0, LocalRangeServerThread, &srvCtx, 0, NULL);
    ASSERT_TRUE(hSrvThread != NULL);

    wchar_t localUrl[128] = {0};
    _snwprintf(localUrl, 127, L"http://127.0.0.1:%u/pause_resume_track.m4a", (unsigned)port);
    wchar_t outPath[MAX_PATH] = {0}, partPath[MAX_PATH + 32] = {0}, resumePath[MAX_PATH + 32] = {0};
    BuildTestFilePath(L"pause_resume_out.m4a", outPath, MAX_PATH);
    _snwprintf(partPath, MAX_PATH + 31, L"%ls.part", outPath);
    _snwprintf(resumePath, MAX_PATH + 31, L"%ls.part.resume", outPath);
    DeleteFileW(outPath);
    DlSpeed_CleanupPartFiles(outPath);

    DlControl ctrl;
    DlControl_Init(&ctrl);
    DlControl_Begin(&ctrl);

    PauseTestProgressCtx pctx = { &ctrl, 0, 0 };
    RunDlThreadArg dlArg;
    memset(&dlArg, 0, sizeof(dlArg));
    dlArg.req.url = localUrl;
    dlArg.req.destPath = outPath;
    dlArg.req.knownTotalBytes = PAYLOAD_LEN;
    dlArg.req.maxChannels = 2;
    dlArg.ctrl = &ctrl;
    dlArg.fn = OnPauseAt20Pct;
    dlArg.userData = &pctx;

    HANDLE hDl = CreateThread(NULL, 0, RunParallelExThread, &dlArg, 0, NULL);
    ASSERT_TRUE(hDl != NULL);
    DWORD waitRes = WaitForSingleObject(hDl, 3000);
    CloseHandle(hDl);
    ASSERT_EQ_INT(WAIT_OBJECT_0, waitRes);
    ASSERT_FALSE(dlArg.result);
    ASSERT_EQ_INT(DL_STATE_PAUSED, DlControl_GetState(&ctrl));

    // Duraklatmada .part ve .part.resume korunmali, hedef dosya olmamali, ag trafigi 0 olmali
    ASSERT_TRUE(GetFileAttributesW(partPath) != INVALID_FILE_ATTRIBUTES);
    ASSERT_TRUE(GetFileAttributesW(resumePath) != INVALID_FILE_ATTRIBUTES);
    ASSERT_TRUE(GetFileAttributesW(outPath) == INVALID_FILE_ATTRIBUTES);

    Sleep(30);
    LONG sentAtPause = InterlockedCompareExchange(&srvCtx.bytesSent, 0, 0);
    Sleep(120);
    LONG sentAfterIdle = InterlockedCompareExchange(&srvCtx.bytesSent, 0, 0);
    ASSERT_EQ_INT(sentAtPause, sentAfterIdle);

    // Devam ettir -> kaldigi bayttan tamamla
    DlControl_Resume(&ctrl);
    srvCtx.chunkDelayMs = 0;
    InterlockedExchange(&srvCtx.bytesSent, 0);
    dlArg.fn = NULL;
    dlArg.userData = NULL;
    BOOL resumeOk = DlSpeed_RunParallelHttpDownloadEx(&dlArg.req, &ctrl, NULL, NULL);
    LONG bytesSentOnResume = InterlockedCompareExchange(&srvCtx.bytesSent, 0, 0);

    ASSERT_TRUE(resumeOk);
    ASSERT_TRUE(bytesSentOnResume > 0 && bytesSentOnResume < PAYLOAD_LEN);
    ASSERT_TRUE(GetFileAttributesW(partPath) == INVALID_FILE_ATTRIBUTES);
    ASSERT_TRUE(GetFileAttributesW(resumePath) == INVALID_FILE_ATTRIBUTES);

    FILE *fp = _wfopen(outPath, L"rb");
    ASSERT_TRUE(fp != NULL);
    unsigned char *actualBytes = (unsigned char*)malloc((size_t)PAYLOAD_LEN);
    ASSERT_TRUE(actualBytes != NULL);
    size_t got = fread(actualBytes, 1, (size_t)PAYLOAD_LEN, fp);
    fclose(fp);
    ASSERT_EQ_INT(PAYLOAD_LEN, (int)got);
    ASSERT_EQ_INT(0, memcmp(expectedBytes, actualBytes, (size_t)PAYLOAD_LEN));
    free(actualBytes);

    // Ikinci senaryo: Pause -> Cancel yaptiginda .part ve .part.resume temizlenmeli
    DeleteFileW(outPath);
    DlControl_Begin(&ctrl);
    srvCtx.chunkDelayMs = 10;
    pctx.pausedOnce = 0;
    pctx.lastPct = 0;
    dlArg.fn = OnPauseAt20Pct;
    dlArg.userData = &pctx;
    hDl = CreateThread(NULL, 0, RunParallelExThread, &dlArg, 0, NULL);
    ASSERT_TRUE(hDl != NULL);
    ASSERT_EQ_INT(WAIT_OBJECT_0, WaitForSingleObject(hDl, 3000));
    CloseHandle(hDl);
    ASSERT_EQ_INT(DL_STATE_PAUSED, DlControl_GetState(&ctrl));
    ASSERT_TRUE(GetFileAttributesW(partPath) != INVALID_FILE_ATTRIBUTES);
    ASSERT_TRUE(GetFileAttributesW(resumePath) != INVALID_FILE_ATTRIBUTES);

    DlControl_Cancel(&ctrl);
    ASSERT_EQ_INT(DL_STATE_CANCELLED, DlControl_GetState(&ctrl));
    ASSERT_TRUE(GetFileAttributesW(partPath) == INVALID_FILE_ATTRIBUTES);
    ASSERT_TRUE(GetFileAttributesW(resumePath) == INVALID_FILE_ATTRIBUTES);

    DlControl_Destroy(&ctrl);
    srvCtx.stop = 1;
    WaitForSingleObject(hSrvThread, 3000);
    CloseHandle(hSrvThread);
    closesocket(ls);
    WSACleanup();
    free(expectedBytes);
}

static volatile LONG g_hookCalls = 0;
static volatile LONG g_hookStarted = 0;
static volatile LONG g_hookShouldFailOnStop = 1;

static BOOL MockSearchDownloadHook(const wchar_t *targetSpec,
                                   const wchar_t *destFolder,
                                   DlControl *ctrl,
                                   YtDlpProgressFn onProgress,
                                   void *userData) {
    (void)targetSpec;
    (void)destFolder;
    InterlockedIncrement(&g_hookCalls);
    InterlockedExchange(&g_hookStarted, 1);
    if (onProgress) onProgress(25, userData);
    for (int i = 0; i < 40; i++) {
        if (ctrl && __atomic_load_n(&ctrl->stopFlag, __ATOMIC_ACQUIRE) != 0) {
            return g_hookShouldFailOnStop ? FALSE : TRUE;
        }
        Sleep(10);
    }
    if (onProgress) onProgress(100, userData);
    return TRUE;
}

static void test_search_engine_download_state_machine(void) {
    SearchEngine_Init(NULL, g_testDir);
    SearchEngine_SetDownloadHookForTest(MockSearchDownloadHook);
    InterlockedExchange(&g_hookCalls, 0);
    InterlockedExchange(&g_hookStarted, 0);

    SearchEngineItem items[2];
    memset(items, 0, sizeof(items));
    wcscpy(items[0].id, L"vid00000001");
    wcscpy(items[0].cleanTitle, L"Birinci Sarki");
    wcscpy(items[0].url, L"https://www.youtube.com/watch?v=vid00000001");
    wcscpy(items[1].id, L"vid00000002");
    wcscpy(items[1].cleanTitle, L"Ikinci Sarki");
    wcscpy(items[1].url, L"https://www.youtube.com/watch?v=vid00000002");
    SearchEngine_SetResultsForTest(items, 2);

    ASSERT_EQ_INT(DL_STATE_IDLE, SearchEngine_GetDownloadState());
    ASSERT_TRUE(SearchEngine_StartDownload(0, g_testDir));
    ASSERT_TRUE(SearchEngine_StartDownload(1, g_testDir));

    for (int w = 0; w < 50 && InterlockedCompareExchange(&g_hookStarted, 0, 0) == 0; w++) {
        Sleep(10);
    }
    ASSERT_EQ_INT(DL_STATE_DOWNLOADING, SearchEngine_GetDownloadState());
    ASSERT_TRUE(SearchEngine_IsDownloading());
    ASSERT_EQ_INT(1, SearchEngine_GetQueueCount());
    ASSERT_EQ_INT(0, SearchEngine_GetActiveDownloadIndex());

    // Pause -> aktif parca ve kuyruk korunmali, thread durmali
    ASSERT_TRUE(SearchEngine_PauseDownloads());
    ASSERT_EQ_INT(DL_STATE_PAUSED, SearchEngine_GetDownloadState());
    ASSERT_TRUE(SearchEngine_IsPaused());
    ASSERT_FALSE(SearchEngine_IsDownloading());
    ASSERT_EQ_INT(1, SearchEngine_GetQueueCount());
    ASSERT_EQ_INT(0, SearchEngine_GetActiveDownloadIndex());

    LONG callsAtPause = InterlockedCompareExchange(&g_hookCalls, 0, 0);
    Sleep(80);
    ASSERT_EQ_INT(callsAtPause, InterlockedCompareExchange(&g_hookCalls, 0, 0));

    // Resume -> kaldigi parca (0) ve kuyruktaki parca (1) tamamlansin
    ASSERT_TRUE(SearchEngine_ResumeDownloads());
    for (int w = 0; w < 200 && SearchEngine_GetDownloadState() != DL_STATE_IDLE; w++) {
        Sleep(15);
    }
    ASSERT_EQ_INT(DL_STATE_IDLE, SearchEngine_GetDownloadState());
    ASSERT_FALSE(SearchEngine_IsDownloading());
    ASSERT_FALSE(SearchEngine_IsPaused());
    ASSERT_EQ_INT(0, SearchEngine_GetQueueCount());

    SearchEngineItem check0, check1;
    ASSERT_TRUE(SearchEngine_CopyItem(0, &check0));
    ASSERT_TRUE(SearchEngine_CopyItem(1, &check1));
    ASSERT_TRUE(check0.downloaded);
    ASSERT_TRUE(check1.downloaded);

    // Pause -> Cancel akisi
    items[0].downloaded = FALSE;
    items[1].downloaded = FALSE;
    SearchEngine_SetResultsForTest(items, 2);
    InterlockedExchange(&g_hookStarted, 0);
    ASSERT_TRUE(SearchEngine_StartDownload(0, g_testDir));
    ASSERT_TRUE(SearchEngine_StartDownload(1, g_testDir));
    for (int w = 0; w < 50 && InterlockedCompareExchange(&g_hookStarted, 0, 0) == 0; w++) {
        Sleep(10);
    }
    ASSERT_TRUE(SearchEngine_PauseDownloads());
    ASSERT_EQ_INT(DL_STATE_PAUSED, SearchEngine_GetDownloadState());

    SearchEngine_CancelDownloads();
    ASSERT_EQ_INT(DL_STATE_CANCELLED, SearchEngine_GetDownloadState());
    ASSERT_FALSE(SearchEngine_IsPaused());
    ASSERT_FALSE(SearchEngine_IsDownloading());
    ASSERT_EQ_INT(0, SearchEngine_GetQueueCount());
    ASSERT_EQ_INT(-1, SearchEngine_GetActiveDownloadIndex());

    SearchEngine_Shutdown();
}

int main(void) {
    SetConsoleOutputCP(CP_UTF8);
    SetupIsolatedTestEnv();

    printf("=== AURNS Windows C99 Birim Test Paketi ===\n");
    RUN_TEST(test_playlist_cleaning_and_matching);
    RUN_TEST(test_playlist_smart_import_export);
    RUN_TEST(test_config_save_and_load_roundtrip);
    RUN_TEST(test_network_tag_encoding_and_id_extraction);
    RUN_TEST(test_friends_requests_rename_and_status);
    RUN_TEST(test_jam_host_and_guest_lifecycle);
    RUN_TEST(test_jam_room_code_normalization_and_join_by_code);
    RUN_TEST(test_updater_versions_manifest_and_pe_header);
    RUN_TEST(test_dl_speed_helpers_and_parallel_http_engine);
    RUN_TEST(test_innertube_parsers_and_video_id_extraction);
    RUN_TEST(test_user_playlists_unlimited_crud_and_persistence);
    RUN_TEST(test_search_queue_api);
    RUN_TEST(test_stream_proxy_range_parsing);
    RUN_TEST(test_exact_youtube_matching_and_device_sync);
    RUN_TEST(test_spotify_embed_and_online_playlist_keys);
    RUN_TEST(test_friends_jam_pref_and_backwards_compat);
    RUN_TEST(test_search_history_store_and_utf8_json);
    RUN_TEST(test_user_playlists_json_import_and_inplace_replace);
    RUN_TEST(test_dl_speed_pause_resume_and_cancel_cleanup);
    RUN_TEST(test_search_engine_download_state_machine);

    CleanupDirectoryRecursive(g_testDir);

    printf("Sonuc: %d test calistirildi, %d basarisiz.\n", g_totalTests, g_failedTests);
    return (g_failedTests == 0) ? 0 : 1;
}
