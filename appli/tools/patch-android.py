"""Après « cap add android » : permissions (Bluetooth, réseau), icône provisoire, écran de démarrage, Wi-Fi sans HTTPS pour le Core2."""
import os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from icone import icone
from PIL import Image
BASE = "android/app/src/main"
m = open(f"{BASE}/AndroidManifest.xml", encoding="utf-8").read()
perms = ["INTERNET", "ACCESS_NETWORK_STATE", "ACCESS_WIFI_STATE", "ACCESS_FINE_LOCATION", "ACCESS_COARSE_LOCATION", "BLUETOOTH_SCAN", "BLUETOOTH_CONNECT"]
ajout = ""
for p in perms:
    if f'android.permission.{p}"' not in m:
        ajout += f'    <uses-permission android:name="android.permission.{p}" />\n'
ajout += '    <uses-feature android:name="android.hardware.bluetooth_le" android:required="false" />\n    <uses-feature android:name="android.hardware.wifi" android:required="false" />\n'
m = m.replace("</manifest>", ajout + "</manifest>")
# le Core2 répond en HTTP (port 80) sur le réseau de la maison : il faut l'autoriser
if "usesCleartextTraffic" not in m:
    m = m.replace("<application", '<application android:usesCleartextTraffic="true"', 1)
open(f"{BASE}/AndroidManifest.xml", "w", encoding="utf-8").write(m)
# icônes : classiques (48..192) et adaptatives (premier plan 108..432)
tailles = {"mdpi": (48, 108), "hdpi": (72, 162), "xhdpi": (96, 216), "xxhdpi": (144, 324), "xxxhdpi": (192, 432)}
for d, (t, tf) in tailles.items():
    dossier = f"{BASE}/res/mipmap-{d}"; os.makedirs(dossier, exist_ok=True)
    icone(t).save(f"{dossier}/ic_launcher.png"); icone(t).save(f"{dossier}/ic_launcher_round.png")
    icone(tf, fond=False, marge=0.2).save(f"{dossier}/ic_launcher_foreground.png")
os.makedirs(f"{BASE}/res/values", exist_ok=True)
open(f"{BASE}/res/values/ic_launcher_background.xml", "w").write('<?xml version="1.0" encoding="utf-8"?>\n<resources>\n    <color name="ic_launcher_background">#07070F</color>\n</resources>\n')
# écran de démarrage sombre avec le motif, à la taille de ceux de Capacitor
for racine, _, fichiers in os.walk(f"{BASE}/res"):
    for f in fichiers:
        if f == "splash.png":
            p = os.path.join(racine, f); w, h = Image.open(p).size
            fond = Image.new("RGB", (w, h), (7, 7, 15)); c = icone(min(w, h) // 3).convert("RGBA")
            fond.paste(c, ((w - c.width) // 2, (h - c.height) // 2), c); fond.save(p)
# plus de place pour les plugins : version minimale d'Android 7 (comme les autres applis)
v = open("android/variables.gradle", encoding="utf-8").read()
v = re.sub(r"minSdkVersion = \d+", "minSdkVersion = 24", v)
open("android/variables.gradle", "w", encoding="utf-8").write(v)
print("permissions, icône et écran de démarrage en place")
