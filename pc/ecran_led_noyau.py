"""Écran LED par le Core2 : logique sans interface (liaisons, rendu, réglages).

Spécification : commun/SPEC.md (§2 liaison USB série, §3 liaison Wi-Fi, §4 état).
"""

from __future__ import annotations

import base64
import io
import json
import os
import re
import threading
import time
import urllib.error
import urllib.parse
import urllib.request
from datetime import datetime
from pathlib import Path

from PIL import Image, ImageOps

import police7

TAILLE = 32
BAUDS = 115200
NOM_MDNS = "core2-francais.local"
MODES = ("horloge", "meteo", "compagnon", "texte", "image", "eteint")
LIGNE_MAX = 8000  # la spécification limite une ligne à 8 Ko


class ErreurCore2(Exception):
    """Erreur avec un message simple, en français, affichable tel quel."""


class LiaisonPerdue(ErreurCore2):
    """La liaison (câble ou Wi-Fi) ne répond plus."""


# ---------------------------------------------------------------- réglages

def dossier_reglages() -> Path:
    base = os.environ.get("APPDATA")
    if base:
        return Path(base) / "EcranLED"
    return Path.home() / ".config" / "EcranLED"


class Reglages:
    DEFAUTS = {
        "ip": "",
        "dernier_port": "",
        "couleur": "#FFB400",
        "luminosite": 80,
        "texte": "SALUT",
    }

    def __init__(self, chemin: Path | None = None):
        self.chemin = Path(chemin) if chemin else dossier_reglages() / "reglages.json"
        self.valeurs = dict(self.DEFAUTS)
        self.charger()

    def charger(self) -> None:
        try:
            donnees = json.loads(self.chemin.read_text(encoding="utf-8"))
            if isinstance(donnees, dict):
                for cle in self.DEFAUTS:
                    if cle in donnees:
                        self.valeurs[cle] = donnees[cle]
        except (OSError, ValueError):
            pass

    def enregistrer(self) -> bool:
        try:
            self.chemin.parent.mkdir(parents=True, exist_ok=True)
            self.chemin.write_text(
                json.dumps(self.valeurs, ensure_ascii=False, indent=2), encoding="utf-8"
            )
            return True
        except OSError:
            return False

    def __getitem__(self, cle):
        return self.valeurs[cle]

    def __setitem__(self, cle, valeur):
        self.valeurs[cle] = valeur


# ------------------------------------------------------------------ rendu

def eclaircir(couleur: tuple[int, int, int], minimum: int = 60) -> tuple[int, int, int]:
    """Les pixels trop sombres ne s'allument pas : on remonte la couleur."""
    r, g, b = couleur
    m = max(r, g, b)
    if m == 0:
        return (minimum, minimum, minimum)
    if m >= minimum:
        return couleur
    f = minimum / m
    return (min(255, round(r * f)), min(255, round(g * f)), min(255, round(b * f)))


def couleur_depuis_hex(texte: str) -> tuple[int, int, int]:
    t = texte.strip().lstrip("#")
    if not re.fullmatch(r"[0-9a-fA-F]{6}", t):
        raise ErreurCore2("Couleur invalide.")
    return (int(t[0:2], 16), int(t[2:4], 16), int(t[4:6], 16))


def hex_depuis_couleur(c: tuple[int, int, int]) -> str:
    return "%02X%02X%02X" % tuple(c)


def _decouper_mot(mot: str, largeur: int) -> list[str]:
    lignes, ligne = [], ""
    for c in mot:
        if ligne and police7.width(ligne + c) > largeur:
            lignes.append(ligne)
            ligne = c
        else:
            ligne += c
    if ligne:
        lignes.append(ligne)
    return lignes


def lignes_texte(texte: str, largeur: int = TAILLE) -> list[str]:
    lignes: list[str] = []
    for paragraphe in texte.splitlines() or [""]:
        for l in police7.wrap(paragraphe, largeur):
            if police7.width(l) > largeur:
                lignes.extend(_decouper_mot(l, largeur))
            else:
                lignes.append(l)
    return lignes


def texte_tient(texte: str) -> bool:
    return 0 < len(lignes_texte(texte)) <= 4


def rendu_texte(texte: str, couleur=(255, 180, 0), fond=(0, 0, 0)) -> Image.Image:
    """Texte centré, 7 pixels de haut, jusqu'à 4 lignes (le reste est coupé)."""
    img = Image.new("RGB", (TAILLE, TAILLE), fond)
    lignes = lignes_texte(texte)[:4]
    if not lignes:
        return img
    couleur = eclaircir(tuple(couleur))
    pas = police7.HEIGHT + 1
    haut = (TAILLE - (len(lignes) * pas - 1)) // 2
    pix = img.load()
    for i, l in enumerate(lignes):
        x = max(0, (TAILLE - police7.width(l)) // 2)
        police7.draw(pix, l, x, haut + i * pas, couleur, clip=(0, TAILLE), height=TAILLE)
    return img


def rendu_horloge(maintenant: datetime | None = None, couleur=(0, 220, 255)) -> Image.Image:
    """Heure sur la ligne du haut, minutes en dessous, chiffres doublés."""
    m = maintenant or datetime.now()
    img = Image.new("RGB", (TAILLE, TAILLE), (0, 0, 0))
    couleur = eclaircir(couleur)
    for texte, y in ((f"{m.hour:02d}", 2), (f"{m.minute:02d}", 17)):
        petit = Image.new("RGB", (police7.width(texte), police7.HEIGHT), (0, 0, 0))
        police7.draw(petit.load(), texte, 0, 0, couleur, clip=(0, petit.width), height=police7.HEIGHT)
        grand = petit.resize((petit.width * 2, petit.height * 2), Image.NEAREST)
        img.paste(grand, ((TAILLE - grand.width) // 2, y))
    return img


def image_vers_32(img: Image.Image) -> Image.Image:
    """Recadrage carré au centre puis réduction à 32x32."""
    if img.mode in ("RGBA", "LA", "P"):
        img = img.convert("RGBA")
        fond = Image.new("RGBA", img.size, (0, 0, 0, 255))
        img = Image.alpha_composite(fond, img)
    img = img.convert("RGB")
    methode = Image.NEAREST if img.size == (TAILLE, TAILLE) else Image.LANCZOS
    return ImageOps.fit(img, (TAILLE, TAILLE), methode, centering=(0.5, 0.5))


def ouvrir_image(chemin: str) -> Image.Image:
    try:
        with Image.open(chemin) as im:
            im.load()
            return image_vers_32(im.copy())
    except FileNotFoundError:
        raise ErreurCore2("Fichier introuvable.")
    except Exception:
        raise ErreurCore2("Ce fichier n'est pas une image lisible.")


def png_octets(img: Image.Image) -> bytes:
    sortie = io.BytesIO()
    img.convert("RGB").save(sortie, "PNG", optimize=True)
    return sortie.getvalue()


def rgb_octets(img: Image.Image) -> bytes:
    return img.convert("RGB").tobytes()


def b64(donnees: bytes) -> str:
    return base64.b64encode(donnees).decode("ascii")


class Toile:
    """Dessin au pixel 32x32."""

    def __init__(self):
        self.pixels = [[(0, 0, 0)] * TAILLE for _ in range(TAILLE)]

    def poser(self, x: int, y: int, couleur) -> bool:
        if 0 <= x < TAILLE and 0 <= y < TAILLE:
            self.pixels[y][x] = tuple(couleur)
            return True
        return False

    def effacer(self) -> None:
        self.__init__()

    def image(self) -> Image.Image:
        img = Image.new("RGB", (TAILLE, TAILLE))
        img.putdata([p for ligne in self.pixels for p in ligne])
        return img

    def charger(self, img: Image.Image) -> None:
        img = img.convert("RGB")
        for y in range(TAILLE):
            for x in range(TAILLE):
                self.pixels[y][x] = img.getpixel((x, y))


# ---------------------------------------------------------------- liaisons

class LiaisonSerie:
    """Core2 par câble USB (SPEC §2)."""

    def __init__(self, port: str, ouvrir=None):
        self.port = port
        self._ouvrir = ouvrir or self._ouvrir_pyserial
        self.s = None
        self.tampon = b""

    @staticmethod
    def _ouvrir_pyserial(port: str):
        import serial

        s = serial.Serial()
        s.port = port
        s.baudrate = BAUDS
        s.timeout = 0.1
        s.write_timeout = 5
        # Ne pas faire redémarrer le Core2 à l'ouverture du port.
        for nom in ("dtr", "rts"):
            try:
                setattr(s, nom, False)
            except Exception:
                pass
        s.open()
        return s

    def ouvrir(self) -> None:
        try:
            self.s = self._ouvrir(self.port)
        except Exception as e:
            raise LiaisonPerdue(f"Impossible d'ouvrir le port {self.port}.") from e

    def fermer(self) -> None:
        try:
            if self.s:
                self.s.close()
        except Exception:
            pass
        self.s = None

    def _lire_ligne(self, fin: float) -> str | None:
        while time.monotonic() < fin:
            if b"\n" in self.tampon:
                brut, self.tampon = self.tampon.split(b"\n", 1)
                return brut.decode("utf-8", "replace").strip()
            try:
                bloc = self.s.read(256)
            except Exception as e:
                raise LiaisonPerdue("Le câble a été débranché.") from e
            if bloc:
                self.tampon += bloc
        return None

    def echanger(self, ligne: str, prefixes: tuple[str, ...], delai: float) -> str:
        """Envoie une ligne et renvoie la première réponse « LED … » attendue."""
        if self.s is None:
            raise LiaisonPerdue("Le câble n'est pas ouvert.")
        if len(ligne) > LIGNE_MAX:
            raise ErreurCore2("Image trop lourde pour le câble.")
        try:
            try:
                self.s.reset_input_buffer()
            except Exception:
                pass
            self.tampon = b""
            self.s.write(ligne.encode("ascii", "replace") + b"\n")
            self.s.flush()
        except Exception as e:
            raise LiaisonPerdue("Le câble a été débranché.") from e
        fin = time.monotonic() + delai
        while True:
            l = self._lire_ligne(fin)
            if l is None:
                raise LiaisonPerdue("Le Core2 ne répond pas.")
            if l.startswith(prefixes):
                return l

    def etat(self, delai: float = 2.0) -> dict:
        l = self.echanger("LED?", ("LED ETAT ",), delai)
        return json.loads(l[len("LED ETAT "):])

    def commande(self, ligne: str, delai: float = 8.0) -> str:
        l = self.echanger(ligne, ("LED OK", "LED ERREUR"), delai)
        if l.startswith("LED ERREUR"):
            raise ErreurCore2(erreur_lisible(l[len("LED ERREUR"):].strip()))
        return l

    def envoyer_image(self, png: bytes, rgb: bytes) -> None:
        ligne = "LED PNG " + b64(png)
        if len(ligne) > LIGNE_MAX:
            ligne = "LED RGB " + b64(rgb)
        self.commande(ligne, delai=20.0)

    def texte(self, texte: str, couleur: str) -> None:
        propre = " ".join(texte.split())
        self.commande(f"LED TEXTE {couleur} {propre}")

    def mode(self, mode: str) -> None:
        self.commande(f"LED MODE {mode}")

    def luminosite(self, n: int) -> None:
        self.commande(f"LED LUM {n}")

    def chercher(self) -> None:
        self.commande("LED CHERCHER", delai=20.0)


class LiaisonWifi:
    """Core2 par Wi-Fi (SPEC §3)."""

    def __init__(self, hote: str):
        self.hote = hote.strip().removeprefix("http://").rstrip("/")

    def fermer(self) -> None:
        pass

    def _appel(self, chemin: str, donnees: bytes | None = None, type_contenu=None, delai=8.0):
        req = urllib.request.Request(f"http://{self.hote}{chemin}", data=donnees)
        if donnees is not None:
            req.add_header("Content-Type", type_contenu or "text/plain")
        try:
            with urllib.request.urlopen(req, timeout=delai) as r:
                corps = r.read().decode("utf-8", "replace")
        except urllib.error.HTTPError as e:
            raise ErreurCore2(f"Le Core2 a refusé la demande (code {e.code}).")
        except Exception as e:
            raise LiaisonPerdue("Le Core2 ne répond pas par Wi-Fi.") from e
        try:
            return json.loads(corps)
        except ValueError:
            raise ErreurCore2("Réponse du Core2 incompréhensible.")

    def _verifier(self, rep) -> None:
        if isinstance(rep, dict) and rep.get("ok") is False:
            raise ErreurCore2(erreur_lisible(str(rep.get("erreur", ""))))

    def etat(self, delai: float = 3.0) -> dict:
        rep = self._appel("/api/led/etat", delai=delai)
        if not isinstance(rep, dict) or "connecte" not in rep:
            raise ErreurCore2("Réponse du Core2 incompréhensible.")
        return rep

    def envoyer_image(self, png: bytes, rgb: bytes) -> None:
        self._verifier(self._appel("/api/led/png", png, "image/png", delai=25.0))

    def _cmd(self, **params) -> None:
        q = urllib.parse.urlencode(params)
        self._verifier(self._appel("/api/led/cmd?" + q, delai=20.0))

    def texte(self, texte: str, couleur: str) -> None:
        self._cmd(mode="texte", texte=" ".join(texte.split()), couleur=couleur)

    def mode(self, mode: str) -> None:
        self._cmd(mode=mode)

    def luminosite(self, n: int) -> None:
        self._cmd(lum=n)

    def chercher(self) -> None:
        self._cmd(chercher=1)


def erreur_lisible(brut: str) -> str:
    brut = brut.strip()
    return f"Le Core2 signale un problème : {brut}" if brut else "Le Core2 signale un problème."


# --------------------------------------------------------- détection / cascade

def lister_ports() -> list[str]:
    try:
        from serial.tools import list_ports

        return [p.device for p in list_ports.comports()]
    except Exception:
        return []


def sonder_port(port: str, ouvrir=None, delai: float = 2.0) -> dict | None:
    """Ouvre le port, envoie « LED? » et renvoie l'état si le Core2 répond."""
    liaison = LiaisonSerie(port, ouvrir)
    try:
        liaison.ouvrir()
        for _ in range(2):
            try:
                return liaison.etat(delai)
            except LiaisonPerdue:
                continue
            except (ValueError, ErreurCore2):
                continue
        return None
    except Exception:
        return None
    finally:
        liaison.fermer()


class Core2:
    """Connexion en cascade : câble USB, puis Wi-Fi (nom, puis adresse mémorisée)."""

    def __init__(self, reglages: Reglages, lister=None, ouvrir_serie=None, noms_wifi=None):
        self.reglages = reglages
        self._lister = lister or lister_ports
        self._ouvrir_serie = ouvrir_serie
        self._noms_wifi = noms_wifi
        self.liaison = None
        self.type_liaison: str | None = None  # "cable" / "wifi" / None
        self.detail = ""
        self.etat_ecran: dict = {}
        self._verrou = threading.RLock()
        self._derniere = None  # octets RVB de la dernière image envoyée

    # -- état affiché
    def texte_liaison(self) -> str:
        if self.type_liaison == "cable":
            return f"Relié par câble ({self.detail})"
        if self.type_liaison == "wifi":
            return f"Relié par Wi-Fi ({self.detail})"
        return "Core2 introuvable"

    def texte_ecran(self) -> str:
        if self.type_liaison is None:
            return "Écran : inconnu"
        if self.etat_ecran.get("connecte"):
            nom = self.etat_ecran.get("nom") or ""
            return "Écran : connecté" + (f" ({nom})" if nom else "")
        return "Écran : non connecté"

    # -- connexion
    def _fermer(self) -> None:
        if self.liaison:
            self.liaison.fermer()
        self.liaison = None
        self.type_liaison = None
        self.detail = ""

    def deconnecter(self) -> None:
        with self._verrou:
            self._fermer()
            self.etat_ecran = {}

    def hotes_wifi(self) -> list[str]:
        if self._noms_wifi is not None:
            hotes = list(self._noms_wifi)
        else:
            hotes = [NOM_MDNS]
            ip = str(self.reglages["ip"]).strip()
            if ip and ip not in hotes:
                hotes.append(ip)
        return hotes

    def connecter(self) -> bool:
        with self._verrou:
            self._fermer()
            self._derniere = None
            ports = list(self._lister())
            dernier = self.reglages["dernier_port"]
            if dernier in ports:
                ports.remove(dernier)
                ports.insert(0, dernier)
            for port in ports:
                etat = sonder_port(port, self._ouvrir_serie)
                if etat is None:
                    continue
                liaison = LiaisonSerie(port, self._ouvrir_serie)
                try:
                    liaison.ouvrir()
                except LiaisonPerdue:
                    continue
                self.liaison, self.type_liaison, self.detail = liaison, "cable", port
                self.etat_ecran = etat
                if self.reglages["dernier_port"] != port:
                    self.reglages["dernier_port"] = port
                    self.reglages.enregistrer()
                return True
            for hote in self.hotes_wifi():
                liaison = LiaisonWifi(hote)
                try:
                    etat = liaison.etat(2.5)
                except ErreurCore2:
                    continue
                self.liaison, self.type_liaison, self.detail = liaison, "wifi", hote
                self.etat_ecran = etat
                return True
            self.etat_ecran = {}
            return False

    def _executer(self, action, avec_reconnexion=True):
        with self._verrou:
            if self.liaison is None and not self.connecter():
                raise ErreurCore2("Core2 introuvable. Branchez le câble USB ou vérifiez le Wi-Fi.")
            try:
                return action(self.liaison)
            except LiaisonPerdue:
                self._fermer()
                if avec_reconnexion and self.connecter():
                    try:
                        return action(self.liaison)
                    except LiaisonPerdue:
                        self._fermer()
                self.etat_ecran = {}
                raise ErreurCore2(
                    "Le Core2 ne répond plus. Vérifiez le câble ou le Wi-Fi, puis appuyez sur Reconnecter."
                )

    # -- fonctions
    def lire_etat(self) -> dict:
        etat = self._executer(lambda l: l.etat(), avec_reconnexion=False)
        self.etat_ecran = etat
        return etat

    def envoyer_image(self, img: Image.Image, forcer: bool = False) -> bool:
        """Renvoie False si l'image est identique à la précédente (rien envoyé)."""
        img = img.convert("RGB")
        if img.size != (TAILLE, TAILLE):
            raise ErreurCore2("L'image doit faire 32 par 32 points.")
        rgb = rgb_octets(img)
        with self._verrou:
            if not forcer and rgb == self._derniere:
                return False
            png = png_octets(img)
            self._executer(lambda l: l.envoyer_image(png, rgb))
            self._derniere = rgb
            return True

    def texte_defilant(self, texte: str, couleur=(255, 180, 0)) -> None:
        if not texte.strip():
            raise ErreurCore2("Écrivez d'abord un texte.")
        c = hex_depuis_couleur(eclaircir(tuple(couleur)))
        self._executer(lambda l: l.texte(texte, c))
        self._derniere = None

    def mode(self, mode: str) -> None:
        if mode not in MODES:
            raise ErreurCore2("Mode inconnu.")
        self._executer(lambda l: l.mode(mode))
        self._derniere = None

    def luminosite(self, n: int) -> None:
        n = max(0, min(100, int(n)))
        self._executer(lambda l: l.luminosite(n))

    def chercher(self) -> None:
        self._executer(lambda l: l.chercher())
        self._derniere = None
