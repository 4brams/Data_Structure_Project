"""SatNOGS HDF5 Observation Reader & Exporter.

Extracts structured metadata and waterfall signal statistics from SatNOGS `.h5`
observation files, returning usable Python dicts/lists and exporting records to
TSV (for the C index engine) or SQLite (for metadata storage & benchmarking).
"""

from __future__ import annotations

import argparse
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import sqlite3
import subprocess
import time
from typing import Any

import h5py
import numpy as np


TSV_COLUMNS = [
    "observation_id",
    "satellite_name",
    "start_time",
    "end_time",
    "frequency",
    "signal_max",
    "signal_mean",
    "latitude",
    "longitude",
    "altitude",
    "start_time_iso",
    "file_path",
]


def _sanitize_field(value: Any) -> str:
    """Sanitize a text field so it cannot break TSV delimiters."""
    return str(value).replace("\t", " ").replace("\r", " ").replace("\n", " ").strip()


def _parse_iso_timestamp(iso_str: str) -> float:
    """Convert an ISO-8601 UTC timestamp string into Unix epoch seconds."""
    text = str(iso_str).strip()
    if text.endswith("Z"):
        text = text[:-1] + "+00:00"
    dt = datetime.fromisoformat(text)
    if dt.tzinfo is None:
        dt = dt.replace(tzinfo=timezone.utc)
    return dt.timestamp()


def _decode_attr(val: Any) -> str:
    """Decode HDF5 string/bytes attributes cleanly."""
    if isinstance(val, (bytes, np.bytes_)):
        return val.decode("utf-8", errors="replace")
    return str(val)


def _extract_satellite_name(tle: str) -> str:
    """Extract satellite name from the first line of a 3-line/2-line TLE."""
    if not tle:
        return "UNKNOWN"
    first_line = tle.splitlines()[0].strip()
    if first_line.startswith("0 "):
        first_line = first_line[2:].strip()
    return first_line or "UNKNOWN"


def _compute_signal_stats(wf_group: h5py.Group) -> tuple[float, float]:
    """Compute calibrated peak and mean signal strength (dB) from waterfall."""
    if "data" not in wf_group:
        return (0.0, 0.0)

    data = wf_group["data"][:]
    if data.size == 0:
        return (0.0, 0.0)

    if "scale" in wf_group and "offset" in wf_group:
        scale = wf_group["scale"][:]
        offset = wf_group["offset"][:]
        # Waterfall data shape is (time_steps, freq_bins); scale/offset are (freq_bins,)
        calibrated = data.astype(np.float64) * scale.astype(np.float64) + offset.astype(np.float64)
        return (float(np.max(calibrated)), float(np.mean(calibrated)))

    return (float(np.max(data)), float(np.mean(data)))


def parse_h5_file(file_path: str | Path) -> dict[str, Any]:
    """Read a SatNOGS HDF5 file and return a structured observation dictionary.

    Returns:
        Dictionary containing observation_id, satellite_name, start_time,
        end_time, duration, frequency, signal_max, signal_mean, latitude,
        longitude, altitude, start_time_iso, and file_path.
    """
    abs_path = os.path.abspath(str(file_path))
    if not os.path.isfile(abs_path):
        raise FileNotFoundError(f"HDF5 file not found: {abs_path}")

    with h5py.File(abs_path, "r") as f:
        raw_meta = _decode_attr(f.attrs["metadata"])
        metadata = json.loads(raw_meta)

        tle = metadata.get("tle", "")
        satellite_name = _extract_satellite_name(tle)
        observation_id = int(metadata["observation_id"])
        frequency = float(metadata.get("frequency", 0.0))

        location = metadata.get("location") or {}
        latitude = float(location.get("latitude", 0.0))
        longitude = float(location.get("longitude", 0.0))
        altitude = float(location.get("altitude", 0.0))

        wf = f["waterfall"]
        start_time_iso = _decode_attr(wf.attrs["start_time"])
        start_time = _parse_iso_timestamp(start_time_iso)

        if "relative_time" in wf and wf["relative_time"].size > 0:
            rel_time = wf["relative_time"][:]
            duration = float(np.max(rel_time))
        else:
            duration = 0.0
        end_time = start_time + duration

        signal_max, signal_mean = _compute_signal_stats(wf)

    return {
        "observation_id": observation_id,
        "satellite_name": satellite_name,
        "start_time": start_time,
        "end_time": end_time,
        "duration": duration,
        "frequency": frequency,
        "signal_max": signal_max,
        "signal_mean": signal_mean,
        "latitude": latitude,
        "longitude": longitude,
        "altitude": altitude,
        "start_time_iso": start_time_iso,
        "file_path": abs_path,
    }


def parse_h5_directory(directory: str | Path, recursive: bool = True) -> list[dict[str, Any]]:
    """Scan a directory for `.h5` files and return parsed observation records."""
    root = Path(directory)
    if not root.exists():
        raise FileNotFoundError(f"Directory not found: {directory}")

    pattern = "**/*.h5" if recursive else "*.h5"
    records: list[dict[str, Any]] = []
    for path in sorted(root.glob(pattern)):
        if path.is_file():
            records.append(parse_h5_file(path))
    return records


def export_tsv(records: list[dict[str, Any]], out_path: str | Path) -> Path:
    """Export observation records to a TSV file readable by the C engine."""
    target = Path(out_path)
    target.parent.mkdir(parents=True, exist_ok=True)

    with target.open("w", encoding="utf-8", newline="\n") as fp:
        fp.write("\t".join(TSV_COLUMNS) + "\n")
        for rec in records:
            row = [
                str(int(rec["observation_id"])),
                _sanitize_field(rec["satellite_name"]),
                f"{float(rec['start_time']):.6f}",
                f"{float(rec['end_time']):.6f}",
                f"{float(rec['frequency']):.2f}",
                f"{float(rec['signal_max']):.4f}",
                f"{float(rec['signal_mean']):.4f}",
                f"{float(rec['latitude']):.6f}",
                f"{float(rec['longitude']):.6f}",
                f"{float(rec['altitude']):.2f}",
                _sanitize_field(rec["start_time_iso"]),
                _sanitize_field(rec["file_path"]),
            ]
            fp.write("\t".join(row) + "\n")

    return target


def export_sqlite(records: list[dict[str, Any]], db_path: str | Path) -> Path:
    """Store observation metadata and file paths into SQLite with indexes."""
    target = Path(db_path)
    target.parent.mkdir(parents=True, exist_ok=True)

    conn = sqlite3.connect(str(target))
    try:
        cur = conn.cursor()
        cur.execute(
            """
            CREATE TABLE IF NOT EXISTS observations (
                observation_id INTEGER PRIMARY KEY,
                satellite_name TEXT NOT NULL,
                start_time REAL NOT NULL,
                end_time REAL NOT NULL,
                frequency REAL NOT NULL,
                signal_max REAL NOT NULL,
                signal_mean REAL NOT NULL,
                latitude REAL,
                longitude REAL,
                altitude REAL,
                start_time_iso TEXT,
                file_path TEXT NOT NULL
            )
            """
        )
        cur.execute("CREATE INDEX IF NOT EXISTS idx_obs_sat ON observations(satellite_name)")
        cur.execute("CREATE INDEX IF NOT EXISTS idx_obs_time ON observations(start_time)")
        cur.execute("CREATE INDEX IF NOT EXISTS idx_obs_freq ON observations(frequency)")
        cur.execute("CREATE INDEX IF NOT EXISTS idx_obs_sig ON observations(signal_max)")

        cur.executemany(
            """
            INSERT OR REPLACE INTO observations (
                observation_id, satellite_name, start_time, end_time,
                frequency, signal_max, signal_mean, latitude, longitude,
                altitude, start_time_iso, file_path
            ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            """,
            [
                (
                    int(r["observation_id"]),
                    r["satellite_name"],
                    float(r["start_time"]),
                    float(r["end_time"]),
                    float(r["frequency"]),
                    float(r["signal_max"]),
                    float(r["signal_mean"]),
                    float(r["latitude"]),
                    float(r["longitude"]),
                    float(r["altitude"]),
                    r["start_time_iso"],
                    r["file_path"],
                )
                for r in records
            ],
        )
        conn.commit()
    finally:
        conn.close()
    return target


def benchmark_sqlite(
    db_path: str | Path,
    sat_name: str | None = None,
    time_range: tuple[float, float] | None = None,
    freq_range: tuple[float, float] | None = None,
    top_k: int = 10,
) -> dict[str, Any]:
    """Run sample SQLite queries and measure latency for comparison with C indexes."""
    conn = sqlite3.connect(str(db_path))
    try:
        cur = conn.cursor()
        results: dict[str, Any] = {}

        if sat_name:
            t0 = time.perf_counter()
            rows = cur.execute(
                "SELECT observation_id, file_path FROM observations WHERE satellite_name = ?",
                (sat_name,),
            ).fetchall()
            results["sat_query_ms"] = (time.perf_counter() - t0) * 1000.0
            results["sat_count"] = len(rows)

        if time_range:
            t0 = time.perf_counter()
            rows = cur.execute(
                "SELECT observation_id, file_path FROM observations WHERE start_time BETWEEN ? AND ?",
                (time_range[0], time_range[1]),
            ).fetchall()
            results["time_range_ms"] = (time.perf_counter() - t0) * 1000.0
            results["time_count"] = len(rows)

        if freq_range:
            t0 = time.perf_counter()
            rows = cur.execute(
                "SELECT observation_id, file_path FROM observations WHERE frequency BETWEEN ? AND ?",
                (freq_range[0], freq_range[1]),
            ).fetchall()
            results["freq_range_ms"] = (time.perf_counter() - t0) * 1000.0
            results["freq_count"] = len(rows)

        t0 = time.perf_counter()
        rows = cur.execute(
            "SELECT observation_id, satellite_name, signal_max, file_path "
            "FROM observations ORDER BY signal_max DESC LIMIT ?",
            (top_k,),
        ).fetchall()
        results["topk_ms"] = (time.perf_counter() - t0) * 1000.0
        results["topk_count"] = len(rows)
        return results
    finally:
        conn.close()


def import_into_c_engine(
    tsv_path: str | Path,
    c_exe_path: str | Path,
    query: str | None = None,
    topk: int | None = None,
) -> int:
    """Invoke the compiled C database engine and import the TSV records into its indexes."""
    cmd = [str(c_exe_path), "--import", str(tsv_path)]
    if query:
        cmd.extend(["--query", query])
    if topk is not None:
        cmd.extend(["--topk", str(topk)])
    if query or topk is not None:
        cmd.append("--no-repl")

    proc = subprocess.run(cmd, check=False)
    return proc.returncode


def _build_arg_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Parse SatNOGS HDF5 files and export/import into C index engine & SQLite."
    )
    parser.add_argument("--file", action="append", default=[], help="Path to a single .h5 file (repeatable).")
    parser.add_argument("--dir", help="Directory containing .h5 files to scan recursively.")
    parser.add_argument("--out", help="Output TSV file path for C engine import.")
    parser.add_argument("--sqlite", help="Optional SQLite database path for metadata storage.")
    parser.add_argument("--json", action="store_true", help="Print parsed records as JSON.")
    parser.add_argument("--run-db", help="Path to compiled C database executable to import data into.")
    parser.add_argument("--query", help="Optional query string passed to --run-db.")
    parser.add_argument("--topk", type=int, help="Optional Top-K value passed to --run-db.")
    parser.add_argument("--bench-sqlite", action="store_true", help="Run SQLite query benchmark after export.")
    return parser


def main() -> int:
    parser = _build_arg_parser()
    args = parser.parse_args()

    records: list[dict[str, Any]] = []
    if args.file:
        for fpath in args.file:
            records.append(parse_h5_file(fpath))
    if args.dir:
        records.extend(parse_h5_directory(args.dir))

    # Default behavior when invoked without arguments: scan the script's directory.
    if not args.file and not args.dir:
        default_dir = Path(__file__).resolve().parent
        records = parse_h5_directory(default_dir)

    if args.json or (not args.out and not args.sqlite and not args.run_db):
        print(json.dumps(records, indent=2, ensure_ascii=False))

    tsv_target = args.out
    if args.run_db and not tsv_target:
        tsv_target = str(Path(__file__).resolve().parent / "fetched_data" / "observations.tsv")

    if tsv_target:
        out_path = export_tsv(records, tsv_target)
        print(f"[read_h5] Exported {len(records)} record(s) to TSV: {out_path}")

    if args.sqlite:
        db_path = export_sqlite(records, args.sqlite)
        print(f"[read_h5] Saved {len(records)} record(s) to SQLite: {db_path}")
        if args.bench_sqlite and records:
            bench = benchmark_sqlite(db_path, sat_name=records[0]["satellite_name"])
            print(f"[read_h5] SQLite benchmark: {json.dumps(bench)}")

    if args.run_db and tsv_target:
        return import_into_c_engine(tsv_target, args.run_db, query=args.query, topk=args.topk)

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
