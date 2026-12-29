"""Rebuild the runtime municipality table with Python 3. No third-party modules required."""
import csv
import io
import json
from pathlib import Path
from urllib.request import urlopen

ROOT = Path(__file__).resolve().parents[2]
GOV = "https://code4fukui.github.io/localgovjp/localgovjp-utf8.csv"
PLATEAU = "https://api.plateauview.mlit.go.jp/datacatalog/plateau-datasets"


def read(url):
    with urlopen(url, timeout=60) as response:
        return response.read().decode("utf-8-sig")


def build(places, catalog):
    # Hamamatsu changed from seven wards to three on 2024-01-01. The new
    # offices use the former Naka, Hamakita and Tenryu locations.
    remap = {"22131": ("22138", "中央区"), "22136": ("22139", "浜名区"),
             "22137": ("22140", "天竜区")}
    lods, parents = {}, set()
    for item in catalog["datasets"]:
        if item["type_en"] != "bldg" or item["format"] != "3D Tiles":
            continue
        if item["lod"] not in ("1", "2") or not item["texture"]:
            continue
        code = item["ward_code"] or item["city_code"]
        lods[code] = max(lods.get(code, 0), int(item["lod"]))
        if item["ward_code"]:
            parents.add(item["city_code"])
    # A city-wide LOD1 composite covers wards where LOD2 is unavailable.
    for parent in parents:
        lods.setdefault(parent, 1)
    rows = {}
    for place in csv.DictReader(io.StringIO(places)):
        code = place["cid"].zfill(5)
        name = place["city"].replace(" ", "").replace("　", "")
        if "22131" <= code <= "22137":
            if code not in remap:
                continue
            code, ward = remap[code]
            name = "浜松市" + ward
        lat, lon = float(place["lat"]), float(place["lng"])
        assert 20 <= lat <= 46 and 122 <= lon <= 154 and len(code) == 5
        layer = code
        if code in ("22138", "22139", "22140") and code not in lods:
            layer = "22130"
        rows[code] = [code, place["pref"], name, f"{lat:.8f}", f"{lon:.8f}", layer, lods.get(layer, 0)]
    assert len(rows) >= 1900 and len({r[1] for r in rows.values()}) == 47
    assert len({(r[1], r[2]) for r in rows.values()}) == len(rows)
    assert sum(bool(r[-1]) for r in rows.values()) > 400
    out = ROOT / "Content/Locations/Japan.csv"
    with out.open("w", encoding="utf-8-sig", newline="") as f:
        writer = csv.writer(f, lineterminator="\n")
        writer.writerow(["code", "prefecture", "municipality", "latitude", "longitude", "layer", "lod"])
        writer.writerows(rows[k] for k in sorted(rows))
    print(len(rows), "locations,", sum(bool(r[-1]) for r in rows.values()), "with PLATEAU buildings")


if __name__ == "__main__":
    build(read(GOV), json.loads(read(PLATEAU)))
