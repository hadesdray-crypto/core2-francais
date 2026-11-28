"""Tests unitaires : lance les tests node, puis contrôle avec Python (zlib.crc32, Pillow). Usage : python3 -I tools/test-unitaires.py"""
import json, os, subprocess, sys, tempfile, zlib
from PIL import Image
OUT = tempfile.mkdtemp(prefix="test-unitaires-")
ici = os.path.dirname(os.path.abspath(__file__))
r = subprocess.run(["node", os.path.join(ici, "test-unitaires.mjs"), OUT], capture_output=True, text=True)
print(r.stdout, r.stderr)
if r.returncode: sys.exit("tests node en échec")
mauvais = 0
for v in json.load(open(f"{OUT}/vecteurs.json")):
    charge, trame = bytes.fromhex(v["charge"]), bytes.fromhex(v["trame"])
    attendu = (len(charge) + 15).to_bytes(2, "little") + b"\x02\x00\x00" + len(charge).to_bytes(4, "little") + zlib.crc32(charge).to_bytes(4, "little") + b"\x00\x65" + charge
    if trame != attendu or v["crc"] != zlib.crc32(charge): mauvais += 1; print("TRAME DIFFÉRENTE", len(charge))
n = 0
for nom in json.load(open(f"{OUT}/liste.json")):
    brut = open(f"{OUT}/{nom}.rgb", "rb").read()
    for suf in ("z", "brut"):
        im = Image.open(f"{OUT}/{nom}-{suf}.png"); im.load()
        if im.size != (32, 32) or im.mode != "RGB" or im.format != "PNG": mauvais += 1; print("PNG FAUX", nom, suf, im.size, im.mode)
        elif im.tobytes() != brut: mauvais += 1; print("PIXELS DIFFÉRENTS", nom, suf)
        n += 1
print(f"Python : {len(json.load(open(f'{OUT}/vecteurs.json')))} trames comparées à zlib.crc32, {n} PNG décodés par Pillow (32x32 RGB exact)")
sys.exit(1 if mauvais else 0)
