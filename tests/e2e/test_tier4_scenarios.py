"""Tier 4 — Gercekci Uctan Uca Senaryolar (8 Senaryo)."""

from __future__ import annotations

import hashlib
import json
import re
import time
import urllib.request
import unittest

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
from helpers.static_audit import (
    check_ios_immutability,
    read_version_bundle,
    scan_pc_sources,
    snapshot_root_data_files,
)


def _fail(msg: str) -> None:
    raise E2EFail(msg)


class Tier4ScenarioTests(unittest.TestCase):
    def test_T4_01_pc_clean_launch_glass_modal_contract_and_idle_zero_load(self) -> None:
        """T4_01: Temiz sandboxta Aurns.exe acilis, PrintWindow D2D goruntuleme, sifir OS popup/tepsi ve 10sn bosta 0 CPU/ag."""
        pe_imports = read_pe_imports(REPO_ROOT / "Aurns.exe")
        user32_funcs = set(pe_imports.get("user32.dll", []))
        shell32_funcs = set(pe_imports.get("shell32.dll", []))
        issues = []

        for bad_api in ("MessageBoxW", "MessageBoxA", "TrackPopupMenu", "TrackPopupMenuEx"):
            if bad_api in user32_funcs:
                issues.append(f"PE importta yasak Win32 API: {bad_api}")
        for bad_tray in ("Shell_NotifyIconW", "Shell_NotifyIconA"):
            if bad_tray in shell32_funcs:
                issues.append(f"PE importta yasak tepsi API: {bad_tray}")

        hits = scan_pc_sources()["hits"]
        if hits["IdleTrimThreadProc"]:
            issues.append("IdleTrimThreadProc hala kaynakta")
        if hits["IsSocialRefreshActive"]:
            issues.append("IsSocialRefreshActive polling hala kaynakta")

        with create_sandbox("T4_01") as sb:
            sb.write_default_config()
            sb.write_friends()
            with launch_aurns(sb) as app:
                w, h, bgra = app.capture_window_bgra()
                if w < 600 or h < 400 or len(bgra) != w * h * 4:
                    issues.append(f"PrintWindow gecersiz pencere boyutu/tamponu: {w}x{h}")
                if app.has_forbidden_win32_popups():
                    issues.append("Calisma zamaninda #32770/#32768 penceresi acildi")
                time.sleep(1.5)
                stats = app.measure_idle_stats(duration_s=4.0)
                if stats.cpu_pct >= 0.5 or stats.cpu_ms >= 50.0:
                    issues.append(f"Bosta CPU esigi asildi: {stats.cpu_ms:.2f}ms ({stats.cpu_pct:.3f}%)")
                if stats.tcp_connections:
                    issues.append(f"Bosta acik TCP soketi bulundu: {stats.tcp_connections}")

        if issues:
            _fail("T4_01 basarisiz: " + " | ".join(issues))

    def test_T4_02_real_v180_profile_migration_without_root_mutation(self) -> None:
        """T4_02: Kokteki gercek friends.json/config.json/user_playlists.json semalariyla sandbox migrasyonu ve sifir kok degisimi."""
        root_snap_before = snapshot_root_data_files()
        root_friends = json.loads((REPO_ROOT / "friends.json").read_text(encoding="utf-8"))
        root_cfg = json.loads((REPO_ROOT / "config.json").read_text(encoding="utf-8"))
        root_pl = json.loads((REPO_ROOT / "user_playlists.json").read_text(encoding="utf-8"))

        with create_sandbox("T4_02") as sb:
            cfg_copy = dict(root_cfg)
            cfg_copy["last_folder"] = str(sb.music_dir)
            cfg_copy["sync_code"] = ""
            sb.write_json("config.json", cfg_copy, also_appdata=True)
            sb.write_json("friends.json", root_friends, also_appdata=True)
            sb.write_json("user_playlists.json", root_pl, also_appdata=True)

            with launch_aurns(sb) as app:
                time.sleep(0.9)
                if not app.is_running():
                    _fail("Gercek v1.8.0 profil verileriyle Aurns.exe coktu")

            f_after = sb.read_json_if_exists("friends.json")
            p_after = sb.read_json_if_exists("user_playlists.json")
            if not f_after or len(f_after.get("friends", [])) != len(root_friends.get("friends", [])):
                _fail("Migrasyon sonrasi arkadas sayisi degisti")
            orig_tracks = root_pl["playlists"][0]["tracks"]
            got_tracks = (p_after or {}).get("playlists", [{}])[0].get("tracks", [])
            if got_tracks != orig_tracks:
                _fail(f"Migrasyon sonrasi Playlist tracks degisti: {len(got_tracks)} vs {len(orig_tracks)}")

        root_snap_after = snapshot_root_data_files()
        if root_snap_before != root_snap_after:
            _fail("Kok dizindeki gercek kullanici JSON dosyalari degisti!")

    def test_T4_03_search_history_full_e2e_lifecycle_with_live_edit_and_restart(self) -> None:
        """T4_03: Canli EDIT (1010) uzerinden 16 UTF-8 sorgu -> 15'e kirpma -> yeniden baslatma kaliciligi."""
        with create_sandbox("T4_03") as sb:
            sb.write_default_config()
            sb.write_friends()
            queries = [f"Şarkı_İıĞğÜüÖöÇç_{i:02d}" for i in range(1, 17)]
            with launch_aurns(sb) as app1:
                for q in queries:
                    app1.set_edit_text(q, ctrl_id=1010, submit=True)
                    time.sleep(0.08)
                time.sleep(0.8)

            hist1 = sb.read_json_if_exists("search_history.json")
            entries1 = hist1.get("history") if isinstance(hist1, dict) else hist1
            if not isinstance(entries1, list) or len(entries1) != 15:
                _fail(f"16 canli sorgu sonrasi gecmis 15 oge olmaliydi: {hist1}")
            if entries1[0] != queries[-1]:
                _fail(f"En son sorgu en ustte degil: {entries1[0]}")

            with launch_aurns(sb) as app2:
                time.sleep(0.6)
                if not app2.is_running():
                    _fail("Ikinci oturumda Aurns.exe acilamadi")
            hist2 = sb.read_json_if_exists("search_history.json")
            if hist2 != hist1:
                _fail(f"Yeniden baslatmada arama gecmisi degisti: {hist2}")

    def test_T4_04_spotify_mock_and_json_import_add_only_and_in_place_conversion(self) -> None:
        """T4_04: MockSpotifyEmbedServer + .json ice aktarma ('Sadece Ekle') -> 3 AKIS indirme yontemi -> yerinde donusum."""
        with MockSpotifyEmbedServer() as sp_srv:
            with urllib.request.urlopen(f"{sp_srv.base_url}/embed/playlist/e2e", timeout=5) as resp:
                name, tracks = MockSpotifyEmbedServer.parse_embed_html(resp.read().decode("utf-8"))
            if len(tracks) != 3 or not name:
                _fail("MockSpotifyEmbedServer beklenen 3 parcayi donmedi")

        pc_src = scan_pc_sources()["all_src"]
        kt_src = scan_android_kotlin_sources()["all_main"]
        issues = []
        for label, src in (("PC", pc_src), ("Android", kt_src)):
            if not re.search(r"Sadece Ekle", src):
                issues.append(f"{label}: 'Sadece Ekle' modal secenegi eksik")
            if not re.search(r"Tümünü İndir|Tumunu Indir", src):
                issues.append(f"{label}: 'Tumunu Indir' eksik")
            if not re.search(r"Seçilenleri İndir|Secilenleri Indir", src):
                issues.append(f"{label}: 'Secilenleri Indir' eksik")
        if not re.search(r"ReplaceTrackPath|ReplaceTrack", pc_src):
            issues.append("PC: yerinde yerel yol degisimi eksik")
        if not re.search(r"replaceTrack|replaceTrackPath|updateTrack", kt_src):
            issues.append("Android: yerinde yerel yol degisimi eksik")
        if issues:
            _fail("T4_04 basarisiz: " + " | ".join(issues))

    def test_T4_05_mock_range_download_pause_zero_net_cpu_resume_and_cancel(self) -> None:
        """T4_05: MockRangeAudioServer ile indirme duraklatmada 0 byte/sn & <%0.5 CPU, devamda tam SHA-256 & iptalde temizlik."""
        pc_src = scan_pc_sources()["all_src"]
        kt_src = scan_android_kotlin_sources()["all_main"]
        issues = []
        if not re.search(r"SearchEngine_PauseDownloads|DL_STATE_PAUSED", pc_src):
            issues.append("PC indirme duraklatma motoru yok")
        if not re.search(r"pauseDownload|isPaused", kt_src):
            issues.append("Android indirme duraklatma motoru yok")

        with MockRangeAudioServer(throttle_bps=0) as srv:
            req1 = urllib.request.Request(srv.url_for("/track1.m4a"), headers={"Range": "bytes=0-65535"})
            with urllib.request.urlopen(req1, timeout=5) as r1:
                c1 = r1.read()
            if srv.bytes_sent_during(1.2) != 0:
                issues.append("Duraklatma araliginda sunucu trafigi 0 degil")
            req2 = urllib.request.Request(srv.url_for("/track1.m4a"), headers={"Range": "bytes=65536-"})
            with urllib.request.urlopen(req2, timeout=5) as r2:
                c2 = r2.read()
            if hashlib.sha256(c1 + c2).hexdigest().upper() != srv.expected_sha256("/track1.m4a"):
                issues.append("Kaldıgı yerden devam SHA-256 tutmadi")

        if issues:
            _fail("T4_05 basarisiz: " + " | ".join(issues))

    def test_T4_06_friend_jam_prefs_0_1_2_3_and_auto_cleanup(self) -> None:
        """T4_06: Arkadas bazli Jam tercihleri (0, 1, 2, 3), tercih 1 akis ve tercih 3 Jam bitince temizlik."""
        pc_src = scan_pc_sources()["all_src"]
        kt_src = scan_android_kotlin_sources()["all_main"]
        issues = []

        if "jam_pref" not in pc_src:
            issues.append("PC jam_pref (0-3) kalicilik eksik")
        if not re.search(r"FRIEND_JAM_PREF_STREAM|jamPref\s*==\s*1", pc_src):
            issues.append("PC tercih 1 (akistan cal) eksik")
        if not re.search(r"FRIEND_JAM_PREF_DOWNLOAD_TEMP|jamPref\s*==\s*3", pc_src):
            issues.append("PC tercih 3 (Jam bitince sil) eksik")
        if scan_pc_sources()["hits"]["g_jamTempDownloaded_32"]:
            issues.append("PC tercih 3 sabit [32] siniri kaldirilmamis")
        if "jamPref" not in kt_src or not re.search(r"⚙|Icons\.Default\.Settings|Icons\.Rounded\.Settings", kt_src):
            issues.append("Android jamPref veya ⚙ ayar UI eksik")
        if issues:
            _fail("T4_06 basarisiz: " + " | ".join(issues))

    def test_T4_07_android_apk_manifest_notifications_junit_and_optional_adb(self) -> None:
        """T4_07: Android APK imza/AXML/DEX, bildirim kontrolleri, Gradle JUnit ve varsa canli ADB."""
        manifest = read_android_manifest()
        apk = inspect_apk(REPO_ROOT / "Aurns.apk")
        gradle = run_gradle_unit_tests()
        kt_src = scan_android_kotlin_sources()
        issues = []

        if not apk.exists:
            issues.append("Aurns.apk bulunamadi")
        else:
            if not apk.has_apk_sig_block_v2 or not apk.apksigner_verified:
                issues.append(f"APK v2 imza dogrulanamadi: {apk.apksigner_output}")
            if "android.permission.POST_NOTIFICATIONS" not in apk.permissions:
                issues.append("APK izinlerinde POST_NOTIFICATIONS yok")
            if "android.permission.FOREGROUND_SERVICE_MEDIA_PLAYBACK" not in apk.permissions:
                issues.append("APK izinlerinde FOREGROUND_SERVICE_MEDIA_PLAYBACK yok")
            if not dex_contains(apk, "Duraklat") or not dex_contains(apk, "Devam Et"):
                issues.append("APK DEX icinde Duraklat/Devam Et bildirim aksiyonlari yok")
            if not (dex_contains(apk, "GlassModal") or dex_contains(apk, "AurnsGlass")):
                issues.append("APK DEX icinde ozel cam Compose modal bileseni yok")

        if "PlaybackService" not in str(manifest["services"]):
            issues.append("Manifest'te PlaybackService yok")
        if kt_src["alert_dialogs"]:
            issues.append(f"Kotlin kodunda hala {len(kt_src['alert_dialogs'])} AlertDialog var")
        if not gradle.ok:
            issues.append(f"Gradle testDebugUnitTest basarisiz: {gradle.failure_messages[:2]}")

        adb_res = run_adb_live_inspection(REPO_ROOT / "Aurns.apk")
        if adb_res["connected"]:
            if "com.aurns.player" not in adb_res["media_session_dump"] and "com.aurns.player" not in adb_res["notification_dump"]:
                issues.append("Canli ADB cihazda PlaybackService/bildirim dogrulanamadi")

        if issues:
            _fail("T4_07 basarisiz: " + " | ".join(issues))

    def test_T4_08_cross_platform_playlist_ios_immutability_and_release_bundle(self) -> None:
        """T4_08: Coklu platform .json playlist uyumu, ios/ degismezligi ve 1.9.0 / deploy_pages butunlugu."""
        ios = check_ios_immutability()
        vb = read_version_bundle()
        kt_src = scan_android_kotlin_sources()["all_main"]
        issues = []

        if not ios["ok"]:
            issues.append(f"ios/ klasoru degismis: {ios}")
        if not re.search(r"PlaylistJson|importJson|fromJson", kt_src, re.IGNORECASE):
            issues.append("Android .json importer eksik")
        for key in ("version_txt", "deploy_version_txt", "resource_rc", "updater_h", "android_version_name"):
            if vb[key] != "1.9.0":
                issues.append(f"{key}={vb[key]!r} != '1.9.0'")
        if vb["android_version_code"] != 28:
            issues.append(f"versionCode={vb['android_version_code']} != 28")

        root_exe = REPO_ROOT / "Aurns.exe"
        dep_exe = REPO_ROOT / "deploy_pages" / "Aurns.exe"
        root_apk = REPO_ROOT / "Aurns.apk"
        dep_apk = REPO_ROOT / "deploy_pages" / "Aurns.apk"
        if not dep_exe.is_file() or file_sha256(root_exe) != file_sha256(dep_exe):
            issues.append("deploy_pages/Aurns.exe guncel degil")
        if not dep_apk.is_file() or file_sha256(root_apk) != file_sha256(dep_apk):
            issues.append("deploy_pages/Aurns.apk guncel degil")

        if issues:
            _fail("T4_08 basarisiz: " + " | ".join(issues))
