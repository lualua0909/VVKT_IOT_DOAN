"""Sinh firmware/src/map_data.h từ OpenStreetMap (© OpenStreetMap contributors, ODbL).

Chạy lại khi muốn đổi tuyến:  python tools/make_map.py  (sửa START/END bên dưới)
"""
import json, math, pathlib, time, urllib.parse, urllib.request

START = (10.7798, 106.6990)  # Nhà thờ Đức Bà
END = (10.7950, 106.7219)    # Landmark 81
MARGIN = 0.005               # độ, phần bản đồ vẽ thêm quanh tuyến
OUT = pathlib.Path(__file__).parent.parent / "firmware/src/map_data.h"
OVERPASS = ["https://overpass-api.de/api/interpreter", "https://overpass.private.coffee/api/interpreter",
            "https://maps.mail.ru/osm/tools/overpass/api/interpreter"]


def fetch(url, data=None):
    req = urllib.request.Request(url, data, {"User-Agent": "robot-map-demo/1.0"})
    return json.load(urllib.request.urlopen(req, timeout=100))


def overpass(query):
    body = urllib.parse.urlencode({"data": query}).encode()
    for attempt in range(6):
        try:
            return fetch(OVERPASS[attempt % len(OVERPASS)], body)["elements"]
        except Exception as e:  # server công cộng hay quá tải
            print("overpass:", e)
            time.sleep(3 * (attempt + 1))
    raise SystemExit("Overpass không phản hồi, chạy lại sau")


def xy(lat, lon):
    """Mét tính từ điểm xuất phát, y hướng bắc. Đủ chính xác cho vùng vài km."""
    return (round((lon - START[1]) * 111320 * math.cos(math.radians(START[0]))),
            round((lat - START[0]) * 110574))


def simplify(pts, eps):
    """Douglas-Peucker."""
    if len(pts) < 3:
        return pts
    (x0, y0), (x1, y1) = pts[0], pts[-1]
    d = math.hypot(x1 - x0, y1 - y0)
    dist = [abs((x1 - x0) * (y0 - y) - (x0 - x) * (y1 - y0)) / d if d else math.hypot(x - x0, y - y0) for x, y in pts]
    i = max(range(len(pts)), key=dist.__getitem__)
    return [pts[0], pts[-1]] if dist[i] <= eps else simplify(pts[: i + 1], eps)[:-1] + simplify(pts[i:], eps)


TURNS = {"left": "LEFT", "sharp left": "LEFT", "slight left": "SLIGHT_LEFT", "right": "RIGHT", "sharp right": "RIGHT",
         "slight right": "SLIGHT_RIGHT", "straight": "STRAIGHT", "uturn": "LEFT"}


def build_steps(steps):
    """Bỏ các bước quá ngắn (<60 m) vì không kịp đọc; giữ bước rẽ đứng sau chúng."""
    out, at = [], 0.0
    for s in steps:
        m = s["maneuver"]
        if m["type"] == "arrive":
            out.append((round(at), "ARRIVE", "Landmark 81"))
        elif m["type"] != "depart" and s["distance"] >= 60:
            turn = "ROUNDABOUT" if "roundabout" in m["type"] else TURNS[m.get("modifier", "straight")]
            out.append((round(at), turn, s["name"]))
        at += s["distance"]
    return out


def main():
    r = fetch("https://router.project-osrm.org/route/v1/driving/"
              f"{START[1]},{START[0]};{END[1]},{END[0]}?steps=true&geometries=geojson&overview=full")["routes"][0]
    route = []
    for lon, lat in r["geometry"]["coordinates"]:
        if not route or xy(lat, lon) != route[-1]:
            route.append(xy(lat, lon))
    s, n = sorted((START[0], END[0])); w, e = sorted((START[1], END[1]))
    box = f"({s - MARGIN},{w - MARGIN},{n + MARGIN},{e + MARGIN})"
    ways = overpass('[out:json][timeout:80];way["highway"~"^(trunk|primary|secondary|tertiary|residential|unclassified)'
                    f'(_link)?$"]{box};out geom;way["natural"="water"]["name"]{box};out geom;')
    pts, polys = [], []
    for way in ways:
        kind = way["tags"].get("highway", "")
        cls = 2 if kind.split("_")[0] in ("trunk", "primary", "secondary") else 1 if kind.startswith("tertiary") else 0
        line = simplify([xy(g["lat"], g["lon"]) for g in way["geometry"]], 6)
        if not kind or len(line) < 2 or (cls == 0 and math.dist(line[0], line[-1]) < 60):
            continue
        polys.append((cls, len(pts), len(line)))
        pts += line
    polys.sort()  # đường nhỏ vẽ trước, đường lớn đè lên
    steps = build_steps(r["legs"][0]["steps"])
    arr = lambda ps: ",".join("{%d,%d}" % p for p in ps)
    OUT.write_text(f"""// Tự sinh bởi tools/make_map.py. Dữ liệu © OpenStreetMap contributors (ODbL).
#pragma once
#include <stdint.h>
struct Pt {{ int16_t x, y; }};  // mét, gốc là điểm xuất phát, y hướng bắc
struct Road {{ uint8_t cls; uint16_t first, count; }};  // cls: 0 nhỏ, 1 vừa, 2 lớn
enum Turn : uint8_t {{ STRAIGHT, LEFT, RIGHT, SLIGHT_LEFT, SLIGHT_RIGHT, ROUNDABOUT, ARRIVE }};
struct Step {{ uint16_t at; Turn turn; const char *street; }};  // at: mét từ đầu tuyến
static const Pt ROUTE[] = {{{arr(route)}}};
static const Pt ROAD_PTS[] = {{{arr(pts)}}};
static const Road ROADS[] = {{{",".join("{%d,%d,%d}" % p for p in polys)}}};
static const Step STEPS[] = {{{",".join('{%d,%s,"%s"}' % t for t in steps)}}};
""", encoding="utf-8")
    print(f"{len(route)} điểm tuyến, {len(polys)} đường, {len(pts)} điểm"); print(*steps, sep="\n")


if __name__ == "__main__":
    main()
