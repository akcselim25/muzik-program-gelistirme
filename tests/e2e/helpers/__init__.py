"""Aurns E2E test yardimci paketi (yalnizca Python 3.12 stdlib + Win32 ctypes)."""

from pathlib import Path

E2E_DIR = Path(__file__).resolve().parent.parent
REPO_ROOT = E2E_DIR.parent.parent


class E2EFail(AssertionError):
    """Gereksinim veya kontrat karsilanmadiginda firlatilan beklenen FAIL hatasi."""
