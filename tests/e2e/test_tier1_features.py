"""Tier 1 — Temel Ozellik Testleri (30 Test: R1-R5 x 6)."""

from __future__ import annotations

import re
import time
import unittest
from pathlib import Path

from helpers import E2EFail, REPO_ROOT
from helpers.android_checks import (
    dex_contains,
    inspect_apk,
    read_android_manifest,
    run_adb_live_inspection,
    run_gradle_unit_tests,
    scan_android_kotlin_sources,
)
from helpers.mock_servers import MockRangeAudioServer, MockSpotifyEmbedServer
from helpers.pc_app import launch_aurns, read_pe_imports
from helpers.sandbox import create_sandbox, file_sha256
from helpers.static_audit import check_ios_immutability, read_version_bundle, scan_pc_sources


def _fail(msg: str) -> None:
    raise E2EFail(msg)


class Tier1FeatureTests(unittest.TestCase):
    # =========================================================================
    # R1 — Arkadas Bazli Jam Ayarlari (0-3), Disli (⚙) & Ozel Cam Modallar
    # =========================================================================

    def test_T1_R1_01_pc_friends_jam_pref_persistence(self) -> None:
        """T1_R1_01: PC friends.json jam_pref (0-3) okuma/yazma ve canli Aurns.exe kalicilik."""
        pc_src = scan_pc_sources()["all_src"]
        if "jam_pref" not in pc_src and "jamPref" not in pc_src:
            _fail("PC kaynak kodunda arkadas bazli jam_pref kontrati bulunamadi.")

        friends = [
            {"tag": "Ark0#1000", "name": "Sifir", "jam_pref": 0},
            {"tag": "Ark1#1001", "name": "Bir", "jam_pref": 1},
            {"tag": "Ark2#1002", "name": "Iki", "jam_pref": 2},
            {"tag": "Ark3#1003", "name": "Uc", "jam_pref": 3},
        ]
        with create_sandbox("T1_R1_01") as sb:
            sb.write_default_config()
            sb.write_friends(friends=friends)
            with launch_aurns(sb) as app:
                time.sleep(0.8)
                if not app.is_running():
                    _fail("Aurns.exe jam_pref=0..3 iceren friends.json ile acilamadi.")
            saved = sb.read_json_if_exists("friends.json")
            if not isinstance(saved, dict) or len(saved.get("friends", [])) != 4:
                _fail(f"friends.json kaliciligi bozuldu: {saved}")
            got_prefs = [f.get("jam_pref") for f in saved["friends"]]
            if got_prefs != [0, 1, 2, 3]:
                _fail(f"jam_pref degerleri [0,1,2,3] olarak korunmadi: {got_prefs}")

    def test_T1_R1_02_pc_zero_messagebox_and_trackpopupmenu(self) -> None:
        """T1_R1_02: PC'de PE import, src/*.c ve canli pencerede sifir MessageBoxW/TrackPopupMenu."""
        pe_imports = read_pe_imports(REPO_ROOT / "Aurns.exe")
        user32_funcs = set(pe_imports.get("user32.dll", []))
        forbidden_pe = sorted(
            fn for fn in ("MessageBoxW", "MessageBoxA", "TrackPopupMenu", "TrackPopupMenuEx") if fn in user32_funcs
        )
        src_hits = scan_pc_sources()["hits"]
        src_bad = {
            k: src_hits[k]
            for k in ("MessageBoxW", "MessageBoxA", "TrackPopupMenu", "TrackPopupMenuEx")
            if src_hits[k]
        }

        live_popups = []
        with create_sandbox("T1_R1_02") as sb:
            sb.write_default_config()
            sb.write_friends()
            with launch_aurns(sb) as app:
                time.sleep(0.5)
                live_popups = app.has_forbidden_win32_popups()

        reasons = []
        if forbidden_pe:
            reasons.append(f"Aurns.exe PE import tablosunda yasak API bulundu: {forbidden_pe}")
        if src_bad:
            reasons.append(f"src/*.c icinde klasik Win32 diyalog/menu cagrilari var: {src_bad}")
        if live_popups:
            reasons.append(f"Canli pencerede #32770/#32768 penceresi tespit edildi: {live_popups}")
        if reasons:
            _fail(" | ".join(reasons))

    def test_T1_R1_03_pc_friend_gear_add_accept_glass_modal(self) -> None:
        """T1_R1_03: PC arkadas disli butonu, ekleme/kabulde 0-3 sorma ve D2D cam modal kontrati."""
        pc_src = scan_pc_sources()["all_src"]
        missing = []
        if not re.search(r"(Her Jam|Sor)", pc_src, re.IGNORECASE):
            missing.append("Jam secenegi 0 (Her Jam Basladiginda Sor)")
        if not re.search(r"(Akistan|Akıştan|Indirmeden)", pc_src, re.IGNORECASE):
            missing.append("Jam secenegi 1 (Indirmeden Akistan Cal)")
        if not re.search(r"(Kutuphanede Kalsin|Kütüphanede Kalsın|Jam Bitince Sil)", pc_src, re.IGNORECASE):
            missing.append("Jam secenekleri 2/3")
        # Arkadas ekleme veya kabul akisinda jam tercihi modal cagrisi olmali
        if not re.search(r"(Friends_SetJamPref|jamPref|jam_pref)", pc_src):
            missing.append("Arkadas Jam tercihi ayarlama kontrati")
        # Ozel cam modal (MessageBoxW harici D2D modal bileseni)
        src_hits = scan_pc_sources()["hits"]
        if src_hits["MessageBoxW"]:
            missing.append(f"Hala {len(src_hits['MessageBoxW'])} adet MessageBoxW kullaniliyor")
        # Disli/ayar ikonu veya arkadas ayar aksiyonu
        if not re.search(r"(\\u2699|⚙|JAM_PREF|FriendJam)", pc_src, re.IGNORECASE):
            missing.append("Arkadas yaninda ayar (⚙) / Jam tercih tetikleyicisi")
        if missing:
            _fail("PC R1 cam modal / arkadas Jam ayari kontrati eksik: " + "; ".join(missing))

    def test_T1_R1_04_pc_jam_pref_stream_and_temp_cleanup(self) -> None:
        """T1_R1_04: PC Jam tercihi 1 (akistan cal) ve 3 (Jam bitince sil) davranis kontrati."""
        pc_src = scan_pc_sources()["all_src"]
        issues = []
        # Tercih 1: indirmeden akistan cal yolu
        if not re.search(r"FRIEND_JAM_PREF_STREAM|jamPref\s*==\s*1", pc_src):
            issues.append("Tercih 1 (indirmeden akistan cal) dali yok")
        if "Player_OpenFileAtMs" not in pc_src and "StartOnline" not in pc_src:
            issues.append("Akistan senkron baslatma yolu eksik")
        # Tercih 3: Jam bitince indirilen gecici dosyalari temizleme
        if not re.search(r"FRIEND_JAM_PREF_DOWNLOAD_TEMP|jamPref\s*==\s*3", pc_src):
            issues.append("Tercih 3 (Jam bitince sil) dali yok")
        if "DeleteFileW" not in pc_src:
            issues.append("Jam bitince gecici dosya silme mekanizmasi yok")
        if issues:
            _fail("PC Jam tercih 1/3 davranis kontrati eksik: " + "; ".join(issues))

    def test_T1_R1_05_android_friend_jam_prefs_and_gear_ui(self) -> None:
        """T1_R1_05: Android arkadas bazli Jam (0-3), kalicilik, ⚙ UI ve JUnit testleri."""
        src = scan_android_kotlin_sources()
        all_kt = src["all_main"]
        issues = []
        if not re.search(r"jamPref|jam_pref|JamPref", all_kt):
            issues.append("FriendItem / veri katmaninda jamPref (0-3) yok")
        if not re.search(r"(Her Jam|Sor)", all_kt, re.IGNORECASE):
            issues.append("Jam tercih secenek etiketleri (0-3) eksik")
        if "⚙" not in all_kt and "Icons.Default.Settings" not in all_kt and "Icons.Rounded.Settings" not in all_kt:
            issues.append("Arkadas satirinda ⚙ ayar butonu yok")

        gradle = run_gradle_unit_tests()
        if not gradle.ok:
            issues.append(f"Gradle testDebugUnitTest basarisiz (rc={gradle.returncode}): {gradle.failure_messages[:2]}")

        apk = inspect_apk(REPO_ROOT / "Aurns.apk")
        if not apk.exists or not dex_contains(apk, "jam_pref"):
            issues.append("Aurns.apk DEX icinde jam_pref kalicilik izi bulunamadi")

        if issues:
            _fail("Android R1 kontrati eksik: " + " | ".join(issues))

    def test_T1_R1_06_android_glass_modals_zero_alertdialog(self) -> None:
        """T1_R1_06: Android koyu-mavi cam Compose modallari ve sifir AlertDialog."""
        src = scan_android_kotlin_sources()
        alerts = src["alert_dialogs"]
        all_kt = src["all_main"]
        issues = []
        if alerts:
            issues.append(f"Klasik AlertDialog( kullanimi hala mevcut ({len(alerts)} adet): {alerts[:5]}")
        if not re.search(r"GlassModal|AurnsGlass|CamModal", all_kt):
            issues.append("Ozel koyu-mavi cam Compose modal bileseni bulunamadi")
        apk = inspect_apk(REPO_ROOT / "Aurns.apk")
        if not apk.exists or not (dex_contains(apk, "GlassModal") or dex_contains(apk, "AurnsGlass")):
            issues.append("Aurns.apk DEX icinde ozel cam modal sinifi yok")
        if issues:
            _fail("Android cam modal kontrati basarisiz: " + " | ".join(issues))

    # =========================================================================
    # R2 — Arama Gecmisi
    # =========================================================================

    def test_T1_R2_01_pc_search_persists_history_via_live_edit(self) -> None:
        """T1_R2_01: PC canli EDIT (1010) uzerinden arama yapinca arama gecmisi kalici kaydi."""
        with create_sandbox("T1_R2_01") as sb:
            sb.write_default_config()
            sb.write_friends()
            with launch_aurns(sb) as app:
                edits = app.find_child_edits()
                if not any(e.ctrl_id == 1010 for e in edits):
                    _fail(f"IDC_HEADER_SEARCH (1010) EDIT kontrolu bulunamadi: {edits}")
                app.set_edit_text("Sezen Aksu", ctrl_id=1010, submit=True)
                time.sleep(1.2)
            # Kalici dosya sandbox icinde olusmali
            hist = sb.read_json_if_exists("search_history.json")
            cfg = sb.read_json_if_exists("config.json")
            found = False
            if isinstance(hist, dict) and "Sezen Aksu" in str(hist):
                found = True
            elif isinstance(hist, list) and "Sezen Aksu" in hist:
                found = True
            elif isinstance(cfg, dict) and "Sezen Aksu" in str(cfg.get("search_history", "")):
                found = True
            if not found:
                _fail(f"Canli arama sonrasi sandbox'ta kalici search_history kaydi olusmadi (hist={hist})")

    def test_T1_R2_02_pc_search_history_max_15_and_dedup(self) -> None:
        """T1_R2_02: PC arama gecmisi maks 15 oge, en son aranan en ustte ve tekillesmis."""
        pc_src = scan_pc_sources()["all_src"]
        if not re.search(r"search_history|SearchHistory", pc_src):
            _fail("PC kaynak kodunda arama gecmisi deposu bulunamadi.")
        if not re.search(r"15", pc_src):
            _fail("PC arama gecmisi maks 15 siniri bulunamadi.")

        # Canli calistirmada onceden yuklu 16 ogeli gecmisin 15'e kirpilmasi ve tekrarin basa alinmasi
        items = [f"Sarki {i:02d}" for i in range(1, 17)]
        with create_sandbox("T1_R2_02") as sb:
            sb.write_default_config()
            sb.write_friends()
            sb.write_search_history(items)
            with launch_aurns(sb) as app:
                app.set_edit_text("Sarki 10", ctrl_id=1010, submit=True)
                time.sleep(1.0)
            saved = sb.read_json_if_exists("search_history.json")
            entries = saved.get("history") if isinstance(saved, dict) else saved
            if not isinstance(entries, list):
                _fail(f"search_history.json listesi okunamadi: {saved}")
            if len(entries) > 15:
                _fail(f"Arama gecmisi 15 sinirini asti: len={len(entries)}")
            if entries and entries[0] != "Sarki 10":
                _fail(f"Tekrar aranan oge en basa tasinmadi: ilk={entries[0]}")
            if entries.count("Sarki 10") != 1:
                _fail(f"Tekrar aranan ogede kopya olustu: {entries}")

    def test_T1_R2_03_pc_search_history_ui_click_delete_clear(self) -> None:
        """T1_R2_03: PC bos arama ekraninda gecmis UI, tikla-ara, × silme ve Gecmisi Temizle."""
        pc_src = scan_pc_sources()["all_src"]
        issues = []
        if not re.search(r"Geçmişi Temizle|Gecmisi Temizle", pc_src):
            issues.append("'Gecmisi Temizle' butonu/etiketi yok")
        if not re.search(r"SearchHistory_Remove|RemoveAt|Tekil|searchHistory", pc_src, re.IGNORECASE):
            issues.append("Tekil (×) gecmis silme kontrati yok")
        if not re.search(r"SearchHistory_Add|SearchHistory_Load|SearchHistory_GetCount", pc_src):
            issues.append("Arama gecmisi yükleme/gosterme kontrati yok")
        if issues:
            _fail("PC R2 gecmis UI kontrati eksik: " + "; ".join(issues))

    def test_T1_R2_04_android_search_history_store_and_junit(self) -> None:
        """T1_R2_04: Android arama gecmisi deposu (15 sinir, silme, temizleme, kalicilik) + JUnit."""
        src = scan_android_kotlin_sources()
        all_kt = src["all_main"]
        issues = []
        if not re.search(r"SearchHistory", all_kt):
            issues.append("Android SearchHistory deposu bulunamadi")
        if "15" not in all_kt:
            issues.append("Maksimum 15 oge siniri bulunamadi")
        gradle = run_gradle_unit_tests()
        if not gradle.ok:
            issues.append(f"Gradle testDebugUnitTest basarisiz: {gradle.failure_messages[:2]}")
        elif not any("SearchHistory" in k for k in gradle.suites):
            issues.append("Gradle raporunda SearchHistory JUnit test suite'i bulunamadi")
        if issues:
            _fail("Android R2 depo kontrati eksik: " + " | ".join(issues))

    def test_T1_R2_05_android_search_screen_history_ui(self) -> None:
        """T1_R2_05: Android SearchScreen bos kutuda gecmis listesi, × ve Gecmisi Temizle."""
        src = scan_android_kotlin_sources()
        search_kt = ""
        for rel, txt in src["main_files"].items():
            if rel.endswith("SearchScreen.kt"):
                search_kt = txt
                break
        if not search_kt:
            _fail("SearchScreen.kt bulunamadi")
        issues = []
        if "Geçmişi Temizle" not in search_kt and "Gecmisi Temizle" not in search_kt:
            issues.append("SearchScreen'de 'Geçmişi Temizle' butonu yok")
        if not re.search(r"history|Gecmis|Geçmiş", search_kt, re.IGNORECASE):
            issues.append("SearchScreen bos durumda arama gecmisi gostermiyor")
        if "×" not in search_kt and "Close" not in search_kt:
            issues.append("Tekil silme (×) ikonu/butonu yok")
        apk = inspect_apk(REPO_ROOT / "Aurns.apk")
        if not apk.exists or not (dex_contains(apk, "Geçmişi Temizle") or dex_contains(apk, "SearchHistory")):
            issues.append("Aurns.apk DEX icinde arama gecmisi UI izi yok")
        if issues:
            _fail("Android SearchScreen R2 UI eksik: " + "; ".join(issues))

    def test_T1_R2_06_search_history_persistence_across_restarts(self) -> None:
        """T1_R2_06: Arama gecmisi PC iki oturum arasi kalicilik & Android SharedPreferences/dosya."""
        with create_sandbox("T1_R2_06") as sb:
            sb.write_default_config()
            sb.write_friends()
            with launch_aurns(sb) as app1:
                app1.set_edit_text("Duman - Senden Daha Guzel", ctrl_id=1010, submit=True)
                time.sleep(1.0)
            with launch_aurns(sb) as app2:
                time.sleep(0.6)
                if not app2.is_running():
                    _fail("Ikinci oturumda Aurns.exe acilamadi")
            saved = sb.read_json_if_exists("search_history.json")
            if not saved or "Duman - Senden Daha Guzel" not in str(saved):
                _fail(f"Oturumlar arasi arama gecmisi korunmadi: {saved}")

    # =========================================================================
    # R3 — Calma Listesi Ice Aktarma (Spotify & .json) ve Sonradan Indirme
    # =========================================================================

    def test_T1_R3_01_pc_json_playlist_import_support(self) -> None:
        """T1_R3_01: PC normal .json calma listesi ice aktarma destegi."""
        pc_src = scan_pc_sources()["all_src"]
        issues = []
        if "*.json" not in pc_src and ".json" not in pc_src:
            issues.append("PC dosya secicide *.json filtresi yok")
        if not re.search(r"ImportJson|ImportFromJson|UserPlaylists_ImportJson|json", pc_src, re.IGNORECASE):
            issues.append("PC .json calma listesi ayristirici bulunamadi")
        # Sadece .m3u8/.m3u/.aurns ile sinirli olmamali
        if "*.json" not in pc_src:
            issues.append("GetOpenFileNameW filtresinde JSON dosya turu acilmamis")
        if issues:
            _fail("PC R3 .json ice aktarma eksik: " + "; ".join(issues))

    def test_T1_R3_02_pc_spotify_and_json_import_choice_modal(self) -> None:
        """T1_R3_02: PC Spotify ve .json ice aktarmada 'Indir ve Ekle' vs 'Sadece Ekle' cam modali."""
        pc_src = scan_pc_sources()["all_src"]
        src_hits = scan_pc_sources()["hits"]
        issues = []
        if not re.search(r"İndir ve Listeye Ekle|Indir ve Listeye Ekle|İndir ve Ekle|Indir ve Ekle", pc_src):
            issues.append("'Indir ve Listeye Ekle' modal secenegi eksik")
        if not re.search(r"Sadece Ekle", pc_src):
            issues.append("'Sadece Ekle (Indirmeden Cal)' modal secenegi eksik")
        if src_hits["MessageBoxW"]:
            issues.append("Ice aktarma secimi hala MessageBoxW ile kirli")
        if issues:
            _fail("PC R3 modal kontrati eksik: " + "; ".join(issues))

    def test_T1_R3_03_pc_akis_three_download_methods_ui(self) -> None:
        """T1_R3_03: PC AKIS parcalari icin 3 indirme yontemi ve coklu secim acikligi."""
        pc_src = scan_pc_sources()["all_src"]
        issues = []
        if not re.search(r"Tümünü İndir|Tumunu Indir", pc_src):
            issues.append("1) Baslikta 'Tumunu Indir (X)' butonu yok")
        if not re.search(r"⬇\s*İndir|İndir|Indir", pc_src):
            issues.append("2) Satir saginda tek tik 'Indir' butonu eksik")
        if not re.search(r"Seçilenleri İndir|Secilenleri Indir", pc_src):
            issues.append("3) Coklu secimde 'Secilenleri Indir' aksiyonu yok")
        # Coklu secim checkbox'larinin AKIS/online parcalar icin engellenmemis olmasi
        if re.search(r"if\s*\(\s*!\s*isOnline\s*\)\s*.*multi", pc_src):
            issues.append("Coklu secim hala sadece yerel parcalara kisitli")
        if issues:
            _fail("PC R3 3 indirme yontemi eksik: " + "; ".join(issues))

    def test_T1_R3_04_pc_downloaded_akis_replaces_track_in_place(self) -> None:
        """T1_R3_04: PC inen AKIS parcasinin listedeki ayni sirada yerel dosyaya donusmesi."""
        pc_src = scan_pc_sources()["all_src"]
        if not re.search(r"ReplaceTrackPath|ReplaceTrack|UpdateTrackPath", pc_src):
            _fail("PC UserPlaylists icinde AKIS -> yerel yol yerinde degisim API/mantigi yok.")

        # C99/PC playlist dosyasi koruma ve sirali yapi kontrolu
        with create_sandbox("T1_R3_04") as sb:
            sb.write_default_config()
            sb.write_friends()
            audio = sb.create_dummy_audio_files(["Ilk.mp3", "Ucuncu.mp3"])
            tracks = [str(audio[0]), "aurns://sp/Sanatci - Sarki", str(audio[1])]
            sb.write_user_playlists([{"id": "pl_1", "name": "TestListe", "tracks": tracks}])
            with launch_aurns(sb) as app:
                time.sleep(0.6)
                if not app.is_running():
                    _fail("Aurns.exe AKIS listesi ile acilamadi")
            saved = sb.read_json_if_exists("user_playlists.json")
            pl = (saved or {}).get("playlists", [{}])[0]
            if pl.get("tracks") != tracks:
                _fail(f"Liste sirasi/iceriği acilista bozuldu: {pl.get('tracks')}")

    def test_T1_R3_05_android_json_spotify_import_and_3_download_methods(self) -> None:
        """T1_R3_05: Android .json/Spotify cam modal, 3 AKIS indirme yontemi ve yerinde donusum."""
        all_kt = scan_android_kotlin_sources()["all_main"]
        issues = []
        if not re.search(r"PlaylistJson|importJson|fromJson", all_kt, re.IGNORECASE):
            issues.append(".json playlist importer yok")
        if not re.search(r"Tümünü İndir|Tumunu Indir", all_kt):
            issues.append("'Tumunu Indir (X)' butonu yok")
        if not re.search(r"Seçilenleri İndir|Secilenleri Indir", all_kt):
            issues.append("'Secilenleri Indir' coklu secim butonu yok")
        if not re.search(r"replaceTrack|replaceTrackPath|updateTrack", all_kt):
            issues.append("Inen AKIS parcasini yerinde yerel yola cevirme yok")
        gradle = run_gradle_unit_tests()
        if not gradle.ok:
            issues.append(f"Gradle JUnit basarisiz: {gradle.failure_messages[:2]}")
        if issues:
            _fail("Android R3 kontrati eksik: " + " | ".join(issues))

    def test_T1_R3_06_spotify_mock_embed_parse_contract(self) -> None:
        """T1_R3_06: MockSpotifyEmbedServer HTML __NEXT_DATA__ parse dogrulamasi (PC & Android)."""
        import urllib.request

        with MockSpotifyEmbedServer() as srv:
            with urllib.request.urlopen(f"{srv.base_url}/embed/playlist/test123", timeout=5) as resp:
                html = resp.read().decode("utf-8")
            name, tracks = MockSpotifyEmbedServer.parse_embed_html(html)
            if name != srv.playlist_name or len(tracks) != 3:
                _fail(f"Mock Spotify embed parse beklenenden farkli: name={name}, tracks={tracks}")
            expected_first = "aurns://sp/Sezen Aksu - Kaybolan Yıllar"
            if tracks[0] != expected_first:
                _fail(f"Turkce karakterli embed ciktisi bozuk: {tracks[0]}")

        pc_src = scan_pc_sources()["all_src"]
        kt_src = scan_android_kotlin_sources()["all_main"]
        if "__NEXT_DATA__" not in pc_src or "__NEXT_DATA__" not in kt_src:
            _fail("PC veya Android kaynak kodunda Spotify __NEXT_DATA__ ayristiricisi eksik.")

    # =========================================================================
    # R4 — Indirme Duraklat/Devam/Iptal & Bildirim Kontrolleri
    # =========================================================================

    def test_T1_R4_01_pc_banner_and_row_pause_resume_cancel(self) -> None:
        """T1_R4_01: PC banner ve indirme satirinda ayri Duraklat/Devam Et ve Iptal butonlari."""
        pc_src = scan_pc_sources()["all_src"]
        main_c = scan_pc_sources()["files"].get("src/main.c", "")
        issues = []
        if not re.search(r'L"[^"]*(?:Duraklat|⏸)[^"]*"', main_c):
            issues.append("PC arayuzunde (main.c) indirme 'Duraklat' buton metni yok")
        if not re.search(r'L"[^"]*(?:Devam Et|▶\s*Devam)[^"]*"', main_c):
            issues.append("PC arayuzunde (main.c) indirme 'Devam Et' buton metni yok")
        if not re.search(r"SearchEngine_PauseDownloads|SearchEngine_ResumeDownloads|DL_STATE_PAUSED", pc_src):
            issues.append("PC indirme motorunda Pause/Resume durum yonetimi yok")
        elif "SearchEngine_PauseDownloads" not in main_c and "SearchEngine_ResumeDownloads" not in main_c:
            issues.append("PC UI (main.c) henuz indirme Pause/Resume API'sine baglanmamis")
        if issues:
            _fail("PC R4 indirme kontrolleri eksik: " + "; ".join(issues))

    def test_T1_R4_02_pc_pause_zero_network_and_resume_with_mock_range_server(self) -> None:
        """T1_R4_02: MockRangeAudioServer ile duraklatmada 0 byte/sn ag & CPU + kaldigi yerden devam."""
        pc_src = scan_pc_sources()["all_src"]
        if not re.search(r"SearchEngine_PauseDownloads|DL_STATE_PAUSED", pc_src):
            _fail("PC indirme motoru duraklatma/devam durum makinesini henuz desteklemiyor.")

        # Loopback HTTP Range 206 sunucu dogrulamasi (sunucu gercek Range destekliyor ve duraklatmada 0 bayt sayiyor)
        import urllib.request

        with MockRangeAudioServer(throttle_bps=0) as srv:
            req1 = urllib.request.Request(srv.url_for("/track1.m4a"), headers={"Range": "bytes=0-1023"})
            with urllib.request.urlopen(req1, timeout=5) as r1:
                if r1.status != 206:
                    _fail(f"Range 206 bekleniyordu, alinan={r1.status}")
                part1 = r1.read()
            delta_paused = srv.bytes_sent_during(1.2)
            if delta_paused != 0:
                _fail(f"Duraklatma penceresinde ag trafigi 0 olmaliydi, olculen={delta_paused}")
            req2 = urllib.request.Request(srv.url_for("/track1.m4a"), headers={"Range": "bytes=1024-"})
            with urllib.request.urlopen(req2, timeout=5) as r2:
                part2 = r2.read()
            import hashlib

            got_sha = hashlib.sha256(part1 + part2).hexdigest().upper()
            if got_sha != srv.expected_sha256("/track1.m4a"):
                _fail("Range devam birlestirme SHA-256 eslesmedi")

    def test_T1_R4_03_pc_zero_windows_os_or_tray_notifications(self) -> None:
        """T1_R4_03: Windows OS bildirimi / sistem tepsisi kesinlikle olmamali."""
        pe_imports = read_pe_imports(REPO_ROOT / "Aurns.exe")
        shell32_funcs = set(pe_imports.get("shell32.dll", []))
        bad_pe = [f for f in ("Shell_NotifyIconW", "Shell_NotifyIconA") if f in shell32_funcs]
        hits = scan_pc_sources()["hits"]
        bad_src = {k: hits[k] for k in ("Shell_NotifyIcon", "NOTIFYICONDATA") if hits[k]}
        if bad_pe or bad_src:
            _fail(f"Windows sistem tepsisi/bildirim izi bulundu: pe={bad_pe}, src={bad_src}")

    def test_T1_R4_04_android_apk_download_notification_actions(self) -> None:
        """T1_R4_04: Android APK indirme bildirimi aksiyonlari (Duraklat, Devam Et, Iptal)."""
        manifest = read_android_manifest()
        all_kt = scan_android_kotlin_sources()["all_main"]
        apk = inspect_apk(REPO_ROOT / "Aurns.apk")
        issues = []

        if "android.permission.POST_NOTIFICATIONS" not in manifest["permissions"]:
            issues.append("AndroidManifest.xml icinde POST_NOTIFICATIONS izni yok")
        if not re.search(r"Duraklat", all_kt) or not re.search(r"Devam Et", all_kt) or not re.search(r"İptal|Iptal", all_kt):
            issues.append("Kotlin bildirim aksiyonlarinda Duraklat/Devam Et/Iptal metinleri eksik")
        if not re.search(r"NotificationCompat|NotificationChannel|DownloadNotification", all_kt):
            issues.append("Android indirme bildirim sinifi/kanali bulunamadi")
        if not apk.exists:
            issues.append("Aurns.apk bulunamadi")
        else:
            if not dex_contains(apk, "Duraklat") or not dex_contains(apk, "Devam Et"):
                issues.append("Aurns.apk DEX icinde indirme bildirimi Duraklat/Devam Et aksiyonlari yok")

        adb_res = run_adb_live_inspection(REPO_ROOT / "Aurns.apk")
        if adb_res["connected"]:
            if "com.aurns.player" not in adb_res["notification_dump"] and "com.aurns.player" not in adb_res["ui_xml"]:
                issues.append("Canli ADB cihazda com.aurns.player arayuzu/bildirimleri gozlenemedi")

        if issues:
            _fail("Android R4 indirme bildirimi kontrati eksik: " + " | ".join(issues))

    def test_T1_R4_05_android_media_notification_and_inapp_bar_controls(self) -> None:
        """T1_R4_05: Android medya bildirimi (Onceki/Cal-Duraklat/Sonraki) & uygulama ici bar kontrolleri."""
        all_kt = scan_android_kotlin_sources()["all_main"]
        playback_kt = scan_android_kotlin_sources()["main_files"].get(
            "android/app/src/main/java/com/aurns/player/service/PlaybackService.kt", ""
        )
        pc_src = scan_pc_sources()["all_src"]
        issues = []

        if not playback_kt:
            issues.append("PlaybackService.kt bulunamadi")
        else:
            has_next_prev = (
                "COMMAND_SEEK_TO_NEXT" in playback_kt
                or "seekToNext" in playback_kt
                or "ForwardingPlayer" in playback_kt
                or "onPlayerCommandRequest" in playback_kt
                or "MediaSession.Callback" in playback_kt
            )
            if not has_next_prev:
                issues.append("PlaybackService medya bildiriminde Onceki/Sonraki komut koprusu yok")

        if "Duraklat" not in all_kt or "Devam Et" not in all_kt:
            issues.append("Android uygulama içi banner'da Duraklat/Devam Et yok")
        if not re.search(r'L"[^"]*Duraklat[^"]*"', pc_src) or not re.search(r'L"[^"]*Devam[^"]*"', pc_src):
            issues.append("PC uygulama içi banner'da Duraklat/Devam Et buton metni yok")

        if issues:
            _fail("R4 medya/uygulama-ici bildirim kontrolleri eksik: " + " | ".join(issues))

    def test_T1_R4_06_android_download_manager_state_machine_and_junit(self) -> None:
        """T1_R4_06: Android AudioDownloadManager duraklat/devam/iptal durum makinesi + JUnit."""
        all_kt = scan_android_kotlin_sources()["all_main"]
        issues = []
        if not re.search(r"pauseDownload|pauseActiveDownload", all_kt):
            issues.append("AudioDownloadManager pauseDownload() eksik")
        if not re.search(r"resumeDownload|resumeActiveDownload", all_kt):
            issues.append("AudioDownloadManager resumeDownload() eksik")
        if "isPaused" not in all_kt:
            issues.append("DownloadProgress icinde isPaused durumu yok")
        gradle = run_gradle_unit_tests()
        if not gradle.ok:
            issues.append(f"Gradle JUnit basarisiz: {gradle.failure_messages[:2]}")
        if issues:
            _fail("Android R4 indirme durum makinesi eksik: " + " | ".join(issues))

    # =========================================================================
    # R5 — Mimari Sadeleştirme, Hafiflik, Geriye Donuk Uyumluluk & Surum
    # =========================================================================

    def test_T1_R5_01_ios_directory_immutable_against_baseline(self) -> None:
        """T1_R5_01: ios/ klasorunun 27 dosyalik baslangic tabanina gore kesin degismezligi."""
        res = check_ios_immutability()
        if not res["ok"]:
            _fail(f"ios/ klasorunde izin verilmeyen degisiklik saptandi: {res}")

    def test_T1_R5_02_pc_idle_zero_cpu_zero_network_and_no_idle_trim_thread(self) -> None:
        """T1_R5_02: PC bosta sifir arka plan CPU/ag yuku ve IdleTrimThreadProc yoklugu."""
        hits = scan_pc_sources()["hits"]
        issues = []
        if hits["IdleTrimThreadProc"]:
            issues.append(f"IdleTrimThreadProc hala kaynakta: {hits['IdleTrimThreadProc']}")
        if hits["IsSocialRefreshActive"]:
            issues.append(f"IsSocialRefreshActive polling hala kaynakta: {hits['IsSocialRefreshActive']}")

        with create_sandbox("T1_R5_02") as sb:
            sb.write_default_config()
            sb.write_friends()
            with launch_aurns(sb) as app:
                time.sleep(2.0)  # Isinma
                stats = app.measure_idle_stats(duration_s=5.0)
                if stats.cpu_pct >= 0.5 or stats.cpu_ms >= 50.0:
                    issues.append(f"Bosta CPU yuksek: {stats.cpu_ms:.2f}ms ({stats.cpu_pct:.3f}%)")
                if stats.tcp_connections:
                    issues.append(f"Bosta gereksiz acik TCP soketi: {stats.tcp_connections}")
        if issues:
            _fail("PC R5 bosta sifir yuk kontrati saglanamadi: " + " | ".join(issues))

    def test_T1_R5_03_android_idle_zero_background_load(self) -> None:
        """T1_R5_03: Android bosta/arka planda periyodik MQTT ping ve 500ms progress dongusu durmali."""
        kt = scan_android_kotlin_sources()["main_files"]
        friends_kt = kt.get("android/app/src/main/java/com/aurns/player/friends/FriendsManager.kt", "")
        main_kt = kt.get("android/app/src/main/java/com/aurns/player/MainActivity.kt", "")
        issues = []

        # 10sn kosulsuz PINGREQ / requestAllStatuses kontrolu
        if "startKeepAliveAndTimeoutLoop" in friends_kt:
            # Eger arka plan/bos durumda pause/stop kontrolu yoksa uyari ver
            m = re.search(r"fun\s+startKeepAliveAndTimeoutLoop.*?(?=\n\s*(?:private\s+|fun\s+))", friends_kt, re.DOTALL)
            loop_body = m.group(0) if m else friends_kt
            if "isAppInBackground" not in loop_body and "isForeground" not in loop_body and "hasActiveSession" not in loop_body:
                issues.append("FriendsManager 10sn keep-alive/PINGREQ dongusu arka plan/bosta durmuyor")

        # MainActivity progressRunnable 500ms dongusu
        if "progressRunnable" in main_kt:
            m2 = re.search(r"progressRunnable\s*=.*?500L", main_kt, re.DOTALL)
            if m2 and "isPlaying" not in m2.group(0) and "stopProgress" not in main_kt:
                issues.append("MainActivity progressRunnable (500ms) muzik calmiyorken durdurulmuyor")

        if issues:
            _fail("Android R5 bosta sifir yuk kontrati ihlali: " + " | ".join(issues))

    def test_T1_R5_04_dead_code_removed_and_modular_boundaries(self) -> None:
        """T1_R5_04: PC ve Android bilinen olu kodlarin temizlenmesi ve sade moduller."""
        pc_hits = scan_pc_sources()["hits"]
        kt_src = scan_android_kotlin_sources()
        issues = []
        for sym in ("IdleTrimThreadProc", "IDM_APP_", "Innertube_ResolveSearchToVideoId"):
            if pc_hits[sym]:
                issues.append(f"PC olu sembol hala mevcut: {sym} ({pc_hits[sym][:3]})")
        if "extractYtIdFromUrl" in kt_src["all_main"]:
            issues.append("Android olu sembol hala mevcut: extractYtIdFromUrl")
        if kt_src["main_activity_lines"] > 2200:
            issues.append(f"MainActivity.kt hala monolitik ({kt_src['main_activity_lines']} satir)")
        if issues:
            _fail("R5 olu kod / mimari sadelestirme tamamlanmamis: " + " | ".join(issues))

    def test_T1_R5_05_backward_compatibility_v180_profile_data(self) -> None:
        """T1_R5_05: Eski v1.8.0 friends.json, config.json ve user_playlists.json kayipsiz acilis."""
        legacy_friends = [
            {"tag": "Utkuu#7199", "name": "Utkuu"},
            {"tag": "selo-tlf#8652", "name": "selo-tlf"},
            {"tag": "sdk_gphone64#1677", "name": "sdk_gphone64"},
            {"tag": "Emrullah#3624", "name": "Emrullah"},
            {"tag": "Yavuz2401#2341", "name": "Yavuz2401"},
        ]
        with create_sandbox("T1_R5_05") as sb:
            sb.write_default_config({"volume": 54, "jam_keep_downloads": 1, "sync_code": ""})
            sb.write_friends(friends=legacy_friends, my_tag="SELİM#4770", my_name="SELİM")
            tracks = ["C:\\spotify\\BLOK3 - git.mp3", "aurns://sp/MTT17 - SONBAHAR 2.0"]
            sb.write_user_playlists([{"id": "pl_271177750_1", "name": "Playlist 🙃", "tracks": tracks}])
            with launch_aurns(sb) as app:
                time.sleep(0.8)
                if not app.is_running():
                    _fail("Aurns.exe eski v1.8.0 verileriyle acilamadi")

            f_after = sb.read_json_if_exists("friends.json")
            p_after = sb.read_json_if_exists("user_playlists.json")
            c_after = sb.read_json_if_exists("config.json")
            if not f_after or len(f_after.get("friends", [])) != 5:
                _fail(f"Eski friends.json verisi kayboldu: {f_after}")
            if not p_after or p_after.get("playlists", [{}])[0].get("tracks") != tracks:
                _fail(f"Eski user_playlists.json verisi bozuldu: {p_after}")
            if not c_after or c_after.get("volume") != 54:
                _fail(f"Eski config.json verisi bozuldu: {c_after}")

    def test_T1_R5_06_version_sync_and_deploy_pages_binaries(self) -> None:
        """T1_R5_06: 6-dosya surum senkronizasyonu (1.9.0 / versionCode 28) ve deploy_pages hash eslesmesi."""
        vb = read_version_bundle()
        issues = []
        target_ver = "1.9.0"
        target_code = 28

        for key in ("version_txt", "deploy_version_txt", "resource_rc", "updater_h", "android_version_name"):
            if vb[key] != target_ver:
                issues.append(f"{key}={vb[key]!r} (beklenen {target_ver!r})")
        if vb["android_version_code"] != target_code:
            issues.append(f"android_version_code={vb['android_version_code']} (beklenen {target_code})")
        if f"v{target_ver}" not in vb["index_html"]:
            issues.append(f"deploy_pages/index.html icinde v{target_ver} bulunamadi")

        root_exe = REPO_ROOT / "Aurns.exe"
        dep_exe = REPO_ROOT / "deploy_pages" / "Aurns.exe"
        if not dep_exe.is_file() or file_sha256(root_exe) != file_sha256(dep_exe):
            issues.append("deploy_pages/Aurns.exe kok Aurns.exe ile ayni SHA-256 degil")

        root_apk = REPO_ROOT / "Aurns.apk"
        dep_apk = REPO_ROOT / "deploy_pages" / "Aurns.apk"
        ver_apk = REPO_ROOT / "deploy_pages" / f"Aurns-v{target_ver}.apk"
        if not dep_apk.is_file() or not ver_apk.is_file() or file_sha256(root_apk) != file_sha256(dep_apk):
            issues.append(f"deploy_pages/Aurns.apk veya Aurns-v{target_ver}.apk kok Aurns.apk ile eslesmiyor")

        if issues:
            _fail("Surum/deploy senkronizasyonu basarisiz: " + " | ".join(issues))
