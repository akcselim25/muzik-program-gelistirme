"""Izole %TEMP% sandbox ortami ve ornek JSON/medya fiksturleri."""

from __future__ import annotations

import hashlib
import json
import os
import shutil
import tempfile
import uuid
from dataclasses import dataclass
from pathlib import Path
from typing import Any

from . import REPO_ROOT


def file_sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        while True:
            chunk = f.read(65536)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest().upper()


@dataclass
class SandboxEnv:
    case_id: str
    root: Path
    workdir: Path
    music_dir: Path
    appdata_dir: Path
    localappdata_dir: Path
    temp_dir: Path
    home_dir: Path
    keep: bool = False

    @property
    def exe_path(self) -> Path:
        return self.workdir / "Aurns.exe"

    @property
    def appdata_aurns(self) -> Path:
        return self.appdata_dir / "Aurns"

    @property
    def localappdata_aurns(self) -> Path:
        return self.localappdata_dir / "Aurns"

    def build_env(self, extra: dict[str, str] | None = None) -> dict[str, str]:
        env = os.environ.copy()
        env["APPDATA"] = str(self.appdata_dir)
        env["LOCALAPPDATA"] = str(self.localappdata_dir)
        env["USERPROFILE"] = str(self.home_dir)
        env["HOME"] = str(self.home_dir)
        env["TEMP"] = str(self.temp_dir)
        env["TMP"] = str(self.temp_dir)
        if extra:
            env.update(extra)
        return env

    def copy_aurns_exe(self, src_exe: Path | None = None) -> Path:
        src = src_exe or (REPO_ROOT / "Aurns.exe")
        if not src.is_file():
            raise FileNotFoundError(f"Aurns.exe bulunamadi: {src}")
        dst = self.exe_path
        shutil.copy2(src, dst)
        return dst

    def write_json(self, rel_or_abs: str | Path, payload: Any, also_appdata: bool = False) -> Path:
        target = Path(rel_or_abs)
        if not target.is_absolute():
            target = self.workdir / target
        target.parent.mkdir(parents=True, exist_ok=True)
        text = json.dumps(payload, ensure_ascii=False, indent=2)
        target.write_text(text, encoding="utf-8")
        if also_appdata:
            ap = self.appdata_aurns / target.name
            ap.parent.mkdir(parents=True, exist_ok=True)
            ap.write_text(text, encoding="utf-8")
        return target

    def write_raw(self, rel_or_abs: str | Path, raw_text: str, also_appdata: bool = False) -> Path:
        target = Path(rel_or_abs)
        if not target.is_absolute():
            target = self.workdir / target
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(raw_text, encoding="utf-8")
        if also_appdata:
            ap = self.appdata_aurns / target.name
            ap.parent.mkdir(parents=True, exist_ok=True)
            ap.write_text(raw_text, encoding="utf-8")
        return target

    def write_default_config(self, overrides: dict[str, Any] | None = None, also_appdata: bool = True) -> Path:
        cfg: dict[str, Any] = {
            "last_folder": str(self.music_dir),
            "volume": 50,
            "shuffle": 0,
            "repeat": 0,
            "jam_keep_downloads": 1,
            "light_theme": 0,
            "sidebar_collapsed": 0,
            "sync_code": "",
            "sync_auto_download": 0,
            "sync_paired_at": 0,
        }
        if overrides:
            cfg.update(overrides)
        return self.write_json("config.json", cfg, also_appdata=also_appdata)

    def write_friends(
        self,
        friends: list[dict[str, Any]] | None = None,
        my_tag: str = "TEST#1234",
        my_name: str = "TestKullanici",
        pending: list[dict[str, Any]] | None = None,
        also_appdata: bool = True,
    ) -> Path:
        data = {
            "my_tag": my_tag,
            "my_name": my_name,
            "friends": friends if friends is not None else [],
            "pending": pending if pending is not None else [],
        }
        return self.write_json("friends.json", data, also_appdata=also_appdata)

    def write_user_playlists(
        self,
        playlists: list[dict[str, Any]],
        also_appdata: bool = True,
    ) -> Path:
        return self.write_json("user_playlists.json", {"playlists": playlists}, also_appdata=also_appdata)

    def write_search_history(self, queries: list[str], also_appdata: bool = True) -> Path:
        # Hem duz liste hem obje formatina uyumlu okuma için standart obje/dizi yazimi
        return self.write_json("search_history.json", {"history": queries}, also_appdata=also_appdata)

    def read_json_if_exists(self, filename: str) -> Any | None:
        for candidate in (self.workdir / filename, self.appdata_aurns / filename):
            if candidate.is_file():
                try:
                    return json.loads(candidate.read_text(encoding="utf-8"))
                except Exception:
                    return None
        return None

    def create_dummy_audio_files(self, names: list[str]) -> list[Path]:
        created: list[Path] = []
        # Minimal gecerli header baytlari (gercek muzik dosyasi taramasi icin)
        payload = b"ID3\x03\x00\x00\x00\x00\x00\x00" + (b"\xff\xfb\x90\x00" * 64)
        for name in names:
            p = self.music_dir / name
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(payload)
            created.append(p)
        return created

    def cleanup(self) -> None:
        if not self.keep and self.root.exists():
            shutil.rmtree(self.root, ignore_errors=True)

    def __enter__(self) -> "SandboxEnv":
        return self

    def __exit__(self, exc_type, exc, tb) -> None:
        self.cleanup()


def create_sandbox(case_id: str, keep: bool | None = None, copy_exe: bool = True) -> SandboxEnv:
    if keep is None:
        keep = os.environ.get("AURNS_E2E_KEEP_SANDBOX") == "1"
    safe_id = "".join(ch if ch.isalnum() or ch in ("_", "-") else "_" for ch in case_id)
    suffix = uuid.uuid4().hex[:6]
    root = Path(tempfile.gettempdir()) / f"aurns_e2e_{os.getpid()}_{safe_id}_{suffix}"
    workdir = root / "workdir"
    music_dir = root / "music"
    appdata_dir = root / "appdata"
    localappdata_dir = root / "localappdata"
    temp_dir = root / "tmp"
    home_dir = root / "home"
    for d in (
        workdir,
        music_dir,
        appdata_dir / "Aurns",
        localappdata_dir / "Aurns",
        temp_dir,
        home_dir,
    ):
        d.mkdir(parents=True, exist_ok=True)

    sb = SandboxEnv(
        case_id=case_id,
        root=root,
        workdir=workdir,
        music_dir=music_dir,
        appdata_dir=appdata_dir,
        localappdata_dir=localappdata_dir,
        temp_dir=temp_dir,
        home_dir=home_dir,
        keep=keep,
    )
    if copy_exe and (REPO_ROOT / "Aurns.exe").is_file():
        sb.copy_aurns_exe()
    return sb
