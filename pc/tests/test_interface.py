"""Ouverture de la fenêtre (ignorée s'il n'y a pas d'écran graphique)."""

import time

import pytest

tk = pytest.importorskip("tkinter")

import ecran_led as app_mod
import ecran_led_noyau as n
from faux_core2 import FauxSerie


@pytest.fixture
def racine():
    try:
        r = tk.Tk()
    except tk.TclError:
        pytest.skip("pas d'écran graphique")
    yield r
    try:
        r.destroy()
    except tk.TclError:
        pass


def attendre(racine, app, delai=8):
    fin = time.time() + delai
    while time.time() < fin:
        racine.update()
        if app.occupe == 0 and app.retours.empty():
            return
        time.sleep(0.05)


def test_fenetre_et_envois(racine, tmp_path):
    f = FauxSerie()
    reg = n.Reglages(tmp_path / "r.json")
    core = n.Core2(reg, lister=lambda: [f.nom], noms_wifi=[])
    try:
        app = app_mod.Application(racine, core, reg)
        attendre(racine, app)
        assert "câble" in app.lbl_liaison.cget("text")
        assert "connecté" in app.lbl_ecran.cget("text")
        # texte
        app.var_texte.set("OK")
        app.envoyer_texte_image()
        attendre(racine, app)
        assert len(f.images) == 1
        app.envoyer_texte_image()  # identique
        attendre(racine, app)
        assert len(f.images) == 1 and "identique" in app.statut.cget("text")
        # dessin
        class Ev:
            x, y = 15, 15
        app._peindre(Ev)
        app.envoyer_dessin()
        attendre(racine, app)
        assert len(f.images) == 2 and f.images[1][1].getpixel((1, 1)) == (255, 0, 0)
        # modes, luminosité, chercher, horloge
        app.choisir_mode("meteo", "Météo")
        app.var_lum.set(33)
        app.envoyer_lum()
        app.chercher()
        app.demarrer_horloge()
        app._horloge_essai = 0
        racine.after(0, lambda: None)
        time.sleep(1.2)
        attendre(racine, app, 3)
        for _ in range(30):
            racine.update()
            time.sleep(0.1)
        attendre(racine, app)
        assert "LED MODE meteo" in f.recus and "LED LUM 33" in f.recus and "LED CHERCHER" in f.recus
        assert len(f.images) >= 3  # image de l'horloge
        # aide
        fen = app.aide()
        racine.update()
        fen.destroy()
        # débranchement : message simple, pas de plantage
        f.arreter()
        app.arreter_horloge()
        app.envoyer_texte_image()
        app.var_texte.set("AB")
        app.envoyer_texte_image()
        attendre(racine, app, 15)
        assert "Core2" in app.statut.cget("text")
        assert app.lbl_liaison.cget("text") == "Core2 introuvable"
        app.fermer()
    finally:
        f.arreter()
