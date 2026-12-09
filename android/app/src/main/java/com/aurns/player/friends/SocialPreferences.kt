package com.aurns.player.friends

import android.content.Context
import org.json.JSONArray
import org.json.JSONObject
import java.io.File

data class LoadedSocialData(
    val friends: List<FriendItem>,
    val pending: List<FriendRequest>,
    val jamPrefsMap: MutableMap<String, Int>
)

/**
 * Saf JVM üzerinde test edilebilir arkadaş Jam tercihleri ve kalıcılık çekirdeği.
 * Hiçbir `android.*` bağımlılığı taşımaz; `friends.json` ile düz şema uyumluluğunu korur.
 */
object SocialPreferences {

    const val JAM_PREF_ASK = 0
    const val JAM_PREF_STREAM = 1
    const val JAM_PREF_KEEP = 2
    const val JAM_PREF_DELETE = 3
    const val DEFAULT_JAM_PREF = JAM_PREF_ASK

    const val PREFS_NAME = "aurns_friends_prefs"
    const val KEY_FRIENDS_JSON = "friends_json"
    const val KEY_PENDING_JSON = "pending_json"
    const val KEY_JAM_PREFS_MAP = "friend_jam_prefs"
    const val KEY_LEGACY_MIGRATED = "jam_keep_downloads_migrated"

    fun isValidJamPref(pref: Int): Boolean = pref in JAM_PREF_ASK..JAM_PREF_DELETE

    fun normalizeJamPref(pref: Int): Int = if (isValidJamPref(pref)) pref else DEFAULT_JAM_PREF

    fun canonicalFriendKey(tag: String): String {
        val trimmed = tag.trim()
        if (trimmed.isEmpty()) return ""
        val tagId = FriendsProtocol.extractTagId(trimmed)
        return if (tagId.length >= 3) tagId else FriendsProtocol.tagToTopicKey(trimmed)
    }

    fun legacyKeepDownloadsToJamPref(hasExplicitKey: Boolean, keepDownloads: Boolean): Int {
        if (!hasExplicitKey) return DEFAULT_JAM_PREF
        return if (keepDownloads) JAM_PREF_KEEP else JAM_PREF_DELETE
    }

    fun shouldKeepDownloadedTrack(jamPref: Int, legacyKeepDownloads: Boolean = false): Boolean {
        return when (normalizeJamPref(jamPref)) {
            JAM_PREF_KEEP -> true
            JAM_PREF_STREAM, JAM_PREF_DELETE -> false
            else -> legacyKeepDownloads
        }
    }

    fun labelForJamPref(pref: Int): String = when (normalizeJamPref(pref)) {
        JAM_PREF_STREAM -> "İndirmeden Akıştan Çal"
        JAM_PREF_KEEP -> "İndir ve Kütüphanede Kalsın"
        JAM_PREF_DELETE -> "İndir ama Jam Bitince Sil"
        else -> "Her Jam Başladığında Bana Sor"
    }

    fun parseJamPrefsMap(jsonStr: String?): MutableMap<String, Int> {
        val out = LinkedHashMap<String, Int>()
        if (jsonStr.isNullOrBlank()) return out
        try {
            val obj = JSONObject(jsonStr)
            val keys = obj.keys()
            while (keys.hasNext()) {
                val rawKey = keys.next()?.trim().orEmpty()
                if (rawKey.isEmpty() || obj.isNull(rawKey)) continue
                val canonical = canonicalFriendKey(rawKey).ifBlank { rawKey }
                val rawVal = obj.opt(rawKey)
                val parsed = when (rawVal) {
                    is Number -> rawVal.toInt()
                    is String -> rawVal.trim().toIntOrNull()
                    else -> null
                } ?: continue
                out[canonical] = normalizeJamPref(parsed)
            }
        } catch (_: Exception) {}
        return out
    }

    fun serializeJamPrefsMap(map: Map<String, Int>): String {
        val obj = JSONObject()
        for ((rawKey, value) in map) {
            val cleanKey = rawKey.trim()
            if (cleanKey.isNotEmpty()) {
                obj.put(cleanKey, normalizeJamPref(value))
            }
        }
        return obj.toString()
    }

    fun getJamPrefFromMap(
        map: Map<String, Int>,
        tag: String,
        fallback: Int = DEFAULT_JAM_PREF
    ): Int {
        val canonical = canonicalFriendKey(tag)
        if (canonical.isNotEmpty()) {
            map[canonical]?.let { return normalizeJamPref(it) }
        }
        val topicKey = FriendsProtocol.tagToTopicKey(tag)
        if (topicKey.isNotEmpty()) {
            map[topicKey]?.let { return normalizeJamPref(it) }
        }
        map[tag.trim()]?.let { return normalizeJamPref(it) }
        return normalizeJamPref(fallback)
    }

    fun putJamPrefInMap(map: MutableMap<String, Int>, tag: String, jamPref: Int): Boolean {
        val canonical = canonicalFriendKey(tag)
        if (canonical.isEmpty()) return false
        val normalized = normalizeJamPref(jamPref)
        val topicKey = FriendsProtocol.tagToTopicKey(tag)
        if (topicKey.isNotEmpty() && topicKey != canonical) {
            map.remove(topicKey)
        }
        map[canonical] = normalized
        return true
    }

    fun removeJamPrefFromMap(map: MutableMap<String, Int>, tag: String): Boolean {
        val canonical = canonicalFriendKey(tag)
        val topicKey = FriendsProtocol.tagToTopicKey(tag)
        var removed = false
        if (canonical.isNotEmpty() && map.remove(canonical) != null) removed = true
        if (topicKey.isNotEmpty() && map.remove(topicKey) != null) removed = true
        if (map.remove(tag.trim()) != null) removed = true
        return removed
    }

    private fun extractOptionalJamPref(obj: JSONObject): Int? {
        if (!obj.has("jam_pref") || obj.isNull("jam_pref")) return null
        val raw = obj.opt("jam_pref")
        val parsed = when (raw) {
            is Number -> raw.toInt()
            is String -> raw.trim().toIntOrNull()
            else -> null
        } ?: return DEFAULT_JAM_PREF
        return normalizeJamPref(parsed)
    }

    fun parseFriendsArray(
        friendsJson: String?,
        prefsMap: Map<String, Int> = emptyMap(),
        defaultWhenMissing: Int = DEFAULT_JAM_PREF
    ): List<FriendItem> {
        val out = mutableListOf<FriendItem>()
        if (friendsJson.isNullOrBlank()) return out
        val safeDefault = normalizeJamPref(defaultWhenMissing)
        try {
            val arr = JSONArray(friendsJson)
            for (i in 0 until arr.length()) {
                val obj = arr.optJSONObject(i) ?: continue
                val t = obj.optString("tag", "").trim()
                val n = obj.optString("name", "").trim()
                if (t.isNotBlank() && out.none { FriendsProtocol.sameUserTag(it.tag, t) }) {
                    val prefFromJson = extractOptionalJamPref(obj)
                    val resolvedPref = prefFromJson ?: getJamPrefFromMap(prefsMap, t, safeDefault)
                    out.add(
                        FriendItem(
                            tag = t,
                            name = n.ifBlank { t },
                            jamPref = resolvedPref
                        )
                    )
                }
            }
        } catch (_: Exception) {}
        return out
    }

    fun serializeFriendsArray(friends: List<FriendItem>): JSONArray {
        val arr = JSONArray()
        for (f in friends) {
            arr.put(JSONObject().apply {
                put("tag", f.tag)
                put("name", f.name)
                put("jam_pref", normalizeJamPref(f.jamPref))
            })
        }
        return arr
    }

    fun parsePendingArray(pendingJson: String?): List<FriendRequest> {
        val out = mutableListOf<FriendRequest>()
        if (pendingJson.isNullOrBlank()) return out
        try {
            val arr = JSONArray(pendingJson)
            for (i in 0 until arr.length()) {
                val obj = arr.optJSONObject(i) ?: continue
                val t = obj.optString("tag", "").trim()
                val n = obj.optString("name", "").trim()
                if (t.isNotBlank() && out.none { FriendsProtocol.sameUserTag(it.tag, t) }) {
                    out.add(FriendRequest(tag = t, name = n.ifBlank { t }))
                }
            }
        } catch (_: Exception) {}
        return out
    }

    fun serializePendingArray(pending: List<FriendRequest>): JSONArray {
        val arr = JSONArray()
        for (p in pending) {
            arr.put(JSONObject().apply {
                put("tag", p.tag)
                put("name", p.name)
            })
        }
        return arr
    }

    fun buildFriendsBackupDocument(
        friends: List<FriendItem>,
        pending: List<FriendRequest>
    ): JSONObject {
        return JSONObject().apply {
            put("friends", serializeFriendsArray(friends))
            put("pending", serializePendingArray(pending))
        }
    }

    private fun isEffectivelyEmptyArray(raw: String?): Boolean {
        val trimmed = raw?.trim().orEmpty()
        return trimmed.isEmpty() || trimmed == "[]"
    }

    fun loadFriendsAndPendingWithBackups(
        prefsFriendsJson: String?,
        prefsPendingJson: String?,
        internalBackupFile: File?,
        externalBackupFile: File?
    ): Pair<String, String> {
        var fJson = prefsFriendsJson?.trim().takeUnless { it.isNullOrEmpty() } ?: "[]"
        var pJson = prefsPendingJson?.trim().takeUnless { it.isNullOrEmpty() } ?: "[]"

        if (isEffectivelyEmptyArray(fJson) || isEffectivelyEmptyArray(pJson)) {
            val backupSources = listOfNotNull(internalBackupFile, externalBackupFile)
            for (file in backupSources) {
                try {
                    if (!file.exists()) continue
                    val root = JSONObject(file.readText())
                    if (isEffectivelyEmptyArray(fJson)) {
                        val fArr = root.optJSONArray("friends")
                        if (fArr != null) fJson = fArr.toString()
                    }
                    if (isEffectivelyEmptyArray(pJson)) {
                        val pArr = root.optJSONArray("pending")
                        if (pArr != null) pJson = pArr.toString()
                    }
                } catch (_: Exception) {}
            }
        }
        return fJson to pJson
    }

    fun writeBackupFiles(document: JSONObject, vararg targets: File?) {
        val jsonStr = document.toString()
        for (target in targets) {
            if (target == null) continue
            try {
                target.parentFile?.let { parent ->
                    if (!parent.exists()) parent.mkdirs()
                }
                target.writeText(jsonStr)
            } catch (_: Exception) {}
        }
    }

    fun applyLegacyKeepDownloadsMigration(
        friends: List<FriendItem>,
        prefsMap: MutableMap<String, Int>,
        hasLegacyKey: Boolean,
        legacyKeepDownloads: Boolean,
        alreadyMigrated: Boolean
    ): Pair<List<FriendItem>, Boolean> {
        if (alreadyMigrated || !hasLegacyKey) {
            return friends to false
        }
        val migratedPref = legacyKeepDownloadsToJamPref(hasExplicitKey = true, keepDownloads = legacyKeepDownloads)
        var changed = false
        val updated = friends.map { f ->
            val key = canonicalFriendKey(f.tag)
            val alreadyInMap = key.isNotEmpty() && prefsMap.containsKey(key)
            if (!alreadyInMap && f.jamPref == DEFAULT_JAM_PREF) {
                if (key.isNotEmpty()) prefsMap[key] = migratedPref
                changed = true
                f.copy(jamPref = migratedPref)
            } else {
                if (key.isNotEmpty() && !alreadyInMap) {
                    prefsMap[key] = normalizeJamPref(f.jamPref)
                }
                f
            }
        }
        return updated to (changed || friends.isEmpty())
    }
}

class SocialPreferencesStore(context: Context) {

    private val friendsPrefs = context.getSharedPreferences(SocialPreferences.PREFS_NAME, Context.MODE_PRIVATE)
    private val playerPrefs = context.getSharedPreferences("aurns_player_prefs", Context.MODE_PRIVATE)

    fun loadAll(internalFile: File?, externalFile: File?): LoadedSocialData {
        val map = SocialPreferences.parseJamPrefsMap(
            friendsPrefs.getString(SocialPreferences.KEY_JAM_PREFS_MAP, null)
        )
        val (friendsJson, pendingJson) = SocialPreferences.loadFriendsAndPendingWithBackups(
            prefsFriendsJson = friendsPrefs.getString(SocialPreferences.KEY_FRIENDS_JSON, "[]"),
            prefsPendingJson = friendsPrefs.getString(SocialPreferences.KEY_PENDING_JSON, "[]"),
            internalBackupFile = internalFile,
            externalBackupFile = externalFile
        )
        val friends = SocialPreferences.parseFriendsArray(friendsJson, map, SocialPreferences.DEFAULT_JAM_PREF)
        for (f in friends) {
            SocialPreferences.putJamPrefInMap(map, f.tag, f.jamPref)
        }
        val pending = SocialPreferences.parsePendingArray(pendingJson)
        return LoadedSocialData(friends = friends, pending = pending, jamPrefsMap = map)
    }

    fun saveAll(
        friends: List<FriendItem>,
        pending: List<FriendRequest>,
        jamPrefsMap: Map<String, Int>,
        internalFile: File?,
        externalFile: File?
    ) {
        val mergedMap = LinkedHashMap(jamPrefsMap)
        for (f in friends) {
            SocialPreferences.putJamPrefInMap(mergedMap, f.tag, f.jamPref)
        }
        val fArr = SocialPreferences.serializeFriendsArray(friends)
        val pArr = SocialPreferences.serializePendingArray(pending)
        friendsPrefs.edit()
            .putString(SocialPreferences.KEY_FRIENDS_JSON, fArr.toString())
            .putString(SocialPreferences.KEY_PENDING_JSON, pArr.toString())
            .putString(SocialPreferences.KEY_JAM_PREFS_MAP, SocialPreferences.serializeJamPrefsMap(mergedMap))
            .commit()

        val doc = JSONObject().apply {
            put("friends", fArr)
            put("pending", pArr)
        }
        SocialPreferences.writeBackupFiles(doc, internalFile, externalFile)
    }

    fun getFriendJamPref(tag: String): Int {
        val map = SocialPreferences.parseJamPrefsMap(
            friendsPrefs.getString(SocialPreferences.KEY_JAM_PREFS_MAP, null)
        )
        return SocialPreferences.getJamPrefFromMap(map, tag, SocialPreferences.DEFAULT_JAM_PREF)
    }

    fun setFriendJamPref(tag: String, jamPref: Int): Int {
        val normalized = SocialPreferences.normalizeJamPref(jamPref)
        val map = SocialPreferences.parseJamPrefsMap(
            friendsPrefs.getString(SocialPreferences.KEY_JAM_PREFS_MAP, null)
        )
        if (SocialPreferences.putJamPrefInMap(map, tag, normalized)) {
            friendsPrefs.edit()
                .putString(SocialPreferences.KEY_JAM_PREFS_MAP, SocialPreferences.serializeJamPrefsMap(map))
                .commit()
        }
        return normalized
    }

    fun readLegacyKeepDownloadsIfSet(): Boolean? {
        return if (playerPrefs.contains("jam_keep_downloads")) {
            playerPrefs.getBoolean("jam_keep_downloads", false)
        } else {
            null
        }
    }
}
