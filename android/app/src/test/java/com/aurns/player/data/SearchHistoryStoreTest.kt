package com.aurns.player.data

import android.content.SharedPreferences
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class SearchHistoryStoreTest {

    private class InMemorySharedPreferences : SharedPreferences {
        private val data = LinkedHashMap<String, Any?>()

        override fun getAll(): MutableMap<String, *> = LinkedHashMap(data)
        override fun getString(key: String?, defValue: String?): String? =
            if (key != null && data.containsKey(key)) data[key] as? String else defValue
        override fun getStringSet(key: String?, defValues: MutableSet<String>?): MutableSet<String>? = defValues
        override fun getInt(key: String?, defValue: Int): Int = (data[key] as? Int) ?: defValue
        override fun getLong(key: String?, defValue: Long): Long = (data[key] as? Long) ?: defValue
        override fun getFloat(key: String?, defValue: Float): Float = (data[key] as? Float) ?: defValue
        override fun getBoolean(key: String?, defValue: Boolean): Boolean = (data[key] as? Boolean) ?: defValue
        override fun contains(key: String?): Boolean = key != null && data.containsKey(key)
        override fun registerOnSharedPreferenceChangeListener(listener: SharedPreferences.OnSharedPreferenceChangeListener?) {}
        override fun unregisterOnSharedPreferenceChangeListener(listener: SharedPreferences.OnSharedPreferenceChangeListener?) {}

        override fun edit(): SharedPreferences.Editor = object : SharedPreferences.Editor {
            private val pending = LinkedHashMap<String, Any?>()
            private val removals = HashSet<String>()
            private var clearAll = false

            override fun putString(key: String?, value: String?): SharedPreferences.Editor = apply {
                if (key != null) {
                    removals.remove(key)
                    pending[key] = value
                }
            }
            override fun putStringSet(key: String?, values: MutableSet<String>?): SharedPreferences.Editor = this
            override fun putInt(key: String?, value: Int): SharedPreferences.Editor = apply { if (key != null) pending[key] = value }
            override fun putLong(key: String?, value: Long): SharedPreferences.Editor = apply { if (key != null) pending[key] = value }
            override fun putFloat(key: String?, value: Float): SharedPreferences.Editor = apply { if (key != null) pending[key] = value }
            override fun putBoolean(key: String?, value: Boolean): SharedPreferences.Editor = apply { if (key != null) pending[key] = value }
            override fun remove(key: String?): SharedPreferences.Editor = apply {
                if (key != null) {
                    pending.remove(key)
                    removals.add(key)
                }
            }
            override fun clear(): SharedPreferences.Editor = apply {
                clearAll = true
                pending.clear()
                removals.clear()
            }
            override fun commit(): Boolean {
                apply()
                return true
            }
            override fun apply() {
                if (clearAll) data.clear()
                for (r in removals) data.remove(r)
                for ((k, v) in pending) {
                    if (v == null) data.remove(k) else data[k] = v
                }
            }
        }
    }

    @Test
    fun codec_enforcesMax15AndDeduplicatesTurkishCaseInsensitive() {
        var list = emptyList<String>()
        for (i in 1..20) {
            list = SearchHistoryCodec.add(list, "Şarkı $i")
        }
        assertEquals(15, list.size)
        assertEquals("Şarkı 20", list.first())
        assertEquals("Şarkı 6", list.last())

        // Boş/whitespace girdiler eklenmemeli
        assertEquals(list, SearchHistoryCodec.add(list, "   \t\n "))

        // Türkçe büyük/küçük harf duyarsız tekrar aramada en başa taşınır
        list = SearchHistoryCodec.add(list, "İbrahim Tatlıses")
        list = SearchHistoryCodec.add(list, "Tarkan")
        val moved = SearchHistoryCodec.add(list, "  ibrahim   tatlıses ")
        assertEquals("ibrahim tatlıses", moved.first())
        assertEquals(1, moved.count { it.equals("ibrahim tatlıses", ignoreCase = true) })
        assertEquals(15, moved.size)
    }

    @Test
    fun codec_toleratesCorruptJsonAndTruncatesTo15() {
        assertTrue(SearchHistoryCodec.fromJsonString(null).isEmpty())
        assertTrue(SearchHistoryCodec.fromJsonString("{not valid json").isEmpty())

        val twentyItemsJson = (1..20).joinToString(prefix = "[", postfix = "]") { "\"q$it\"" }
        val parsed = SearchHistoryCodec.fromJsonString(twentyItemsJson)
        assertEquals(15, parsed.size)
        assertEquals("q1", parsed.first())
        assertEquals("q15", parsed.last())
    }

    @Test
    fun store_persistsAcrossInstancesAndSupportsSingleAndBulkDelete() {
        val prefs = InMemorySharedPreferences()
        val store1 = SearchHistoryStore(prefs)

        store1.add("Sezen Aksu")
        store1.add("Duman")
        store1.add("Teoman")
        assertEquals(listOf("Teoman", "Duman", "Sezen Aksu"), store1.items.value)

        // Yeni instance ile kalıcılık kontrolü
        val store2 = SearchHistoryStore(prefs)
        assertEquals(listOf("Teoman", "Duman", "Sezen Aksu"), store2.getAll())

        // Tekil indeks silme ve sorgu ile silme
        store2.removeAt(1)
        assertEquals(listOf("Teoman", "Sezen Aksu"), store2.getAll())
        store2.remove("sezen aksu")
        assertEquals(listOf("Teoman"), store2.getAll())

        // Geçersiz indeks değişikliğe yol açmaz
        store2.removeAt(99)
        assertEquals(listOf("Teoman"), store2.getAll())

        // Tümünü temizle ve yeniden yüklemede boş kaldığını doğrula
        store2.clear()
        assertTrue(store2.getAll().isEmpty())
        val store3 = SearchHistoryStore(prefs)
        assertTrue(store3.getAll().isEmpty())
    }
}
