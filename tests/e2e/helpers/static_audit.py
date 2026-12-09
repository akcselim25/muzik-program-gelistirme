"""Salt-okunur statik kontrat, ios/ degismezlik, surum & deploy_pages butunluk denetimleri."""

from __future__ import annotations

import re
import subprocess
from pathlib import Path
from typing import Any

from . import REPO_ROOT
from .sandbox import file_sha256

# Spec Miner 2 tarafindan kaydedilen 27 ios/ dosyasinin baslangic SHA-256 tabani
IOS_BASELINE_SHA256: dict[str, str] = {
    "ios/Aurns/AurnsApp.swift": "BF0AA88CC2AE8C7B07A2F90233D80DA653C4297B01E25EF20A54D168C0AA06DD",
    "ios/Aurns/Core/FriendsProtocol.swift": "B30F9CF786FE98426FFA8B3C6002C8BA0A396B8E4968E37FC1C3F442B468E1CD",
    "ios/Aurns/Core/MusicLibraryCore.swift": "25CC2EF25903AF13D710054B0E88A87875B354A93F2FF393BD6B2B6C494B3267",
    "ios/Aurns/Info.plist": "D51240BE7ED46CE1D0A3FF0D27BDB1B4FE7E422624E4F2855112EC34D2E10AF6",
    "ios/Aurns/Models/TrackModels.swift": "D49ABA116FB85C22D5EB1779458B3935E59D7AE04FC0D0B0CAEDC3527BC5F3E0",
    "ios/Aurns/Resources/Assets.xcassets/AppIcon.appiconset/AppIcon-1024.png": "98C9DD3126A2B2B871A4DE5819A856453875C34569D8A87B34D18B47BC43111E",
    "ios/Aurns/Resources/Assets.xcassets/AppIcon.appiconset/Contents.json": "3D6CC14EBAA4F4DBBE42BFD25A0E82A7B5ABED4AB584C6CAAAB8EDC747D856C1",
    "ios/Aurns/Resources/Assets.xcassets/AppLogo.imageset/Contents.json": "9C255F3F47CC5E87AF4F934D68D4FA9961995C6CC31C60C68F2692ECAAF76E56",
    "ios/Aurns/Resources/Assets.xcassets/AppLogo.imageset/logo_1x.png": "920C878EEAC8235BAB7C7B4A39504FF689C9C01DFF9BACF239F0768A295A34F3",
    "ios/Aurns/Resources/Assets.xcassets/AppLogo.imageset/logo_2x.png": "53F7D7D42340AFFF69B5CA5359745157C340517EF6F6E7656E9ED2C12EF8CA86",
    "ios/Aurns/Resources/Assets.xcassets/AppLogo.imageset/logo_3x.png": "9C25D935153B3481AF7FA43551ED14155D264B84DB7D6C7627B6869A724C0FA8",
    "ios/Aurns/Resources/Assets.xcassets/Contents.json": "266EB8FF55054B330E57204E25D6C05FD1E5307D889618D1A5CB493314F88066",
    "ios/Aurns/Resources/Assets.xcassets/LaunchBg.colorset/Contents.json": "8E7FECBA906F360875CDAF7783EFCBF4ABA66C16692B96F7E62888AAE7D51F1F",
    "ios/Aurns/Services/AppCoordinator.swift": "8E972CFB7C0C16121C0A1016BF2B11661F480170CFD968B5FBAD92BF03071EE6",
    "ios/Aurns/Services/AudioPlayerEngine.swift": "5D8192F9D855DE6C1C5E25526FBE40EF02461A68E6F7F53B9C7CCE8C2069E9EF",
    "ios/Aurns/Services/FriendsNetworkManager.swift": "C285ADE89218683BC836F2E470CB8F83E1E7E083DC3614C35C8C7B5E95BC9324",
    "ios/Aurns/Services/InnertubeService.swift": "64929B5D91408EAB6D2882CD2BB2A8C184472BA32F8E90891940ABE485FE443A",
    "ios/Aurns/Services/LibraryManager.swift": "A86222D02CCC0C99417A604AE2A93F9D74292551DF981FA9FB9E53FB72DAB535",
    "ios/Aurns/Theme/AurnsTheme.swift": "7971418E6128D7C855FAC55EFC05E5336759FDCD68CCD8788DDFB12FADDEAE10",
    "ios/Aurns/UI/FriendsView.swift": "A926F57CDE5BBEA8084030CF6AE4B255EA02C89EF70894DF00F49FB9786F89CB",
    "ios/Aurns/UI/LibraryView.swift": "632BB2023CC40DB909DE6BA7099F0EFB08DB933B26A857B485D6A1E568DC121C",
    "ios/Aurns/UI/MainTabView.swift": "9B241A76362FBE85464F95A19D491723D820D2AB73EEBEB7BB547A636DDDBB5E",
    "ios/Aurns/UI/NowPlayingSheet.swift": "3F1D186AEC765C035EC0D1194FF37ADC921093B0ED0E5DDFAA387810A27FB6F8",
    "ios/Aurns/UI/SearchView.swift": "BEAB7BAD44BD414252B7B359F595BF9F9214E6A42547C918B0B442AC908243C1",
    "ios/Aurns/UI/SettingsView.swift": "3B52499F74116582761D6892B5D217E29754398C83FE57C42B92CFBEAE18D2B7",
    "ios/AurnsTests/AurnsCoreTests.swift": "23BDFE5B044F20DBBFFC8BA5006540DAE7ADE777AA33B6C4A37351900542FB0C",
    "ios/project.yml": "684EE66E9FD74FD04CC80FEE8EF8D199D20052A76EC506C4538DD7E7BCADFCCB",
}


def check_ios_immutability() -> dict[str, Any]:
    ios_dir = REPO_ROOT / "ios"
    actual_files = {
        p.relative_to(REPO_ROOT).as_posix(): file_sha256(p)
        for p in sorted(ios_dir.rglob("*"))
        if p.is_file()
    }
    added = sorted(set(actual_files) - set(IOS_BASELINE_SHA256))
    removed = sorted(set(IOS_BASELINE_SHA256) - set(actual_files))
    changed = sorted(
        k for k in set(actual_files) & set(IOS_BASELINE_SHA256) if actual_files[k] != IOS_BASELINE_SHA256[k]
    )

    git_status_lines: list[str] = []
    try:
        res = subprocess.run(
            ["git", "status", "--short", "--", "ios"],
            cwd=str(REPO_ROOT),
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=10,
        )
        git_status_lines = [ln for ln in (res.stdout or "").splitlines() if ln.strip()]
    except Exception:
        pass

    # Yalnızca oturum öncesi mevcut M ios/Aurns/Services/InnertubeService.swift izin verilir
    unexpected_git = [
        ln for ln in git_status_lines if ln.strip() != "M ios/Aurns/Services/InnertubeService.swift"
    ]
    ok = (len(actual_files) == 27) and not added and not removed and not changed and not unexpected_git
    return {
        "ok": ok,
        "count": len(actual_files),
        "added": added,
        "removed": removed,
        "changed": changed,
        "unexpected_git": unexpected_git,
    }


def scan_pc_sources() -> dict[str, Any]:
    src_dir = REPO_ROOT / "src"
    files: dict[str, str] = {}
    for ext in ("*.c", "*.h"):
        for p in sorted(src_dir.glob(ext)):
            files[p.relative_to(REPO_ROOT).as_posix()] = p.read_text(encoding="utf-8", errors="replace")

    patterns = {
        "MessageBoxW": re.compile(r"\bMessageBoxW\s*\("),
        "MessageBoxA": re.compile(r"\bMessageBoxA\s*\("),
        "TrackPopupMenuEx": re.compile(r"\bTrackPopupMenuEx\s*\("),
        "TrackPopupMenu": re.compile(r"\bTrackPopupMenu\s*\("),
        "Shell_NotifyIcon": re.compile(r"\bShell_NotifyIcon[AW]?\b"),
        "NOTIFYICONDATA": re.compile(r"\bNOTIFYICONDATA[AW]?\b"),
        "IdleTrimThreadProc": re.compile(r"\bIdleTrimThreadProc\b"),
        "IDM_APP_": re.compile(r"\bIDM_APP_"),
        "Innertube_ResolveSearchToVideoId": re.compile(r"\bInnertube_ResolveSearchToVideoId\b"),
        "IsSocialRefreshActive": re.compile(r"\bIsSocialRefreshActive\b"),
        "g_multiSelected_4096": re.compile(r"g_multiSelected\s*\[\s*4096\s*\]"),
        "g_jamTempDownloaded_32": re.compile(r"g_jamTempDownloaded\s*\[\s*32\s*\]"),
    }
    hits: dict[str, list[str]] = {k: [] for k in patterns}
    for rel, content in files.items():
        for idx, line in enumerate(content.splitlines(), start=1):
            for key, pat in patterns.items():
                if pat.search(line):
                    hits[key].append(f"{rel}:{idx}")

    all_src = "\n".join(files.values())
    return {"files": files, "all_src": all_src, "hits": hits}


def read_version_bundle() -> dict[str, Any]:
    v_root = (REPO_ROOT / "version.txt").read_text(encoding="utf-8", errors="replace").splitlines()[0].strip()
    v_deploy = (REPO_ROOT / "deploy_pages" / "version.txt").read_text(encoding="utf-8", errors="replace").splitlines()[0].strip()

    rc_text = (REPO_ROOT / "resource.rc").read_text(encoding="utf-8", errors="replace")
    m_rc = re.search(r'"FileVersion",\s*"([^"\\]+)', rc_text)
    v_rc = m_rc.group(1).strip() if m_rc else ""

    upd_text = (REPO_ROOT / "src" / "updater.h").read_text(encoding="utf-8", errors="replace")
    m_upd = re.search(r'#define\s+APP_VERSION_STR\s+L"([^"]+)"', upd_text)
    v_upd = m_upd.group(1).strip() if m_upd else ""

    gradle_text = (REPO_ROOT / "android" / "app" / "build.gradle.kts").read_text(encoding="utf-8", errors="replace")
    m_vc = re.search(r"versionCode\s*=\s*(\d+)", gradle_text)
    m_vn = re.search(r'versionName\s*=\s*"([^"]+)"', gradle_text)
    v_code = int(m_vc.group(1)) if m_vc else 0
    v_android = m_vn.group(1).strip() if m_vn else ""

    html_text = (REPO_ROOT / "deploy_pages" / "index.html").read_text(encoding="utf-8", errors="replace")
    html_hrefs = re.findall(r'href="(/[^"]+)"', html_text)

    return {
        "version_txt": v_root,
        "deploy_version_txt": v_deploy,
        "resource_rc": v_rc,
        "updater_h": v_upd,
        "android_version_name": v_android,
        "android_version_code": v_code,
        "index_html": html_text,
        "index_hrefs": html_hrefs,
    }


def snapshot_root_data_files() -> dict[str, str]:
    out: dict[str, str] = {}
    for name in ("friends.json", "config.json", "user_playlists.json"):
        p = REPO_ROOT / name
        if p.is_file():
            out[name] = file_sha256(p)
    return out
