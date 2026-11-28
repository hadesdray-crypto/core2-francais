"""Écran LED 32x32 piloté depuis le PC, à travers le Core2 (câble USB ou Wi-Fi)."""

from __future__ import annotations

import base64
import os
import queue
import sys
import threading
import time
import tkinter as tk
from datetime import datetime
from tkinter import colorchooser, filedialog, ttk

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import ecran_led_noyau as noyau  # noqa: E402
from ecran_led_noyau import ErreurCore2  # noqa: E402

FOND = "#F4F6F8"
VERT = "#1B7F3B"
ROUGE = "#B3261E"
ORANGE = "#B26A00"
POLICE = ("Segoe UI", 11)
POLICE_BOUTON = ("Segoe UI", 12, "bold")

PALETTE = [
    "#FF0000", "#FF7F00", "#FFD400", "#FFFF00", "#7CFF00", "#00C800",
    "#00FFC8", "#00C8FF", "#0050FF", "#8A2BE2", "#FF00FF", "#FF69B4",
    "#FFFFFF", "#A0A0A0", "#8B5A2B", "#000000",
]

MODE_D_EMPLOI = """MODE D'EMPLOI

Le PC parle au Core2, et le Core2 parle à l'écran LED.
Le PC n'a pas besoin de Bluetooth.

1. Branchez le Core2 au PC avec son câble USB.
   Sans câble, le programme essaie le Wi-Fi.
   Si le nom ne marche pas, saisissez l'adresse du Core2
   dans la case prévue, puis appuyez sur Enregistrer.

2. En haut, deux lignes vous disent où en est la liaison :
   le Core2 (câble, Wi-Fi ou introuvable) et l'écran
   (connecté ou non). Le bouton Reconnecter relance la recherche.

3. Onglet Texte : écrivez un mot court, choisissez la couleur,
   puis Envoyer en image (4 lignes de 6 lettres au plus)
   ou Faire défiler pour un texte long.

4. Onglet Image : choisissez un fichier. Il est recadré au centre
   en carré puis réduit à 32 par 32 points.

5. Onglet Dessin : cliquez ou glissez sur la grille avec la souris.
   Gomme pour effacer un point, Tout effacer pour recommencer.

6. Onglet Horloge : l'heure du PC est envoyée une fois par minute.

7. Onglet Modes : demande au Core2 d'afficher lui-même
   l'horloge, la météo, le compagnon, ou d'éteindre l'écran.

8. Le curseur Luminosité règle l'éclairage de l'écran (0 à 100).
   Le bouton Chercher l'écran relance la recherche de l'écran
   par le Core2 si l'écran n'est pas connecté.

Une image identique à la précédente n'est pas renvoyée.
Les couleurs très sombres ne s'allument pas sur l'écran.
Si le câble est débranché, rien ne plante : rebranchez-le
et appuyez sur Reconnecter.
"""


class Application:
    def __init__(self, racine: tk.Tk, core: noyau.Core2 | None = None, reglages=None):
        self.racine = racine
        self.reglages = reglages or noyau.Reglages()
        self.core = core or noyau.Core2(self.reglages)
        self.toile = noyau.Toile()
        self.couleur_texte = str(self.reglages["couleur"])
        self.couleur_dessin = PALETTE[0]
        self.image_fichier = None
        self.horloge_active = False
        self._horloge_minute = None
        self._horloge_essai = 0.0
        self._apercu_photo = None
        self._derniere_lum_envoyee = None

        self.taches: queue.Queue = queue.Queue()
        self.retours: queue.Queue = queue.Queue()
        self.occupe = 0
        self._ferme = False
        threading.Thread(target=self._ouvrier, daemon=True).start()

        racine.title("Écran LED par le Core2")
        racine.configure(bg=FOND)
        racine.minsize(820, 640)
        self._style()
        self._construire()
        self.maj_etat()
        self._maj_apercu_onglet()
        self.racine.after(150, self._sonder_retours)
        self.racine.after(1000, self._tic_horloge)
        self.racine.after(10000, self._tic_etat)
        self.lancer(self.core.connecter, message="Recherche du Core2…")

    # ------------------------------------------------------------ tâches
    def _ouvrier(self):
        while True:
            tache = self.taches.get()
            if tache is None:
                return
            fonction, apres, message_ok = tache
            try:
                res = fonction()
                self.retours.put((apres, res, None, message_ok))
            except ErreurCore2 as e:
                self.retours.put((apres, None, str(e), None))
            except Exception as e:  # jamais de plantage
                self.retours.put((apres, None, f"Problème inattendu : {e}", None))

    def lancer(self, fonction, apres=None, message=None, message_ok=None):
        self.occupe += 1
        if message:
            self.dire(message, ORANGE)
        self.taches.put((fonction, apres, message_ok))

    def _sonder_retours(self):
        if self._ferme:
            return
        try:
            while True:
                apres, res, erreur, message_ok = self.retours.get_nowait()
                self.occupe = max(0, self.occupe - 1)
                if erreur:
                    self.dire(erreur, ROUGE)
                else:
                    if message_ok:
                        self.dire(message_ok, VERT)
                    elif self.occupe == 0 and self.statut.cget("fg") == ORANGE:
                        self.dire("Prêt.", VERT)
                    if apres:
                        apres(res)
                self.maj_etat()
        except queue.Empty:
            pass
        self.racine.after(150, self._sonder_retours)

    def _tic_etat(self):
        if self._ferme:
            return
        if self.occupe == 0:
            self.lancer(self._sonde)
        self.racine.after(10000, self._tic_etat)

    def _sonde(self):
        try:
            self.core.lire_etat()
        except ErreurCore2:
            pass  # l'indicateur affiche déjà « Core2 introuvable »

    # ------------------------------------------------------------ interface
    def _style(self):
        st = ttk.Style(self.racine)
        try:
            st.theme_use("clam")
        except tk.TclError:
            pass
        st.configure("TNotebook", background=FOND)
        st.configure("TNotebook.Tab", font=POLICE_BOUTON, padding=(14, 8))
        st.configure("TFrame", background=FOND)
        st.configure("TLabel", background=FOND, font=POLICE)

    def bouton(self, parent, texte, commande, **kw):
        return tk.Button(
            parent, text=texte, command=commande, font=POLICE_BOUTON,
            padx=14, pady=8, bg="#E3E8EE", activebackground="#CBD5E1", relief="raised", **kw,
        )

    def _construire(self):
        haut = tk.Frame(self.racine, bg=FOND)
        haut.pack(fill="x", padx=12, pady=(10, 4))
        textes = tk.Frame(haut, bg=FOND)
        textes.pack(side="left", fill="x", expand=True)
        self.lbl_liaison = tk.Label(textes, text="", font=("Segoe UI", 14, "bold"), bg=FOND, anchor="w")
        self.lbl_liaison.pack(fill="x")
        self.lbl_ecran = tk.Label(textes, text="", font=("Segoe UI", 12), bg=FOND, anchor="w")
        self.lbl_ecran.pack(fill="x")
        droite = tk.Frame(haut, bg=FOND)
        droite.pack(side="right")
        self.bouton(droite, "Reconnecter", self.reconnecter).pack(side="left", padx=4)
        self.bouton(droite, "Chercher l'écran", self.chercher).pack(side="left", padx=4)
        tk.Button(
            droite, text="?", command=self.aide, font=("Segoe UI", 14, "bold"),
            width=3, bg="#D6E4FF", activebackground="#B7CFFF",
        ).pack(side="left", padx=(8, 0))

        ligne_ip = tk.Frame(self.racine, bg=FOND)
        ligne_ip.pack(fill="x", padx=12, pady=2)
        tk.Label(ligne_ip, text="Adresse du Core2 pour le Wi-Fi (facultatif) :", font=POLICE, bg=FOND).pack(side="left")
        self.var_ip = tk.StringVar(value=str(self.reglages["ip"]))
        tk.Entry(ligne_ip, textvariable=self.var_ip, width=18, font=POLICE).pack(side="left", padx=6)
        self.bouton(ligne_ip, "Enregistrer", self.enregistrer_ip).pack(side="left")

        corps = tk.Frame(self.racine, bg=FOND)
        corps.pack(fill="both", expand=True, padx=12, pady=6)
        self.onglets = ttk.Notebook(corps)
        self.onglets.pack(side="left", fill="both", expand=True)
        self.onglets.bind("<<NotebookTabChanged>>", lambda e: self._maj_apercu_onglet())
        self._onglet_texte()
        self._onglet_image()
        self._onglet_dessin()
        self._onglet_horloge()
        self._onglet_modes()

        cote = tk.Frame(corps, bg=FOND)
        cote.pack(side="right", padx=(12, 0), anchor="n")
        tk.Label(cote, text="Aperçu agrandi", font=POLICE_BOUTON, bg=FOND).pack()
        self.cadre_apercu = tk.Canvas(cote, width=224, height=224, bg="#000000", highlightthickness=2,
                                      highlightbackground="#888888")
        self.cadre_apercu.pack(pady=4)
        self.lbl_apercu = tk.Label(cote, text="", font=POLICE, bg=FOND, wraplength=230, justify="left")
        self.lbl_apercu.pack()

        bas = tk.Frame(self.racine, bg=FOND)
        bas.pack(fill="x", padx=12, pady=(2, 4))
        tk.Label(bas, text="Luminosité :", font=POLICE_BOUTON, bg=FOND).pack(side="left")
        self.var_lum = tk.IntVar(value=int(self.reglages["luminosite"]))
        self.curseur = tk.Scale(bas, from_=0, to=100, orient="horizontal", length=380, variable=self.var_lum,
                                font=POLICE, bg=FOND, highlightthickness=0)
        self.curseur.pack(side="left", padx=8)
        self.curseur.bind("<ButtonRelease-1>", lambda e: self.envoyer_lum())
        self.bouton(bas, "Appliquer la luminosité", self.envoyer_lum).pack(side="left")

        self.statut = tk.Label(self.racine, text="", font=POLICE, bg=FOND, anchor="w", justify="left", wraplength=780)
        self.statut.pack(fill="x", padx=12, pady=(0, 10))

    def _onglet_texte(self):
        f = ttk.Frame(self.onglets, padding=12)
        self.onglets.add(f, text="Texte")
        tk.Label(f, text="Texte à afficher :", font=POLICE, bg=FOND).pack(anchor="w")
        self.var_texte = tk.StringVar(value=str(self.reglages["texte"]))
        e = tk.Entry(f, textvariable=self.var_texte, font=("Segoe UI", 14))
        e.pack(fill="x", pady=6)
        self.var_texte.trace_add("write", lambda *a: self._maj_apercu_onglet())
        ligne = tk.Frame(f, bg=FOND)
        ligne.pack(fill="x", pady=6)
        self.puce_texte = tk.Label(ligne, width=4, bg=self.couleur_texte, relief="sunken")
        self.puce_texte.pack(side="left", padx=(0, 8), ipady=8)
        self.bouton(ligne, "Choisir la couleur", self.choisir_couleur_texte).pack(side="left")
        self.bouton(f, "Envoyer en image", self.envoyer_texte_image).pack(fill="x", pady=(14, 4))
        self.bouton(f, "Faire défiler (texte long)", self.envoyer_texte_defilant).pack(fill="x", pady=4)
        tk.Label(f, text="Image : 4 lignes de 6 lettres environ.\nDéfiler : le Core2 fait défiler le texte.",
                 font=POLICE, bg=FOND, justify="left").pack(anchor="w", pady=8)

    def _onglet_image(self):
        f = ttk.Frame(self.onglets, padding=12)
        self.onglets.add(f, text="Image")
        self.bouton(f, "Choisir un fichier image", self.choisir_image).pack(fill="x", pady=6)
        self.lbl_fichier = tk.Label(f, text="Aucun fichier choisi.", font=POLICE, bg=FOND, wraplength=420,
                                    justify="left")
        self.lbl_fichier.pack(anchor="w", pady=6)
        self.bouton(f, "Envoyer l'image", self.envoyer_image_fichier).pack(fill="x", pady=(14, 4))
        tk.Label(f, text="L'image est recadrée au centre en carré,\npuis réduite à 32 par 32 points.",
                 font=POLICE, bg=FOND, justify="left").pack(anchor="w", pady=8)

    def _onglet_dessin(self):
        f = ttk.Frame(self.onglets, padding=8)
        self.onglets.add(f, text="Dessin")
        self.pas = 10
        self.grille = tk.Canvas(f, width=32 * self.pas, height=32 * self.pas, bg="#000000",
                                highlightthickness=1, highlightbackground="#888888", cursor="crosshair")
        self.grille.grid(row=0, column=0, rowspan=2, padx=(0, 10))
        self.cases = {}
        for y in range(32):
            for x in range(32):
                self.cases[(x, y)] = self.grille.create_rectangle(
                    x * self.pas, y * self.pas, (x + 1) * self.pas, (y + 1) * self.pas,
                    fill="#000000", outline="#1c1c1c")
        self.grille.bind("<Button-1>", self._peindre)
        self.grille.bind("<B1-Motion>", self._peindre)
        pal = tk.Frame(f, bg=FOND)
        pal.grid(row=0, column=1, sticky="n")
        tk.Label(pal, text="Couleurs :", font=POLICE, bg=FOND).grid(row=0, column=0, columnspan=4, sticky="w")
        for i, c in enumerate(PALETTE):
            tk.Button(pal, bg=c, activebackground=c, width=3, height=1,
                      command=lambda c=c: self.choisir_couleur_dessin(c)).grid(row=1 + i // 4, column=i % 4, padx=2, pady=2)
        self.puce_dessin = tk.Label(pal, text="Couleur active", bg=self.couleur_dessin, font=POLICE, relief="sunken")
        self.puce_dessin.grid(row=6, column=0, columnspan=4, sticky="ew", pady=6, ipady=4)
        act = tk.Frame(f, bg=FOND)
        act.grid(row=1, column=1, sticky="s")
        self.bouton(act, "Autre couleur", self.autre_couleur_dessin).pack(fill="x", pady=2)
        self.bouton(act, "Gomme", lambda: self.choisir_couleur_dessin("#000000")).pack(fill="x", pady=2)
        self.bouton(act, "Tout effacer", self.effacer_dessin).pack(fill="x", pady=2)
        self.bouton(act, "Envoyer le dessin", self.envoyer_dessin).pack(fill="x", pady=2)

    def _onglet_horloge(self):
        f = ttk.Frame(self.onglets, padding=12)
        self.onglets.add(f, text="Horloge")
        tk.Label(f, text="Envoie l'heure du PC à l'écran,\nune image par minute.", font=POLICE, bg=FOND,
                 justify="left").pack(anchor="w", pady=6)
        self.bouton(f, "Démarrer l'horloge du PC", self.demarrer_horloge).pack(fill="x", pady=4)
        self.bouton(f, "Arrêter l'horloge du PC", self.arreter_horloge).pack(fill="x", pady=4)
        self.lbl_horloge = tk.Label(f, text="Horloge arrêtée.", font=POLICE, bg=FOND)
        self.lbl_horloge.pack(anchor="w", pady=8)

    def _onglet_modes(self):
        f = ttk.Frame(self.onglets, padding=12)
        self.onglets.add(f, text="Modes")
        tk.Label(f, text="Le Core2 affiche lui-même :", font=POLICE, bg=FOND).pack(anchor="w", pady=6)
        for texte, mode in (("Horloge du Core2", "horloge"), ("Météo", "meteo"),
                            ("Compagnon", "compagnon"), ("Éteindre l'écran", "eteint")):
            self.bouton(f, texte, lambda m=mode, t=texte: self.choisir_mode(m, t)).pack(fill="x", pady=4)

    # ------------------------------------------------------------ état / aperçu
    def dire(self, texte: str, couleur: str = "#222222"):
        self.statut.config(text=texte, fg=couleur)

    def maj_etat(self):
        c = self.core
        couleur = ROUGE if c.type_liaison is None else VERT
        self.lbl_liaison.config(text=c.texte_liaison(), fg=couleur)
        ok = c.type_liaison is not None and c.etat_ecran.get("connecte")
        self.lbl_ecran.config(text=c.texte_ecran(), fg=VERT if ok else (ROUGE if c.type_liaison else "#555555"))

    def afficher_apercu(self, img, legende=""):
        grand = img.resize((224, 224), noyau.Image.NEAREST)
        donnees = base64.b64encode(noyau.png_octets(grand))
        self._apercu_photo = tk.PhotoImage(data=donnees)
        self.cadre_apercu.delete("all")
        self.cadre_apercu.create_image(0, 0, image=self._apercu_photo, anchor="nw")
        self.lbl_apercu.config(text=legende)

    def _onglet_courant(self) -> str:
        return self.onglets.tab(self.onglets.select(), "text")

    def _maj_apercu_onglet(self):
        if not hasattr(self, "cadre_apercu"):
            return
        nom = self._onglet_courant()
        if nom == "Texte":
            self.afficher_apercu(noyau.rendu_texte(self.var_texte.get(), noyau.couleur_depuis_hex(self.couleur_texte)),
                                 "Ce qui sera envoyé en image.")
        elif nom == "Image" and self.image_fichier is not None:
            self.afficher_apercu(self.image_fichier, "Image réduite à 32 par 32.")
        elif nom == "Dessin":
            self.afficher_apercu(self.toile.image(), "Votre dessin.")
        elif nom == "Horloge":
            self.afficher_apercu(noyau.rendu_horloge(), "Heure du PC.")
        else:
            self.afficher_apercu(noyau.Image.new("RGB", (32, 32)), "")

    # ------------------------------------------------------------ actions : liaison
    def reconnecter(self):
        self.lancer(self.core.connecter, message="Recherche du Core2…")

    def enregistrer_ip(self):
        self.reglages["ip"] = self.var_ip.get().strip()
        ok = self.reglages.enregistrer()
        self.dire("Adresse enregistrée." if ok else "Impossible d'enregistrer les réglages.", VERT if ok else ROUGE)
        self.reconnecter()

    def chercher(self):
        self.lancer(self.core.chercher, message="Recherche de l'écran par le Core2…",
                    message_ok="Recherche de l'écran lancée.")

    def envoyer_lum(self):
        n = int(self.var_lum.get())
        self.reglages["luminosite"] = n
        self.reglages.enregistrer()
        self.lancer(lambda: self.core.luminosite(n), message_ok=f"Luminosité réglée à {n}.")

    def choisir_mode(self, mode, texte):
        self._arreter_horloge_silencieux()
        self.lancer(lambda: self.core.mode(mode), message_ok=f"Mode « {texte} » demandé au Core2.")

    # ------------------------------------------------------------ actions : envoi
    def _envoyer(self, img, legende):
        self._arreter_horloge_silencieux()
        self.afficher_apercu(img, legende)

        def apres(envoye):
            if not envoye:
                self.dire("Image identique à la précédente : rien renvoyé.", ORANGE)

        self.lancer(lambda: self.core.envoyer_image(img), apres=apres, message="Envoi en cours…",
                    message_ok="Image envoyée.")

    def choisir_couleur_texte(self):
        res = colorchooser.askcolor(color=self.couleur_texte, title="Couleur du texte")
        if res and res[1]:
            self.couleur_texte = res[1]
            self.puce_texte.config(bg=self.couleur_texte)
            self.reglages["couleur"] = self.couleur_texte
            self.reglages.enregistrer()
            self._maj_apercu_onglet()

    def envoyer_texte_image(self):
        t = self.var_texte.get()
        if not t.strip():
            self.dire("Écrivez d'abord un texte.", ROUGE)
            return
        if not noyau.texte_tient(t):
            self.dire("Texte trop long pour une image : utilisez « Faire défiler ».", ROUGE)
            return
        self.reglages["texte"] = t
        self.reglages.enregistrer()
        self._envoyer(noyau.rendu_texte(t, noyau.couleur_depuis_hex(self.couleur_texte)), "Texte envoyé en image.")

    def envoyer_texte_defilant(self):
        t = self.var_texte.get()
        if not t.strip():
            self.dire("Écrivez d'abord un texte.", ROUGE)
            return
        self._arreter_horloge_silencieux()
        c = noyau.couleur_depuis_hex(self.couleur_texte)
        self.lancer(lambda: self.core.texte_defilant(t, c), message_ok="Texte défilant envoyé.")

    def choisir_image(self):
        chemin = filedialog.askopenfilename(
            title="Choisir une image",
            filetypes=[("Images", "*.png *.jpg *.jpeg *.gif *.bmp *.webp"), ("Tous les fichiers", "*.*")])
        if not chemin:
            return
        try:
            self.image_fichier = noyau.ouvrir_image(chemin)
        except ErreurCore2 as e:
            self.dire(str(e), ROUGE)
            return
        self.lbl_fichier.config(text=os.path.basename(chemin))
        self._maj_apercu_onglet()

    def envoyer_image_fichier(self):
        if self.image_fichier is None:
            self.dire("Choisissez d'abord un fichier image.", ROUGE)
            return
        self._envoyer(self.image_fichier, "Image envoyée.")

    # dessin
    def choisir_couleur_dessin(self, c):
        self.couleur_dessin = c
        self.puce_dessin.config(bg=c, fg="#FFFFFF" if c == "#000000" else "#000000")

    def autre_couleur_dessin(self):
        res = colorchooser.askcolor(color=self.couleur_dessin, title="Couleur du dessin")
        if res and res[1]:
            self.choisir_couleur_dessin(res[1])

    def _peindre(self, ev):
        x, y = ev.x // self.pas, ev.y // self.pas
        c = noyau.couleur_depuis_hex(self.couleur_dessin)
        if self.toile.poser(x, y, c):
            self.grille.itemconfig(self.cases[(x, y)], fill=self.couleur_dessin)
            self._maj_apercu_onglet()

    def effacer_dessin(self):
        self.toile.effacer()
        for id_ in self.cases.values():
            self.grille.itemconfig(id_, fill="#000000")
        self._maj_apercu_onglet()

    def envoyer_dessin(self):
        self._envoyer(self.toile.image(), "Dessin envoyé.")

    # horloge
    def demarrer_horloge(self):
        self.horloge_active = True
        self._horloge_minute = None
        self._horloge_essai = 0.0
        self.lbl_horloge.config(text="Horloge du PC en marche.")
        self._maj_apercu_onglet()

    def arreter_horloge(self):
        self._arreter_horloge_silencieux()
        self.dire("Horloge arrêtée.", "#222222")

    def _arreter_horloge_silencieux(self):
        self.horloge_active = False
        self._horloge_minute = None
        if hasattr(self, "lbl_horloge"):
            self.lbl_horloge.config(text="Horloge arrêtée.")

    def _tic_horloge(self):
        if self._ferme:
            return
        if self.horloge_active:
            m = datetime.now()
            cle = (m.hour, m.minute)
            if cle != self._horloge_minute and time.monotonic() - self._horloge_essai > 10:
                self._horloge_essai = time.monotonic()
                img = noyau.rendu_horloge(m)
                self.afficher_apercu(img, f"Heure envoyée : {m.hour:02d}:{m.minute:02d}")

                def apres(_):
                    self._horloge_minute = cle

                self.lancer(lambda: self.core.envoyer_image(img), apres=apres)
        self.racine.after(1000, self._tic_horloge)

    # aide
    def aide(self):
        fen = tk.Toplevel(self.racine)
        fen.title("Mode d'emploi")
        fen.configure(bg=FOND)
        zone = tk.Text(fen, width=66, height=32, font=("Segoe UI", 11), wrap="word", padx=10, pady=10)
        zone.insert("1.0", MODE_D_EMPLOI)
        zone.config(state="disabled")
        zone.pack(fill="both", expand=True, padx=8, pady=8)
        self.bouton(fen, "Fermer", fen.destroy).pack(pady=(0, 8))
        return fen

    def fermer(self):
        self._ferme = True
        self.taches.put(None)
        self.racine.destroy()


def principal():
    racine = tk.Tk()
    app = Application(racine)
    racine.protocol("WM_DELETE_WINDOW", app.fermer)
    racine.mainloop()


if __name__ == "__main__":
    principal()
