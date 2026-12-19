"""SatNOGS Network & DB 自動抓取工具.

整合兩個官方 API：
1. SatNOGS Network API (https://network.satnogs.org/api/)
   - GET /api/stations/                 (stationsList)
   - GET /api/stations/{id}/            (stationsRetrieve)
   - GET /api/observations/             (observationsList)
   - GET /api/observations/{id}/        (observationsRetrieve)
2. SatNOGS DB Artifacts API (https://db.satnogs.org/api/schema/)
   - GET /api/artifacts/?observation_ids=... / ?network_obs_id=...
     -> 取得每筆觀測對應的 .h5 (HDF5) artifact_file 下載網址並自動下載至本機

下載回來的 .h5 檔會自動交由 read_h5.py (parse_h5_file) 解析訊號強度與時間/頻率，
並匯出 TSV / SQLite，可直接導入本專題的 C 語言 Hash Table & AVL Tree 查詢引擎。
"""

from __future__ import annotations

import argparse
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import re
import time
from typing import Any
from urllib.parse import parse_qs, urlparse

import requests

from read_h5 import export_sqlite, export_tsv, import_into_c_engine, parse_h5_file

PROJECT_ROOT = Path(__file__).resolve().parent
DATA_DIR = PROJECT_ROOT / "fetched_data"


# ============================================================================
# TODO: 【需要手動修改的地面站與 API Token 設定區】
# 請依你的實際地面站與帳號資訊修改以下常數，或執行時用命令列參數覆寫。
# ============================================================================

# TODO(1): 請手動填入地面站 ID（整數，例如 5112；若改用下方名稱查詢則設為 None）
GROUND_STATION_ID: int | None = 5112  # <-- TODO: 請手動修改成你的地面站 ID

# TODO(2): 若不知道 ID，可填入地面站名稱，程式會呼叫 /api/stations/?name=... 自動反查 ID
GROUND_STATION_NAME: str = "CIA_S4"  # <-- TODO: 請手動修改成你的地面站名稱（例如 "CIA_S4"）

# TODO(3): 若需依觀測者 (observer) 帳號 ID 篩選請填入整數，否則保留 None
OBSERVER_ID: int | None = None  # <-- TODO: 選填，觀察者 ID

# TODO(4): 【下載 .h5 檔必備】SatNOGS DB API Token（來自 https://db.satnogs.org/ 個人設定）
#          /api/artifacts/ 端點強制要求認證，未填寫無法取得 .h5 下載網址（會回 401）
#          也可透過環境變數 SATNOGS_DB_API_TOKEN 提供
SATNOGS_DB_API_TOKEN: str = ""  # <-- TODO: 請填入 https://db.satnogs.org 的 API Token

# TODO(5): SatNOGS Network API Token（來自 https://network.satnogs.org/，公開讀取可留空）
#          也可透過環境變數 SATNOGS_NETWORK_API_TOKEN 提供
SATNOGS_NETWORK_API_TOKEN: str = ""  # <-- TODO: 選填，Network API Token

# ============================================================================
# 選用查詢篩選與下載參數（可視需求調整）
# ============================================================================
NETWORK_BASE_URL = "https://network.satnogs.org"
DB_BASE_URL = "https://db.satnogs.org"

NORAD_CAT_ID: int | None = None           # 例如 68980 (PEARL-1B)，不限定則設 None
START_TIME: str | None = "2026-10-01T00:00:00Z"           # 例如 "2026-11-01T00:00:00Z"
END_TIME: str | None = "2026-10-20T23:59:59Z"               # 例如 "2026-11-30T23:59:59Z"
OBS_STATUS: int | None = None             # 依 Network API status 代碼篩選
WATERFALL_STATUS: bool | None = None      # True / False / None
MAX_PAGES: int = 2                        # 最多抓取 Network 分頁數
REQUEST_DELAY_SEC: float = 0.5            # 每次請求間隔秒數

DOWNLOAD_H5_ARTIFACTS: bool = True        # 是否自動向 db.satnogs.org 查詢並下載 .h5 檔
DOWNLOAD_MEDIA_ARTIFACTS: bool = False    # 是否額外下載 Network 的 .png 瀑布圖 / .ogg 音訊


def _build_session(api_token: str | None, env_var: str) -> requests.Session:
    """建立含 JSON Accept 標頭與選用 Token 認證的 HTTP Session。"""
    session = requests.Session()
    session.headers.update({"Accept": "application/json", "User-Agent": "SatNOGS-DS-Project/1.0"})
    token = (api_token or os.environ.get(env_var, "")).strip()
    if token:
        session.headers["Authorization"] = token if token.startswith("Token ") else f"Token {token}"
    return session


def _extract_next_cursor(link_header: str | None) -> str | None:
    """從 HTTP Link 標頭解析下一頁 cursor 參數 (rel="next")。"""
    if not link_header:
        return None
    for part in link_header.split(","):
        if 'rel="next"' in part or "rel='next'" in part:
            m = re.search(r"<([^>]+)>", part)
            if m:
                qs = parse_qs(urlparse(m.group(1)).query)
                if "cursor" in qs and qs["cursor"]:
                    return qs["cursor"][0]
    return None


def fetch_station_info(
    session: requests.Session,
    station_id: int | None = None,
    station_name: str | None = None,
    base_url: str = NETWORK_BASE_URL,
) -> dict[str, Any] | None:
    """呼叫 /api/stations/{id}/ 或 /api/stations/?name=... 取得地面站資訊。"""
    if station_id is not None:
        url = f"{base_url.rstrip('/')}/api/stations/{station_id}/"
        resp = session.get(url, timeout=20)
        resp.raise_for_status()
        return resp.json()

    if station_name:
        url = f"{base_url.rstrip('/')}/api/stations/"
        resp = session.get(url, params={"name": station_name}, timeout=20)
        resp.raise_for_status()
        data = resp.json()
        items = data.get("results", data) if isinstance(data, dict) else data
        if isinstance(items, list) and items:
            return items[0]
    return None


def fetch_observation_detail(
    session: requests.Session,
    obs_id: int,
    base_url: str = NETWORK_BASE_URL,
) -> dict[str, Any]:
    """呼叫 /api/observations/{id}/ 取得單筆觀測完整資訊。"""
    url = f"{base_url.rstrip('/')}/api/observations/{obs_id}/"
    resp = session.get(url, timeout=20)
    resp.raise_for_status()
    return resp.json()


def fetch_observations(
    session: requests.Session,
    ground_station: int | None = None,
    observer: int | None = None,
    norad_cat_id: int | None = None,
    start: str | None = None,
    end: str | None = None,
    status: int | None = None,
    waterfall_status: bool | None = None,
    max_pages: int = 2,
    delay_sec: float = 0.5,
    base_url: str = NETWORK_BASE_URL,
) -> list[dict[str, Any]]:
    """呼叫 Network /api/observations/ 並透過 cursor 分頁抓取觀測清單。"""
    url = f"{base_url.rstrip('/')}/api/observations/"
    params: dict[str, Any] = {}

    if ground_station is not None:
        params["ground_station"] = ground_station
    if observer is not None:
        params["observer"] = observer
    if norad_cat_id is not None:
        params["satellite__norad_cat_id"] = norad_cat_id
    if start:
        params["start"] = start
    if end:
        params["end"] = end
    if status is not None:
        params["status"] = status
    if waterfall_status is not None:
        params["waterfall_status"] = str(waterfall_status).lower()

    all_obs: list[dict[str, Any]] = []
    cursor: str | None = None

    for page_idx in range(1, max_pages + 1):
        req_params = dict(params)
        if cursor:
            req_params["cursor"] = cursor

        resp = session.get(url, params=req_params, timeout=30)
        resp.raise_for_status()
        payload = resp.json()

        if isinstance(payload, list):
            items = payload
            next_url = None
        elif isinstance(payload, dict):
            items = payload.get("results", [])
            next_url = payload.get("next")
        else:
            break

        all_obs.extend(items)
        print(f"[Network API] 第 {page_idx} 頁取得 {len(items)} 筆觀測資料（累計 {len(all_obs)} 筆）")

        cursor = _extract_next_cursor(resp.headers.get("Link"))
        if not cursor and isinstance(next_url, str):
            qs = parse_qs(urlparse(next_url).query)
            cursor = qs.get("cursor", [None])[0]

        if not cursor or not items:
            break
        if delay_sec > 0 and page_idx < max_pages:
            time.sleep(delay_sec)

    return all_obs


def fetch_h5_artifact_urls(
    db_session: requests.Session,
    observation_ids: list[int],
    db_base_url: str = DB_BASE_URL,
    batch_size: int = 50,
    delay_sec: float = 0.3,
) -> dict[int, list[str]]:
    """向 SatNOGS DB (/api/artifacts/) 查詢各 observation_id 對應的 .h5 artifact_file URL。"""
    if not observation_ids:
        return {}
    if "Authorization" not in db_session.headers:
        print(
            "[DB Artifacts] 尚未設定 SATNOGS_DB_API_TOKEN，略過 .h5 檔案下載。\n"
            "  -> 若要自動下載 .h5，請至 https://db.satnogs.org/ 取得 API Token，\n"
            "     填入 fetch_satnogs.py 頂端的 SATNOGS_DB_API_TOKEN（或 --db-token）。"
        )
        return {}

    url = f"{db_base_url.rstrip('/')}/api/artifacts/"
    mapping: dict[int, list[str]] = {}

    for start_idx in range(0, len(observation_ids), batch_size):
        chunk = observation_ids[start_idx : start_idx + batch_size]
        ids_param = ",".join(str(x) for x in chunk)
        page = 1

        while True:
            resp = db_session.get(
                url,
                params={"observation_ids": ids_param, "page": page},
                timeout=30,
            )
            if resp.status_code == 401:
                print("[DB Artifacts] Token 認證失敗 (401)，請確認 SATNOGS_DB_API_TOKEN 是否正確。")
                return mapping
            resp.raise_for_status()

            data = resp.json()
            results = data.get("results", []) if isinstance(data, dict) else data
            for item in results:
                obs_id = item.get("network_obs_id")
                file_url = item.get("artifact_file")
                if obs_id is not None and file_url:
                    mapping.setdefault(int(obs_id), []).append(str(file_url))

            if not isinstance(data, dict) or not data.get("next"):
                break
            page += 1
            if delay_sec > 0:
                time.sleep(delay_sec)

    return mapping


def _download_file(session: requests.Session, url: str, dest: Path, skip_existing: bool = True) -> Path:
    """串流下載單一檔案至本機，若已存在且大小 > 0 可選擇跳過。"""
    dest.parent.mkdir(parents=True, exist_ok=True)
    if skip_existing and dest.is_file() and dest.stat().st_size > 0:
        return dest

    with session.get(url, stream=True, timeout=120) as resp:
        resp.raise_for_status()
        with dest.open("wb") as fp:
            for chunk in resp.iter_content(chunk_size=65536):
                if chunk:
                    fp.write(chunk)
    return dest


def download_h5_for_observations(
    db_session: requests.Session,
    obs_ids: list[int],
    h5_dir: Path,
    db_base_url: str = DB_BASE_URL,
) -> dict[int, Path]:
    """自動查詢並下載對應 observation_id 的 .h5 檔案至 h5_dir。"""
    url_map = fetch_h5_artifact_urls(db_session, obs_ids, db_base_url=db_base_url)
    downloaded: dict[int, Path] = {}

    for obs_id, urls in url_map.items():
        for file_url in urls:
            filename = Path(urlparse(file_url).path).name or f"{obs_id}.h5"
            dest = h5_dir / filename
            try:
                saved = _download_file(db_session, file_url, dest)
                downloaded[obs_id] = saved.resolve()
                print(f"[DB Artifacts] 下載 .h5 完成 (obs={obs_id}) -> {saved}")
                break  # 每筆觀測取第一個可用 .h5
            except requests.RequestException as exc:
                print(f"[DB Artifacts] 下載失敗 (obs={obs_id}, url={file_url}): {exc}")

    return downloaded


def download_media_artifacts(
    session: requests.Session,
    obs: dict[str, Any],
    output_dir: Path,
) -> dict[str, str]:
    """下載 Network 觀測之 waterfall (.png) / payload (.ogg) 媒體檔案。"""
    obs_id = obs.get("id")
    obs_dir = output_dir / f"obs_{obs_id}"
    saved: dict[str, str] = {}

    for key, default_name in (
        ("waterfall", f"waterfall_{obs_id}.png"),
        ("payload", f"payload_{obs_id}.ogg"),
    ):
        url = obs.get(key)
        if not url or not isinstance(url, str):
            continue
        parsed_name = Path(urlparse(url).path).name or default_name
        local_path = _download_file(session, url, obs_dir / parsed_name)
        saved[key] = str(local_path.resolve())

    return saved


def _parse_iso_ts(iso_str: str | None) -> float:
    if not iso_str:
        return 0.0
    text = iso_str.strip()
    if text.endswith("Z"):
        text = text[:-1] + "+00:00"
    dt = datetime.fromisoformat(text)
    if dt.tzinfo is None:
        dt = dt.replace(tzinfo=timezone.utc)
    return dt.timestamp()


def _extract_frequency_hz(obs: dict[str, Any]) -> float:
    """依序嘗試從 center_frequency、observation_frequency、client_metadata 取得頻率 (Hz)。"""
    for key in ("center_frequency", "observation_frequency"):
        val = obs.get(key)
        if val not in (None, ""):
            try:
                return float(val)
            except (TypeError, ValueError):
                pass

    raw_cm = obs.get("client_metadata")
    if isinstance(raw_cm, str) and raw_cm.strip():
        try:
            cm = json.loads(raw_cm)
            if "frequency" in cm and cm["frequency"] is not None:
                return float(cm["frequency"])
            rx_freq = cm.get("radio", {}).get("parameters", {}).get("rx-freq")
            if rx_freq is not None:
                return float(rx_freq)
        except (json.JSONDecodeError, TypeError, ValueError):
            pass

    for key in ("transmitter_downlink_low", "transmitter_downlink_high"):
        val = obs.get(key)
        if val not in (None, ""):
            try:
                return float(val)
            except (TypeError, ValueError):
                pass
    return 0.0


def api_obs_to_engine_record(
    obs: dict[str, Any],
    h5_local_path: Path | None = None,
    media_paths: dict[str, str] | None = None,
) -> dict[str, Any]:
    """將抓取資料轉成與 C 引擎相容的紀錄；若已有本機 .h5 則直接解析其真實 dB 與時間資料。"""
    if h5_local_path and h5_local_path.is_file():
        return parse_h5_file(h5_local_path)

    media_paths = media_paths or {}
    sat_name = str(obs.get("tle0") or "").strip()
    if sat_name.startswith("0 "):
        sat_name = sat_name[2:].strip()
    if not sat_name:
        norad = obs.get("norad_cat_id")
        sat_name = f"NORAD-{norad}" if norad else "UNKNOWN"

    start_iso = str(obs.get("start") or "")
    end_iso = str(obs.get("end") or "")
    start_ts = _parse_iso_ts(start_iso)
    end_ts = _parse_iso_ts(end_iso) if end_iso else start_ts

    file_path = (
        media_paths.get("waterfall")
        or obs.get("waterfall")
        or f"{NETWORK_BASE_URL}/observations/{obs.get('id')}/"
    )

    return {
        "observation_id": int(obs["id"]),
        "satellite_name": sat_name,
        "start_time": start_ts,
        "end_time": end_ts,
        "duration": max(0.0, end_ts - start_ts),
        "frequency": _extract_frequency_hz(obs),
        "signal_max": 0.0,   # 無 .h5 時無 dB 陣列；下載 .h5 後會自動走上方 parse_h5_file() 計算
        "signal_mean": 0.0,
        "latitude": float(obs.get("station_lat") or 0.0),
        "longitude": float(obs.get("station_lng") or 0.0),
        "altitude": float(obs.get("station_alt") or 0.0),
        "start_time_iso": start_iso,
        "file_path": str(file_path),
    }


def _build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(description="從 SatNOGS Network & DB API 自動抓取觀測資料與 .h5 檔")
    p.add_argument("--station-id", type=int, default=GROUND_STATION_ID, help="地面站 ID（覆寫 GROUND_STATION_ID）")
    p.add_argument("--station-name", default=GROUND_STATION_NAME, help="地面站名稱（覆寫 GROUND_STATION_NAME）")
    p.add_argument("--observer", type=int, default=OBSERVER_ID, help="觀測者 ID")
    p.add_argument("--obs-id", type=int, action="append", default=[], help="直接指定單筆/多筆 observation_id 下載 .h5（可重複）")
    p.add_argument("--db-token", default=SATNOGS_DB_API_TOKEN, help="SatNOGS DB API Token（下載 .h5 必備）")
    p.add_argument("--token", default=SATNOGS_NETWORK_API_TOKEN, help="SatNOGS Network API Token（選填）")
    p.add_argument("--norad", type=int, default=NORAD_CAT_ID, help="衛星 NORAD CAT ID")
    p.add_argument("--start", default=START_TIME, help="起始時間 (ISO-8601)")
    p.add_argument("--end", default=END_TIME, help="結束時間 (ISO-8601)")
    p.add_argument("--max-pages", type=int, default=MAX_PAGES, help="最多抓取 Network 頁數")
    p.add_argument("--no-h5", action="store_true", help="停用自動從 db.satnogs.org 下載 .h5 檔")
    p.add_argument("--download-media", action="store_true", default=DOWNLOAD_MEDIA_ARTIFACTS, help="額外下載 .png 瀑布圖與 .ogg 音訊")
    p.add_argument("--h5-dir", default=str(DATA_DIR / "h5_files"), help=".h5 檔案儲存目錄（預設 Data_Structure_Project/fetched_data/h5_files）")
    p.add_argument("--out-dir", default=str(DATA_DIR / "downloads"), help="媒體產物下載目錄")
    p.add_argument("--out-json", default=str(DATA_DIR / "api_observations.json"), help="原始 API JSON 輸出路徑")
    p.add_argument("--out-tsv", default=str(DATA_DIR / "api_observations.tsv"), help="匯入 C 引擎用 TSV 輸出路徑")
    p.add_argument("--sqlite", default="", help="選填：同步儲存至 SQLite 資料庫路徑")
    p.add_argument("--run-db", default="", help="選填：指定 C 執行檔 (例如 src/main.exe) 自動導入索引")
    p.add_argument("--query", default="", help="搭配 --run-db 執行的查詢運算式")
    return p


def main() -> int:
    args = _build_parser().parse_args()
    net_session = _build_session(args.token, "SATNOGS_NETWORK_API_TOKEN")
    db_session = _build_session(args.db_token, "SATNOGS_DB_API_TOKEN")

    raw_obs: list[dict[str, Any]] = []

    if args.obs_id:
        for oid in args.obs_id:
            raw_obs.append(fetch_observation_detail(net_session, oid))
    else:
        station_id = args.station_id
        if station_id is None and not args.station_name and args.norad is None and args.observer is None:
            print(
                "[提醒] 尚未設定地面站資訊！\n"
                "請開啟 fetch_satnogs.py 修改檔案頂端的 GROUND_STATION_ID / GROUND_STATION_NAME（標記 TODO 處），\n"
                "或於執行時加上參數，例如：\n"
                "  python fetch_satnogs.py --station-id 5112 --db-token <你的_DB_TOKEN>\n"
                "  python fetch_satnogs.py --obs-id 15398778 --db-token <你的_DB_TOKEN>"
            )
            return 1

        if station_id is None and args.station_name:
            station = fetch_station_info(net_session, station_name=args.station_name)
            if not station:
                print(f"[錯誤] 在 /api/stations/ 找不到名稱為 '{args.station_name}' 的地面站。")
                return 1
            station_id = int(station["id"])
            print(f"[Station] 找到地面站 '{station.get('name')}' -> ID={station_id} "
                  f"(lat={station.get('lat')}, lng={station.get('lng')})")
        elif station_id is not None:
            station = fetch_station_info(net_session, station_id=station_id)
            if station:
                alt = station.get("altitude", station.get("alt"))
                alt_str = f"{alt}m" if alt is not None else "N/A"
                print(f"[Station] 地面站 ID={station_id} | 名稱={station.get('name')} | "
                      f"位置=({station.get('lat')}, {station.get('lng')}, alt={alt_str})")

        raw_obs = fetch_observations(
            net_session,
            ground_station=station_id,
            observer=args.observer,
            norad_cat_id=args.norad,
            start=args.start,
            end=args.end,
            status=OBS_STATUS,
            waterfall_status=WATERFALL_STATUS,
            max_pages=args.max_pages,
            delay_sec=REQUEST_DELAY_SEC,
        )

    out_json = Path(args.out_json)
    out_json.parent.mkdir(parents=True, exist_ok=True)
    out_json.write_text(json.dumps(raw_obs, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[Network API] 已儲存原始 JSON ({len(raw_obs)} 筆) -> {out_json}")

    obs_ids = [int(o["id"]) for o in raw_obs if "id" in o]
    downloaded_h5: dict[int, Path] = {}
    if DOWNLOAD_H5_ARTIFACTS and not args.no_h5 and obs_ids:
        downloaded_h5 = download_h5_for_observations(db_session, obs_ids, Path(args.h5_dir))

    engine_records: list[dict[str, Any]] = []
    skipped_no_h5 = 0
    media_root = Path(args.out_dir)
    for obs in raw_obs:
        oid = int(obs["id"])
        h5_path = downloaded_h5.get(oid)
        if not h5_path:
            skipped_no_h5 += 1
            continue
        media_paths = download_media_artifacts(net_session, obs, media_root) if args.download_media else {}
        engine_records.append(api_obs_to_engine_record(obs, h5_path, media_paths))

    if skipped_no_h5:
        print(f"[API] 已略過 {skipped_no_h5} 筆無 .h5 檔的紀錄")

    tsv_path = export_tsv(engine_records, args.out_tsv)
    print(f"[API] 已匯出 C 引擎 TSV ({len(engine_records)} 筆，含 {len(downloaded_h5)} 筆本地 .h5 解析) -> {tsv_path}")

    if args.sqlite:
        db_path = export_sqlite(engine_records, args.sqlite)
        print(f"[API] 已同步寫入 SQLite -> {db_path}")

    if args.run_db:
        return import_into_c_engine(tsv_path, args.run_db, query=args.query or None)

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
