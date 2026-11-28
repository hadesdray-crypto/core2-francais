"""Faux Core2 pour les tests : port série virtuel (pty) et serveur HTTP."""

from __future__ import annotations

import base64
import io
import json
import os
import pty
import threading
import tty
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

from PIL import Image

ETAT = {"connecte": True, "nom": "LED_BLE_1A2B3C4D", "adresse": "aa:bb:cc:dd:ee:ff", "taille": "32x32",
        "mode": "horloge", "lum": 80, "images": 0, "erreurs": 0, "version": "1"}


def verifier_png(png: bytes):
    im = Image.open(io.BytesIO(png))
    im.load()
    assert im.size == (32, 32)
    return im.convert("RGB")


class FauxSerie:
    """Écoute un pty, répond selon la SPEC §2, ignore la casse des traces."""

    def __init__(self, repond=True, bavard=True):
        self.maitre, self.esclave = pty.openpty()
        tty.setraw(self.maitre)
        tty.setraw(self.esclave)
        self.nom = os.ttyname(self.esclave)
        self.repond = repond
        self.bavard = bavard
        self.recus: list[str] = []
        self.images: list = []
        self.etat = dict(ETAT)
        self._stop = False
        self.fil = threading.Thread(target=self._boucle, daemon=True)
        self.fil.start()

    def _ecrire(self, texte: str):
        try:
            os.write(self.maitre, (texte + "\n").encode())
        except OSError:
            pass

    def _boucle(self):
        import select

        tampon = b""
        while not self._stop:
            try:
                pret, _, _ = select.select([self.maitre], [], [], 0.1)
                if not pret:
                    continue
                tampon += os.read(self.maitre, 65536)
            except OSError:
                return
            while b"\n" in tampon:
                ligne, tampon = tampon.split(b"\n", 1)
                self._traiter(ligne.decode().strip())

    def _traiter(self, l: str):
        self.recus.append(l)
        if not self.repond:
            return
        if self.bavard:
            self._ecrire("[I] trace du Core2 : ligne ignorée")
            self._ecrire("LEDX pas une vraie réponse")
        if l == "LED?":
            self._ecrire("LED ETAT " + json.dumps(self.etat))
        elif l.startswith("LED PNG "):
            png = base64.b64decode(l[8:], validate=True)
            self.images.append(("png", verifier_png(png)))
            self._ecrire("LED OK")
        elif l.startswith("LED RGB "):
            brut = base64.b64decode(l[8:], validate=True)
            if len(brut) != 3072:
                self._ecrire("LED ERREUR taille")
                return
            self.images.append(("rgb", Image.frombytes("RGB", (32, 32), brut)))
            self._ecrire("LED OK")
        elif l.startswith("LED TEXTE "):
            self._ecrire("LED OK texte")
        elif l.startswith("LED MODE "):
            self._ecrire("LED ETAT " + json.dumps(self.etat))  # ligne à ignorer
            if l.split()[2] in ("horloge", "meteo", "compagnon", "texte", "image", "eteint"):
                self._ecrire("LED OK")
            else:
                self._ecrire("LED ERREUR mode inconnu")
        elif l.startswith("LED LUM "):
            self._ecrire("LED OK")
        elif l == "LED CHERCHER":
            self._ecrire("LED OK")
        else:
            self._ecrire("LED ERREUR commande inconnue")

    def arreter(self):
        self._stop = True
        for fd in (self.maitre, self.esclave):
            try:
                os.close(fd)
            except OSError:
                pass


class FauxHttp:
    def __init__(self, ecran_connecte=True):
        self.recus: list[tuple] = []
        self.images: list = []
        outer = self

        class H(BaseHTTPRequestHandler):
            def log_message(self, *a):
                pass

            def _rep(self, obj, code=200):
                corps = json.dumps(obj).encode()
                self.send_response(code)
                self.send_header("Content-Type", "application/json")
                self.send_header("Access-Control-Allow-Origin", "*")
                self.send_header("Content-Length", str(len(corps)))
                self.end_headers()
                self.wfile.write(corps)

            def do_GET(self):
                outer.recus.append(("GET", self.path))
                if self.path == "/api/led/etat":
                    e = dict(ETAT)
                    e["connecte"] = ecran_connecte
                    self._rep(e)
                elif self.path.startswith("/api/led/cmd"):
                    self._rep({"ok": True})
                else:
                    self._rep({"ok": False, "erreur": "inconnu"}, 404)

            def do_POST(self):
                n = int(self.headers.get("Content-Length", 0))
                corps = self.rfile.read(n)
                outer.recus.append(("POST", self.path, self.headers.get("Content-Type")))
                if self.path == "/api/led/png":
                    try:
                        outer.images.append(verifier_png(corps))
                        self._rep({"ok": True})
                    except Exception:
                        self._rep({"ok": False, "erreur": "png invalide"})
                else:
                    self._rep({"ok": False, "erreur": "inconnu"})

        self.serveur = ThreadingHTTPServer(("127.0.0.1", 0), H)
        self.hote = f"127.0.0.1:{self.serveur.server_address[1]}"
        threading.Thread(target=self.serveur.serve_forever, daemon=True).start()

    def arreter(self):
        self.serveur.shutdown()
        self.serveur.server_close()
