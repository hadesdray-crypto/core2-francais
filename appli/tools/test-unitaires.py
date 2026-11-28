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
# ---- GIF : décodage par Pillow, trame identique à build_frame de protocol.py (référence), liste de lecture
import importlib.util
spec = importlib.util.spec_from_file_location("protocol", "/home/claude/ext/ha-bk-light-panel/custom_components/bk_light_panel/protocol.py")
proto = importlib.util.module_from_spec(spec); sys.modules["protocol"] = proto; spec.loader.exec_module(proto)
ng = 0
for f in json.load(open(f"{OUT}/fluides.json")):
    nom = f["id"]; gif = open(f"{OUT}/" + ("anim-" + nom if not f.get("exact") else nom) + ".gif", "rb").read(); brut = open(f"{OUT}/" + ("anim-" + nom if not f.get("exact") else nom) + ".gif.rgb", "rb").read()
    im = Image.open(f"{OUT}/" + ("anim-" + nom if not f.get("exact") else nom) + ".gif")
    if im.format != "GIF" or im.size != (32, 32): mauvais += 1; print("GIF FAUX", nom, im.format, im.size); continue
    if im.n_frames != f["nb"]: mauvais += 1; print("NOMBRE D'IMAGES", nom, im.n_frames, f["nb"])
    if im.info.get("loop", -1) != 0: mauvais += 1; print("PAS DE BOUCLE INFINIE", nom, im.info.get("loop"))
    if not f.get("exact"):
        durees = set()
        for i in range(im.n_frames):
            im.seek(i); durees.add(im.info["duration"])
        if durees != {f["delai"] * 10}: mauvais += 1; print("DÉLAI FAUX", nom, durees, f["delai"] * 10)
    err = 0; maxi = 0
    for i in range(im.n_frames):
        im.seek(i); d = im.convert("RGB").tobytes(); o = brut[i * 3072:(i + 1) * 3072]
        e = sum(abs(a - b) for a, b in zip(d, o)) / 3072; err += e; maxi = max(maxi, e)
    moy = err / im.n_frames
    lim = 0.5 if f.get("exact") else 14  # écart moyen par composante (0..255)
    if f.get("exact") and f["id"] in ("bruit3", "bruit4", "bruit5", "bruit17", "bruit100", "bruit256"): lim = 30
    if moy > lim: mauvais += 1; print("COULEURS TROP LOIN", nom, round(moy, 2))
    if not f.get("exact"):
        tr = open(f"{OUT}/anim-{nom}.trame", "rb").read()
        if tr != proto.build_frame(gif, 3, mode=0x02, slot=1): mauvais += 1; print("TRAME GIF DIFFÉRENTE", nom)
        if len(gif) >= 30000: mauvais += 1; print("GIF TROP GROS", nom, len(gif))
    ng += 1
for l in json.load(open(f"{OUT}/listes.json")):
    if bytes.fromhex(l["hex"]) != proto.playlist_command(l["l"]): mauvais += 1; print("LISTE DE LECTURE DIFFÉRENTE", l)
print(f"Python : {ng} GIF décodés par Pillow (32x32, bon nombre d'images, boucle infinie, délais, couleurs proches), trames GIF comparées à build_frame, listes comparées à playlist_command")
sys.exit(1 if mauvais else 0)
