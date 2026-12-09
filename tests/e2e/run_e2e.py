"""Aurns E2E Test Kosucusu (Tier 1-4, dis bagimliliksiz Python 3.12 stdlib)."""

from __future__ import annotations

import argparse
import atexit
import json
import os
import sys
import time
import unittest
from pathlib import Path
from typing import Any

E2E_DIR = Path(__file__).resolve().parent
if str(E2E_DIR) not in sys.path:
    sys.path.insert(0, str(E2E_DIR))

from helpers import E2EFail  # noqa: E402
from helpers.android_checks import _cleanup_substs  # noqa: E402
from helpers.pc_app import _cleanup_orphan_processes  # noqa: E402

atexit.register(_cleanup_orphan_processes)
atexit.register(_cleanup_substs)

TIER_MODULES = {
    "1": "test_tier1_features",
    "2": "test_tier2_boundaries",
    "3": "test_tier3_pairwise",
    "4": "test_tier4_scenarios",
}


class StructuredE2EResult(unittest.TestResult):
    def __init__(self) -> None:
        super().__init__()
        self.records: list[dict[str, Any]] = []
        self._start_times: dict[str, float] = {}

    def startTest(self, test: unittest.TestCase) -> None:
        super().startTest(test)
        self._start_times[test.id()] = time.monotonic()

    def _elapsed(self, test: unittest.TestCase) -> float:
        t0 = self._start_times.get(test.id(), time.monotonic())
        return round(time.monotonic() - t0, 3)

    def addSuccess(self, test: unittest.TestCase) -> None:
        super().addSuccess(test)
        dur = self._elapsed(test)
        name = test._testMethodName
        self.records.append({"id": name, "full_id": test.id(), "status": "PASS", "duration_s": dur, "detail": ""})
        print(f"[PASS] {name} ({dur:.2f}s)", flush=True)

    def addFailure(self, test: unittest.TestCase, err) -> None:
        super().addFailure(test, err)
        dur = self._elapsed(test)
        name = test._testMethodName
        msg = str(err[1]).strip() if err and err[1] else "Assertion failed"
        self.records.append({"id": name, "full_id": test.id(), "status": "FAIL", "duration_s": dur, "detail": msg})
        print(f"[FAIL] {name} ({dur:.2f}s) -> {msg}", flush=True)

    def addError(self, test: unittest.TestCase, err) -> None:
        super().addError(test, err)
        dur = self._elapsed(test)
        name = test._testMethodName
        if err and isinstance(err[1], E2EFail):
            # E2EFail asla ERROR olmamali
            self.errors.pop()
            self.failures.append((test, self._exc_info_to_string(err, test)))
            msg = str(err[1]).strip()
            self.records.append({"id": name, "full_id": test.id(), "status": "FAIL", "duration_s": dur, "detail": msg})
            print(f"[FAIL] {name} ({dur:.2f}s) -> {msg}", flush=True)
            return
        tb_txt = self._exc_info_to_string(err, test)
        self.records.append({"id": name, "full_id": test.id(), "status": "ERROR", "duration_s": dur, "detail": tb_txt})
        print(f"[ERROR] {name} ({dur:.2f}s) -> {err[1]}", flush=True)


def _iter_tests(suite: unittest.TestSuite):
    for item in suite:
        if isinstance(item, unittest.TestSuite):
            yield from _iter_tests(item)
        else:
            yield item


def build_suite(tier: str, name_filter: str | None) -> unittest.TestSuite:
    loader = unittest.TestLoader()
    tiers = ["1", "2", "3", "4"] if tier == "all" else [tier]
    suite = unittest.TestSuite()
    for t in tiers:
        mod_name = TIER_MODULES[t]
        loaded = loader.loadTestsFromName(mod_name)
        for tc in _iter_tests(loaded):
            if name_filter and name_filter.lower() not in tc._testMethodName.lower():
                continue
            suite.addTest(tc)
    return suite


def main(argv: list[str] | None = None) -> int:
    # Turkce konsol cikti guvenligi
    if hasattr(sys.stdout, "reconfigure"):
        try:
            sys.stdout.reconfigure(encoding="utf-8", errors="replace")
        except Exception:
            pass

    parser = argparse.ArgumentParser(description="Aurns E2E Test Kosucusu")
    parser.add_argument("--tier", choices=["1", "2", "3", "4", "all"], default="all", help="Calistirilacak test katmani")
    parser.add_argument("--json-out", type=Path, default=None, help="JSON rapor cikti yolu")
    parser.add_argument("--keep-sandbox", action="store_true", help="Test sonrasi %%TEMP%% sandbox klasorunu silme")
    parser.add_argument("--filter", type=str, default=None, help="Test adina gore alt-dize filtresi")
    parser.add_argument("--timeout", type=float, default=120.0, help="Tekil test zaman asimi bilgisi (sn)")
    args = parser.parse_args(argv)

    if args.keep_sandbox:
        os.environ["AURNS_E2E_KEEP_SANDBOX"] = "1"
    else:
        os.environ.pop("AURNS_E2E_KEEP_SANDBOX", None)
    os.environ["AURNS_E2E_TIMEOUT"] = str(args.timeout)

    suite = build_suite(args.tier, args.filter)
    result = StructuredE2EResult()

    print(f"=== Aurns E2E Test Paketi Basliyor (tier={args.tier}, toplam={suite.countTestCases()}) ===", flush=True)
    t0 = time.monotonic()
    try:
        suite.run(result)
    finally:
        _cleanup_orphan_processes()
        _cleanup_substs()
    total_dur = round(time.monotonic() - t0, 3)

    pass_cnt = sum(1 for r in result.records if r["status"] == "PASS")
    fail_cnt = sum(1 for r in result.records if r["status"] == "FAIL")
    err_cnt = sum(1 for r in result.records if r["status"] == "ERROR")
    total_cnt = len(result.records)

    print("\n=== E2E Ozet ===", flush=True)
    print(f"Toplam: {total_cnt} | PASS: {pass_cnt} | FAIL: {fail_cnt} | ERROR: {err_cnt} | Sure: {total_dur:.2f}s", flush=True)

    summary = {
        "tier": args.tier,
        "filter": args.filter,
        "total": total_cnt,
        "pass": pass_cnt,
        "fail": fail_cnt,
        "error": err_cnt,
        "duration_s": total_dur,
        "results": result.records,
    }
    if args.json_out is not None:
        args.json_out.parent.mkdir(parents=True, exist_ok=True)
        args.json_out.write_text(json.dumps(summary, ensure_ascii=False, indent=2), encoding="utf-8")
        print(f"JSON rapor yazildi: {args.json_out}", flush=True)

    return 0 if (total_cnt > 0 and fail_cnt == 0 and err_cnt == 0) else 1


if __name__ == "__main__":
    raise SystemExit(main())
