"""Test de toutes les pages dans un navigateur mobile simulé, avec un FAUX Bluetooth (écran simulé qui vérifie les trames) et un faux Core2.
Usage (après « node tools/build-app.mjs ») : python3 -I tools/test-navigateur.py [dossier-captures]"""
import sys, os, io, json, threading, http.server, functools, time, zlib, struct
from playwright.sync_api import sync_playwright
from PIL import Image
RACINE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = sys.argv[1] if len(sys.argv) > 1 else "/tmp/captures-ecran"
os.makedirs(OUT, exist_ok=True)
h = functools.partial(http.server.SimpleHTTPRequestHandler, directory=os.path.join(RACINE, "dist/apk"))
h.log_message = lambda *a, **k: None
srv = http.server.ThreadingHTTPServer(("127.0.0.1", 8766), h)
threading.Thread(target=srv.serve_forever, daemon=True).start()

FAUX = r"""
(() => {
  const P = window.__panel = { poignees: 0, images: [], lum: [], ecritures: 0, sansReponse: 0, avecReponse: 0, init: 0, scans: 0, connects: 0, deconnecte: 0, tampon: [], attendu: 0, tailleMax: 0, erreurFormat: [], ecranTrouve: true, echecConnexion: false, exit: 0, spoken: [], maj: [] };
  const ecouteurs = {}; let n = 0;
  const emet = (cle, d) => (ecouteurs[cle] || []).forEach((f) => f(d));
  const hex2 = (s) => Uint8Array.from((s.match(/../g) || []).map((x) => parseInt(x, 16)));
  const h2 = (d) => Array.from(d, (b) => b.toString(16).padStart(2, "0")).join("");
  const notif = (x) => setTimeout(() => emet("notification|AA:BB:CC:DD:EE:FF|0000fa00-0000-1000-8000-00805f9b34fb|0000fa03-0000-1000-8000-00805f9b34fb", { value: x }), 5);
  function crc32(d) { let c, t = crc32.t; if (!t) { t = crc32.t = []; for (let i = 0; i < 256; i++) { c = i; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[i] = c >>> 0; } } c = 0xffffffff; for (const b of d) c = t[(c ^ b) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; }
  function ecrire(d, resp) {
    P.ecritures++; resp ? P.avecReponse++ : P.sansReponse++; P.tailleMax = Math.max(P.tailleMax, d.length);
    const x = h2(d);
    if (x === "080001800e063200") { P.poignees++; notif("0c000180810000"); return; }
    if (x === "04000580") { notif("0800058001000000"); return; }
    if (x.startsWith("05000480")) { P.lum.push(d[4]); notif("0500048001"); return; }
    for (const b of d) P.tampon.push(b);
    if (!P.attendu && P.tampon.length >= 2) P.attendu = P.tampon[0] | (P.tampon[1] << 8);
    if (P.attendu && P.tampon.length >= P.attendu) {
      const t = Uint8Array.from(P.tampon); P.tampon = []; const att = P.attendu; P.attendu = 0;
      const dv = new DataView(t.buffer), png = t.subarray(15), err = [];
      if (t.length !== att) err.push("longueur");
      if (t[2] !== 2) err.push("type"); if (dv.getUint32(5, true) !== png.length) err.push("taille png"); if (dv.getUint32(9, true) !== crc32(png)) err.push("crc");
      if (t[13] !== 0 || t[14] !== 0x65) err.push("emplacement");
      const pv = new DataView(png.buffer, png.byteOffset); if (pv.getUint32(16) !== 32 || pv.getUint32(20) !== 32 || png[24] !== 8 || png[25] !== 2) err.push("ihdr");
      if (err.length) P.erreurFormat.push(err.join(","));
      P.images.push(Array.from(png)); notif("0500020003");
    }
  }
  P.couper = () => emet("disconnected|AA:BB:CC:DD:EE:FF", null);
  const bt = {
    initialize: () => { P.init++; return {}; }, isEnabled: () => ({ value: true }), requestEnable: () => ({}),
    requestLEScan: () => { P.scans++; if (P.ecranTrouve) setTimeout(() => emet("onScanResult", { device: { deviceId: "AA:BB:CC:DD:EE:FF", name: "LED_BLE_1A2B3C4D" }, localName: "LED_BLE_1A2B3C4D", rssi: -52 }), 300); return {}; },
    stopLEScan: () => ({}),
    connect: async () => { P.connects++; await new Promise((r) => setTimeout(r, 150)); if (P.echecConnexion) throw new Error("Connexion impossible (simulée)"); return {}; },
    disconnect: () => { P.deconnecte++; return {}; },
    getServices: () => ({ services: [{ uuid: "0000fa00-0000-1000-8000-00805f9b34fb", characteristics: [{ uuid: "0000fa02-0000-1000-8000-00805f9b34fb" }, { uuid: "0000fa03-0000-1000-8000-00805f9b34fb" }] }] }),
    getMtu: () => ({ value: 512 }), startNotifications: () => ({}),
    writeWithoutResponse: (o) => { ecrire(hex2(o.value), false); return {}; }, write: (o) => { ecrire(hex2(o.value), true); return {}; },
  };
  const upd = {
    download: async (o) => { P.maj.push("download " + o.url); for (const p of [10, 50, 100]) { await new Promise((r) => setTimeout(r, 120)); emet("download", { percent: p }); } return { id: "b1", version: o.version }; },
    set: () => { P.maj.push("set"); return {}; }, notifyAppReady: () => ({}), current: () => ({ bundle: { version: "builtin" } }),
  };
  window.Capacitor = {
    PluginHeaders: [{ name: "BluetoothLe" }, { name: "App" }, { name: "CapacitorUpdater" }], isPluginAvailable: () => true,
    nativePromise: async (plugin, methode, o) => {
      if (plugin === "BluetoothLe" && bt[methode]) return bt[methode](o || {});
      if (plugin === "CapacitorUpdater" && upd[methode]) return upd[methode](o || {});
      if (plugin === "App") { if (methode === "exitApp") { P.exit++; return {}; } if (methode === "getInfo") return { version: "1.5" }; }
      if (methode === "removeListener") return {};
      throw new Error("module inconnu " + plugin + "." + methode);
    },
    nativeCallback: (plugin, methode, o, cb) => { const k = o.eventName; (ecouteurs[k] = ecouteurs[k] || []).push(cb); return "id" + (++n); },
  };
  // voix françaises simulées
  const voix = [{ name: "Voix A", lang: "fr-FR" }, { name: "Voix B", lang: "fr-CA" }, { name: "Voix C", lang: "fr-FR" }, { name: "English", lang: "en-US" }];
  Object.defineProperty(window, "speechSynthesis", { value: { getVoices: () => voix, speak: (u) => P.spoken.push(u.text + "|" + (u.voice ? u.voice.name : "")), cancel() {}, addEventListener() {} }, configurable: true });
  window.SpeechSynthesisUtterance = function (t) { this.text = t; };
})();
"""

erreurs, echecs, rapport = [], [], []
def verifie(cond, msg):
    if not cond: echecs.append(msg); print("  DÉFAUT :", msg)
    return cond

CONTROLE = r"""() => {
  const W = window.innerWidth, res = [];
  const de = document.documentElement;
  if (de.scrollWidth > W + 1 || document.body.scrollWidth > W + 1) res.push("défilement horizontal " + de.scrollWidth + ">" + W);
  for (const el of document.querySelectorAll("body *")) {
    const r = el.getBoundingClientRect(), cs = getComputedStyle(el);
    if (r.width === 0 || r.height === 0 || cs.visibility === "hidden" || cs.display === "none") continue;
    if (el.closest(".avis:not(.is-on)")) continue;
    if (el.tagName === "OPTION" || el.tagName === "SCRIPT" || el.tagName === "STYLE") continue;
    if (r.left < -0.5 || r.right > W + 0.5) res.push("déborde (" + el.tagName + "." + el.className + " " + Math.round(r.left) + ".." + Math.round(r.right) + ") : " + (el.textContent || "").slice(0, 30));
  }
  const hd = document.querySelector(".haut"); if (hd) { const r = hd.getBoundingClientRect(); if (r.top < -0.5 || r.bottom > innerHeight) res.push("barre du haut cachée"); }
  const modal = document.querySelector(".voile .fenetre__pied"); if (modal) { const r = modal.getBoundingClientRect(); if (r.bottom > innerHeight + 0.5 || r.top < 0) res.push("boutons de la fenêtre hors écran"); }
  return res;
}"""
CLIQUABLES = r"""() => {
  const res = [], zone = document.querySelector(".voile .fenetre__corps") || document.querySelector(".corps");
  const els = [...document.querySelectorAll("button, select, textarea, input:not([hidden]), label[for]")].filter((e) => { const r = e.getBoundingClientRect(); return r.width > 0 && r.height > 0 && !e.closest(".pilule") && e.className !== "pilule" && getComputedStyle(e).visibility !== "hidden"; });
  for (const e of els) {
    if (e.closest(".voile") !== null && !document.querySelector(".voile").contains(e)) continue;
    if (document.querySelector(".voile") && !e.closest(".voile")) continue; // une fenêtre est ouverte : on ne teste que ses boutons
    e.scrollIntoView({ block: "center" });
    const r = e.getBoundingClientRect(), x = Math.min(Math.max(r.left + r.width / 2, 1), innerWidth - 1), y = Math.min(Math.max(r.top + r.height / 2, 1), innerHeight - 1);
    const t = document.elementFromPoint(x, y);
    if (!(t === e || e.contains(t) || (t && t.contains && t.closest("label") === e) || (e.id && t && t.closest && t.closest("label[for=" + e.id + "]")))) res.push("non cliquable : " + e.tagName + " " + (e.textContent || e.getAttribute("aria-label") || e.className).slice(0, 30) + " couvert par " + (t ? t.tagName + "." + t.className : "rien"));
    if (r.height < 30 && e.tagName === "BUTTON") res.push("bouton trop petit : " + (e.textContent || "").slice(0, 20));
  }
  return res;
}"""

def controler(page, nom, vp):
    for m in page.evaluate(CONTROLE): verifie(False, f"[{vp}] {nom} : {m}")
    for m in page.evaluate(CLIQUABLES): verifie(False, f"[{vp}] {nom} : {m}")
    page.screenshot(path=f"{OUT}/{vp}-{nom.replace(' ', '-').replace('/', '-')}.png")

PIX = lambda im: [im.getpixel((x, y)) for y in range(32) for x in range(32)]
def png_ok(octets, nom):
    try:
        im = Image.open(io.BytesIO(bytes(octets))); im.load()
        return verifie(im.size == (32, 32) and im.mode == "RGB", f"{nom} : PNG {im.size} {im.mode}") and im
    except Exception as e:
        verifie(False, f"{nom} : PNG illisible {e}"); return None

def une_session(p, largeur, hauteur):
    vp = f"{largeur}x{hauteur}"; print("=== écran", vp)
    b = p.chromium.launch(executable_path="/usr/bin/google-chrome", headless=True, args=["--no-sandbox"])
    ctx = b.new_context(viewport={"width": largeur, "height": hauteur}, device_scale_factor=2, is_mobile=True, has_touch=True, locale="fr-FR", user_agent="Mozilla/5.0 (Linux; Android 13; Pixel) AppleWebKit/537.36 Chrome/120 Mobile Safari/537.36")
    ctx.add_init_script(FAUX)
    etat_maj = {"version": 5}; core = {"posts": [], "cmds": [], "etat": {"connecte": True, "nom": "LED_BLE_1A2B3C4D", "mode": "compagnon", "lum": 70, "images": 12, "erreurs": 0}}
    def raw(route):
        u = route.request.url
        if "derniere.json" in u: route.fulfill(status=200, content_type="application/json", body=json.dumps({"version": etat_maj["version"], "sha256": "ab" * 32, "taille": 150000}))
        elif "nouveautes.json" in u: route.fulfill(status=200, content_type="application/json", body=json.dumps([{"version": 5, "titre": "Test de mise à jour", "points": ["Premier changement", "Deuxième changement"]}]))
        else: route.fulfill(status=404, body="")
    ctx.route("**/raw.githubusercontent.com/**", raw)
    def c2(route):
        r = route.request; cors = {"Access-Control-Allow-Origin": "*", "Access-Control-Allow-Headers": "*"}
        if r.method == "OPTIONS": route.fulfill(status=204, headers=cors); return
        if r.url.endswith("/api/led/etat"): route.fulfill(status=200, content_type="application/json", headers=cors, body=json.dumps(core["etat"]))
        elif r.url.endswith("/api/led/png"): core["posts"].append(r.post_data_buffer); route.fulfill(status=200, content_type="application/json", headers=cors, body='{"ok":true}')
        elif "/api/led/cmd" in r.url: core["cmds"].append(r.url.split("/api/led/cmd")[1]); route.fulfill(status=200, content_type="application/json", headers=cors, body='{"ok":true}')
        else: route.fulfill(status=404, body="")
    ctx.route("http://core2-francais.local/**", c2)
    page = ctx.new_page(); page.set_default_timeout(15000)
    page.on("pageerror", lambda e: erreurs.append((vp, "page", str(e))))
    page.on("console", lambda m: erreurs.append((vp, "console", m.text)) if m.type == "error" else None)
    P = lambda: page.evaluate("window.__panel")
    def attend_images(n, ms=8000):
        t = time.time()
        while time.time() - t < ms / 1000:
            if len(page.evaluate("window.__panel.images")) >= n: return True
            page.wait_for_timeout(100)
        return False
    def nb_images(): return page.evaluate("window.__panel.images.length")
    def retour_accueil(nom):
        page.go_back(); page.wait_for_timeout(300)
        verifie(page.locator("h1", has_text="Écran LED").count() > 0, f"[{vp}] flèche retour depuis {nom} ne revient pas à l'accueil")

    page.goto("http://127.0.0.1:8766/index.html"); page.wait_for_timeout(800)
    # --- premier lancement
    verifie(page.get_by_role("button", name="Commencer").count() == 1, "écran de bienvenue absent"); controler(page, "bienvenue", vp)
    page.get_by_role("button", name="Commencer").click(); page.wait_for_timeout(800)
    verifie(page.evaluate("window.__panel.init") == 1, "accès Bluetooth non demandés au premier lancement")
    # --- mise à jour sur place (fenêtre ouverte toute seule)
    page.wait_for_selector(".maj-modal"); verifie("Premier changement" in page.inner_text(".maj-modal"), "liste des changements absente"); controler(page, "maj-propose", vp)
    page.get_by_role("button", name="Mettre à jour").click(); page.wait_for_selector("text=C'est prêt", timeout=8000); controler(page, "maj-pret", vp)
    verifie(page.get_by_role("button", name="Redémarrer").count() == 1, "bouton Redémarrer absent")
    page.get_by_role("button", name="Redémarrer").click(); page.wait_for_timeout(300)
    maj = page.evaluate("window.__panel.maj"); verifie(any("ecran-led-maj/appli/web-5.zip" in x for x in maj) and "set" in maj, f"mise à jour : appels {maj}")
    etat_maj["version"] = 0; page.reload(); page.wait_for_timeout(1000)  # la page redémarre : on repart avec « à jour »
    verifie(page.locator(".maj-modal").count() == 0, "fenêtre de mise à jour encore ouverte alors que tout est à jour")
    # --- accueil + connexion automatique en cascade (Bluetooth direct)
    controler(page, "accueil-deconnecte", vp)
    verifie("Déconnecté" in page.inner_text(".puce"), "état « Déconnecté » absent en haut")
    page.get_by_role("button", name="Connecter l'écran").click()
    page.wait_for_function("document.querySelector('.puce') && document.querySelector('.puce').textContent.includes('Bluetooth direct')", timeout=15000)
    verifie(True, ""); controler(page, "accueil-connecte", vp)
    verifie(any("Écran connecté" in s for s in page.evaluate("window.__panel.spoken")), "annonce vocale « Écran connecté » absente")
    verifie(page.evaluate("window.__panel.poignees") == 1, "poignée de main non faite une fois")
    # --- flèche retour : depuis l'accueil -> fenêtre « Quitter ? »
    # --- pages
    def ouvre(nom):
        page.locator(".mode", has_text=nom).first.click(); page.wait_for_timeout(300)
        verifie(page.locator("h1", has_text=nom).count() > 0, f"[{vp}] page {nom} ne s'ouvre pas")
    # Texte
    ouvre("Texte"); controler(page, "texte", vp)
    n0 = nb_images(); page.fill("textarea", "Bonjour"); page.get_by_role("button", name="Afficher sur l'écran").click(); verifie(attend_images(n0 + 1), "Texte : aucune image reçue par l'écran")
    n1 = nb_images(); page.get_by_role("button", name="Afficher sur l'écran").click(); page.wait_for_timeout(1500); verifie(nb_images() == n1, "Texte : une image identique a été renvoyée")
    im = png_ok(page.evaluate("window.__panel.images")[-1], "Texte"); verifie(im and any(px != (0, 0, 0) for px in PIX(im)), "Texte : image noire")
    page.get_by_role("button", name="Défilant").click(); page.get_by_role("button", name="Faire défiler sur l'écran").click(); n2 = nb_images(); controler(page, "texte-defilant", vp)
    page.wait_for_timeout(3400); gagne = nb_images() - n2; verifie(2 <= gagne <= 8, f"Texte défilant : {gagne} images en 3,4 s (attendu 2 à 8, ≤ 2/s)")
    page.get_by_role("button", name="Arrêter le défilement").click(); page.get_by_role("button", name="Grand").click(); page.wait_for_timeout(200); controler(page, "texte-grand", vp)
    page.fill("textarea", "Un texte vraiment très très long pour tester le débordement de la ligne sans espace: Anticonstitutionnellement"); page.wait_for_timeout(200); controler(page, "texte-long", vp)
    retour_accueil("Texte")
    # Dessin
    ouvre("Dessin"); controler(page, "dessin", vp)
    n0 = nb_images(); page.locator("canvas.grille-dessin").scroll_into_view_if_needed(); page.evaluate("document.querySelector('.corps').scrollTo(0,0)"); box = page.locator("canvas.grille-dessin").bounding_box()
    page.mouse.move(box["x"] + 20, box["y"] + 20); page.mouse.down(); page.mouse.move(box["x"] + box["width"] - 30, box["y"] + box["height"] / 2, steps=8); page.mouse.up()
    verifie(attend_images(n0 + 1), "Dessin : aucune image envoyée après le trait")
    im = png_ok(page.evaluate("window.__panel.images")[-1], "Dessin"); verifie(im and any(px != (0, 0, 0) for px in PIX(im)), "Dessin : image noire")
    page.get_by_role("button", name="Remplir").click(); page.mouse.click(box["x"] + 10, box["y"] + box["height"] - 10); page.wait_for_timeout(1500)
    im = png_ok(page.evaluate("window.__panel.images")[-1], "Dessin rempli"); verifie(im and im.getpixel((2, 29)) != (0, 0, 0), "Dessin : le remplissage n'a rien rempli")
    page.get_by_role("button", name="Annuler").click(); page.wait_for_timeout(1200)
    page.get_by_role("button", name="Enregistrer", exact=True).click(); page.wait_for_selector(".voile"); controler(page, "dessin-enregistrer", vp)
    page.locator(".voile input[type=text]").fill("Mon essai"); page.locator(".voile").get_by_role("button", name="Enregistrer").click(); page.wait_for_timeout(300)
    page.get_by_role("button", name="Mes dessins").click(); page.wait_for_selector(".voile"); verifie("Mon essai" in page.inner_text(".voile"), "Dessin : le dessin enregistré n'est pas dans la liste"); controler(page, "dessin-liste", vp)
    page.locator(".voile").get_by_role("button", name="Ouvrir").click(); page.wait_for_timeout(300)
    page.get_by_role("button", name="Tout effacer").click(); page.wait_for_timeout(1200)
    page.get_by_role("button", name="Mes dessins").click(); page.locator(".voile").get_by_role("button", name="Supprimer").click(); verifie("aucun dessin" in page.inner_text(".voile"), "Dessin : suppression sans effet"); page.locator(".voile").get_by_role("button", name="Fermer").click()
    retour_accueil("Dessin")
    # Image
    ouvre("Image"); controler(page, "image-vide", vp)
    g = Image.new("RGB", (200, 120)); g.putdata([(x, y * 2, 255 - x) for y in range(120) for x in range(200)]); g.save(f"{OUT}/essai.png")
    page.set_input_files("#choix-photo", f"{OUT}/essai.png"); page.wait_for_timeout(600); page.locator("input[type=range]").fill("2"); page.wait_for_timeout(200); controler(page, "image-chargee", vp)
    n0 = nb_images(); page.get_by_role("button", name="Afficher sur l'écran").click(); verifie(attend_images(n0 + 1), "Image : aucune image envoyée")
    im = png_ok(page.evaluate("window.__panel.images")[-1], "Image"); verifie(im and len(set(PIX(im))) > 100, "Image : la photo n'est pas rendue en dégradé")
    retour_accueil("Image")
    # Horloge
    ouvre("Horloge"); controler(page, "horloge", vp); n0 = nb_images()
    page.get_by_role("button", name="Afficher l'heure").click(); verifie(attend_images(n0 + 1), "Horloge : aucune image"); png_ok(page.evaluate("window.__panel.images")[-1], "Horloge")
    page.get_by_role("button", name="Demander l'horloge au Core2").click(); page.wait_for_timeout(500); verifie(any("mode=horloge" in c for c in core["cmds"]), "Horloge : commande au Core2 non envoyée")
    page.get_by_role("button", name="Arrêter l'horloge").click(); retour_accueil("Horloge")
    # Animations
    ouvre("Animations"); controler(page, "animations", vp)
    for nom in ["Feu", "Coeur qui bat", "Pluie", "Vague", "Étoiles", "Arc-en-ciel"]:
        n0 = nb_images(); page.get_by_role("button", name=nom, exact=True).click(); page.wait_for_timeout(2600); gagne = nb_images() - n0
        verifie(1 <= gagne <= 6, f"Animation {nom} : {gagne} images en 2,6 s (≤ 2/s attendu, jamais 0)"); png_ok(page.evaluate("window.__panel.images")[-1], "Animation " + nom)
    controler(page, "animations-en-cours", vp); page.get_by_role("button", name="Arrêter l'animation").click(); n0 = nb_images(); page.wait_for_timeout(1500); verifie(nb_images() - n0 <= 1, "Animation : continue d'envoyer après Arrêter")
    retour_accueil("Animations")
    # Compagnon
    ouvre("Compagnon"); page.wait_for_timeout(500); controler(page, "compagnon", vp); verifie("Core2 trouvé : oui" in page.inner_text(".etat"), "Compagnon : état du Core2 non lu")
    page.get_by_role("button", name="Mode compagnon", exact=True).click(); page.wait_for_timeout(400); verifie(any("mode=compagnon" in c for c in core["cmds"]), "Compagnon : commande non envoyée")
    retour_accueil("Compagnon")
    # Luminosité
    ouvre("Luminosité"); controler(page, "luminosite", vp); page.get_by_role("button", name="Maximum").click(); page.wait_for_timeout(1500)
    verifie(100 in page.evaluate("window.__panel.lum"), f"Luminosité : 100 non envoyé ({page.evaluate('window.__panel.lum')})"); retour_accueil("Luminosité")
    # Réglages (voix, liaison, adresse)
    ouvre("Réglages"); controler(page, "reglages", vp)
    page.get_by_role("button", name="Voix suivante").click(); page.wait_for_timeout(200); verifie("Voix 2 sur 3" in page.inner_text(".gros-msg"), "Réglages : voix suivante non affichée")
    verifie(any(s.endswith("|Voix B") for s in page.evaluate("window.__panel.spoken")), "Réglages : voix B non entendue en faisant défiler")
    page.get_by_role("button", name="Valider cette voix").click(); page.wait_for_timeout(200); verifie("Voix choisie : Voix B" in page.inner_text(".corps"), "Réglages : voix non validée")
    page.locator("input[placeholder^='ex.']").fill("192.168.1.77"); page.get_by_role("button", name="Tester le Core2").click(); page.wait_for_timeout(600)
    verifie("répond" in page.inner_text(".corps"), "Réglages : test du Core2 sans résultat"); controler(page, "reglages-bas", vp)
    page.get_by_role("button", name="Vérifier maintenant").click(); page.wait_for_timeout(1000); verifie("dernière version" in page.inner_text(".corps"), "Mises à jour : résultat de « Vérifier maintenant » absent")
    page.evaluate("document.querySelector('.corps').scrollTo(0, 99999)"); controler(page, "reglages-fin", vp)
    retour_accueil("Réglages")
    # Mises à jour
    ouvre("Mises à jour"); controler(page, "mises-a-jour", vp); retour_accueil("Mises à jour")
    # Connexion (via la puce du haut)
    page.locator(".puce").click(); page.wait_for_timeout(300); verifie(page.locator("h1", has_text="Connexion").count() > 0, "Connexion : la puce du haut n'ouvre pas la page"); controler(page, "connexion", vp)
    page.get_by_role("button", name="Chercher les écrans").click(); page.wait_for_selector("text=LED_BLE_1A2B3C4D", timeout=8000); controler(page, "connexion-liste", vp); page.wait_for_timeout(2500)
    retour_accueil("Connexion")
    # Signaler une erreur (« ? » sur chaque page)
    page.locator(".pilule").click(); page.wait_for_selector(".voile"); controler(page, "signaler", vp)
    verifie(page.locator(".voile").get_by_role("button", name="Écrire le courriel").count() == 1, "« ? » : bouton courriel absent"); page.locator(".voile").get_by_role("button", name="Annuler").click()
    # coupure Bluetooth -> reconnexion automatique
    page.evaluate("window.__panel.couper()"); page.wait_for_timeout(600); verifie("Déconnecté" in page.inner_text(".puce"), "coupure : état non mis à jour")
    page.wait_for_function("document.querySelector('.puce').textContent.includes('Bluetooth direct')", timeout=15000); verifie(True, "")
    # écran noir + état d'erreurs de format côté faux écran
    pf = page.evaluate("window.__panel")
    verifie(not pf["erreurFormat"], f"trames mal formées vues par le faux écran : {pf['erreurFormat'][:3]}"); verifie(pf["tailleMax"] <= 509, f"écriture trop grosse : {pf['tailleMax']}")
    verifie(pf["avecReponse"] == 0, "des écritures AVEC réponse alors que tout allait bien"); rapport.append(f"{vp} : {len(pf['images'])} images reçues, {pf['poignees']} poignées de main, plus grosse écriture {pf['tailleMax']} octets")
    # flèche retour sur l'accueil -> Quitter ?
    page.go_back(); page.wait_for_timeout(400); verifie(page.locator(".voile", has_text="Quitter").count() == 1, "retour sur l'accueil : pas de fenêtre « Quitter ? »"); controler(page, "quitter", vp)
    page.get_by_role("button", name="Quitter").click(); page.wait_for_timeout(300); verifie(page.evaluate("window.__panel.exit") == 1, "bouton Quitter sans effet")
    ctx.close()
    # --- 2e contexte : le Bluetooth ne marche pas -> cascade vers le Core2
    ctx2 = b.new_context(viewport={"width": largeur, "height": hauteur}, is_mobile=True, has_touch=True, locale="fr-FR", user_agent="Mozilla/5.0 (Linux; Android 10; Pixel) AppleWebKit/537.36 Chrome/120 Mobile Safari/537.36")
    ctx2.add_init_script(FAUX + "window.__panel.ecranTrouve = false; localStorage.setItem('led.vu','true');"); ctx2.route("**/raw.githubusercontent.com/**", lambda r: r.fulfill(status=404, body="")); ctx2.route("http://core2-francais.local/**", c2)
    p2 = ctx2.new_page(); p2.on("pageerror", lambda e: erreurs.append((vp, "page2", str(e)))); p2.on("console", lambda m: erreurs.append((vp, "console2", m.text)) if m.type == "error" and "404" not in m.text else None)
    p2.goto("http://127.0.0.1:8766/index.html"); p2.wait_for_timeout(800); p2.get_by_role("button", name="Connecter l'écran").click()
    p2.wait_for_function("document.querySelector('.puce').textContent.includes('Par le Core2')", timeout=20000); verifie(True, "")
    verifie(p2.evaluate("window.__panel.init") == 1, "Android 10 : initialisation Bluetooth absente")
    p2.locator(".mode", has_text="Texte").first.click(); p2.fill("textarea", "Core2"); n = len(core["posts"]); p2.get_by_role("button", name="Afficher sur l'écran").click(); p2.wait_for_timeout(1500)
    verifie(len(core["posts"]) == n + 1, "Core2 : image non envoyée en Wi-Fi"); png_ok(core["posts"][-1], "Core2 PNG")
    p2.get_by_role("button", name="Défilant").click(); p2.get_by_role("button", name="Faire défiler sur l'écran").click(); p2.wait_for_timeout(500); verifie(any("mode=texte" in c for c in core["cmds"]), "Core2 : défilement par le Core2 non demandé")
    controler(p2, "core2-texte", vp); ctx2.close(); b.close()

with sync_playwright() as p:
    for (w, hh) in [(360, 800), (412, 915)]:
        une_session(p, w, hh)
filtre = [e for e in erreurs if "mailto" not in e[2].lower()]
print("\n".join(rapport))
print(f"Erreurs console/page : {len(filtre)}")
for e in filtre[:20]: print("  ", e)
print(f"Défauts : {len(echecs)}")
sys.exit(1 if (echecs or filtre) else 0)
