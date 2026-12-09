"""Yerel loopback HTTP Range medya sunucusu ve Spotify embed HTML sunucusu."""

from __future__ import annotations

import hashlib
import json
import re
import threading
import time
from dataclasses import dataclass, field
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from typing import Any


@dataclass
class ServerRequestRecord:
    ts: float
    method: str
    path: str
    range_header: str
    status: int
    bytes_written: int


class MockRangeAudioServer:
    """HTTP Range (206) destekli, byte sayacli ve hata enjeksiyonlu yerel medya sunucusu."""

    def __init__(
        self,
        tracks: dict[str, bytes] | None = None,
        throttle_bps: int = 0,
        chunk_size: int = 8192,
    ) -> None:
        self.tracks: dict[str, bytes] = dict(tracks or {})
        if "/track1.m4a" not in self.tracks:
            self.tracks["/track1.m4a"] = self._make_deterministic_payload(b"AURNS_TRACK_1_", 256 * 1024)
        if "/track2.m4a" not in self.tracks:
            self.tracks["/track2.m4a"] = self._make_deterministic_payload(b"AURNS_TRACK_2_", 256 * 1024)
        if "/track3.m4a" not in self.tracks:
            self.tracks["/track3.m4a"] = self._make_deterministic_payload(b"AURNS_TRACK_3_", 256 * 1024)

        self.throttle_bps = throttle_bps
        self.chunk_size = max(512, chunk_size)
        self.inject_status_code: int | None = None
        self.drop_after_bytes: int | None = None

        self._lock = threading.Lock()
        self.bytes_sent: int = 0
        self.requests: list[ServerRequestRecord] = []
        self._server: ThreadingHTTPServer | None = None
        self._thread: threading.Thread | None = None

    @staticmethod
    def _make_deterministic_payload(seed: bytes, total_len: int) -> bytes:
        # MP4/M4A ftyp basligi + tekrarli deterministic icerik
        header = b"\x00\x00\x00\x18ftypM4A \x00\x00\x00\x00M4A mp42isom"
        body = (seed * ((total_len // len(seed)) + 1))[: max(0, total_len - len(header))]
        return header + body

    def expected_sha256(self, path: str) -> str:
        return hashlib.sha256(self.tracks[path]).hexdigest().upper()

    @property
    def base_url(self) -> str:
        assert self._server is not None
        host, port = self._server.server_address[:2]
        return f"http://{host}:{port}"

    def url_for(self, path: str) -> str:
        if not path.startswith("/"):
            path = "/" + path
        return f"{self.base_url}{path}"

    def snapshot_bytes_sent(self) -> int:
        with self._lock:
            return self.bytes_sent

    def bytes_sent_during(self, duration_s: float) -> int:
        start_b = self.snapshot_bytes_sent()
        time.sleep(duration_s)
        end_b = self.snapshot_bytes_sent()
        return max(0, end_b - start_b)

    def reset_stats(self) -> None:
        with self._lock:
            self.bytes_sent = 0
            self.requests.clear()

    def start(self) -> "MockRangeAudioServer":
        parent = self

        class _Handler(BaseHTTPRequestHandler):
            protocol_version = "HTTP/1.1"

            def log_message(self, format: str, *args: Any) -> None:
                return

            def _record(self, status: int, range_hdr: str, written: int) -> None:
                with parent._lock:
                    parent.bytes_sent += written
                    parent.requests.append(
                        ServerRequestRecord(
                            ts=time.monotonic(),
                            method=self.command,
                            path=self.path,
                            range_header=range_hdr,
                            status=status,
                            bytes_written=written,
                        )
                    )

            def do_HEAD(self) -> None:
                clean_path = self.path.split("?", 1)[0]
                if parent.inject_status_code is not None:
                    code = parent.inject_status_code
                    self.send_response(code)
                    self.send_header("Content-Length", "0")
                    self.send_header("Connection", "close")
                    self.end_headers()
                    self._record(code, "", 0)
                    return
                data = parent.tracks.get(clean_path)
                if data is None:
                    self.send_response(404)
                    self.send_header("Content-Length", "0")
                    self.end_headers()
                    self._record(404, "", 0)
                    return
                self.send_response(200)
                self.send_header("Accept-Ranges", "bytes")
                self.send_header("Content-Type", "audio/mp4")
                self.send_header("Content-Length", str(len(data)))
                self.end_headers()
                self._record(200, "", 0)

            def do_GET(self) -> None:
                clean_path = self.path.split("?", 1)[0]
                range_hdr = self.headers.get("Range", "")
                if parent.inject_status_code is not None:
                    code = parent.inject_status_code
                    body = f"Injected error {code}".encode("utf-8")
                    self.send_response(code)
                    self.send_header("Content-Length", str(len(body)))
                    self.send_header("Connection", "close")
                    self.end_headers()
                    self.wfile.write(body)
                    self._record(code, range_hdr, len(body))
                    return

                data = parent.tracks.get(clean_path)
                if data is None:
                    self.send_response(404)
                    self.send_header("Content-Length", "0")
                    self.end_headers()
                    self._record(404, range_hdr, 0)
                    return

                total = len(data)
                start = 0
                end = total - 1
                status = 200
                m = re.match(r"bytes=(\d*)-(\d*)", range_hdr.strip())
                if m:
                    s_str, e_str = m.groups()
                    if s_str:
                        start = int(s_str)
                    if e_str:
                        end = min(total - 1, int(e_str))
                    if start >= total or start > end:
                        self.send_response(416)
                        self.send_header("Content-Range", f"bytes */{total}")
                        self.send_header("Content-Length", "0")
                        self.end_headers()
                        self._record(416, range_hdr, 0)
                        return
                    status = 206

                slice_data = data[start : end + 1]
                self.send_response(status)
                self.send_header("Accept-Ranges", "bytes")
                self.send_header("Content-Type", "audio/mp4")
                self.send_header("Content-Length", str(len(slice_data)))
                if status == 206:
                    self.send_header("Content-Range", f"bytes {start}-{end}/{total}")
                self.send_header("Connection", "close")
                self.end_headers()

                written = 0
                drop_limit = parent.drop_after_bytes
                offset = 0
                try:
                    while offset < len(slice_data):
                        chunk = slice_data[offset : offset + parent.chunk_size]
                        if drop_limit is not None and written + len(chunk) > drop_limit:
                            rem = max(0, drop_limit - written)
                            if rem > 0:
                                self.wfile.write(chunk[:rem])
                                self.wfile.flush()
                                written += rem
                                with parent._lock:
                                    parent.bytes_sent += rem
                            # Istemciye eksik govde vererek soketi kapat
                            self.close_connection = True
                            break
                        self.wfile.write(chunk)
                        self.wfile.flush()
                        written += len(chunk)
                        offset += len(chunk)
                        with parent._lock:
                            parent.bytes_sent += len(chunk)
                        if parent.throttle_bps > 0:
                            time.sleep(len(chunk) / float(parent.throttle_bps))
                except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError, OSError):
                    pass
                finally:
                    with parent._lock:
                        parent.requests.append(
                            ServerRequestRecord(
                                ts=time.monotonic(),
                                method="GET",
                                path=clean_path,
                                range_header=range_hdr,
                                status=status,
                                bytes_written=written,
                            )
                        )

        class _ReusableThreadingServer(ThreadingHTTPServer):
            allow_reuse_address = True
            daemon_threads = True

        self._server = _ReusableThreadingServer(("127.0.0.1", 0), _Handler)
        self._thread = threading.Thread(target=self._server.serve_forever, daemon=True)
        self._thread.start()
        return self

    def stop(self) -> None:
        if self._server is not None:
            try:
                self._server.shutdown()
                self._server.server_close()
            finally:
                self._server = None
        if self._thread is not None:
            self._thread.join(timeout=2.0)
            self._thread = None

    def __enter__(self) -> "MockRangeAudioServer":
        return self.start()

    def __exit__(self, exc_type, exc, tb) -> None:
        self.stop()


class MockSpotifyEmbedServer:
    """Deterministic Spotify __NEXT_DATA__ HTML + 404/corrupt test uclari sunan loopback sunucu."""

    DEFAULT_TRACKS = [
        ("Sezen Aksu", "Kaybolan Yıllar"),
        ("Müslüm Gürses", "İtirazım Var"),
        ("Şebnem Ferah", "Çakıl Taşları"),
    ]

    def __init__(self, tracks: list[tuple[str, str]] | None = None, playlist_name: str = "Aurns Test Listesi 🎵") -> None:
        self.tracks = list(tracks or self.DEFAULT_TRACKS)
        self.playlist_name = playlist_name
        self._server: ThreadingHTTPServer | None = None
        self._thread: threading.Thread | None = None

    @property
    def base_url(self) -> str:
        assert self._server is not None
        host, port = self._server.server_address[:2]
        return f"http://{host}:{port}"

    def build_embed_html(self) -> str:
        track_list = []
        for idx, (artist, title) in enumerate(self.tracks, start=1):
            track_list.append(
                {
                    "uri": f"spotify:track:test{idx:04d}",
                    "title": title,
                    "subtitle": artist,
                    "artists": [{"name": artist}],
                    "name": title,
                }
            )
        next_data = {
            "props": {
                "pageProps": {
                    "state": {
                        "data": {
                            "entity": {
                                "name": self.playlist_name,
                                "title": self.playlist_name,
                                "trackList": track_list,
                            }
                        }
                    }
                }
            }
        }
        payload_json = json.dumps(next_data, ensure_ascii=False)
        return (
            "<!DOCTYPE html><html><head><meta charset='utf-8'>"
            f"<title>{self.playlist_name} - Spotify</title></head><body>"
            f"<script id=\"__NEXT_DATA__\" type=\"application/json\">{payload_json}</script>"
            "</body></html>"
        )

    @staticmethod
    def parse_embed_html(html: str) -> tuple[str, list[str]]:
        """Spotify embed HTML'inden liste adini ve 'aurns://sp/Artist - Title' ogelerini cikarir."""
        m = re.search(
            r'<script[^>]+id=["\']__NEXT_DATA__["\'][^>]*>(.*?)</script>',
            html,
            flags=re.DOTALL | re.IGNORECASE,
        )
        if not m:
            raise ValueError("__NEXT_DATA__ bulunamadi")
        data = json.loads(m.group(1))
        entity = data["props"]["pageProps"]["state"]["data"]["entity"]
        name = str(entity.get("name") or entity.get("title") or "Spotify Listesi").strip()
        out: list[str] = []
        for item in entity.get("trackList") or []:
            title = str(item.get("title") or item.get("name") or "").strip()
            artist = str(item.get("subtitle") or "").strip()
            if not artist and isinstance(item.get("artists"), list) and item["artists"]:
                artist = str(item["artists"][0].get("name") or "").strip()
            if artist and title:
                out.append(f"aurns://sp/{artist} - {title}")
            elif title:
                out.append(f"aurns://sp/{title}")
        return name, out

    def start(self) -> "MockSpotifyEmbedServer":
        parent = self

        class _Handler(BaseHTTPRequestHandler):
            protocol_version = "HTTP/1.1"

            def log_message(self, format: str, *args: Any) -> None:
                return

            def do_GET(self) -> None:
                clean_path = self.path.split("?", 1)[0]
                if "notfound" in clean_path:
                    body = b"<html><body>404 Not Found</body></html>"
                    self.send_response(404)
                    self.send_header("Content-Type", "text/html; charset=utf-8")
                    self.send_header("Content-Length", str(len(body)))
                    self.end_headers()
                    self.wfile.write(body)
                    return
                if "corrupt" in clean_path:
                    body = b"<html><body><script id='__NEXT_DATA__'>{bozuk json!!!</script></body></html>"
                    self.send_response(200)
                    self.send_header("Content-Type", "text/html; charset=utf-8")
                    self.send_header("Content-Length", str(len(body)))
                    self.end_headers()
                    self.wfile.write(body)
                    return
                body = parent.build_embed_html().encode("utf-8")
                self.send_response(200)
                self.send_header("Content-Type", "text/html; charset=utf-8")
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                self.wfile.write(body)

        class _ReusableServer(ThreadingHTTPServer):
            allow_reuse_address = True
            daemon_threads = True

        self._server = _ReusableServer(("127.0.0.1", 0), _Handler)
        self._thread = threading.Thread(target=self._server.serve_forever, daemon=True)
        self._thread.start()
        return self

    def stop(self) -> None:
        if self._server is not None:
            try:
                self._server.shutdown()
                self._server.server_close()
            finally:
                self._server = None
        if self._thread is not None:
            self._thread.join(timeout=2.0)
            self._thread = None

    def __enter__(self) -> "MockSpotifyEmbedServer":
        return self.start()

    def __exit__(self, exc_type, exc, tb) -> None:
        self.stop()
