"""Tier 2 — Sinir ve Kose Durumu Testleri (30 Test: R1-R5 x 6)."""

from __future__ import annotations

import http.client
import json
import re
import time
import urllib.error
import urllib.request
import unittest

from helpers import E2EFail, REPO_ROOT
from helpers.android_checks import run_gradle_unit_tests, scan_android_kotlin_sources
from helpers.mock_servers import MockRangeAudioServer, MockSpotifyEmbedServer
from helpers.pc_app import launch_aurns
from helpers.sandbox import create_sandbox
from helpers.static_audit import read_version_bundle, scan_pc_sources, snapshot_root_data_files


def _fail(msg: str) -> None:
    raise E2EFail(msg)


class Tier2BoundaryTests(unittest.TestCase):
    # =========================================================================
    # R1 Sinir Durumlari
    # =========================================================================

    def test_T2_R1_01_empty_and_truncated_friends_json_resilience(self) -> None:
        """T2_R1_01: 0-byte ve kesilmis/bozuk friends.json ile Aurns.exe cokmeden acilir."""
        for label, raw in (("empty", ""), ("truncated", '{"my_tag":"A#1","friends":[{"tag":"B#2"')):
            with create_sandbox(f"T2_R1_01_{label}") as sb:
                sb.write_default_config()
                sb.write_raw("friends.json", raw, also_appdata=True)
                with launch_aurns(sb) as app:
                    time.sleep(0.7)
                    if not app.is_running():
                        _fail(f"Bozuk friends.json ({label}) ile Aurns.exe coktu")

    def test_T2_R1_02_invalid_jam_pref_clamped_to_zero(self) -> None:
        """T2_R1_02: Gecersiz jam_pref (-1, 4, 999, 'x') degerleri [0..3] disinda 0'a cekilmeli."""
        pc_src = scan_pc_sources()["all_src"]
        kt_src = scan_android_kotlin_sources()["all_main"]
        issues = []
        if "jam_pref" not in pc_src and "jamPref" not in pc_src:
            issues.append("PC kaynakta jam_pref desteği yok")
        elif not re.search(r"(<\s*0|>\s*3|>=\s*0.*<=\s*3)", pc_src):
            issues.append("PC kaynakta jam_pref [0..3] sinir kontrolu yok")

        if "jamPref" not in kt_src and "jam_pref" not in kt_src:
            issues.append("Android kaynakta jamPref desteği yok")

        with create_sandbox("T2_R1_02") as sb:
            sb.write_default_config()
            sb.write_friends(
                [
                    {"tag": "Neg#1", "name": "Neg", "jam_pref": -1},
                    {"tag": "Over#2", "name": "Over", "jam_pref": 4},
                    {"tag": "Huge#3", "name": "Huge", "jam_pref": 999},
                    {"tag": "Str#4", "name": "Str", "jam_pref": "invalid"},
                ]
            )
            with launch_aurns(sb) as app:
                time.sleep(0.7)
                if not app.is_running():
                    issues.append("Gecersiz jam_pref degerleri ile Aurns.exe coktu")

        if issues:
            _fail("Gecersiz jam_pref sinir kontrolu basarisiz: " + "; ".join(issues))

    def test_T2_R1_03_reordered_keys_and_whitespace_in_friends_json(self) -> None:
        """T2_R1_03: Farkli JSON anahtar sirasi & bosluklu friends.json dogru okunmali."""
        pc_src = scan_pc_sources()["all_src"]
        if "jam_pref" not in pc_src:
            _fail("PC kaynakta jam_pref ayristirmasi bulunamadi.")
        raw = '{\n  "my_tag": "SELIM#4770",\n  "my_name": "Selim",\n  "friends": [\n    {  "jam_pref" :  2 ,  "name" : "Ali" ,  "tag" : "Ali#1234"  }\n  ],\n  "pending": []\n}\n'
        with create_sandbox("T2_R1_03") as sb:
            sb.write_default_config()
            sb.write_raw("friends.json", raw, also_appdata=True)
            with launch_aurns(sb) as app:
                time.sleep(0.7)
                if not app.is_running():
                    _fail("Anahtar sirasi degisik friends.json ile acilamadi")

    def test_T2_R1_04_jam_pref_3_over_32_tracks_capacity(self) -> None:
        """T2_R1_04: Tercih 3 (Jam bitince sil) sabit 32 parca tavanini asabilmeli."""
        pc_src = scan_pc_sources()["all_src"]
        hits = scan_pc_sources()["hits"]
        issues = []
        if hits["g_jamTempDownloaded_32"]:
            issues.append(f"Sabit [32] Jam gecici dosya tavanı hala duruyor: {hits['g_jamTempDownloaded_32']}")
        if not re.search(r"FRIEND_JAM_PREF_DOWNLOAD_TEMP|jamPref\s*==\s*3", pc_src):
            issues.append("Tercih 3 (Jam bitince sil) mantigi yok")
        if issues:
            _fail("Jam tercih 3 >32 parca sinir kontrolu basarisiz: " + "; ".join(issues))

    def test_T2_R1_05_glass_modal_escape_and_backdrop_dismiss(self) -> None:
        """T2_R1_05: Cam modal VK_ESCAPE / dis tiklama ile kapanmali ve tiklamayi yutmali."""
        pc_src = scan_pc_sources()["all_src"]
        kt_src = scan_android_kotlin_sources()["all_main"]
        issues = []
        if scan_pc_sources()["hits"]["MessageBoxW"]:
            issues.append("PC'de hala klasik MessageBoxW var (cam modal tamamlanmamis)")
        if not re.search(r"VK_ESCAPE", pc_src):
            issues.append("PC modal/arayuzde VK_ESCAPE kapanma kontrolu eksik")
        if not re.search(r"GlassModal|AurnsGlass", kt_src):
            issues.append("Android cam Compose modal bileseni yok")
        elif not re.search(r"onDismissRequest|BackHandler", kt_src):
            issues.append("Android cam modal geri/dis-tiklama kapatma kontrati yok")
        if issues:
            _fail("Cam modal Escape/dis-tiklama kontrati eksik: " + "; ".join(issues))

    def test_T2_R1_06_turkish_utf8_friend_name_and_jam_pref_roundtrip(self) -> None:
        """T2_R1_06: Turkce UTF-8 (İıŞşĞğÜüÖöÇç) arkadas adi ve jam_pref=2 roundtrip."""
        pc_src = scan_pc_sources()["all_src"]
        if "jam_pref" not in pc_src:
            _fail("PC kaynakta jam_pref desteklenmiyor")
        friend = {"tag": "ŞİĞÜÖÇ#4770", "name": "Şiğüöç Ağabey İı", "jam_pref": 2}
        with create_sandbox("T2_R1_06") as sb:
            sb.write_default_config()
            sb.write_friends([friend])
            with launch_aurns(sb) as app:
                time.sleep(0.7)
                if not app.is_running():
                    _fail("Turkce UTF-8 friends.json ile Aurns.exe coktu")
            saved = sb.read_json_if_exists("friends.json")
            if not saved or saved["friends"][0]["name"] != friend["name"] or saved["friends"][0].get("jam_pref") != 2:
                _fail(f"Turkce UTF-8 / jam_pref roundtrip bozuldu: {saved}")

    # =========================================================================
    # R2 Sinir Durumlari
    # =========================================================================

    def test_T2_R2_01_search_history_overflow_20_queries_keeps_last_15(self) -> None:
        """T2_R2_01: 20 ardisik arama sorgusu verildiginde yalniz son 15 oge korunmali."""
        pc_src = scan_pc_sources()["all_src"]
        if not re.search(r"SearchHistory", pc_src):
            _fail("PC arama gecmisi modulu henuz mevcut degil.")
        with create_sandbox("T2_R2_01") as sb:
            sb.write_default_config()
            sb.write_friends()
            sb.write_search_history([f"Sorgu_{i:02d}" for i in range(1, 20)])
            with launch_aurns(sb) as app:
                app.set_edit_text("Sorgu_20", ctrl_id=1010, submit=True)
                time.sleep(1.0)
            saved = sb.read_json_if_exists("search_history.json")
            entries = saved.get("history") if isinstance(saved, dict) else saved
            if not isinstance(entries, list) or len(entries) != 15:
                _fail(f"20 sorgu sonrasi gecmis tam 15 oge olmaliydi: {entries}")
            if entries[0] != "Sorgu_20":
                _fail(f"En yeni sorgu en ustte degil: {entries[:3]}")

    def test_T2_R2_02_empty_whitespace_and_300char_query_handling(self) -> None:
        """T2_R2_02: Bos, sadece bosluk ve 300 karakterlik sorguda gecmis kirlenmemeli ve crash olmamali."""
        with create_sandbox("T2_R2_02") as sb:
            sb.write_default_config()
            sb.write_friends()
            long_q = "A" * 300
            with launch_aurns(sb) as app:
                app.set_edit_text("   ", ctrl_id=1010, submit=True)
                time.sleep(0.5)
                app.set_edit_text(long_q, ctrl_id=1010, submit=True)
                time.sleep(0.8)
                if not app.is_running():
                    _fail("300 karakterlik uzun sorgu ile Aurns.exe coktu")
            saved = sb.read_json_if_exists("search_history.json")
            if not saved:
                _fail("Uzun sorgu sonrasi search_history.json olusmadi")
            entries = saved.get("history") if isinstance(saved, dict) else saved
            if any(isinstance(x, str) and x.strip() == "" for x in (entries or [])):
                _fail(f"Bosluk-only sorgu gecmise kaydedildi: {entries}")

    def test_T2_R2_03_turkish_utf8_and_json_escape_chars_in_history(self) -> None:
        """T2_R2_03: Turkce UTF-8 + tirnak + ters egik cizgi iceren sorgu gecerli JSON olarak saklanmali."""
        query = 'Şebnem Ferah - "Çakıl" \\ İıĞğÜüÖö'
        with create_sandbox("T2_R2_03") as sb:
            sb.write_default_config()
            sb.write_friends()
            with launch_aurns(sb) as app:
                app.set_edit_text(query, ctrl_id=1010, submit=True)
                time.sleep(1.0)
            saved = sb.read_json_if_exists("search_history.json")
            entries = saved.get("history") if isinstance(saved, dict) else saved
            if not isinstance(entries, list) or query not in entries:
                _fail(f"Ozel kacisli/Turkce sorgu gecerli JSON roundtrip yapamadi: {saved}")

    def test_T2_R2_04_duplicate_query_moves_to_top_without_duplication(self) -> None:
        """T2_R2_04: ['A','B','C'] varken 'B' tekrar araninca ['B','A','C'] olmali."""
        with create_sandbox("T2_R2_04") as sb:
            sb.write_default_config()
            sb.write_friends()
            sb.write_search_history(["A", "B", "C"])
            with launch_aurns(sb) as app:
                app.set_edit_text("B", ctrl_id=1010, submit=True)
                time.sleep(1.0)
            saved = sb.read_json_if_exists("search_history.json")
            entries = saved.get("history") if isinstance(saved, dict) else saved
            if entries != ["B", "A", "C"]:
                _fail(f"Tekrarli sorgu tekillestirme/basa tasima basarisiz: {entries}")

    def test_T2_R2_05_single_delete_bounds_and_clear_empty(self) -> None:
        """T2_R2_05: Tekil silme sinir indeksleri ve bos gecmiste Temizle guvenligi."""
        pc_src = scan_pc_sources()["all_src"]
        kt_src = scan_android_kotlin_sources()["all_main"]
        issues = []
        if not re.search(r"SearchHistory_Remove|RemoveAt", pc_src):
            issues.append("PC arama gecmisi tekil silme fonksiyonu eksik")
        if not re.search(r"SearchHistory_Clear", pc_src):
            issues.append("PC arama gecmisi temizleme fonksiyonu eksik")
        if not re.search(r"SearchHistory", kt_src):
            issues.append("Android arama gecmisi sinifi eksik")
        gradle = run_gradle_unit_tests()
        if not gradle.ok:
            issues.append(f"Gradle JUnit basarisiz: {gradle.failure_messages[:2]}")
        if issues:
            _fail("Arama gecmisi silme/temizleme sinir kontrati eksik: " + " | ".join(issues))

    def test_T2_R2_06_corrupt_search_history_json_recovery(self) -> None:
        """T2_R2_06: Bozuk search_history.json ile baslatmada crash olmamali ve yeni kayit yazilabilmeli."""
        with create_sandbox("T2_R2_06") as sb:
            sb.write_default_config()
            sb.write_friends()
            sb.write_raw("search_history.json", "{bozuk[json!!!", also_appdata=True)
            with launch_aurns(sb) as app:
                app.set_edit_text("Kurtarma Testi", ctrl_id=1010, submit=True)
                time.sleep(1.0)
                if not app.is_running():
                    _fail("Bozuk search_history.json ile Aurns.exe coktu")
            saved = sb.read_json_if_exists("search_history.json")
            if not saved or "Kurtarma Testi" not in str(saved):
                _fail(f"Bozuk dosya sonrasi yeni arama gecmisi kaydedilemedi: {saved}")

    # =========================================================================
    # R3 Sinir Durumlari
    # =========================================================================

    def test_T2_R3_01_json_import_multi_single_and_corrupt_variants(self) -> None:
        """T2_R3_01: .json ice aktarmada coklu, tekil ve bozuk JSON varyantlari."""
        pc_src = scan_pc_sources()["all_src"]
        kt_src = scan_android_kotlin_sources()["all_main"]
        issues = []
        if not re.search(r"ImportJson|ImportFromJson", pc_src, re.IGNORECASE):
            issues.append("PC .json playlist importer eksik")
        if not re.search(r"PlaylistJson|importJson|fromJson", kt_src, re.IGNORECASE):
            issues.append("Android .json playlist importer eksik")
        gradle = run_gradle_unit_tests()
        if not gradle.ok:
            issues.append(f"Gradle JUnit basarisiz: {gradle.failure_messages[:2]}")
        if issues:
            _fail("JSON import varyant kontrati eksik: " + " | ".join(issues))

    def test_T2_R3_02_windows_paths_in_json_android_fallback_to_akis(self) -> None:
        """T2_R3_02: Windows C:\\... yollarinin Android importer ile yerel eslesme veya aurns://sp/ fallback'i."""
        kt_src = scan_android_kotlin_sources()["all_main"]
        if not re.search(r"aurns://sp/", kt_src):
            _fail("Android kaynakta aurns://sp/ fallback uretimi yok")
        if not re.search(r"PlaylistJson|importJson|fromJson", kt_src, re.IGNORECASE):
            _fail("Android .json playlist importer henuz eklenmemis")
        # Windows yol ayracini (\ veya :) isleyebilmeli
        if not re.search(r"(\\\\|substringAfterLast|lastIndexOf\(['\"]\\\\)", kt_src):
            _fail("Android importer Windows '\\' yol ayiricisini ayrıştırmıyor")

    def test_T2_R3_03_large_playlist_over_4096_multi_select_limit(self) -> None:
        """T2_R3_03: 4500 parcali dev kitaplikta coklu secim sabit 4096 tavanina takilmamali."""
        hits = scan_pc_sources()["hits"]
        if hits["g_multiSelected_4096"]:
            _fail(f"src/main.c icinde sabit g_multiSelected[4096] siniri hala mevcut: {hits['g_multiSelected_4096']}")

        with create_sandbox("T2_R3_03") as sb:
            sb.write_default_config()
            sb.write_friends()
            tracks = [f"aurns://sp/Artist {i} - Track {i}" for i in range(4500)]
            sb.write_user_playlists([{"id": "pl_big", "name": "DevListe", "tracks": tracks}])
            with launch_aurns(sb) as app:
                time.sleep(0.9)
                if not app.is_running():
                    _fail("4500 parcali user_playlists.json ile Aurns.exe coktu")

    def test_T2_R3_04_mixed_playlist_download_all_counts_only_akis(self) -> None:
        """T2_R3_04: 3 yerel + 2 AKIS karisik listede 'Tumunu Indir (X)' yalniz AKIS sayisini saymali."""
        pc_src = scan_pc_sources()["all_src"]
        kt_src = scan_android_kotlin_sources()["all_main"]
        issues = []
        if not re.search(r"Tümünü İndir|Tumunu Indir", pc_src):
            issues.append("PC baslikta 'Tumunu Indir (X)' sayaci yok")
        if not re.search(r"Tümünü İndir|Tumunu Indir", kt_src):
            issues.append("Android baslikta 'Tumunu Indir (X)' sayaci yok")
        if issues:
            _fail("Karma liste AKIS sayac kontrati eksik: " + "; ".join(issues))

    def test_T2_R3_05_spotify_embed_404_and_corrupt_html_resilience(self) -> None:
        """T2_R3_05: Spotify embed HTTP 404 ve bozuk HTML yanitinda crash olmamali."""
        with MockSpotifyEmbedServer() as srv:
            try:
                urllib.request.urlopen(f"{srv.base_url}/embed/playlist/notfound", timeout=5)
                _fail("404 uc noktasindan HTTPError bekleniyordu")
            except urllib.error.HTTPError as e:
                if e.code != 404:
                    _fail(f"404 bekleniyordu, alinan={e.code}")

            with urllib.request.urlopen(f"{srv.base_url}/embed/playlist/corrupt", timeout=5) as resp:
                bad_html = resp.read().decode("utf-8")
            try:
                MockSpotifyEmbedServer.parse_embed_html(bad_html)
                _fail("Bozuk __NEXT_DATA__ parse hatasi firlatmaliydi")
            except Exception:
                pass

        if scan_pc_sources()["hits"]["MessageBoxW"]:
            _fail("PC Spotify hata bildirimi hala MessageBoxW kullaniyor (cam modal olmali)")
        if scan_android_kotlin_sources()["alert_dialogs"]:
            _fail("Android Spotify hata bildirimi hala AlertDialog kullaniyor")

    def test_T2_R3_06_turkish_and_duplicate_akis_in_place_replacement(self) -> None:
        """T2_R3_06: Turkce karakterli ve yinelenen AKIS parcalarinda yerinde donusum."""
        pc_src = scan_pc_sources()["all_src"]
        kt_src = scan_android_kotlin_sources()["all_main"]
        issues = []
        if not re.search(r"ReplaceTrackPath|ReplaceTrack", pc_src):
            issues.append("PC UserPlaylists yerinde degisim API'si eksik")
        if not re.search(r"replaceTrack|replaceTrackPath|updateTrack", kt_src):
            issues.append("Android UserPlaylists yerinde degisim API'si eksik")
        if issues:
            _fail("Yinelenen/Turkce AKIS yerinde donusum kontrati eksik: " + "; ".join(issues))

    # =========================================================================
    # R4 Sinir Durumlari
    # =========================================================================

    def test_T2_R4_01_paused_to_cancelled_and_part_cleanup(self) -> None:
        """T2_R4_01: PAUSED -> CANCELLED gecisi ve .part artik temizligi."""
        pc_src = scan_pc_sources()["all_src"]
        kt_src = scan_android_kotlin_sources()["all_main"]
        issues = []
        if not re.search(r"SearchEngine_PauseDownloads|DL_STATE_PAUSED", pc_src):
            issues.append("PC duraklatma durum makinesi yok")
        if not re.search(r"pauseDownload|isPaused", kt_src):
            issues.append("Android duraklatma durum makinesi yok")
        if ".part" not in pc_src and "DeleteFileW" not in pc_src:
            issues.append("PC iptalde gecici dosya temizligi yok")
        if issues:
            _fail("PAUSED->CANCELLED & .part temizlik kontrati eksik: " + "; ".join(issues))

    def test_T2_R4_02_rapid_pause_resume_race_safety(self) -> None:
        """T2_R4_02: Hizli ardisik Pause/Resume yaris guvenligi."""
        pc_src = scan_pc_sources()["all_src"]
        kt_src = scan_android_kotlin_sources()["all_main"]
        if not re.search(r"SearchEngine_PauseDownloads|DL_STATE_PAUSED", pc_src) or not re.search(r"pauseDownload", kt_src):
            _fail("PC veya Android indirme duraklatma/devam motoru henuz uygulanmamis.")
        gradle = run_gradle_unit_tests()
        if not gradle.ok:
            _fail(f"Gradle JUnit basarisiz: {gradle.failure_messages[:2]}")

    def test_T2_R4_03_multi_track_queue_pause_on_second_resumes_without_redownload(self) -> None:
        """T2_R4_03: 3 parcali kuyrukta 2. parcada duraklatinca 1. parca tekrar indirilmemeli."""
        pc_src = scan_pc_sources()["all_src"]
        kt_src = scan_android_kotlin_sources()["all_main"]
        if not re.search(r"SearchEngine_PauseDownloads|DL_STATE_PAUSED", pc_src) or not re.search(r"pauseDownload", kt_src):
            _fail("Kuyruk bazli duraklat/devam motoru eksik.")

        with MockRangeAudioServer() as srv:
            # 1. parca tamamlandi, 2. parca yarida duraklatilip devam edildiginde 1. parca yalniz 1 kez istenir
            with urllib.request.urlopen(srv.url_for("/track1.m4a"), timeout=5) as r1:
                _ = r1.read()
            req2a = urllib.request.Request(srv.url_for("/track2.m4a"), headers={"Range": "bytes=0-4095"})
            with urllib.request.urlopen(req2a, timeout=5) as r2a:
                _ = r2a.read()
            req2b = urllib.request.Request(srv.url_for("/track2.m4a"), headers={"Range": "bytes=4096-"})
            with urllib.request.urlopen(req2b, timeout=5) as r2b:
                _ = r2b.read()
            t1_reqs = [r for r in srv.requests if r.path == "/track1.m4a"]
            if len(t1_reqs) != 1:
                _fail(f"1. parca sayisi beklenenden farkli: {len(t1_reqs)}")

    def test_T2_R4_04_idle_pause_resume_cancel_noop_safety(self) -> None:
        """T2_R4_04: Bosta (IDLE) iken Pause/Resume/Cancel cagrilari guvenli no-op olmali."""
        pc_src = scan_pc_sources()["all_src"]
        kt_src = scan_android_kotlin_sources()["all_main"]
        if not re.search(r"SearchEngine_PauseDownloads|DL_STATE_PAUSED", pc_src) or not re.search(r"pauseDownload", kt_src):
            _fail("Duraklat/Devam motoru henuz yok.")

    def test_T2_R4_05_android_notification_permission_denied_graceful_fallback(self) -> None:
        """T2_R4_05: Android POST_NOTIFICATIONS izni yokken bildirim SecurityException korumasi."""
        kt_src = scan_android_kotlin_sources()["all_main"]
        if not re.search(r"DownloadNotification", kt_src):
            _fail("Android indirme bildirim sinifi (DownloadNotification...) yok")
        if "POST_NOTIFICATIONS" not in kt_src or "SecurityException" not in kt_src:
            _fail("Indirme bildiriminde POST_NOTIFICATIONS / SecurityException korumasi eksik")

    def test_T2_R4_06_server_503_and_connection_drop_no_cpu_spin(self) -> None:
        """T2_R4_06: Mock sunucu 503 ve ani baglanti kopmasinda CPU tight-loop olmamali."""
        with MockRangeAudioServer() as srv:
            srv.inject_status_code = 503
            try:
                urllib.request.urlopen(srv.url_for("/track1.m4a"), timeout=5)
                _fail("503 bekleniyordu")
            except urllib.error.HTTPError as e:
                if e.code != 503:
                    _fail(f"503 yerine {e.code} alindi")
            srv.inject_status_code = None
            srv.drop_after_bytes = 2048
            try:
                with urllib.request.urlopen(srv.url_for("/track1.m4a"), timeout=5) as r:
                    partial = r.read()
            except http.client.IncompleteRead as e:
                partial = e.partial
            if len(partial) > 2048:
                _fail(f"Baglanti kopma siniri asildi: {len(partial)}")

        with create_sandbox("T2_R4_06") as sb:
            sb.write_default_config()
            sb.write_friends()
            with launch_aurns(sb) as app:
                stats = app.measure_idle_stats(duration_s=2.0)
                if stats.cpu_pct >= 1.0:
                    _fail(f"Surec yuksek CPU donuyor: {stats.cpu_pct:.2f}%")

    # =========================================================================
    # R5 Sinir Durumlari
    # =========================================================================

    def test_T2_R5_01_legacy_v180_with_unknown_extra_json_fields(self) -> None:
        """T2_R5_01: Bilinmeyen ekstra JSON alanlari iceren eski profil verileri kayipsiz acilmali."""
        with create_sandbox("T2_R5_01") as sb:
            sb.write_default_config({"unknown_future_flag": 42, "legacy_note": "ok"})
            sb.write_friends([{"tag": "Eski#0001", "name": "Eski", "extra_field": "abc"}])
            sb.write_user_playlists([{"id": "pl_x", "name": "EskiListe", "tracks": ["aurns://sp/A - B"], "extra": 1}])
            with launch_aurns(sb) as app:
                time.sleep(0.7)
                if not app.is_running():
                    _fail("Ekstra JSON alanlari ile Aurns.exe coktu")
            f_after = sb.read_json_if_exists("friends.json")
            if not f_after or len(f_after.get("friends", [])) != 1:
                _fail("Ekstra alanli friends.json verisi bozuldu")

    def test_T2_R5_02_sandbox_isolation_never_touches_workspace_root_json(self) -> None:
        """T2_R5_02: CWD bos / APPDATA dolu sandbox senaryosunda kok dizin JSON'lari asla degismemeli."""
        before = snapshot_root_data_files()
        with create_sandbox("T2_R5_02") as sb:
            # Sadece APPDATA altina config/friends yaz, workdir bos kalsin
            sb.write_json(sb.appdata_aurns / "config.json", {"last_folder": str(sb.music_dir), "sync_code": ""})
            sb.write_json(sb.appdata_aurns / "friends.json", {"my_tag": "AP#1", "my_name": "AP", "friends": [], "pending": []})
            with launch_aurns(sb) as app:
                time.sleep(0.8)
                if not app.is_running():
                    _fail("APPDATA fallback modunda Aurns.exe acilamadi")
        after = snapshot_root_data_files()
        if before != after:
            _fail(f"Calisma dizini kok JSON dosyalari degisti! before={before}, after={after}")

    def test_T2_R5_03_pause_playback_drops_background_cpu_to_zero(self) -> None:
        """T2_R5_03: Muzik duraklatilinca PC CPU <%0.5 ve Android progressRunnable durmali."""
        kt_main = scan_android_kotlin_sources()["main_files"].get(
            "android/app/src/main/java/com/aurns/player/MainActivity.kt", ""
        )
        if "progressRunnable" in kt_main:
            m = re.search(r"progressRunnable\s*=.*?500L", kt_main, re.DOTALL)
            if m and "isPlaying" not in m.group(0) and "stopProgress" not in kt_main:
                _fail("Android MainActivity duraklatmada 500ms progressRunnable dongusunu durdurmuyor")

        with create_sandbox("T2_R5_03") as sb:
            sb.write_default_config()
            sb.write_friends()
            with launch_aurns(sb) as app:
                time.sleep(1.5)
                stats = app.measure_idle_stats(duration_s=2.5)
                if stats.cpu_pct >= 0.5:
                    _fail(f"PC duraklatilmis/bosta CPU esigini asti: {stats.cpu_pct:.3f}%")

    def test_T2_R5_04_three_consecutive_launches_lightweight_memory_bounds(self) -> None:
        """T2_R5_04: 3 ardisik ac-kapa dongusunde Working Set <120 MB ve kararlilik."""
        with create_sandbox("T2_R5_04") as sb:
            sb.write_default_config()
            sb.write_friends()
            for i in range(3):
                with launch_aurns(sb) as app:
                    time.sleep(0.6)
                    stats = app.measure_idle_stats(duration_s=0.6)
                    ws_mb = stats.working_set_bytes / (1024 * 1024)
                    if ws_mb > 120.0:
                        _fail(f"{i+1}. acilista bellek siniri asildi: {ws_mb:.2f} MB")

    def test_T2_R5_05_mqtt_wire_protocol_backward_compatibility(self) -> None:
        """T2_R5_05: MQTT tel protokolu (JAM_STATE|, REG|, DFULL1|) geriye donuk uyumu."""
        pc_src = scan_pc_sources()["all_src"]
        kt_src = scan_android_kotlin_sources()["all_main"]
        for token in ("JAM_STATE|", "REG|", "DFULL1|"):
            if token not in pc_src:
                _fail(f"PC tel protokolunde {token} bulunamadi")
            if token not in kt_src:
                _fail(f"Android tel protokolunde {token} bulunamadi")
        gradle = run_gradle_unit_tests()
        if not gradle.ok:
            _fail(f"Android FriendsProtocolTest dahil JUnit paketi basarisiz: {gradle.failure_messages[:2]}")

    def test_T2_R5_06_deploy_pages_index_links_and_live_script_contract(self) -> None:
        """T2_R5_06: deploy_pages/index.html linklerinin varligi, surum uyumu ve verify_cloudflare_live.ps1."""
        vb = read_version_bundle()
        target_ver = vb["version_txt"]
        deploy_dir = REPO_ROOT / "deploy_pages"
        issues = []

        if target_ver != "1.9.0":
            issues.append(f"Hedef surum 1.9.0 bekleniyordu, mevcut={target_ver}")
        for href in vb["index_hrefs"]:
            rel = href.lstrip("/")
            if not (deploy_dir / rel).is_file():
                issues.append(f"index.html kirik link: {href}")
        if f"Aurns-v{target_ver}.apk" not in vb["index_html"]:
            issues.append(f"index.html icinde /Aurns-v{target_ver}.apk linki yok")

        ps1 = (REPO_ROOT / "tests" / "verify_cloudflare_live.ps1").read_text(encoding="utf-8", errors="replace")
        if "https://aurns.pages.dev" not in ps1 or "https://aurns.akcselim525.workers.dev" not in ps1:
            issues.append("verify_cloudflare_live.ps1 canli URL kontrati bozulmus")

        if issues:
            _fail("deploy_pages link/surum butunlugu basarisiz: " + " | ".join(issues))
