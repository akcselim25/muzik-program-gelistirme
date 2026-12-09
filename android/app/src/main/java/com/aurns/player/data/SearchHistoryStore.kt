package com.aurns.player.data

import android.content.Context
import android.content.SharedPreferences
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import org.json.JSONArray
import java.util.Locale

/**
 * Saf JVM üzerinde test edilebilir arama geçmişi serileştirme ve düzenleme çekirdeği.
 */
object SearchHistoryCodec {

    const val MAX_ITEMS = 15
    const val PREF_FILE_NAME = "aurns_player_prefs"
    const val PREF_KEY_SEARCH_HISTORY = "search_history_json"

    private val TR_LOCALE = Locale("tr", "TR")
    private val WHITESPACE_REGEX = Regex("\\s+")

    fun normalizeQuery(raw: String?): String {
        if (raw.isNullOrBlank()) return ""
        return raw.trim().replace(WHITESPACE_REGEX, " ").take(160)
    }

    fun dedupKey(query: String): String {
        return normalizeQuery(query).lowercase(TR_LOCALE)
    }

    fun add(current: List<String>, rawQuery: String, maxItems: Int = MAX_ITEMS): List<String> {
        val normalized = normalizeQuery(rawQuery)
        if (normalized.isEmpty() || maxItems <= 0) return current
        val targetKey = normalized.lowercase(TR_LOCALE)
        val out = ArrayList<String>(minOf(maxItems, current.size + 1))
        out.add(normalized)
        for (existing in current) {
            val cleanExisting = normalizeQuery(existing)
            if (cleanExisting.isEmpty()) continue
            if (cleanExisting.lowercase(TR_LOCALE) != targetKey && out.size < maxItems) {
                out.add(cleanExisting)
            }
        }
        return out
    }

    fun removeAt(current: List<String>, index: Int): List<String> {
        if (index !in current.indices) return current
        return current.filterIndexed { i, _ -> i != index }
    }

    fun remove(current: List<String>, rawQuery: String): List<String> {
        val targetKey = dedupKey(rawQuery)
        if (targetKey.isEmpty()) return current
        return current.filterNot { dedupKey(it) == targetKey }
    }

    fun toJsonString(items: List<String>): String {
        val arr = JSONArray()
        for (item in items) {
            val clean = normalizeQuery(item)
            if (clean.isNotEmpty()) arr.put(clean)
        }
        return arr.toString()
    }

    fun fromJsonString(raw: String?, maxItems: Int = MAX_ITEMS): List<String> {
        if (raw.isNullOrBlank() || maxItems <= 0) return emptyList()
        return try {
            val arr = JSONArray(raw)
            val out = ArrayList<String>(minOf(maxItems, arr.length()))
            val seenKeys = HashSet<String>()
            for (i in 0 until arr.length()) {
                val item = arr.opt(i) as? String ?: continue
                val clean = normalizeQuery(item)
                if (clean.isEmpty()) continue
                val key = clean.lowercase(TR_LOCALE)
                if (seenKeys.add(key)) {
                    out.add(clean)
                    if (out.size >= maxItems) break
                }
            }
            out
        } catch (_: Exception) {
            emptyList()
        }
    }
}

class SearchHistoryStore(
    private val prefs: SharedPreferences,
    private val prefKey: String = SearchHistoryCodec.PREF_KEY_SEARCH_HISTORY,
    private val maxItems: Int = SearchHistoryCodec.MAX_ITEMS
) {
    constructor(context: Context) : this(
        prefs = context.getSharedPreferences(SearchHistoryCodec.PREF_FILE_NAME, Context.MODE_PRIVATE)
    )

    private val _items = MutableStateFlow(loadFromPrefs())
    val items: StateFlow<List<String>> = _items.asStateFlow()

    private fun loadFromPrefs(): List<String> {
        val raw = prefs.getString(prefKey, null)
        return SearchHistoryCodec.fromJsonString(raw, maxItems)
    }

    private fun persist(next: List<String>) {
        prefs.edit().putString(prefKey, SearchHistoryCodec.toJsonString(next)).apply()
    }

    @Synchronized
    fun getAll(): List<String> = _items.value

    @Synchronized
    fun add(query: String): List<String> {
        val cur = _items.value
        val next = SearchHistoryCodec.add(cur, query, maxItems)
        if (next != cur) {
            _items.value = next
            persist(next)
        }
        return next
    }

    @Synchronized
    fun removeAt(index: Int): List<String> {
        val cur = _items.value
        val next = SearchHistoryCodec.removeAt(cur, index)
        if (next != cur) {
            _items.value = next
            persist(next)
        }
        return next
    }

    @Synchronized
    fun remove(query: String): List<String> {
        val cur = _items.value
        val next = SearchHistoryCodec.remove(cur, query)
        if (next != cur) {
            _items.value = next
            persist(next)
        }
        return next
    }

    @Synchronized
    fun clear(): List<String> {
        if (_items.value.isNotEmpty()) {
            _items.value = emptyList()
        }
        prefs.edit().remove(prefKey).apply()
        return emptyList()
    }
}
