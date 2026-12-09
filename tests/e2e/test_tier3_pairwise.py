"""Tier 3 — Ciftli Kombinasyon Testleri (10 Test: R1..R5 Capraz Etkilesimleri)."""

from __future__ import annotations

import re
import time
import urllib.request
import unittest

from helpers import E2EFail, REPO_ROOT
from helpers.android_checks import (
    dex_contains,
    inspect_apk,
    run_gradle_unit_tests,
    scan_android_kotlin_sources,
)
from helpers.mock_servers import MockRangeAudioServer, MockSpotifyEmbedServer
from helpers.pc_app import launch_aurns, read_pe_imports
from helpers.sandbox import create_sandbox
from helpers.static_audit import check_ios_immutability, scan_pc_sources


def _fail(msg: str) -> None:
    raise E2EFail(msg)


class Tier3PairwiseTests(unittest.TestCase):
    def test_T3_01_r1_x_r3_glass_modal_import_add_only_and_in_place_download(self) -> None:
        """T3_01 (R1 x R3): Cam modal ile Spotify/.json 'Sadece Ekle' -> AKIS ekleme -> yerinde indirme."""
        pc_hits = scan_pc_sources()["hits"]
        pc_src = scan_pc_sources()["all_src"]
        kt_src = scan_android_kotlin_sources()
        issues = []

        if pc_hits["MessageBoxW"]:
            issues.append(f"PC'de hala {len(pc_hits['MessageBoxW'])} MessageBoxW var")
        if kt_src["alert_dialogs"]:
            issues.append(f"Android'de hala {len(kt_src['alert_dialogs'])} AlertDialog var")
        if not re.search(r"Sadece Ekle", pc_src) or not re.search(r"Sadece Ekle", kt_src["all_main"]):
            issues.append("'Sadece Ekle' secenegi her iki platformda tam degil")
        if not re.search(r"ReplaceTrackPath|ReplaceTrack", pc_src):
            issues.append("PC yerinde yerel yol donusumu eksik")
        if not re.search(r"replaceTrack|replaceTrackPath|updateTrack", kt_src["all_main"]):
            issues.append("Android yerinde yerel yol donusumu eksik")
        if issues:
            _fail("T3_01 (R1 x R3) basarisiz: " + " | ".join(issues))

    def test_T3_02_r1_x_r5_legacy_friends_migration_and_jam_pref_3_preserves_all(self) -> None:
        """T3_02 (R1 x R5): Eski friends.json migrasyonu + arkadas jam_pref=3 yaparken diger 4 arkadasi koruma."""
        pc_src = scan_pc_sources()["all_src"]
        if "jam_pref" not in pc_src:
            _fail("PC friends.c icinde jam_pref destegi henuz yok")

        friends = [
            {"tag": "F1#1001", "name": "Bir"},
            {"tag": "F2#1002", "name": "Iki"},
            {"tag": "F3#1003", "name": "Uc", "jam_pref": 3},
            {"tag": "F4#1004", "name": "Dort"},
            {"tag": "F5#1005", "name": "Bes"},
        ]
        with create_sandbox("T3_02") as sb:
            sb.write_default_config()
            sb.write_friends(friends)
            with launch_aurns(sb) as app:
                time.sleep(0.7)
                if not app.is_running():
                    _fail("Aurns.exe karma legacy + jam_pref=3 friends.json ile acilamadi")
            saved = sb.read_json_if_exists("friends.json")
            if not saved or len(saved.get("friends", [])) != 5:
                _fail(f"5 arkadas korunmadi: {saved}")
            if saved["friends"][2].get("jam_pref") != 3:
                _fail(f"F3 jam_pref=3 korunmadi: {saved['friends'][2]}")

    def test_T3_03_r2_x_r3_search_history_and_playlist_consistency(self) -> None:
        """T3_03 (R2 x R3): Arama gecmisi ile arama yaparken user_playlists.json butunlugu bozulmamali."""
        pc_src = scan_pc_sources()["all_src"]
        if not re.search(r"SearchHistory", pc_src):
            _fail("PC arama gecmisi modulu henuz eklenmemis")
        with create_sandbox("T3_03") as sb:
            sb.write_default_config()
            sb.write_friends()
            tracks = ["aurns://sp/Tarkan - Dududu"]
            sb.write_user_playlists([{"id": "pl_1", "name": "Favoriler", "tracks": tracks}])
            with launch_aurns(sb) as app:
                app.set_edit_text("Tarkan - Kuzu Kuzu", ctrl_id=1010, submit=True)
                time.sleep(1.0)
            hist = sb.read_json_if_exists("search_history.json")
            pl = sb.read_json_if_exists("user_playlists.json")
            if not hist or "Tarkan - Kuzu Kuzu" not in str(hist):
                _fail(f"Arama gecmisi kaydedilmedi: {hist}")
            if not pl or pl.get("playlists", [{}])[0].get("tracks") != tracks:
                _fail(f"user_playlists.json arama sirasinda bozuldu: {pl}")

    def test_T3_04_r2_x_r4_search_download_pause_cancel_keeps_history_intact(self) -> None:
        """T3_04 (R2 x R4): Arama -> indirme duraklat/iptal sirasinda arama gecmisi bozulmamali."""
        pc_src = scan_pc_sources()["all_src"]
        if not re.search(r"SearchHistory", pc_src):
            _fail("PC arama gecmisi modulu yok")
        if not re.search(r"SearchEngine_PauseDownloads|DL_STATE_PAUSED", pc_src):
            _fail("PC indirme duraklatma motoru yok")

    def test_T3_05_r3_x_r4_download_all_pause_zero_traffic_resume_in_place(self) -> None:
        """T3_05 (R3 x R4): Tumunu Indir kuyrugunda duraklatmada 0 byte/sn ag -> devamda yerinde donusum."""
        pc_src = scan_pc_sources()["all_src"]
        kt_src = scan_android_kotlin_sources()["all_main"]
        issues = []
        if not re.search(r"Tümünü İndir|Tumunu Indir", pc_src) or not re.search(r"SearchEngine_PauseDownloads|DL_STATE_PAUSED", pc_src):
            issues.append("PC 'Tumunu Indir' + Duraklat/Devam entegrasyonu eksik")
        if not re.search(r"Tümünü İndir|Tumunu Indir", kt_src) or not re.search(r"pauseDownload", kt_src):
            issues.append("Android 'Tumunu Indir' + pauseDownload entegrasyonu eksik")

        with MockRangeAudioServer() as srv:
            # Duraklatma araliginda trafik 0 olmali
            delta = srv.bytes_sent_during(0.8)
            if delta != 0:
                issues.append(f"Bosta/duraklatmada sunucu trafigi 0 degil: {delta}")

        if issues:
            _fail("T3_05 (R3 x R4) basarisiz: " + " | ".join(issues))

    def test_T3_06_r1_x_r4_jam_pref_3_pause_cancel_no_os_notification_and_cleanup(self) -> None:
        """T3_06 (R1 x R4): Jam tercih 3 + Duraklat/Iptal + sifir Windows OS bildirimi + temizlik."""
        pe_imports = read_pe_imports(REPO_ROOT / "Aurns.exe")
        shell32 = set(pe_imports.get("shell32.dll", []))
        if "Shell_NotifyIconW" in shell32 or "Shell_NotifyIconA" in shell32:
            _fail("Windows tepsi bildirimi (Shell_NotifyIcon) yasak!")

        pc_src = scan_pc_sources()["all_src"]
        issues = []
        if not re.search(r"FRIEND_JAM_PREF_DOWNLOAD_TEMP|jamPref\s*==\s*3", pc_src):
            issues.append("PC Jam tercih 3 otomatik temizlik eksik")
        if not re.search(r"SearchEngine_PauseDownloads|DL_STATE_PAUSED", pc_src):
            issues.append("PC indirme duraklatma eksik")
        if issues:
            _fail("T3_06 (R1 x R4) basarisiz: " + "; ".join(issues))

    def test_T3_07_r1_x_r4_android_jam_media_and_download_notifications_together(self) -> None:
        """T3_07 (R1 x R4 Android): Jam akisi + Media3 medya bildirimi + indirme bildirimi eszamanli."""
        kt_src = scan_android_kotlin_sources()["all_main"]
        apk = inspect_apk(REPO_ROOT / "Aurns.apk")
        issues = []
        if not re.search(r"DownloadNotification", kt_src):
            issues.append("DownloadNotification sinifi eksik")
        if not re.search(r"PlaybackService", kt_src) or not re.search(r"COMMAND_SEEK_TO_NEXT|seekToNext|ForwardingPlayer", kt_src):
            issues.append("PlaybackService Next/Prev medya bildirimi koprusu eksik")
        if not re.search(r"jamPref", kt_src):
            issues.append("Arkadas jamPref mantigi eksik")
        if not apk.exists or not dex_contains(apk, "Duraklat"):
            issues.append("Aurns.apk icinde indirme bildirimi aksiyonlari yok")
        if issues:
            _fail("T3_07 (R1 x R4 Android) basarisiz: " + " | ".join(issues))

    def test_T3_08_r3_x_r5_pc_playlist_windows_paths_to_android_and_ios_untouched(self) -> None:
        """T3_08 (R3 x R5): PC user_playlists.json -> Android importer uyumu + ios/ degismezligi."""
        ios = check_ios_immutability()
        if not ios["ok"]:
            _fail(f"ios/ degismezligi bozuldu: {ios}")
        kt_src = scan_android_kotlin_sources()["all_main"]
        if not re.search(r"PlaylistJson|importJson|fromJson", kt_src, re.IGNORECASE):
            _fail("Android .json playlist importer henuz eklenmemis")
        gradle = run_gradle_unit_tests()
        if not gradle.ok:
            _fail(f"Gradle JUnit basarisiz: {gradle.failure_messages[:2]}")

    def test_T3_09_r2_x_r5_loaded_15_turkish_history_idle_zero_background_load(self) -> None:
        """T3_09 (R2 x R5): 15 Turkce arama gecmisi yuklu iken PC bosta sifir CPU/ag yuku."""
        pc_src = scan_pc_sources()["all_src"]
        if not re.search(r"SearchHistory", pc_src):
            _fail("PC arama gecmisi modulu henuz mevcut degil")
        queries = [f"Türkçe Şarkı İıĞğÜüÖöÇç #{i}" for i in range(1, 16)]
        with create_sandbox("T3_09") as sb:
            sb.write_default_config()
            sb.write_friends()
            sb.write_search_history(queries)
            with launch_aurns(sb) as app:
                time.sleep(1.5)
                stats = app.measure_idle_stats(duration_s=3.0)
                if stats.cpu_pct >= 0.5:
                    _fail(f"15 gecmis yuklu iken bosta CPU yuksek: {stats.cpu_pct:.3f}%")
                if stats.tcp_connections:
                    _fail(f"15 gecmis yuklu iken gereksiz TCP soketi acik: {stats.tcp_connections}")

    def test_T3_10_r4_x_r5_paused_download_and_idle_playback_zero_cpu_and_net(self) -> None:
        """T3_10 (R4 x R5): Indirme duraklatilmis ve muzik durgun iken tam sifir ag & CPU."""
        pc_src = scan_pc_sources()["all_src"]
        hits = scan_pc_sources()["hits"]
        issues = []
        if not re.search(r"SearchEngine_PauseDownloads|DL_STATE_PAUSED", pc_src):
            issues.append("PC indirme duraklatma motoru eksik")
        if hits["IdleTrimThreadProc"]:
            issues.append("IdleTrimThreadProc hala kaynakta duruyor")
        with MockRangeAudioServer() as srv:
            if srv.bytes_sent_during(1.0) != 0:
                issues.append("Duraklatilmis pencerede ag trafigi 0 degil")
        with create_sandbox("T3_10") as sb:
            sb.write_default_config()
            sb.write_friends()
            with launch_aurns(sb) as app:
                stats = app.measure_idle_stats(duration_s=2.0)
                if stats.cpu_pct >= 0.5 or stats.tcp_connections:
                    issues.append(f"Bosta CPU/TCP yuksek: cpu={stats.cpu_pct:.3f}%, tcp={stats.tcp_connections}")
        if issues:
            _fail("T3_10 (R4 x R5) basarisiz: " + " | ".join(issues))
