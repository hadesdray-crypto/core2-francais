import json
import os
from datetime import datetime

import pytest
from PIL import Image

import ecran_led_noyau as n
from faux_core2 import FauxHttp, FauxSerie, verifier_png


@pytest.fixture
def reglages(tmp_path):
    return n.Reglages(tmp_path / "reglages.json")


@pytest.fixture
def serie():
    f = FauxSerie()
    yield f
    f.arreter()


def core_serie(reglages, ports, **kw):
    return n.Core2(reglages, lister=lambda: ports, noms_wifi=kw.pop("noms_wifi", []), **kw)


def test_reglages_aller_retour(tmp_path):
    r = n.Reglages(tmp_path / "x" / "reglages.json")
    r["ip"] = "192.168.1.50"
    assert r.enregistrer()
    r2 = n.Reglages(tmp_path / "x" / "reglages.json")
    assert r2["ip"] == "192.168.1.50" and r2["luminosite"] == 80


def test_reglages_fichier_abime(tmp_path):
    p = tmp_path / "r.json"
    p.write_text("{pas du json")
    assert n.Reglages(p)["ip"] == ""


def test_dossier_reglages_appdata(monkeypatch, tmp_path):
    monkeypatch.setenv("APPDATA", str(tmp_path))
    assert n.Reglages().chemin == tmp_path / "EcranLED" / "reglages.json"


def test_detection_port_ignore_traces(reglages, serie):
    muet = FauxSerie(repond=False)
    try:
        c = core_serie(reglages, ["/dev/inexistant-xyz", muet.nom, serie.nom],
                       ouvrir_serie=None)
        assert c.connecter()
        assert c.type_liaison == "cable" and c.detail == serie.nom
        assert c.texte_liaison().startswith("Relié par câble")
        assert c.texte_ecran().startswith("Écran : connecté")
        assert reglages["dernier_port"] == serie.nom
        assert "LED?" in serie.recus
    finally:
        muet.arreter()


def test_envoi_png_decodable(reglages, serie):
    c = core_serie(reglages, [serie.nom])
    assert c.connecter()
    img = n.rendu_texte("HELLO")
    assert c.envoyer_image(img) is True
    assert c.envoyer_image(img) is False  # identique : pas renvoyée
    assert c.envoyer_image(img, forcer=True) is True
    assert len(serie.images) == 2
    type_, recue = serie.images[0]
    assert type_ == "png" and recue.tobytes() == img.tobytes()


def test_rgb_si_ligne_trop_longue(reglages, serie, monkeypatch):
    c = core_serie(reglages, [serie.nom])
    c.connecter()
    monkeypatch.setattr(n, "LIGNE_MAX", 4110)
    bruit = Image.frombytes("RGB", (32, 32), os.urandom(3072))
    assert c.envoyer_image(bruit)
    type_, recue = serie.images[-1]
    assert type_ == "rgb" and recue.tobytes() == bruit.tobytes()


def test_commandes(reglages, serie):
    c = core_serie(reglages, [serie.nom])
    c.connecter()
    c.texte_defilant("Bonjour  le monde", (255, 0, 0))
    c.mode("meteo")
    c.luminosite(55)
    c.luminosite(500)
    c.chercher()
    r = serie.recus
    assert "LED TEXTE FF0000 Bonjour le monde" in r
    assert "LED MODE meteo" in r
    assert "LED LUM 55" in r and "LED LUM 100" in r
    assert "LED CHERCHER" in r
    with pytest.raises(n.ErreurCore2):
        c.mode("nimporte")


def test_texte_sombre_eclairci(reglages, serie):
    c = core_serie(reglages, [serie.nom])
    c.connecter()
    c.texte_defilant("a", (10, 0, 0))
    ligne = [l for l in serie.recus if l.startswith("LED TEXTE")][0]
    couleur = n.couleur_depuis_hex(ligne.split()[2])
    assert max(couleur) >= 60


def test_erreur_du_core2(reglages, serie):
    c = core_serie(reglages, [serie.nom])
    c.connecter()
    serie.etat = serie.etat
    liaison = c.liaison
    with pytest.raises(n.ErreurCore2) as e:
        liaison.commande("LED BIDON")
    assert "problème" in str(e.value)


def test_repli_wifi(reglages):
    http = FauxHttp()
    try:
        c = n.Core2(reglages, lister=lambda: ["/dev/inexistant"], noms_wifi=["introuvable.invalid:1", http.hote])
        assert c.connecter()
        assert c.type_liaison == "wifi" and "Wi-Fi" in c.texte_liaison()
        img = n.rendu_texte("WIFI")
        assert c.envoyer_image(img)
        assert http.images and http.images[0].tobytes() == img.tobytes()
        assert ("POST", "/api/led/png", "image/png") in http.recus
        c.texte_defilant("Salut", (0, 255, 0))
        c.mode("compagnon")
        c.luminosite(40)
        c.chercher()
        chemins = [r[1] for r in http.recus if r[0] == "GET"]
        assert any("mode=texte" in p and "texte=Salut" in p and "couleur=00FF00" in p for p in chemins)
        assert any("mode=compagnon" in p for p in chemins)
        assert any("lum=40" in p for p in chemins)
        assert any("chercher=1" in p for p in chemins)
    finally:
        http.arreter()


def test_wifi_ip_des_reglages(reglages):
    http = FauxHttp(ecran_connecte=False)
    try:
        reglages["ip"] = http.hote
        c = n.Core2(reglages, lister=lambda: [])
        # le nom .local n'existe pas ici : repli sur l'adresse mémorisée
        assert c.hotes_wifi() == [n.NOM_MDNS, http.hote]
        c.noms_wifi = None
        c._noms_wifi = [http.hote]
        assert c.connecter()
        assert c.texte_ecran() == "Écran : connecté".replace("connecté", "non connecté")
    finally:
        http.arreter()


def test_introuvable(reglages):
    c = core_serie(reglages, [])
    assert not c.connecter()
    assert c.texte_liaison() == "Core2 introuvable"
    with pytest.raises(n.ErreurCore2) as e:
        c.mode("horloge")
    assert "introuvable" in str(e.value)


def test_debranchement_pas_de_plantage(reglages):
    f = FauxSerie()
    c = core_serie(reglages, [f.nom])
    assert c.connecter()
    f.arreter()
    with pytest.raises(n.ErreurCore2):
        c.envoyer_image(n.rendu_texte("X"))
    assert c.type_liaison is None
    assert c.texte_liaison() == "Core2 introuvable"


def test_cable_perdu_puis_wifi(reglages):
    f = FauxSerie()
    http = FauxHttp()
    try:
        c = n.Core2(reglages, lister=lambda: [f.nom], noms_wifi=[http.hote])
        assert c.connecter() and c.type_liaison == "cable"
        f.arreter()
        c.luminosite(30)  # reconnexion automatique en Wi-Fi
        assert c.type_liaison == "wifi"
        assert any("lum=30" in r[1] for r in http.recus if r[0] == "GET")
    finally:
        http.arreter()


def test_rendu_texte_et_image():
    img = n.rendu_texte("Été à Noël")
    assert img.size == (32, 32) and img.getbbox() is not None
    assert n.texte_tient("ABC") and not n.texte_tient("un texte beaucoup trop long pour tenir en quatre lignes")
    assert n.lignes_texte("ABCDEFGHIJKLMNOP")  # mot coupé
    assert n.rendu_texte("").getbbox() is None
    h = n.rendu_horloge(datetime(2026, 1, 1, 9, 5))
    assert h.size == (32, 32) and h.getbbox() is not None


def test_image_recadrage(tmp_path):
    large = Image.new("RGB", (200, 100), (255, 0, 0))
    for x in range(75, 125):
        for y in range(100):
            large.putpixel((x, y), (0, 0, 255))
    chemin = tmp_path / "a.png"
    large.save(chemin)
    r = n.ouvrir_image(str(chemin))
    assert r.size == (32, 32)
    assert r.getpixel((16, 16)) == (0, 0, 255) and r.getpixel((0, 0)) == (255, 0, 0)
    with pytest.raises(n.ErreurCore2):
        n.ouvrir_image(str(tmp_path / "absent.png"))
    (tmp_path / "b.png").write_text("pas une image")
    with pytest.raises(n.ErreurCore2):
        n.ouvrir_image(str(tmp_path / "b.png"))


def test_png_et_toile():
    t = n.Toile()
    assert t.poser(3, 4, (255, 0, 0)) and not t.poser(32, 0, (1, 1, 1))
    img = t.image()
    assert img.getpixel((3, 4)) == (255, 0, 0)
    assert verifier_png(n.png_octets(img)).getpixel((3, 4)) == (255, 0, 0)
    t.effacer()
    assert t.image().getbbox() is None
