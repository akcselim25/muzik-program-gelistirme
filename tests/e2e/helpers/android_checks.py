"""Android APK, Manifest, DEX, Gradle JUnit, Kotlin sozlesme ve ADB denetim yardimcisi."""

from __future__ import annotations

import atexit
import os
import re
import shutil
import string
import subprocess
import xml.etree.ElementTree as ET
import zipfile
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any

from . import REPO_ROOT

DEFAULT_JAVA_HOME = Path(r"C:\Users\akcel\.jdks\jbr-21.0.11")
DEFAULT_SDK_ROOT = Path(r"C:\Users\akcel\AppData\Local\Android\Sdk")
DEFAULT_GRADLE_BAT = Path(
    r"C:\Users\akcel\.gradle\wrapper\dists\gradle-8.7-bin\bhs2wmbdwecv87pi65oeuq5iu\gradle-8.7\bin\gradle.bat"
)

_ACTIVE_SUBSTS: set[str] = set()
_GRADLE_CACHE: "GradleTestReport | None" = None


def _cleanup_substs() -> None:
    for drive in list(_ACTIVE_SUBSTS):
        try:
            subprocess.run(
                ["cmd", "/c", "subst", f"{drive}:", "/d"],
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
                timeout=10,
            )
        except Exception:
            pass
        _ACTIVE_SUBSTS.discard(drive)


atexit.register(_cleanup_substs)


def find_sdk_build_tool(exe_name: str) -> Path | None:
    bt_dir = DEFAULT_SDK_ROOT / "build-tools"
    if not bt_dir.is_dir():
        found = shutil.which(exe_name)
        return Path(found) if found else None
    versions = sorted([p for p in bt_dir.iterdir() if p.is_dir()], key=lambda p: p.name, reverse=True)
    for v in versions:
        cand = v / exe_name
        if cand.is_file():
            return cand
    found = shutil.which(exe_name)
    return Path(found) if found else None


def find_adb() -> Path | None:
    for cand in (
        DEFAULT_SDK_ROOT / "platform-tools" / "adb.exe",
        Path(r"C:\Users\akcel\platform-tools\adb.exe"),
    ):
        if cand.is_file():
            return cand
    found = shutil.which("adb.exe") or shutil.which("adb")
    return Path(found) if found else None


def find_java_home() -> Path | None:
    if DEFAULT_JAVA_HOME.is_dir() and (DEFAULT_JAVA_HOME / "bin" / "java.exe").is_file():
        return DEFAULT_JAVA_HOME
    env_jh = os.environ.get("JAVA_HOME")
    if env_jh and Path(env_jh).is_dir():
        return Path(env_jh)
    return None


def find_gradle_bat() -> Path | None:
    if DEFAULT_GRADLE_BAT.is_file():
        return DEFAULT_GRADLE_BAT
    dists = Path.home() / ".gradle" / "wrapper" / "dists"
    if dists.is_dir():
        for p in sorted(dists.rglob("gradle.bat"), reverse=True):
            return p
    found = shutil.which("gradle.bat") or shutil.which("gradle")
    return Path(found) if found else None


def _pick_free_drive_letter() -> str | None:
    for ch in ("Z", "Y", "X", "W", "V", "U", "T", "S"):
        if not Path(f"{ch}:\\").exists():
            return ch
    for ch in reversed(string.ascii_uppercase):
        if ch in ("A", "B", "C", "D"):
            continue
        if not Path(f"{ch}:\\").exists():
            return ch
    return None


@dataclass
class GradleTestReport:
    ok: bool
    returncode: int
    total_tests: int
    failures: int
    errors: int
    skipped: int
    suites: dict[str, dict[str, int]] = field(default_factory=dict)
    failure_messages: list[str] = field(default_factory=list)
    output_tail: str = ""


def run_gradle_unit_tests(use_cache: bool = True, timeout: float = 240.0) -> GradleTestReport:
    global _GRADLE_CACHE
    if use_cache and _GRADLE_CACHE is not None:
        return _GRADLE_CACHE

    gradle_bat = find_gradle_bat()
    java_home = find_java_home()
    if gradle_bat is None or java_home is None:
        rep = GradleTestReport(
            ok=False,
            returncode=-1,
            total_tests=0,
            failures=1,
            errors=0,
            skipped=0,
            failure_messages=[f"Gradle veya JAVA_HOME bulunamadi (gradle={gradle_bat}, java={java_home})"],
        )
        _GRADLE_CACHE = rep
        return rep

    env = os.environ.copy()
    env["JAVA_HOME"] = str(java_home)
    env["PATH"] = f"{java_home / 'bin'};{gradle_bat.parent};{env.get('PATH', '')}"

    drive = _pick_free_drive_letter()
    subst_created = False
    work_android_dir = REPO_ROOT / "android"
    if drive is not None:
        res_sub = subprocess.run(
            ["cmd", "/c", "subst", f"{drive}:", str(REPO_ROOT)],
            capture_output=True,
            text=True,
            timeout=15,
        )
        if res_sub.returncode == 0:
            _ACTIVE_SUBSTS.add(drive)
            subst_created = True
            work_android_dir = Path(f"{drive}:\\android")

    try:
        proc = subprocess.run(
            ["cmd", "/c", str(gradle_bat), "testDebugUnitTest", "--no-daemon"],
            cwd=str(work_android_dir),
            env=env,
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=timeout,
        )
        combined = (proc.stdout or "") + "\n" + (proc.stderr or "")
        tail = "\n".join(combined.splitlines()[-40:])
    finally:
        if subst_created and drive is not None:
            subprocess.run(
                ["cmd", "/c", "subst", f"{drive}:", "/d"],
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
                timeout=10,
            )
            _ACTIVE_SUBSTS.discard(drive)

    xml_dir = REPO_ROOT / "android" / "app" / "build" / "test-results" / "testDebugUnitTest"
    total = failures = errors = skipped = 0
    suites: dict[str, dict[str, int]] = {}
    fail_msgs: list[str] = []

    if xml_dir.is_dir():
        for xml_file in sorted(xml_dir.glob("TEST-*.xml")):
            try:
                root = ET.parse(xml_file).getroot()
                name = root.attrib.get("name", xml_file.stem)
                t = int(root.attrib.get("tests", 0))
                f = int(root.attrib.get("failures", 0))
                e = int(root.attrib.get("errors", 0))
                s = int(root.attrib.get("skipped", 0))
                total += t
                failures += f
                errors += e
                skipped += s
                suites[name] = {"tests": t, "failures": f, "errors": e, "skipped": s}
                for tc in root.findall("testcase"):
                    for child in list(tc):
                        if child.tag in ("failure", "error"):
                            fail_msgs.append(
                                f"{name}.{tc.attrib.get('name', '?')}: {child.attrib.get('message', child.text or '')}"
                            )
            except Exception as ex:
                fail_msgs.append(f"XML parse hatasi ({xml_file.name}): {ex}")

    ok = proc.returncode == 0 and total > 0 and failures == 0 and errors == 0
    rep = GradleTestReport(
        ok=ok,
        returncode=proc.returncode,
        total_tests=total,
        failures=failures,
        errors=errors,
        skipped=skipped,
        suites=suites,
        failure_messages=fail_msgs,
        output_tail=tail,
    )
    _GRADLE_CACHE = rep
    return rep


@dataclass
class ApkInspection:
    path: Path
    exists: bool
    has_manifest: bool = False
    has_resources: bool = False
    dex_files: list[str] = field(default_factory=list)
    has_apk_sig_block_v2: bool = False
    apksigner_verified: bool = False
    apksigner_v2: bool = False
    apksigner_output: str = ""
    package_name: str = ""
    version_code: int = 0
    version_name: str = ""
    min_sdk: int = 0
    target_sdk: int = 0
    permissions: list[str] = field(default_factory=list)
    manifest_xmltree: str = ""
    dex_blob: bytes = b""


def inspect_apk(apk_path: Path) -> ApkInspection:
    if not apk_path.is_file():
        return ApkInspection(path=apk_path, exists=False)

    info = ApkInspection(path=apk_path, exists=True)
    raw_bytes = apk_path.read_bytes()
    info.has_apk_sig_block_v2 = b"APK Sig Block 42" in raw_bytes

    dex_chunks: list[bytes] = []
    with zipfile.ZipFile(apk_path, "r") as zf:
        names = zf.namelist()
        info.has_manifest = "AndroidManifest.xml" in names
        info.has_resources = "resources.arsc" in names
        info.dex_files = [n for n in names if re.fullmatch(r"classes\d*\.dex", n)]
        for dn in info.dex_files:
            dex_chunks.append(zf.read(dn))
    info.dex_blob = b"\n".join(dex_chunks)

    apksigner = find_sdk_build_tool("apksigner.bat")
    java_home = find_java_home()
    env = os.environ.copy()
    if java_home is not None:
        env["JAVA_HOME"] = str(java_home)
        env["PATH"] = f"{java_home / 'bin'};{env.get('PATH', '')}"

    if apksigner is not None:
        res = subprocess.run(
            ["cmd", "/c", str(apksigner), "verify", "--verbose", "--print-certs", str(apk_path)],
            env=env,
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=30,
        )
        out = (res.stdout or "") + "\n" + (res.stderr or "")
        info.apksigner_output = out.strip()
        info.apksigner_verified = res.returncode == 0 and "Verifies" in out
        info.apksigner_v2 = "Verified using v2 scheme (APK Signature Scheme v2): true" in out

    aapt2 = find_sdk_build_tool("aapt2.exe")
    if aapt2 is not None:
        badg = subprocess.run(
            [str(aapt2), "dump", "badging", str(apk_path)],
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=30,
        )
        b_out = badg.stdout or ""
        m_pkg = re.search(r"package:\s+name='([^']+)'\s+versionCode='(\d+)'\s+versionName='([^']+)'", b_out)
        if m_pkg:
            info.package_name = m_pkg.group(1)
            info.version_code = int(m_pkg.group(2))
            info.version_name = m_pkg.group(3)
        m_min = re.search(r"sdkVersion:'(\d+)'", b_out)
        if m_min:
            info.min_sdk = int(m_min.group(1))
        m_tgt = re.search(r"targetSdkVersion:'(\d+)'", b_out)
        if m_tgt:
            info.target_sdk = int(m_tgt.group(1))

        perms = subprocess.run(
            [str(aapt2), "dump", "permissions", str(apk_path)],
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=30,
        )
        info.permissions = re.findall(r"uses-permission:\s+name='([^']+)'", perms.stdout or "")

        tree = subprocess.run(
            [str(aapt2), "dump", "xmltree", str(apk_path), "--file", "AndroidManifest.xml"],
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=30,
        )
        info.manifest_xmltree = tree.stdout or ""

    return info


def dex_contains(apk: ApkInspection, token: str) -> bool:
    if not apk.dex_blob:
        return False
    return token.encode("utf-8") in apk.dex_blob


def read_android_manifest() -> dict[str, Any]:
    manifest_path = REPO_ROOT / "android" / "app" / "src" / "main" / "AndroidManifest.xml"
    text = manifest_path.read_text(encoding="utf-8")
    root = ET.fromstring(text)
    ns = "{http://schemas.android.com/apk/res/android}"
    permissions = [el.attrib.get(f"{ns}name", "") for el in root.findall("uses-permission")]
    app = root.find("application")
    services: list[dict[str, str]] = []
    receivers: list[dict[str, str]] = []
    activities: list[dict[str, str]] = []
    if app is not None:
        for s in app.findall("service"):
            services.append(
                {
                    "name": s.attrib.get(f"{ns}name", ""),
                    "foregroundServiceType": s.attrib.get(f"{ns}foregroundServiceType", ""),
                    "exported": s.attrib.get(f"{ns}exported", ""),
                }
            )
        for r in app.findall("receiver"):
            receivers.append(
                {
                    "name": r.attrib.get(f"{ns}name", ""),
                    "exported": r.attrib.get(f"{ns}exported", ""),
                }
            )
        for a in app.findall("activity"):
            activities.append({"name": a.attrib.get(f"{ns}name", "")})
    return {
        "raw": text,
        "permissions": permissions,
        "services": services,
        "receivers": receivers,
        "activities": activities,
    }


def scan_android_kotlin_sources() -> dict[str, Any]:
    src_root = REPO_ROOT / "android" / "app" / "src" / "main" / "java"
    test_root = REPO_ROOT / "android" / "app" / "src" / "test" / "java"
    main_files: dict[str, str] = {}
    test_files: dict[str, str] = {}
    for p in sorted(src_root.rglob("*.kt")):
        rel = p.relative_to(REPO_ROOT).as_posix()
        main_files[rel] = p.read_text(encoding="utf-8", errors="replace")
    if test_root.is_dir():
        for p in sorted(test_root.rglob("*.kt")):
            rel = p.relative_to(REPO_ROOT).as_posix()
            test_files[rel] = p.read_text(encoding="utf-8", errors="replace")

    all_main = "\n".join(main_files.values())
    all_test = "\n".join(test_files.values())

    alert_dialogs: list[str] = []
    for rel, content in main_files.items():
        for idx, line in enumerate(content.splitlines(), start=1):
            if re.search(r"\bAlertDialog\s*\(", line):
                alert_dialogs.append(f"{rel}:{idx}")

    main_activity_lines = 0
    for rel, content in main_files.items():
        if rel.endswith("/MainActivity.kt"):
            main_activity_lines = len(content.splitlines())

    return {
        "main_files": main_files,
        "test_files": test_files,
        "all_main": all_main,
        "all_test": all_test,
        "alert_dialogs": alert_dialogs,
        "main_activity_lines": main_activity_lines,
    }


def get_adb_devices() -> list[dict[str, str]]:
    adb = find_adb()
    if adb is None:
        return []
    try:
        res = subprocess.run(
            [str(adb), "devices", "-l"],
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=10,
        )
    except Exception:
        return []
    devices: list[dict[str, str]] = []
    for line in (res.stdout or "").splitlines()[1:]:
        line = line.strip()
        if not line:
            continue
        parts = line.split()
        if len(parts) >= 2 and parts[1] == "device":
            devices.append({"serial": parts[0], "raw": line})
    return devices


def run_adb_live_inspection(apk_path: Path | None = None) -> dict[str, Any]:
    devices = get_adb_devices()
    if not devices:
        return {"connected": False, "devices": []}
    adb = find_adb()
    assert adb is not None
    serial = devices[0]["serial"]

    def _adb(*args: str, timeout: float = 20.0) -> subprocess.CompletedProcess[str]:
        return subprocess.run(
            [str(adb), "-s", serial, *args],
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=timeout,
        )

    if apk_path and apk_path.is_file():
        _adb("install", "-r", str(apk_path), timeout=60.0)
    _adb("shell", "pm", "grant", "com.aurns.player", "android.permission.POST_NOTIFICATIONS")
    _adb("shell", "pm", "grant", "com.aurns.player", "android.permission.READ_MEDIA_AUDIO")
    _adb("shell", "am", "start", "-n", "com.aurns.player/.MainActivity")
    _adb("shell", "uiautomator", "dump", "/sdcard/aurns_ui.xml")
    ui_xml = _adb("exec-out", "cat", "/sdcard/aurns_ui.xml").stdout or ""
    notif_dump = _adb("shell", "dumpsys", "notification", "--noredact").stdout or ""
    media_dump = _adb("shell", "dumpsys", "media_session").stdout or ""
    return {
        "connected": True,
        "devices": devices,
        "ui_xml": ui_xml,
        "notification_dump": notif_dump,
        "media_session_dump": media_dump,
    }
