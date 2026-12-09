package com.aurns.player.friends

import org.json.JSONObject
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File

class SocialPreferencesTest {

    @get:Rule
    val tempFolder = TemporaryFolder()

    @Test
    fun normalizeAndValidateJamPref_clampsInvalidValuesToAskDefault() {
        for (valid in 0..3) {
            assertTrue(SocialPreferences.isValidJamPref(valid))
            assertEquals(valid, SocialPreferences.normalizeJamPref(valid))
        }
        assertFalse(SocialPreferences.isValidJamPref(-1))
        assertFalse(SocialPreferences.isValidJamPref(4))
        assertEquals(SocialPreferences.JAM_PREF_ASK, SocialPreferences.normalizeJamPref(-1))
        assertEquals(SocialPreferences.JAM_PREF_ASK, SocialPreferences.normalizeJamPref(4))
        assertEquals(SocialPreferences.JAM_PREF_ASK, SocialPreferences.normalizeJamPref(99))
    }

    @Test
    fun parseFriendsArray_handlesLegacySchemaWithoutJamPrefAndPreservesExistingPrefs() {
        val legacyJson = """
            [
              {"tag":"Utkuu#7199","name":"Utkuu"},
              {"tag":"Kaan#5421","name":"Kaan","jam_pref":2},
              {"tag":"Ece#8810","name":"Ece","jam_pref":3},
              {"tag":"Mert#1122","name":"Mert","jam_pref":99},
              {"tag":"UtkuuYeni#7199","name":"UtkuuYeni","jam_pref":1}
            ]
        """.trimIndent()

        val friends = SocialPreferences.parseFriendsArray(legacyJson)
        assertEquals(4, friends.size)

        assertEquals("Utkuu#7199", friends[0].tag)
        assertEquals(SocialPreferences.JAM_PREF_ASK, friends[0].jamPref)

        assertEquals("Kaan#5421", friends[1].tag)
        assertEquals(SocialPreferences.JAM_PREF_KEEP, friends[1].jamPref)

        assertEquals("Ece#8810", friends[2].tag)
        assertEquals(SocialPreferences.JAM_PREF_DELETE, friends[2].jamPref)

        assertEquals("Mert#1122", friends[3].tag)
        assertEquals(SocialPreferences.JAM_PREF_ASK, friends[3].jamPref)
    }

    @Test
    fun serializeFriendsArray_writesFlatSchemaCompatibleWithDesktopFriendsJson() {
        val items = listOf(
            FriendItem(tag = "Selim#4770", name = "Selim", isOnline = true, jamPref = 1),
            FriendItem(tag = "Utkuu#7199", name = "Utkuu", jamPref = 3),
            FriendItem(tag = "Invalid#9999", name = "Invalid", jamPref = 7)
        )

        val arr = SocialPreferences.serializeFriendsArray(items)
        assertEquals(3, arr.length())

        val firstObj = arr.getJSONObject(0)
        assertEquals(setOf("tag", "name", "jam_pref"), firstObj.keys().asSequence().toSet())
        assertEquals("Selim#4770", firstObj.getString("tag"))
        assertEquals("Selim", firstObj.getString("name"))
        assertEquals(1, firstObj.getInt("jam_pref"))
        assertEquals(0, arr.getJSONObject(2).getInt("jam_pref"))

        val reparsed = SocialPreferences.parseFriendsArray(arr.toString())
        assertEquals(3, reparsed.size)
        assertEquals(1, reparsed[0].jamPref)
        assertEquals(3, reparsed[1].jamPref)
        assertEquals(0, reparsed[2].jamPref)
    }

    @Test
    fun canonicalKeyAndMap_preservesJamPrefAcrossFriendRename() {
        val map = mutableMapOf<String, Int>()
        assertTrue(SocialPreferences.putJamPrefInMap(map, "Selim#4829", SocialPreferences.JAM_PREF_DELETE))
        assertEquals(SocialPreferences.JAM_PREF_DELETE, SocialPreferences.getJamPrefFromMap(map, "YeniSelim#4829"))

        val serialized = SocialPreferences.serializeJamPrefsMap(map)
        val parsed = SocialPreferences.parseJamPrefsMap(serialized)
        assertEquals(SocialPreferences.JAM_PREF_DELETE, SocialPreferences.getJamPrefFromMap(parsed, "BaskaAd#4829"))

        val friends = SocialPreferences.parseFriendsArray(
            """[{"tag":"YeniSelim#4829","name":"YeniSelim"}]""",
            prefsMap = parsed
        )
        assertEquals(1, friends.size)
        assertEquals(SocialPreferences.JAM_PREF_DELETE, friends[0].jamPref)

        assertTrue(SocialPreferences.removeJamPrefFromMap(parsed, "YeniSelim#4829"))
        assertEquals(SocialPreferences.JAM_PREF_ASK, SocialPreferences.getJamPrefFromMap(parsed, "YeniSelim#4829"))
    }

    @Test
    fun backupDocumentRoundTrip_recoversFromInternalAndExternalBackupFiles() {
        val internalFile = File(tempFolder.root, "internal/aurns_friends.json")
        val externalFile = File(tempFolder.root, "external/Music/Aurns/.aurns_friends.json")

        val friends = listOf(
            FriendItem(tag = "Ali#1001", name = "Ali", jamPref = SocialPreferences.JAM_PREF_STREAM),
            FriendItem(tag = "Veli#2002", name = "Veli", jamPref = SocialPreferences.JAM_PREF_KEEP)
        )
        val pending = listOf(FriendRequest(tag = "Can#3003", name = "Can"))
        val doc = SocialPreferences.buildFriendsBackupDocument(friends, pending)
        SocialPreferences.writeBackupFiles(doc, internalFile, externalFile)

        val (recoveredFriendsJson, recoveredPendingJson) = SocialPreferences.loadFriendsAndPendingWithBackups(
            prefsFriendsJson = "[]",
            prefsPendingJson = "[]",
            internalBackupFile = internalFile,
            externalBackupFile = externalFile
        )
        val recoveredFriends = SocialPreferences.parseFriendsArray(recoveredFriendsJson)
        val recoveredPending = SocialPreferences.parsePendingArray(recoveredPendingJson)
        assertEquals(2, recoveredFriends.size)
        assertEquals(SocialPreferences.JAM_PREF_STREAM, recoveredFriends[0].jamPref)
        assertEquals(SocialPreferences.JAM_PREF_KEEP, recoveredFriends[1].jamPref)
        assertEquals(1, recoveredPending.size)
        assertEquals("Can#3003", recoveredPending[0].tag)

        // Dahili dosya bozuksa harici yedekten kurtarabilmeli
        internalFile.writeText("{bozuk json!!!")
        val (fromExtF, fromExtP) = SocialPreferences.loadFriendsAndPendingWithBackups(
            prefsFriendsJson = "[]",
            prefsPendingJson = "[]",
            internalBackupFile = internalFile,
            externalBackupFile = externalFile
        )
        assertEquals(2, SocialPreferences.parseFriendsArray(fromExtF).size)
        assertEquals(1, SocialPreferences.parsePendingArray(fromExtP).size)
    }

    @Test
    fun legacyKeepDownloadsMigration_onlyAppliesWhenExplicitlyPresent() {
        assertEquals(
            SocialPreferences.JAM_PREF_ASK,
            SocialPreferences.legacyKeepDownloadsToJamPref(hasExplicitKey = false, keepDownloads = false)
        )
        assertEquals(
            SocialPreferences.JAM_PREF_KEEP,
            SocialPreferences.legacyKeepDownloadsToJamPref(hasExplicitKey = true, keepDownloads = true)
        )
        assertEquals(
            SocialPreferences.JAM_PREF_DELETE,
            SocialPreferences.legacyKeepDownloadsToJamPref(hasExplicitKey = true, keepDownloads = false)
        )

        val initialFriends = listOf(
            FriendItem(tag = "A#1001", name = "A", jamPref = SocialPreferences.JAM_PREF_ASK),
            FriendItem(tag = "B#2002", name = "B", jamPref = SocialPreferences.JAM_PREF_STREAM)
        )
        val map = mutableMapOf("2002" to SocialPreferences.JAM_PREF_STREAM)

        // Eski anahtar yoksa dokunma
        val (noKeyFriends, noKeyMigrated) = SocialPreferences.applyLegacyKeepDownloadsMigration(
            friends = initialFriends,
            prefsMap = map,
            hasLegacyKey = false,
            legacyKeepDownloads = true,
            alreadyMigrated = false
        )
        assertFalse(noKeyMigrated)
        assertEquals(SocialPreferences.JAM_PREF_ASK, noKeyFriends[0].jamPref)

        // Eski anahtar varsa yalnızca açık tercihi olmayan arkadaşlara uygula
        val (migratedFriends, didMigrate) = SocialPreferences.applyLegacyKeepDownloadsMigration(
            friends = initialFriends,
            prefsMap = map,
            hasLegacyKey = true,
            legacyKeepDownloads = true,
            alreadyMigrated = false
        )
        assertTrue(didMigrate)
        assertEquals(SocialPreferences.JAM_PREF_KEEP, migratedFriends[0].jamPref)
        assertEquals(SocialPreferences.JAM_PREF_STREAM, migratedFriends[1].jamPref)

        // Zaten migrate edildiyse tekrar ezme
        val (againFriends, againFlag) = SocialPreferences.applyLegacyKeepDownloadsMigration(
            friends = migratedFriends,
            prefsMap = map,
            hasLegacyKey = true,
            legacyKeepDownloads = false,
            alreadyMigrated = true
        )
        assertFalse(againFlag)
        assertEquals(SocialPreferences.JAM_PREF_KEEP, againFriends[0].jamPref)
    }

    @Test
    fun shouldKeepDownloadedTrack_andTwoArgFriendItem_preserveDefaults() {
        val twoArg = FriendItem(tag = "Test#1234", name = "Test")
        assertEquals(SocialPreferences.JAM_PREF_ASK, twoArg.jamPref)

        assertFalse(SocialPreferences.shouldKeepDownloadedTrack(SocialPreferences.JAM_PREF_STREAM, legacyKeepDownloads = true))
        assertTrue(SocialPreferences.shouldKeepDownloadedTrack(SocialPreferences.JAM_PREF_KEEP, legacyKeepDownloads = false))
        assertFalse(SocialPreferences.shouldKeepDownloadedTrack(SocialPreferences.JAM_PREF_DELETE, legacyKeepDownloads = true))
        assertTrue(SocialPreferences.shouldKeepDownloadedTrack(SocialPreferences.JAM_PREF_ASK, legacyKeepDownloads = true))
        assertFalse(SocialPreferences.shouldKeepDownloadedTrack(SocialPreferences.JAM_PREF_ASK, legacyKeepDownloads = false))
    }
}
