#!/usr/bin/env python3
"""Compare, octet pour octet, les trames du Core2 avec celles des projets publics.
Usage : python3 tests/comparer_trames.py [dossier_des_projets]   (par défaut /tmp/ref : ha-bk-light-panel, pypixelcolor, go-ipxl)
Les projets se récupèrent avec git clone (gatekeeper8/ha-bk-light-panel, lucagoc/pypixelcolor, yyewolf/go-ipxl)."""
import ast, binascii, importlib.util, io, os, random, subprocess, sys, tempfile
from PIL import Image
ici = os.path.dirname(os.path.abspath(__file__)); ref = sys.argv[1] if len(sys.argv) > 1 else "/tmp/ref"
exe = os.path.join(tempfile.mkdtemp(), "trames")
subprocess.run(["g++", "-std=c++17", "-w", "-o", exe, os.path.join(ici, "trames_hote.cpp")], check=True)
sp = importlib.util.spec_from_file_location("protocol", f"{ref}/ha-bk-light-panel/custom_components/bk_light_panel/protocol.py")
HA = importlib.util.module_from_spec(sp); sp.loader.exec_module(HA)
# pypixelcolor : on extrait ses fonctions d'assemblage (sans charger bleak)
src = open(f"{ref}/pypixelcolor/src/pypixelcolor/commands/send_image.py", encoding="utf-8").read()
arbre = ast.parse(src); noms = {"_crc32_le", "_len_prefix_for", "_build_send_plan"}
corps = [n for n in arbre.body if isinstance(n, ast.FunctionDef) and n.name in noms]
class Window:
    def __init__(self, data, requires_ack): self.data = data
class SendPlan:
    def __init__(self, nom, windows): self.windows = windows
ns = {"binascii": binascii, "Window": Window, "SendPlan": SendPlan, "logger": type("L", (), {"info": lambda *a: None})()}
exec(compile(ast.Module(corps, []), "pypixelcolor", "exec"), ns)
def trame(rvb, *args): return subprocess.run([exe, *map(str, args)], input=rvb, capture_output=True, check=True).stdout
random.seed(7)
def images():
    yield "bleu plein", bytes([0, 60, 255] * 1024)
    yield "noir", bytes(3072)
    b = bytearray(3072)
    for y in range(32):
        for x in range(32):
            c = (255, 0, 0) if (y < 16 and x < 16) else (0, 255, 0) if y < 16 else (0, 0, 255) if x < 16 else (255, 255, 255)
            if x in (0, 31) or y in (0, 31): c = (255, 220, 0)
            b[(y * 32 + x) * 3:(y * 32 + x) * 3 + 3] = bytes(c)
    yield "quatre carres", bytes(b)
    yield "degrade", bytes(v for y in range(32) for x in range(32) for v in (x * 8, y * 8, (x + y) * 4))
    yield "bruit", bytes(random.randrange(256) for _ in range(3072))
# ipixel_qt : protocole complet (trames et commandes)
sq = importlib.util.spec_from_file_location("ipixel_protocol", f"{ref}/ipixel_qt/src/ipixel/protocol.py")
QT = importlib.util.module_from_spec(sq); sys.modules["ipixel_protocol"] = QT; sq.loader.exec_module(QT)
ok = True
def verdict(nom, bon):
    global ok; ok &= bon; print(("OK     " if bon else "ECHEC  ") + nom)
for nom, rvb in images():
    for comp in (1, 0):
        t = trame(rvb, comp); png = t[15:]
        im = Image.open(io.BytesIO(png)); im.load()
        verdict(f"{nom} (PNG {'compresse' if comp else 'non compresse'}, {len(png)} octets) : PNG valide, memes pixels", im.convert("RGB").tobytes() == rvb and im.size == (32, 32))
        verdict(f"{nom} ({'compresse' if comp else 'non compresse'}) : trame = ha-bk-light-panel build_frame (emplacement 101)", t == HA.build_frame(png))
        t0 = trame(rvb, comp, 0); fenetre = ns["_build_send_plan"](png, False, "essai", 0).windows[0].data
        verdict(f"{nom} ({'compresse' if comp else 'non compresse'}) : trame = pypixelcolor (emplacement 0)", t0 == fenetre)
    b = trame(rvb, "brute")
    attendu = (3081).to_bytes(2, "little") + b"\x00\x00\x00" + (1024).to_bytes(4, "little") + rvb
    verdict(f"{nom} : trame brute = go-ipxl TYPE_CAMERA (longueur+9, 00 00, option 0, 1024, RVB)", b == attendu)
    verdict(f"{nom} : trame brute 12288 (variantes 11 et 12) = ipixel_qt RAW_RGB", trame(rvb, "brute", 12288) == QT.upload_blocks(QT.Upload.RAW_RGB, rvb, 101, 12288)[0])
    png = trame(rvb, 1)[15:]
    verdict(f"{nom} : trame PNG emplacement 1 (variante 9) = ipixel_qt upload PNG slot 1", trame(rvb, 1, 1) == QT.upload_blocks(QT.Upload.PNG, png, 1, 12288)[0])
verdict("commandes : effacer tout = 04 00 03 80 (ipixel_qt clear_all)", QT.clear_all() == bytes.fromhex("04000380"))
verdict("commandes : liste 101 = 07 00 08 80 01 00 65 (ipixel_qt play_slots, HA playlist_command)", QT.play_slots([101]) == bytes.fromhex("07000880010065") == HA.playlist_command([101]))
verdict("commandes : liste 1 = 07 00 08 80 01 00 01", QT.play_slots([1]) == bytes.fromhex("07000880010001"))
verdict("commandes : mode direct 1/2/3/0 = 05 00 04 01 xx", [QT.diy_mode(m) for m in (1, 2, 3, 0)] == [bytes.fromhex(h) for h in ("0500040101", "0500040102", "0500040103", "0500040100")])
verdict("commandes : supprimer emplacements 1 a 32 = 26 00 02 01 20 00 01 .. 20", QT.delete_slots(list(range(1, 33))) == bytes([38, 0, 2, 1, 32, 0]) + bytes(range(1, 33)))
print("TOUT EST IDENTIQUE" if ok else "DIFFERENCES TROUVEES"); sys.exit(0 if ok else 1)
