"""Nhật ký sự kiện của robot, lưu SQLite để xem lại và xuất Excel."""
import io
import pathlib
import sqlite3
import threading
from datetime import datetime

from openpyxl import Workbook
from openpyxl.styles import Font

DB = pathlib.Path(__file__).with_name("data") / "history.db"
_lock = threading.Lock()

KINDS = {"chat", "alert", "command", "connection"}
SOURCES = {"web", "voice", "telegram", "camera", "robot", "system"}
KIND_VI = {"chat": "Hội thoại", "alert": "Cảnh báo", "command": "Lệnh", "connection": "Kết nối"}
SOURCE_VI = {"web": "Web", "voice": "Giọng nói", "telegram": "Telegram", "camera": "Camera",
             "robot": "Robot", "system": "Hệ thống"}
ROLE_VI = {"user": "Người dùng", "bot": "Robot", "": ""}

_SCHEMA = """
CREATE TABLE IF NOT EXISTS events (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    ts TEXT NOT NULL,
    source TEXT NOT NULL,
    kind TEXT NOT NULL,
    role TEXT NOT NULL DEFAULT '',
    text TEXT NOT NULL,
    speed INTEGER,
    distance INTEGER,
    alert TEXT NOT NULL DEFAULT ''
)
"""


def set_db(path):
    global DB
    DB = pathlib.Path(path)


def _connect():
    DB.parent.mkdir(parents=True, exist_ok=True)
    con = sqlite3.connect(DB, check_same_thread=False)
    con.row_factory = sqlite3.Row
    return con


def init():
    with _lock:
        con = _connect()
        try:
            con.execute(_SCHEMA)
            con.commit()
        finally:
            con.close()


def _row(r) -> dict:
    return {"id": r["id"], "ts": r["ts"], "source": r["source"], "kind": r["kind"], "role": r["role"],
            "text": r["text"], "speed": r["speed"], "distance": r["distance"], "alert": r["alert"]}


def add(source: str, kind: str, text: str, *, role: str = "", speed=None, distance=None, alert: str = "") -> dict:
    text = str(text).strip()[:1000]
    if not text:
        raise ValueError("empty event")
    ts = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    with _lock:
        con = _connect()
        try:
            cur = con.execute(
                "INSERT INTO events (ts, source, kind, role, text, speed, distance, alert) VALUES (?,?,?,?,?,?,?,?)",
                (ts, source, kind, role, text, speed, distance, alert or ""))
            con.commit()
            event_id = cur.lastrowid
        finally:
            con.close()
    return {"id": event_id, "ts": ts, "source": source, "kind": kind, "role": role, "text": text,
            "speed": speed, "distance": distance, "alert": alert or ""}


def _where(kind: str, source: str, q: str):
    clauses, args = [], []
    if kind in KINDS:
        clauses.append("kind = ?")
        args.append(kind)
    if source in SOURCES:
        clauses.append("source = ?")
        args.append(source)
    q = q.strip()[:100]
    if q:
        clauses.append("text LIKE ? ESCAPE '\\'")
        args.append("%" + q.replace("\\", "\\\\").replace("%", "\\%").replace("_", "\\_") + "%")
    sql = (" WHERE " + " AND ".join(clauses)) if clauses else ""
    return sql, args


def query(kind: str = "", source: str = "", q: str = "", limit: int = 50, offset: int = 0) -> tuple[list[dict], int]:
    limit = max(1, min(int(limit), 200))
    offset = max(0, int(offset))
    where, args = _where(kind, source, q)
    with _lock:
        con = _connect()
        try:
            total = con.execute("SELECT COUNT(*) FROM events" + where, args).fetchone()[0]
            rows = con.execute(
                "SELECT * FROM events" + where + " ORDER BY id DESC LIMIT ? OFFSET ?",
                [*args, limit, offset]).fetchall()
        finally:
            con.close()
    return [_row(r) for r in rows], total


def recent(limit: int = 10, kind: str = "") -> list[dict]:
    items, _ = query(kind=kind, limit=limit)
    return items


def stats_today() -> dict:
    today = datetime.now().strftime("%Y-%m-%d")
    with _lock:
        con = _connect()
        try:
            rows = con.execute(
                "SELECT kind, role, alert, COUNT(*) AS n FROM events WHERE ts LIKE ? GROUP BY kind, role, alert",
                (today + "%",)).fetchall()
        finally:
            con.close()
    out = {"questions": 0, "alerts": 0, "commands": 0, "connections": 0,
           "gap": 0, "lane": 0, "speed": 0}
    for r in rows:
        n = r["n"]
        if r["kind"] == "chat" and r["role"] == "user":
            out["questions"] += n
        elif r["kind"] == "alert" and r["alert"] in ("gap", "lane", "speed"):
            out["alerts"] += n
            out[r["alert"]] += n
        elif r["kind"] == "command":
            out["commands"] += n
        elif r["kind"] == "connection":
            out["connections"] += n
    return out


def to_xlsx(kind: str = "", source: str = "", q: str = "") -> bytes:
    where, args = _where(kind, source, q)
    with _lock:
        con = _connect()
        try:
            rows = con.execute("SELECT * FROM events" + where + " ORDER BY id ASC", args).fetchall()
        finally:
            con.close()
    wb = Workbook()
    ws = wb.active
    ws.title = "Lich su"
    headers = ["Thời gian", "Nguồn", "Loại", "Vai trò", "Nội dung", "Tốc độ (km/h)", "Khoảng cách (m)", "Cảnh báo"]
    ws.append(headers)
    for cell in ws[1]:
        cell.font = Font(bold=True)
    for r in rows:
        ws.append([
            r["ts"],
            SOURCE_VI.get(r["source"], r["source"]),
            KIND_VI.get(r["kind"], r["kind"]),
            ROLE_VI.get(r["role"], r["role"]),
            r["text"],
            r["speed"] if r["speed"] is not None else "",
            r["distance"] if r["distance"] is not None else "",
            r["alert"],
        ])
    for col, width in zip("ABCDEFGH", (20, 14, 14, 14, 60, 16, 18, 16)):
        ws.column_dimensions[col].width = width
    buf = io.BytesIO()
    wb.save(buf)
    return buf.getvalue()
