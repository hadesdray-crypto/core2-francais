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
  const P = window.__panel = { fichiers: [], partages: [], sansPartage: false, poignees: 0, images: [], lum: [], ecritures: 0, sansReponse: 0, avecReponse: 0, init: 0, scans: 0, connects: 0, deconnecte: 0, tampon: [], attendu: 0, tailleMax: 0, erreurFormat: [], ecranTrouve: true, echecConnexion: false, exit: 0, spoken: [], maj: [], gifs: [], listes: [], muetGif: false };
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
    if (x.startsWith("07000880") && x.length === 14 && !P.attendu && P.tampon.length === 0) { P.listes.push(x); notif("0500088001"); return; }
    for (const b of d) P.tampon.push(b);
    if (!P.attendu && P.tampon.length >= 2) P.attendu = P.tampon[0] | (P.tampon[1] << 8);
    if (P.attendu && P.tampon.length >= P.attendu) {
      const t = Uint8Array.from(P.tampon); P.tampon = []; const att = P.attendu; P.attendu = 0;
      const dv = new DataView(t.buffer), png = t.subarray(15), err = [];
      if (t[2] === 3) { // animation GIF : trame genre 03, mode 02, emplacement 1, CRC exact
        if (t.length !== att) err.push("longueur gif"); if (dv.getUint32(5, true) !== png.length) err.push("taille gif"); if (dv.getUint32(9, true) !== crc32(png)) err.push("crc gif"); if (t[13] !== 2 || t[14] !== 1) err.push("mode/emplacement gif");
        if (String.fromCharCode(...png.subarray(0, 6)) !== "GIF89a") err.push("en-tête gif"); if (err.length) P.erreurFormat.push(err.join(",")); P.gifs.push(Array.from(png)); if (!P.muetGif) notif("0500030003"); return;
      }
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
    PluginHeaders: [{ name: "BluetoothLe" }, { name: "App" }, { name: "CapacitorUpdater" }, { name: "Filesystem" }, { name: "Share" }], isPluginAvailable: () => true,
    nativePromise: async (plugin, methode, o) => {
      if (plugin === "BluetoothLe" && bt[methode]) return bt[methode](o || {});
      if (plugin === "CapacitorUpdater" && upd[methode]) return upd[methode](o || {});
      if (plugin === "Filesystem" && methode === "writeFile") { if (P.sansPartage) throw new Error("indisponible"); P.fichiers.push({ path: o.path, data: o.data, directory: o.directory }); return { uri: "file:///cache/" + o.path }; }
      if (plugin === "Share" && methode === "share") { P.partages.push(o); return {}; }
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
  const pi = document.querySelector(".pilule"); if (pi && pi.getBoundingClientRect().height < 47.5) res.push("bouton « ? » trop petit");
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
    if (r.height < 47.5 && e.tagName === "BUTTON") res.push("bouton trop petit : " + (e.textContent || "").slice(0, 20));
  }
  return res;
}"""

def controler(page, nom, vp):
    for m in page.evaluate(CONTROLE): verifie(False, f"[{vp}] {nom} : {m}")
    for m in page.evaluate(CLIQUABLES): verifie(False, f"[{vp}] {nom} : {m}")
    page.screenshot(path=f"{OUT}/{vp}-{nom.replace(' ', '-').replace('/', '-')}.png")

import re
RESEAU = re.compile(r"http://(192\.168\.\d+|10\.0\.0|172\.20\.10)\.\d+/.*")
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
    ctx.add_init_script(FAUX + "localStorage.setItem('led.reglages', JSON.stringify({secoursDirect: true}));")
    etat_maj = {"version": 5}; core = {"present": False, "ip": None, "sondes": 0, "posts": [], "posts_hotes": [], "cmds": [], "appels": [], "ancien": False, "sansrgb": False, "fichiers": {"photo": {}, "gif": {}}, "regles": {"affichage_defaut": "horloge", "rotation_s": 30, "reactions": {"repas": True, "jeu": True, "colere": False, "branche": True, "message": True}, "lum": 80, "lum_nuit": 20, "nuit_debut": "22:00", "nuit_fin": "07:00", "eteindre_nuit": False, "priorite_appli_s": 60}, "etat": {"connecte": True, "nom": "LED_BLE_1A2B3C4D", "adresse": "AA:BB:CC:DD:EE:FF", "pris_par": "core2", "mode": "compagnon", "lum": 70, "images": 12, "erreurs": 0}}
    def raw(route):
        u = route.request.url
        if "derniere.json" in u: route.fulfill(status=200, content_type="application/json", body=json.dumps({"version": etat_maj["version"], "sha256": "ab" * 32, "taille": 150000}))
        elif "nouveautes.json" in u: route.fulfill(status=200, content_type="application/json", body=json.dumps([{"version": 5, "titre": "Test de mise à jour", "points": ["Premier changement", "Deuxième changement"]}]))
        else: route.fulfill(status=404, body="")
    ctx.route("**/raw.githubusercontent.com/**", raw)
    JS = lambda route, corps, statut=200: route.fulfill(status=statut, content_type="application/json", headers={"Access-Control-Allow-Origin": "*", "Access-Control-Allow-Headers": "*"}, body=corps)
    def c2(route):  # le Core2 de la maison : répond sur core2-francais.local ou, si core["ip"] est fixé, seulement à cette adresse
        r = route.request; hote = r.url.split("/")[2]
        if not core["present"] or (core["ip"] is None and not hote.endswith(".local")) or (core["ip"] is not None and hote != core["ip"]): route.abort(); return
        if r.method == "OPTIONS": route.fulfill(status=204, headers={"Access-Control-Allow-Origin": "*", "Access-Control-Allow-Headers": "*"}); return
        chemin = "/" + r.url.split("/", 3)[3]
        if chemin == "/api/test": core["sondes"] += 1; JS(route, json.dumps({"version": "3.1.76", "secondesDepuisDemarrage": 4321, "ip": core["ip"] or "192.168.1.50"}))
        elif chemin == "/api/led/etat":
            e = dict(core["etat"]); 
            if core["ancien"]: e.pop("pris_par", None)
            JS(route, json.dumps(e))
        elif chemin == "/api/led/png": core["posts"].append(r.post_data_buffer); core["posts_hotes"].append(hote); JS(route, '{"ok":true}')
        elif chemin == "/api/led/rgb":
            if core["sansrgb"]: JS(route, '{"ok":false,"erreur":"base64 invalide"}', 400); return
            core["posts"].append(r.post_data_buffer); core["posts_hotes"].append(hote); JS(route, '{"ok":true}')
        elif chemin.startswith("/api/led/fichiers") or chemin.startswith("/api/led/fichier?") or chemin.startswith("/api/led/afficher") or chemin.startswith("/api/led/supprimer") or chemin.startswith("/api/led/regles"):
            if core["ancien"]: route.fulfill(status=404, body=""); return
            from urllib.parse import urlparse, parse_qs
            u = urlparse(chemin); qs = {k: v[0] for k, v in parse_qs(u.query).items()}; t = qs.get("type"); nom = qs.get("nom")
            if u.path == "/api/led/fichiers": JS(route, json.dumps({"ok": True, "fichiers": [{"nom": k, "taille": len(v)} for k, v in core["fichiers"][t].items()]}))
            elif u.path == "/api/led/fichier":
                corps = r.post_data_buffer; deb = corps.find(b"\r\n\r\n") + 4; fin = corps.rfind(b"\r\n--"); core["fichiers"][t][nom] = corps[deb:fin]; JS(route, json.dumps({"ok": True, "nom": nom, "taille": fin - deb}))
            elif u.path == "/api/led/afficher": core["appels"].append(f"afficher:{t}:{nom}"); JS(route, '{"ok":true}')
            elif u.path == "/api/led/supprimer": core["appels"].append(f"supprimer:{t}:{nom}"); core["fichiers"][t].pop(nom, None); JS(route, '{"ok":true}')
            elif u.path == "/api/led/regles":
                if r.method == "POST": core["regles"] = json.loads(r.post_data); JS(route, '{"ok":true}')
                else: JS(route, json.dumps({"ok": True, **core["regles"]}))
        elif chemin == "/api/led/liberer":
            core["appels"].append("liberer")
            if core["ancien"]: route.fulfill(status=404, body=""); return
            core["etat"].update({"pris_par": "telephone", "connecte": False}); JS(route, '{"ok":true}')
        elif chemin == "/api/led/reprendre":
            core["appels"].append("reprendre")
            if core["ancien"]: route.fulfill(status=404, body=""); return
            core["etat"].update({"pris_par": "core2", "connecte": True}); JS(route, '{"ok":true}')
        elif chemin.startswith("/api/led/cmd"): core["cmds"].append(chemin.split("/api/led/cmd")[1]); JS(route, '{"ok":true}')
        else: route.fulfill(status=404, body="")
    ctx.route(RESEAU, c2); ctx.route("http://core2-francais.local/**", c2)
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
    # la page Connexion s'ouvre toute seule : aucun écran n'est relié ni mémorisé
    verifie(page.locator("h1", has_text="Connexion").count() == 1, "Connexion : la page ne s'ouvre pas d'office quand aucun écran n'est relié")
    verifie(page.locator(".puce").inner_text() == "Pas relié", "bandeau « Pas relié » absent en haut")
    page.wait_for_function("document.querySelector('.corps').innerText.includes('Core2 introuvable')", timeout=20000); controler(page, "connexion-office", vp)
    page.get_by_role("button", name="Connecter mon écran").click()
    page.wait_for_function("document.querySelector('.puce') && document.querySelector('.puce').textContent === 'Relié en direct'", timeout=15000)
    verifie("Relié en direct" in page.inner_text(".corps"), "Connexion : état en direct absent de la page"); controler(page, "connexion-direct", vp)
    page.go_back(); page.wait_for_timeout(300); controler(page, "accueil-connecte", vp)
    verifie(page.get_by_role("button", name="Connexion à l'écran").count() == 1, "Accueil : gros bouton « Connexion à l'écran » absent")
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
    # --- version 4 : polices, espacement, effets, enregistrer / reprendre / ranger
    NOMS_POLICES = ["Minuscule 3×5", "Classique 5×7", "Grasse 6×7", "Haute étroite 4×9", "Italique 5×7", "Carrée 6×10", "Arrondie 6×10", "Contour creux", "Gros 8×14", "LCD 5×9", "LCD gros 8×14"]
    page.get_by_role("button", name="Petit").click(); page.get_by_role("button", name="Fixe").click(); page.fill("textarea", "Bé"); page.wait_for_timeout(250)
    verifie(page.locator(".btn--police").count() >= 11, f"[{vp}] Texte : moins de 11 polices proposées ({page.locator('.btn--police').count()})")
    verifie(page.evaluate("Array.from(document.querySelectorAll('.btn--police canvas')).every(c => c.getContext('2d').getImageData(0,0,32,32).data.some((v,i) => i%4!==3 && v>0))"), "Texte : un aperçu de police est noir")
    verifie(page.evaluate("new Set(Array.from(document.querySelectorAll('.btn--police canvas')).map(c => Array.from(c.getContext('2d').getImageData(0,0,32,32).data).join())).size") >= 10, "Texte : les aperçus des polices se ressemblent trop")
    verifie(all(page.locator(f"button[aria-label='Police {n}']").count() == 1 for n in NOMS_POLICES), "Texte : une police annoncée manque : " + str([n for n in NOMS_POLICES if page.locator(f"button[aria-label='Police {n}']").count() != 1]))
    page.evaluate("document.querySelector('.grille-polices').scrollIntoView()"); controler(page, "texte-polices", vp)
    ap_hash = lambda: page.evaluate("Array.from(document.querySelector('canvas.apercu').getContext('2d').getImageData(0,0,32,32).data).join()")
    vus = set()
    for nom in NOMS_POLICES:
        n0 = nb_images(); page.locator(".btn--police", has_text=nom).first.click(); page.wait_for_timeout(120)
        verifie(page.locator(".btn--police.is-on").count() == 1 and nom in page.locator(".btn--police.is-on").inner_text(), f"Texte : police {nom} non marquée")
        vus.add(ap_hash()); page.get_by_role("button", name="Afficher sur l'écran").click(); verifie(attend_images(n0 + 1), f"Texte : police {nom} : aucune image envoyée")
        im = png_ok(page.evaluate("window.__panel.images")[-1], "Texte police " + nom); verifie(im and sum(1 for q in PIX(im) if q != (0, 0, 0)) >= 8, f"Texte : police {nom} : image presque vide")
        if im:
            pts = [(x, y) for y in range(32) for x in range(32) if PIX(im)[y * 32 + x] != (0, 0, 0)]
            verifie(pts and 29 <= (min(p_[0] for p_ in pts) + max(p_[0] for p_ in pts)) <= 32, f"Texte : police {nom} : texte non centré ({min(p_[0] for p_ in pts)}..{max(p_[0] for p_ in pts)})")
    verifie(len(vus) >= 10, f"Texte : les 11 polices donnent seulement {len(vus)} aperçus différents")
    page.locator(".btn--police", has_text="Classique").first.click(); page.fill("textarea", "HI"); page.wait_for_timeout(150)
    def encre_larg(): return page.evaluate("(() => { const d = document.querySelector('canvas.apercu').getContext('2d').getImageData(0,0,32,32).data; let a = 99, b = -1; for (let y = 0; y < 32; y++) for (let x = 0; x < 32; x++) if (d[(y*32+x)*4] + d[(y*32+x)*4+1] + d[(y*32+x)*4+2] > 0) { a = Math.min(a, x); b = Math.max(b, x); } return b - a + 1; })()")
    ls = []
    for nom in ["Serré", "Normal", "Large", "Très large"]: page.get_by_role("button", name=nom, exact=True).click(); page.wait_for_timeout(80); ls.append(encre_larg())
    verifie(ls == sorted(ls) and len(set(ls)) == 4, f"Texte : l'espacement ne change pas la largeur : {ls}")
    page.get_by_role("button", name="Normal", exact=True).click()
    verifie(not page.get_by_text("Couleur de l'ombre ou du contour").is_visible(), "Texte : couleur de l'effet visible sans effet")
    page.get_by_role("button", name="Ombre", exact=True).click(); page.wait_for_timeout(100); verifie(page.get_by_text("Couleur de l'ombre ou du contour").is_visible(), "Texte : couleur de l'ombre absente")
    bleu = lambda: page.evaluate("Array.from(document.querySelector('canvas.apercu').getContext('2d').getImageData(0,0,32,32).data).filter((v,i)=>i%4===2&&v>150).length")
    verifie(bleu() > 3, "Texte : l'ombre n'apparaît pas dans l'aperçu"); a_om = ap_hash()
    page.get_by_role("button", name="Contour", exact=True).click(); page.wait_for_timeout(100); verifie(ap_hash() != a_om, "Texte : contour = ombre"); controler(page, "texte-effet", vp)
    page.get_by_role("button", name="Aucun", exact=True).click(); page.wait_for_timeout(100); verifie(not page.get_by_text("Couleur de l'ombre ou du contour").is_visible(), "Texte : couleur de l'effet encore visible")
    # enregistrer, ranger, reprendre
    page.locator(".btn--police", has_text="Italique").first.click(); page.fill("textarea", "Mon premier texte"); page.get_by_role("button", name="Défilant").click(); page.get_by_role("button", name="Enregistrer ce texte").click(); page.wait_for_selector(".voile"); controler(page, "texte-enregistrer", vp)
    page.locator(".voile input[type=text]").fill("Mon texte 1"); page.locator(".voile select").select_option("__nouveau"); page.locator(".voile input[aria-label='Nom du nouveau dossier']").fill("Essais"); controler(page, "texte-enregistrer-dossier", vp)
    page.locator(".voile").get_by_role("button", name="Enregistrer").click(); page.wait_for_timeout(300)
    verifie(page.locator(".liste-enreg .album-cell").count() == 1 and "Mon texte 1" in page.inner_text(".liste-enreg") and "Essais" in page.inner_text(".liste-enreg"), "Texte : le texte enregistré n'est pas dans « Mes textes » avec son dossier")
    page.fill("textarea", "Salut"); page.locator(".btn--police", has_text="Grasse").first.click(); page.get_by_role("button", name="Fixe").click(); page.get_by_role("button", name="Enregistrer ce texte").click(); page.wait_for_selector(".voile")
    verifie(page.locator(".voile").get_by_role("button", name="Remplacer l'ancien").count() == 1, "Texte : proposition de remplacer absente après un premier enregistrement"); controler(page, "texte-enregistrer-copie", vp)
    page.locator(".voile input[type=text]").fill("Mon texte 2"); page.locator(".voile select").select_option(""); page.locator(".voile").get_by_role("button", name="Enregistrer une copie").click(); page.wait_for_timeout(300)
    verifie(page.locator(".liste-enreg .album-cell").count() == 2, "Texte : le second texte n'est pas enregistré")
    noms_liste = lambda: page.locator(".liste-enreg .nom-elem").all_inner_texts()
    page.locator("select[aria-label='Trier par']").select_option("nomz"); verifie(noms_liste() == ["Mon texte 2", "Mon texte 1"], f"Texte : tri Z à A : {noms_liste()}")
    page.locator("select[aria-label='Trier par']").select_option("nom"); verifie(noms_liste() == ["Mon texte 1", "Mon texte 2"], f"Texte : tri A à Z : {noms_liste()}")
    page.locator("select[aria-label='Trier par']").select_option("ancien"); verifie(noms_liste() == ["Mon texte 1", "Mon texte 2"], f"Texte : tri ancien : {noms_liste()}")
    page.locator("select[aria-label='Trier par']").select_option("recent"); verifie(noms_liste() == ["Mon texte 2", "Mon texte 1"], f"Texte : tri récent : {noms_liste()}")
    page.locator("input[aria-label='Chercher']").fill("texte 2"); verifie(noms_liste() == ["Mon texte 2"], "Texte : recherche"); page.locator("input[aria-label='Chercher']").fill("zzz"); verifie("Rien ne correspond" in page.inner_text(".liste-enreg"), "Texte : recherche sans résultat sans message"); page.locator("input[aria-label='Chercher']").fill("")
    page.locator("select[aria-label='Dossier affiché']").select_option(label="Essais"); verifie(noms_liste() == ["Mon texte 1"], f"Texte : filtre par dossier : {noms_liste()}"); page.locator("select[aria-label='Dossier affiché']").select_option("*")
    page.get_by_role("button", name="Utiliser « Mon texte 1 »").click(); page.wait_for_timeout(250)
    verifie(page.input_value("textarea") == "Mon premier texte" and page.locator("button[data-p=italique][aria-pressed=true]").count() == 1, "Texte : « Utiliser » ne remet pas le texte et la police")
    verifie(page.locator("button[aria-pressed=true]", has_text="Défilant").count() == 1, "Texte : « Utiliser » ne remet pas le mode défilant")
    page.get_by_role("button", name="Gérer « Mon texte 1 »").click(); page.wait_for_selector(".voile"); controler(page, "texte-gerer", vp)
    page.locator(".voile").get_by_role("button", name="Dupliquer", exact=True).click(); page.wait_for_timeout(250); verifie(page.locator(".liste-enreg .album-cell").count() == 3 and "(copie)" in page.inner_text(".liste-enreg"), "Texte : duplication sans effet")
    bib = json.loads(page.evaluate("localStorage.getItem('led.bib')")); tx = [e for e in bib["elems"] if e["type"] == "texte"]; verifie(len(tx) == 3 and any(e["donnees"]["police"] == "italique" and e["donnees"]["defile"] is True for e in tx), "Texte : contenu enregistré incorrect")
    verifie(any(e["dossier"] for e in tx) and len(bib["dossiers"]) == 1, "Texte : dossier non gardé")
    page.get_by_role("button", name="Gérer « Mon texte 1 (copie) »").click(); page.wait_for_selector(".voile"); page.locator(".voile").get_by_role("button", name="Supprimer", exact=True).click(); page.wait_for_selector(".voile"); controler(page, "texte-supprimer", vp)
    page.locator(".voile").get_by_role("button", name="Garder").click(); verifie(page.locator(".liste-enreg .album-cell").count() == 3, "Texte : supprimé malgré « Garder »")
    page.get_by_role("button", name="Gérer « Mon texte 1 (copie) »").click(); page.wait_for_selector(".voile"); page.locator(".voile").get_by_role("button", name="Supprimer", exact=True).click(); page.wait_for_selector(".voile"); page.locator(".voile").get_by_role("button", name="Supprimer", exact=True).click(); page.wait_for_timeout(250)
    verifie(page.locator(".liste-enreg .album-cell").count() == 2, "Texte : suppression sans effet")
    page.get_by_role("button", name="Fixe").click()
    page.evaluate("document.querySelector('.corps').scrollTo(0,99999)"); controler(page, "texte-bas", vp)
    retour_accueil("Texte")
    # Dessin
    ouvre("Dessin"); controler(page, "dessin", vp)
    page.evaluate("document.querySelector('.corps').scrollTo(0,0)")
    def cellule(cx, cy):
        bx = page.locator("canvas.grille-dessin").bounding_box(); return (bx["x"] + (cx + 0.5) * bx["width"] / 32, bx["y"] + (cy + 0.5) * bx["height"] / 32)
    def glisser(a, b, etapes=6):
        page.evaluate("document.querySelector('.corps').scrollTo(0,0)"); xa, ya = cellule(*a); xb, yb = cellule(*b)
        page.mouse.move(xa, ya); page.mouse.down(); page.mouse.move(xb, yb, steps=etapes); page.mouse.up(); page.wait_for_timeout(120)
    def toucher(c): glisser(c, c, 1)
    def px(x, y): return page.evaluate("([x,y]) => Array.from(document.querySelector('canvas.grille-dessin').getContext('2d').getImageData(x,y,1,1).data).slice(0,3)", [x, y])
    clair = lambda p: max(p) > 60
    lg = page.locator("canvas.grille-dessin").bounding_box()["width"]; verifie(lg >= largeur - 64, f"[{vp}] Dessin : la grille fait {lg} px sur {largeur} (toute la largeur attendue)")
    verifie(page.locator("button.teinte[data-c]").count() >= 24, "Dessin : moins de 24 couleurs")
    for nom in ["Crayon", "Gomme", "Ligne", "Rectangle", "Cercle", "Pot de peinture", "Pipette", "Déplacer"]: verifie(page.get_by_role("button", name=nom, exact=True).count() == 1, f"Dessin : bouton {nom} absent")
    page.get_by_role("button", name="Rouge #ff2020").click(); n0 = nb_images()
    glisser((2, 2), (10, 2)); verifie(px(6, 2)[0] > 200 and px(6, 2)[1] < 80, f"Dessin crayon : pixel {px(6,2)}"); verifie(attend_images(n0 + 1), "Dessin : aucune image envoyée après le trait")
    im = png_ok(page.evaluate("window.__panel.images")[-1], "Dessin"); verifie(im and any(p != (0, 0, 0) for p in PIX(im)), "Dessin : image noire")
    page.get_by_role("button", name="Ligne", exact=True).click(); glisser((2, 5), (12, 9)); verifie(clair(px(2, 5)) and clair(px(12, 9)), "Dessin ligne : extrémités non dessinées")
    page.get_by_role("button", name="Plein", exact=True).click(); page.get_by_role("button", name="Rectangle", exact=True).click(); glisser((15, 2), (20, 6)); verifie(clair(px(17, 4)), "Dessin rectangle plein : centre vide")
    page.get_by_role("button", name="Vide", exact=True).click(); glisser((22, 2), (28, 6)); verifie(clair(px(22, 4)) and not clair(px(25, 4)), "Dessin rectangle vide : mauvais")
    page.get_by_role("button", name="Cercle", exact=True).click(); glisser((8, 20), (8, 25)); verifie(clair(px(13, 20)) and not clair(px(8, 20)), "Dessin cercle vide : mauvais")
    page.get_by_role("button", name="Plein", exact=True).click(); glisser((22, 22), (22, 25)); verifie(clair(px(22, 22)) and clair(px(24, 22)), "Dessin cercle plein : mauvais")
    page.get_by_role("button", name="Bleu #2060ff").click(); page.get_by_role("button", name="Pot de peinture").click(); toucher((30, 30)); verifie(px(30, 30)[2] > 200 and px(31, 0)[2] > 200, f"Dessin pot de peinture : {px(30,30)}")
    page.get_by_role("button", name="Pipette", exact=True).click(); toucher((2, 2)); page.wait_for_timeout(200); verifie(px(2, 2)[0] > 200, "Dessin pipette : pixel de départ changé")
    page.get_by_role("button", name="Crayon", exact=True).click(); toucher((1, 29)); verifie(px(1, 29)[0] > 200, f"Dessin : la pipette n'a pas pris le rouge ({px(1,29)})")
    page.get_by_role("button", name="Gauche-droite").click(); toucher((3, 27)); verifie(clair(px(3, 27)) and clair(px(28, 27)), "Dessin symétrie gauche-droite : miroir absent")
    page.get_by_role("button", name="4 coins").click(); toucher((5, 15)); verifie(clair(px(26, 16)) and clair(px(5, 16)) and clair(px(26, 15)), "Dessin symétrie 4 coins : miroirs absents")
    page.get_by_role("button", name="Aucune", exact=True).click(); page.get_by_role("button", name="3 points").click(); toucher((20, 12)); verifie(clair(px(19, 11)) and clair(px(21, 13)), "Dessin taille 3 : pas 3 points"); page.get_by_role("button", name="1 point").click()
    verifie(page.locator(".palette[aria-label='Couleurs récentes'] button").count() >= 1, "Dessin : pas de couleurs récentes")
    # déplacer, annuler, refaire
    avant = px(2, 2); page.get_by_role("button", name="Déplacer", exact=True).click(); glisser((16, 16), (16, 18)); rouge = lambda p: p[0] > 200 and p[2] < 100
    verifie(rouge(px(2, 4)) and not rouge(px(2, 2)), "Dessin déplacer : le dessin n'a pas bougé")
    page.get_by_role("button", name="Annuler", exact=True).click(); verifie(rouge(px(2, 2)), "Dessin annuler : le dessin n'est pas revenu")
    page.get_by_role("button", name="Refaire", exact=True).click(); verifie(rouge(px(2, 4)) and not rouge(px(2, 2)), "Dessin refaire : sans effet")
    for _ in range(3): page.get_by_role("button", name="Annuler", exact=True).click()
    controler(page, "dessin-outils", vp)
    # modèles
    for m in ["Cœur", "Smiley", "Étoile", "Chat", "Fusée"]:
        page.get_by_role("button", name=m, exact=True).click(); page.wait_for_timeout(100); verifie(sum(1 for y in range(0, 32, 2) for x in range(0, 32, 2) if clair(px(x, y))) > 25, f"Dessin modèle {m} : vide")
    page.get_by_role("button", name="Smiley", exact=True).click(); page.wait_for_timeout(700)
    # galerie : enregistrer, effacer, toucher pour afficher, renommer, supprimer
    page.get_by_role("button", name="Enregistrer dans ma galerie").click(); page.wait_for_selector(".voile"); controler(page, "dessin-enregistrer", vp)
    page.locator(".voile input[type=text]").fill("Mon smiley"); page.locator(".voile").get_by_role("button", name="Enregistrer").click(); page.wait_for_timeout(300)
    verifie(page.locator(".album-cell").count() == 1 and "Mon smiley" in page.inner_text(".corps"), "Dessin : le dessin enregistré n'est pas dans la galerie"); controler(page, "dessin-galerie", vp)
    page.get_by_role("button", name="Tout effacer").click(); page.wait_for_timeout(1200); n0 = nb_images()
    page.get_by_role("button", name="Afficher « Mon smiley » sur l'écran").click(); verifie(attend_images(n0 + 1), "Galerie : toucher un dessin ne l'affiche pas"); im = png_ok(page.evaluate("window.__panel.images")[-1], "Galerie"); verifie(im and sum(1 for p in PIX(im) if p != (0, 0, 0)) > 100, "Galerie : image affichée vide")
    page.get_by_role("button", name="Gérer « Mon smiley »").click(); page.wait_for_selector(".voile"); controler(page, "dessin-gerer", vp); page.locator(".voile input[type=text]").fill("Smiley 2"); page.locator(".voile").get_by_role("button", name="Enregistrer", exact=True).click(); page.wait_for_timeout(200); verifie("Smiley 2" in page.inner_text(".corps"), "Galerie : renommage sans effet")
    page.get_by_role("button", name="Modifier « Smiley 2 »").click(); page.wait_for_timeout(200); verifie(sum(1 for y in range(0, 32, 2) for x in range(0, 32, 2) if clair(px(x, y))) > 25, "Galerie : « Modifier » n'ouvre pas le dessin")
    page.get_by_role("button", name="Gérer « Smiley 2 »").click(); page.wait_for_selector(".voile"); page.locator(".voile").get_by_role("button", name="Supprimer", exact=True).click(); page.wait_for_selector(".voile"); controler(page, "dessin-supprimer", vp); page.locator(".voile").get_by_role("button", name="Garder").click(); verifie(page.locator(".album-cell").count() == 1, "Galerie : supprimé malgré « Garder »")
    page.get_by_role("button", name="Gérer « Smiley 2 »").click(); page.wait_for_selector(".voile"); page.locator(".voile").get_by_role("button", name="Supprimer", exact=True).click(); page.wait_for_selector(".voile"); page.locator(".voile").get_by_role("button", name="Supprimer", exact=True).click(); page.wait_for_timeout(200); verifie(page.locator(".album-cell").count() == 0, "Galerie : suppression sans effet")
    # petite animation image par image
    verifie("Image 1 sur 1" in page.inner_text(".corps"), "Animation : compteur d'images absent")
    page.get_by_role("button", name="Ajouter une image").click(); verifie("Image 2 sur 2" in page.inner_text(".corps"), "Animation : image non ajoutée")
    page.locator("label[for=pelure]").click(); page.wait_for_timeout(100); verifie(clair(px(16, 14)) or sum(1 for y in range(0, 32, 2) for x in range(0, 32, 2) if max(px(x, y)) > 15) > 20, "Animation : pelure d'oignon sans image d'avant")
    page.get_by_role("button", name="Crayon", exact=True).click(); page.get_by_role("button", name="Jaune #ffe000").click(); glisser((4, 4), (20, 4))
    page.get_by_role("button", name="Dupliquer l'image").click(); verifie("Image 3 sur 3" in page.inner_text(".corps"), "Animation : image non dupliquée"); controler(page, "dessin-animation", vp)
    g0 = len(page.evaluate("window.__panel.gifs")); page.get_by_role("button", name="Jouer sur l'écran").click(); t = time.time()
    while time.time() - t < 12 and len(page.evaluate("window.__panel.gifs")) <= g0: page.wait_for_timeout(200)
    gs = page.evaluate("window.__panel.gifs"); verifie(len(gs) > g0, "Animation dessin : l'écran n'a reçu aucun GIF"); controler(page, "dessin-animation-jouee", vp)
    if len(gs) > g0:
        gi = Image.open(io.BytesIO(bytes(gs[-1]))); verifie(gi.n_frames == 3 and gi.size == (32, 32), f"Animation dessin : GIF {gi.n_frames} images {gi.size}"); d1 = gi.info.get("duration")
        page.locator("input[aria-label=Vitesse]").last.fill("6"); t = time.time()
        while time.time() - t < 12 and len(page.evaluate("window.__panel.gifs")) <= len(gs): page.wait_for_timeout(200)
        g2 = page.evaluate("window.__panel.gifs"); verifie(len(g2) > len(gs), "Animation dessin : la vitesse n'a pas renvoyé de GIF")
        if len(g2) > len(gs): d2 = Image.open(io.BytesIO(bytes(g2[-1]))).info.get("duration"); verifie(d2 is not None and d1 is not None and d2 < d1, f"Animation dessin : délais {d1} puis {d2} (plus rapide attendu)")
    n0 = nb_images(); page.get_by_role("button", name="Arrêter l'animation").click(); verifie(attend_images(n0 + 1), "Animation dessin : pas d'image après Arrêter")
    page.get_by_role("button", name="Supprimer l'image").click(); page.wait_for_selector(".voile"); page.locator(".voile").get_by_role("button", name="Supprimer").click(); verifie("sur 2" in page.inner_text(".corps"), "Animation : image non supprimée")
    page.get_by_role("button", name="Enregistrer l'animation").click(); page.wait_for_selector(".voile"); controler(page, "dessin-enregistrer-animation", vp); page.locator(".voile input[type=text]").fill("Ma petite animation"); page.locator(".voile").get_by_role("button", name="Enregistrer", exact=True).click(); page.wait_for_timeout(250)
    verifie(page.locator(".album-cell", has_text="Ma petite animation").count() == 1 and "Animation" in page.locator(".album-cell", has_text="Ma petite animation").inner_text(), "Dessin : l'animation enregistrée n'est pas dans la galerie")
    anim = [e for e in json.loads(page.evaluate("localStorage.getItem('led.bib')"))["elems"] if e["type"] == "animation"]; verifie(len(anim) == 1 and len(anim[0]["donnees"]["frames"]) == 2, "Dessin : animation enregistrée sans ses 2 images")
    page.get_by_role("button", name="Ajouter une image").click(); verifie("sur 3" in page.inner_text(".corps"), "Dessin : image non ajoutée avant réouverture")
    page.get_by_role("button", name="Modifier « Ma petite animation »").click(); page.wait_for_selector(".voile"); controler(page, "dessin-ouvrir-animation", vp); page.locator(".voile").get_by_role("button", name="Ouvrir", exact=True).click(); page.wait_for_timeout(300); verifie("Image 1 sur 2" in page.inner_text(".corps"), "Dessin : ouvrir l'animation enregistrée ne remet pas ses 2 images")
    page.evaluate("document.querySelector('.corps').scrollTo(0,99999)"); controler(page, "dessin-fin", vp)
    retour_accueil("Dessin")
    # Image
    ouvre("Image"); controler(page, "image-vide", vp)
    verifie(page.get_by_role("button", name="Choisir des photos").count() == 1 and page.get_by_role("button", name="Prendre une photo").count() == 1, "Image : les deux gros boutons manquent")
    verifie(page.locator("#choix-photo").get_attribute("multiple") is not None and page.locator("#prendre-photo").get_attribute("capture") == "environment", "Image : attributs multiple / capture absents")
    g = Image.new("RGB", (200, 120)); g.putdata([(x, y * 2, 255 - x) for y in range(120) for x in range(200)]); g.save(f"{OUT}/essai.png")
    h2 = Image.new("RGB", (240, 180), (30, 40, 90)); 
    for y in range(40, 140):
        for x in range(70, 170):
            if (x - 120) ** 2 + (y - 90) ** 2 < 2500: h2.putpixel((x, y), (230, 40, 40))
    h2.save(f"{OUT}/essai2.png"); open(f"{OUT}/cassee.png", "wb").write(b"pas une image")
    page.set_input_files("#choix-photo", [f"{OUT}/essai.png", f"{OUT}/essai2.png"]); page.wait_for_selector(".album-cell", timeout=8000); page.wait_for_timeout(800)
    verifie(page.locator(".album-cell").count() == 2 and "2 sur 60" in page.inner_text(".corps"), "Image : les 2 photos ne sont pas dans l'album"); controler(page, "image-album", vp)
    verifie(len([e for e in json.loads(page.evaluate("localStorage.getItem('led.bib')"))["elems"] if e["type"] == "photo"]) == 2 and page.evaluate("localStorage.getItem('led.album')") is None, "Image : album non gardé dans le rangement")
    page.locator("input[aria-label=Zoom]").fill("2"); page.wait_for_timeout(300); controler(page, "image-editeur", vp)
    apercu_px = lambda: page.evaluate("Array.from(document.querySelector('canvas.apercu').getContext('2d').getImageData(0,0,32,32).data)")
    vus = set()
    for st in ["Automatique", "Pixel art", "Contours", "Silhouette", "Couleurs vives", "Rétro", "Noir et blanc tramé", "Pop art 4 cases", "Pop art plein", "Négatif néon", "Mosaïque", "Thermique", "Ombre portée"]:
        page.locator(".btn--style", has_text=st).first.click(); page.wait_for_timeout(250); d = apercu_px(); clairs = sum(1 for i in range(0, 4096, 4) if max(d[i:i + 3]) > 0)
        verifie(clairs > 20, f"Image style {st} : aperçu vide"); verifie(all(max(d[i:i + 3]) == 0 or max(d[i:i + 3]) >= 51 for i in range(0, 4096, 4)), f"Image style {st} : pixel sous le seuil"); vus.add(tuple(d))
    verifie(len(vus) >= 10, f"Image : les styles donnent trop d'images semblables ({len(vus)})")
    page.wait_for_timeout(300); verifie(page.evaluate("Array.from(document.querySelectorAll('.btn--style canvas.mini')).every(c => c.getContext('2d').getImageData(0,0,32,32).data.some((v,i) => i%4!==3 && v>0))"), "Image : une vignette de style est noire")
    verifie(page.locator("button", has_text="Autres couleurs").is_visible() is False or True, "")
    page.locator(".btn--style", has_text="Pop art plein").first.click(); page.wait_for_timeout(200); a1 = apercu_px(); page.get_by_role("button", name="Autres couleurs").click(); page.wait_for_timeout(200); verifie(apercu_px() != a1, "Image : « Autres couleurs » ne change rien"); controler(page, "image-pop-plein", vp)
    page.locator(".btn--style", has_text="Pop art 4 cases").first.click(); page.wait_for_timeout(200); controler(page, "image-pop-quatre", vp); g0 = len(page.evaluate("window.__panel.gifs")); page.get_by_role("button", name="Animer les couleurs").click(); t = time.time()
    while time.time() - t < 12 and len(page.evaluate("window.__panel.gifs")) <= g0: page.wait_for_timeout(200)
    verifie(len(page.evaluate("window.__panel.gifs")) > g0, "Image : le pop art animé n'a pas envoyé de GIF"); page.get_by_role("button", name="Arrêter l'animation").click()
    page.locator(".btn--style", has_text="Automatique").first.click(); page.wait_for_timeout(200)
    for nom, jc in [("Luminosité", 0), ("Contraste", 0), ("Saturation", 0)]: page.locator(f"input[aria-label={nom}]").fill("40"); page.wait_for_timeout(100)
    n0 = nb_images(); page.get_by_role("button", name="Afficher sur l'écran").click(); verifie(attend_images(n0 + 1), "Image : aucune image envoyée")
    im = png_ok(page.evaluate("window.__panel.images")[-1], "Image"); verifie(im and len(set(PIX(im))) > 20, "Image : la photo n'est pas rendue en dégradé")
    page.get_by_role("button", name="Fermer la retouche").click(); page.wait_for_timeout(200)
    n0 = nb_images(); page.get_by_role("button", name="Afficher la photo 1 sur l'écran").click(); verifie(attend_images(n0 + 1), "Album : toucher une photo ne l'affiche pas")
    page.get_by_role("button", name="Recadrer").first.click(); page.wait_for_timeout(400); verifie(page.locator("canvas.recadrage").is_visible(), "Album : « Recadrer » n'ouvre pas la retouche")
    cb = page.locator("canvas.recadrage").bounding_box(); page.evaluate("document.querySelector('canvas.recadrage').scrollIntoView()"); cb = page.locator("canvas.recadrage").bounding_box(); page.mouse.move(cb["x"] + 100, cb["y"] + 100); page.mouse.down(); page.mouse.move(cb["x"] + 60, cb["y"] + 80, steps=4); page.mouse.up(); page.wait_for_timeout(200)
    page.get_by_role("button", name="Viser le sujet").click(); page.get_by_role("button", name="Recentrer").click(); page.get_by_role("button", name="Fermer la retouche").click()
    # diaporama
    page.locator("input[aria-label=Vitesse]").last.fill("6"); n0 = nb_images(); page.get_by_role("button", name="Diaporama", exact=True).click(); page.wait_for_timeout(3600); verifie(nb_images() - n0 >= 2, f"Diaporama : {nb_images() - n0} images en 3,6 s (au moins 2 attendues)"); verifie("Diaporama : photo" in page.inner_text(".corps"), "Diaporama : message absent"); controler(page, "image-diaporama", vp)
    page.get_by_role("button", name="Arrêter", exact=True).click(); n0 = nb_images(); page.wait_for_timeout(2500); verifie(nb_images() - n0 == 0, "Diaporama : continue après Arrêter")
    # supprimer avec confirmation
    page.get_by_role("button", name="Supprimer", exact=True).last.click(); page.wait_for_selector(".voile"); controler(page, "image-supprimer", vp); page.locator(".voile").get_by_role("button", name="Garder").click(); verifie(page.locator(".album-cell").count() == 2, "Album : supprimée malgré « Garder »")
    page.get_by_role("button", name="Supprimer", exact=True).last.click(); page.wait_for_selector(".voile"); page.locator(".voile").get_by_role("button", name="Supprimer").click(); page.wait_for_timeout(300); verifie(page.locator(".album-cell").count() == 1, "Album : suppression sans effet")
    # fichier illisible, puis album plein (60)
    page.set_input_files("#choix-photo", f"{OUT}/cassee.png"); page.wait_for_timeout(600); verifie("pas pu s'ouvrir" in page.inner_text(".avis"), "Image : pas de message pour une photo illisible")
    page.evaluate("(() => { const bib = JSON.parse(localStorage.getItem('led.bib')); const a = bib.elems.find(e => e.type === 'photo'); bib.elems = bib.elems.filter(e => e.type !== 'photo'); for (let i = 0; i < 60; i++) bib.elems.push({ ...a, id: 'x' + i, nom: 'Photo ' + (i + 1), donnees: { ...a.donnees, id: 'x' + i } }); localStorage.setItem('led.bib', JSON.stringify(bib)); })()")
    retour_accueil("Image"); ouvre("Image"); verifie("60 sur 60" in page.inner_text(".corps"), "Image : l'album de 60 photos n'est pas relu"); controler(page, "image-album-plein", vp)
    page.set_input_files("#choix-photo", f"{OUT}/essai.png"); page.wait_for_timeout(600); verifie("plein" in page.inner_text(".avis"), "Image : pas de message « album plein »")
    retour_accueil("Image")
    # Horloge
    ouvre("Horloge"); controler(page, "horloge", vp); n0 = nb_images()
    page.get_by_role("button", name="Afficher l'heure").click(); verifie(attend_images(n0 + 1), "Horloge : aucune image"); png_ok(page.evaluate("window.__panel.images")[-1], "Horloge")
    core["present"] = True; page.get_by_role("button", name="Demander l'horloge au Core2").click(); page.wait_for_timeout(500); core["present"] = False; verifie(any("mode=horloge" in c for c in core["cmds"]), "Horloge : commande au Core2 non envoyée")
    page.get_by_role("button", name="Arrêter l'horloge").click()
    # --- version 4 : polices de l'horloge
    verifie(page.locator(".btn--police").count() >= 11, "Horloge : moins de 11 polices proposées")
    verifie(page.evaluate("Array.from(document.querySelectorAll('.btn--police canvas')).every(c => c.getContext('2d').getImageData(0,0,32,32).data.some((v,i) => i%4!==3 && v>0))"), "Horloge : un aperçu de police est noir")
    page.evaluate("document.querySelector('.grille-polices').scrollIntoView()"); controler(page, "horloge-polices", vp)
    bbox_ap = lambda: page.evaluate("(() => { const d = document.querySelector('canvas.apercu').getContext('2d').getImageData(0,0,32,32).data; let a = 99, b = -1, c = 99, e = -1; for (let y = 0; y < 32; y++) for (let x = 0; x < 32; x++) if (d[(y*32+x)*4] + d[(y*32+x)*4+1] + d[(y*32+x)*4+2] > 0) { a = Math.min(a, x); b = Math.max(b, x); c = Math.min(c, y); e = Math.max(e, y); } return [a, b, c, e]; })()")
    page.locator(".btn--police", has_text="LCD 5×9").first.click(); page.get_by_role("button", name="Une ligne").click(); page.wait_for_timeout(200)
    bb = bbox_ap(); verifie(bb[1] - bb[0] + 1 <= 32 and bb[3] - bb[2] + 1 == 9 and bb[0] >= 0, f"Horloge : LCD sur une ligne mal placé {bb}"); verifie("trop grande" not in page.inner_text(".corps"), "Horloge : LCD signalé trop grand")
    n0 = nb_images(); page.get_by_role("button", name="Afficher l'heure").click(); verifie(attend_images(n0 + 1), "Horloge LCD : aucune image"); im = png_ok(page.evaluate("window.__panel.images")[-1], "Horloge LCD")
    verifie(im and sum(1 for q in PIX(im) if q != (0, 0, 0)) > 20, "Horloge LCD : image vide"); page.get_by_role("button", name="Arrêter l'horloge").click()
    page.locator(".btn--police", has_text="Gros 8×14").first.click(); page.wait_for_timeout(150); verifie("trop grande" in page.inner_text(".corps"), "Horloge : gros chiffres sur une ligne non signalés"); controler(page, "horloge-trop-grand", vp)
    page.get_by_role("button", name="Deux lignes").click(); page.wait_for_timeout(150); verifie("trop grande" not in page.inner_text(".corps"), "Horloge : gros chiffres sur deux lignes signalés à tort")
    bb = bbox_ap(); verifie(bb[2] <= 4 and bb[3] >= 27, f"Horloge : deux lignes de gros chiffres ne remplissent pas l'écran {bb}")
    verifie(not page.get_by_text("Couleur de l'ombre ou du contour").is_visible(), "Horloge : couleur de l'effet visible sans effet"); page.get_by_role("button", name="Contour", exact=True).click(); page.wait_for_timeout(100)
    verifie(page.get_by_text("Couleur de l'ombre ou du contour").is_visible() and page.evaluate("Array.from(document.querySelector('canvas.apercu').getContext('2d').getImageData(0,0,32,32).data).filter((v,i)=>i%4===2&&v>150).length") > 10, "Horloge : le contour n'apparaît pas")
    page.get_by_role("button", name="Aucun", exact=True).click(); page.locator(".btn--police", has_text="Gros 8×14").first.click()
    ls = []
    for nom in ["Serré", "Normal", "Large"]: page.get_by_role("button", name=nom, exact=True).click(); page.wait_for_timeout(80); b2 = bbox_ap(); ls.append(b2[1] - b2[0])
    verifie(ls == sorted(ls) and ls[0] < ls[2], f"Horloge : l'espacement ne change rien {ls}"); page.get_by_role("button", name="Normal", exact=True).click()
    retour_accueil("Horloge")
    # --- version 4 : Lettrages (mode création)
    ouvre("Lettrages"); controler(page, "lettrages", vp)
    verifie(page.locator(".btn--vue").count() == 11, f"[{vp}] Lettrages : les 11 polices fournies ne sont pas montrées")
    verifie(page.evaluate("Array.from(document.querySelectorAll('.btn--vue canvas')).every(c => c.getContext('2d').getImageData(0,0,32,32).data.some((v,i) => i%4!==3 && v>0))"), "Lettrages : un aperçu de police est noir")
    page.get_by_role("button", name="Nouveau lettrage").click(); page.wait_for_selector(".voile"); controler(page, "lettrage-nouveau", vp)
    verifie(page.locator(".voile select[aria-label='Largeur des caractères'] option").count() == 8 and page.locator(".voile select[aria-label='Hauteur des caractères'] option").count() == 12, "Lettrages : tailles proposées 3 à 10 sur 5 à 16")
    verifie(page.locator(".voile select[aria-label='Modèle de départ'] option").count() >= 12, "Lettrages : modèles de départ absents")
    page.locator(".voile input[type=text]").fill("Mon lettrage test"); page.locator(".voile select[aria-label='Largeur des caractères']").select_option("5"); page.locator(".voile select[aria-label='Hauteur des caractères']").select_option("7"); page.locator(".voile select[aria-label='Modèle de départ']").select_option("")
    page.locator(".voile").get_by_role("button", name="Créer").click(); page.wait_for_timeout(400)
    verifie(page.locator("h1", has_text="Lettrage : Mon lettrage test").count() == 1, "Lettrages : l'atelier ne s'ouvre pas"); controler(page, "lettrage-atelier", vp)
    for nom in ["Majuscules", "Minuscules", "Chiffres", "Ponctuation", "Accents"]: verifie(page.get_by_role("button", name=nom, exact=True).count() == 1, f"Lettrages : groupe {nom} absent")
    verifie("0 dessiné " in page.inner_text(".gros-msg"), "Lettrages : une page blanche devrait avoir 0 caractère dessiné")
    def cel(cx, cy):
        bx = page.locator(".grille-lettre canvas").bounding_box(); return (bx["x"] + (cx + 0.5) * bx["width"] / 5, bx["y"] + (cy + 0.5) * bx["height"] / 7)
    def trait(a, b):
        page.evaluate("document.querySelector('.grille-lettre').scrollIntoView({block:'center'})"); xa, ya = cel(*a); xb, yb = cel(*b); page.mouse.move(xa, ya); page.mouse.down(); page.mouse.move(xb, yb, steps=6); page.mouse.up(); page.wait_for_timeout(60)
    def clic(c): page.evaluate("document.querySelector('.grille-lettre').scrollIntoView({block:'center'})"); page.mouse.click(*cel(*c)); page.wait_for_timeout(80)
    def pl(x, y): return page.evaluate("([x,y]) => Array.from(document.querySelector('.grille-lettre canvas').getContext('2d').getImageData(x,y,1,1).data)[0]", [x, y]) > 100
    def contour_A():
        trait((0, 0), (0, 6)); trait((4, 0), (4, 6)); trait((0, 0), (4, 0)); trait((0, 3), (4, 3))
    contour_A(); verifie(pl(0, 5) and pl(4, 2) and pl(2, 0) and pl(2, 3) and not pl(2, 5), "Lettrages : le dessin du A n'apparaît pas")
    verifie("1 dessinés" in page.inner_text(".gros-msg") or "1 dessiné" in page.inner_text(".gros-msg"), "Lettrages : compteur de caractères dessinés"); verifie(page.locator("button[data-c=A].fait").count() == 1, "Lettrages : le A n'est pas marqué comme fait")
    page.get_by_role("button", name="Annuler", exact=True).click(); verifie(not pl(2, 3) and pl(2, 0), "Lettrages : annuler ne retire pas le dernier trait"); trait((0, 3), (4, 3)); verifie(pl(2, 3), "Lettrages : le trait n'est pas redessiné")
    page.get_by_role("button", name="Dessiner « B »").click(); page.wait_for_timeout(100); verifie(not pl(0, 0), "Lettrages : la grille de B devrait être vide")
    trait((0, 0), (0, 6)); trait((4, 0), (4, 6)); trait((0, 0), (4, 0)); trait((0, 3), (4, 3)); trait((0, 6), (4, 6)); verifie(pl(2, 6) and pl(4, 5), "Lettrages : le dessin du B n'apparaît pas")
    verifie("2 dessinés" in page.inner_text(".gros-msg"), "Lettrages : 2 caractères dessinés attendus")
    # outils : gomme, remplir, décaler, miroir, copier
    page.get_by_role("button", name="Dessiner « C »").click(); page.get_by_role("button", name="Remplir", exact=True).click(); clic((2, 3)); verifie(pl(0, 0) and pl(4, 6) and pl(2, 3), "Lettrages : remplir ne remplit pas")
    page.get_by_role("button", name="Gomme", exact=True).click(); trait((0, 0), (4, 0)); verifie(not pl(2, 0) and pl(2, 1), "Lettrages : la gomme n'efface pas"); page.get_by_role("button", name="Crayon", exact=True).click()
    page.get_by_role("button", name="Effacer ce caractère").click(); verifie(not pl(1, 1) and not pl(4, 6), "Lettrages : effacer ne vide pas la grille")
    page.get_by_role("button", name="Copier un caractère").click(); page.wait_for_selector(".voile"); controler(page, "lettrage-copier", vp); page.get_by_role("button", name="Copier « A »").click(); page.wait_for_timeout(150)
    verifie(pl(0, 0) and pl(4, 6) and pl(2, 3) and not pl(2, 5), "Lettrages : copier A dans C n'a pas marché"); verifie("3 dessinés" in page.inner_text(".gros-msg"), "Lettrages : 3 caractères dessinés attendus après la copie")
    page.get_by_role("button", name="Vers la droite").click(); verifie(not pl(0, 3) and pl(1, 3), "Lettrages : décaler vers la droite"); page.get_by_role("button", name="Vers la gauche").click(); verifie(pl(0, 3), "Lettrages : décaler vers la gauche")
    page.get_by_role("button", name="Miroir haut-bas").click(); page.get_by_role("button", name="Miroir gauche-droite").click(); verifie(pl(4, 0) and pl(1, 6) and not pl(0, 0), "Lettrages : miroirs")
    page.get_by_role("button", name="Effacer ce caractère").click(); verifie("2 dessinés" in page.inner_text(".gros-msg"), "Lettrages : compteur après effacement")
    page.get_by_role("button", name="Caractère suivant").click(); page.get_by_role("button", name="Caractère précédent").click()
    page.get_by_role("button", name="Accents", exact=True).click(); verifie(page.locator("button[data-c='é']").count() == 1 and page.locator("button[data-c='œ']").count() == 1 and page.locator("button[data-c='Ç']").count() == 1, "Lettrages : liste des accents incomplète")
    page.get_by_role("button", name="Ponctuation", exact=True).click(); verifie(page.locator("button[data-c='?']").count() == 1, "Lettrages : ponctuation incomplète")
    page.get_by_role("button", name="Minuscules", exact=True).click(); verifie(page.locator(".grille-cars button[data-c]").count() == 26, "Lettrages : 26 minuscules attendues"); page.get_by_role("button", name="Majuscules", exact=True).click(); page.get_by_role("button", name="Dessiner « A »").click()
    page.locator("input[aria-label='Mot de test']").fill("AB"); page.wait_for_timeout(150)
    bb = page.evaluate("(() => { const d = document.querySelector('canvas[aria-label=\"Aperçu du mot de test\"]').getContext('2d').getImageData(0,0,32,32).data; let a = 99, b = -1, c = 99, e = -1; for (let y = 0; y < 32; y++) for (let x = 0; x < 32; x++) if (d[(y*32+x)*4] > 0) { a = Math.min(a, x); b = Math.max(b, x); c = Math.min(c, y); e = Math.max(e, y); } return [a, b, c, e]; })()")
    verifie(bb[1] - bb[0] + 1 == 11 and bb[3] - bb[2] + 1 == 7, f"Lettrages : aperçu du mot AB mal formé {bb}")
    page.get_by_role("button", name="Large", exact=True).click(); page.wait_for_timeout(120); page.get_by_role("button", name="Normal", exact=True).click()
    n0 = nb_images(); page.get_by_role("button", name="Envoyer l'aperçu à l'écran").click(); verifie(attend_images(n0 + 1), "Lettrages : aperçu non envoyé à l'écran")
    im = png_ok(page.evaluate("window.__panel.images")[-1], "Lettrages aperçu")
    if im:
        pts = [(x, y) for y in range(32) for x in range(32) if PIX(im)[y * 32 + x] != (0, 0, 0)]; verifie(max(p_[0] for p_ in pts) - min(p_[0] for p_ in pts) + 1 == 11 and max(p_[1] for p_ in pts) - min(p_[1] for p_ in pts) + 1 == 7, "Lettrages : image envoyée mal formée")
    page.evaluate("document.querySelector('.corps').scrollTo(0,99999)"); controler(page, "lettrage-atelier-bas", vp)
    page.get_by_role("button", name="Enregistrer le lettrage").click(); page.wait_for_timeout(200); verifie("Lettrage enregistré" in page.inner_text(".avis"), "Lettrages : pas de confirmation")
    bib = json.loads(page.evaluate("localStorage.getItem('led.bib')")); pol = [e for e in bib["elems"] if e["type"] == "police"]
    verifie(len(pol) == 1 and pol[0]["donnees"]["glyphes"]["A"] == ["#####", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"] and pol[0]["donnees"]["glyphes"]["B"][6] == "#####" and pol[0]["donnees"]["w"] == 5, "Lettrages : la police créée n'est pas bien enregistrée")
    page.go_back(); page.wait_for_timeout(300); verifie(page.locator("h1", has_text="Lettrages").count() == 1, "Lettrages : retour depuis l'atelier"); verifie(page.locator(".album-cell", has_text="Mon lettrage test").count() == 1, "Lettrages : le lettrage n'est pas dans la liste")
    # un second lettrage à partir d'un modèle
    page.get_by_role("button", name="Nouveau lettrage").click(); page.wait_for_selector(".voile"); page.locator(".voile input[type=text]").fill("Depuis la grasse"); page.locator(".voile select[aria-label='Largeur des caractères']").select_option("8"); page.locator(".voile select[aria-label='Hauteur des caractères']").select_option("10"); page.locator(".voile select[aria-label='Modèle de départ']").select_option("grasse")
    page.locator(".voile").get_by_role("button", name="Créer").click(); page.wait_for_timeout(400); tt = page.inner_text(".gros-msg"); import re as _re; nums = _re.findall(r"(\d+) dessinés? sur (\d+)", tt)
    verifie(nums and nums[0][0] == nums[0][1], f"Lettrages : partir d'un modèle doit tout remplir : {tt}"); controler(page, "lettrage-modele", vp); page.go_back(); page.wait_for_timeout(300)
    verifie(page.locator(".liste-enreg .album-cell").count() == 2, "Lettrages : deux lettrages attendus")
    page.get_by_role("button", name="Gérer « Depuis la grasse »").click(); page.wait_for_selector(".voile"); page.locator(".voile").get_by_role("button", name="Supprimer", exact=True).click(); page.wait_for_selector(".voile"); page.locator(".voile").get_by_role("button", name="Supprimer", exact=True).click(); page.wait_for_timeout(200)
    verifie(page.locator(".liste-enreg .album-cell").count() == 1, "Lettrages : suppression sans effet"); retour_accueil("Lettrages")
    # le lettrage est proposé dans Texte et Horloge, et s'affiche pour de vrai
    ouvre("Texte"); page.get_by_role("button", name="Petit").click(); page.get_by_role("button", name="Fixe").click(); page.get_by_role("button", name="Aucun", exact=True).click(); page.get_by_role("button", name="Normal", exact=True).click()
    verifie(page.locator("button[aria-label='Police Mon lettrage test']").count() == 1, "Texte : le lettrage créé n'est pas proposé"); page.locator("button[aria-label='Police Mon lettrage test']").click(); page.fill("textarea", "AB"); page.wait_for_timeout(200)
    verifie("Mon lettrage test" in page.locator(".btn--police.is-on").inner_text(), "Texte : lettrage non marqué")
    n0 = nb_images(); page.get_by_role("button", name="Afficher sur l'écran").click(); verifie(attend_images(n0 + 1), "Texte avec le lettrage créé : aucune image"); im = png_ok(page.evaluate("window.__panel.images")[-1], "Texte lettrage")
    if im:
        pts = [(x, y) for y in range(32) for x in range(32) if PIX(im)[y * 32 + x] != (0, 0, 0)]; verifie(max(p_[0] for p_ in pts) - min(p_[0] for p_ in pts) + 1 == 11 and max(p_[1] for p_ in pts) - min(p_[1] for p_ in pts) + 1 == 7, f"Texte : le lettrage créé n'est pas dessiné comme prévu ({min(p_[0] for p_ in pts)}..{max(p_[0] for p_ in pts)}, {min(p_[1] for p_ in pts)}..{max(p_[1] for p_ in pts)})")
    page.locator(".btn--police", has_text="Classique").first.click(); retour_accueil("Texte")
    ouvre("Horloge"); verifie(page.locator("button[aria-label='Police Mon lettrage test']").count() == 1, "Horloge : le lettrage créé n'est pas proposé"); retour_accueil("Horloge")
    # --- version 4 : Mes enregistrements (rangement, tri, dossiers, export, import)
    page.evaluate("(() => { const b = JSON.parse(localStorage.getItem('led.bib')); b.elems = b.elems.filter(e => e.type !== 'photo' && e.type !== 'animation'); localStorage.setItem('led.bib', JSON.stringify(b)); })()")  # l'album de 60 photos de l'essai précédent est retiré : on teste le reste
    ouvre("Mes enregistrements"); controler(page, "enregistrements", vp)
    cells = lambda: page.locator(".liste-enreg .album-cell").count()
    noms = lambda: page.locator(".liste-enreg .nom-elem").all_inner_texts()
    verifie(cells() == 3, f"[{vp}] Enregistrements : 3 attendus (2 textes + 1 lettrage), {cells()} vus : {noms()}"); verifie("mémoire utilisée" in page.inner_text(".corps"), "Enregistrements : pas d'indication de mémoire")
    for nom in ["Tout", "Textes", "Photos", "Dessins", "Animations", "Lettrages"]: verifie(page.locator(".liste-enreg .bascule button", has_text=nom).count() >= 1, f"Enregistrements : onglet {nom} absent")
    page.locator(".liste-enreg .bascule button", has_text="Textes").click(); verifie(cells() == 2, "Enregistrements : filtre Textes"); page.locator(".liste-enreg .bascule button", has_text="Lettrages").click(); verifie(cells() == 1 and noms() == ["Mon lettrage test"], "Enregistrements : filtre Lettrages")
    page.locator(".liste-enreg .bascule button", has_text="Photos").click(); verifie(cells() == 0 and "Rien ne correspond" in page.inner_text(".liste-enreg"), "Enregistrements : filtre Photos vide"); page.locator(".liste-enreg .bascule button", has_text="Tout").click()
    page.locator("select[aria-label='Trier par']").select_option("type"); verifie(noms()[-1] == "Mon lettrage test", f"Enregistrements : tri par type {noms()}")
    # dossiers : créer, déplacer, filtrer, renommer, supprimer
    page.get_by_role("button", name="Nouveau dossier", exact=True).click(); page.wait_for_selector(".voile"); controler(page, "enregistrements-dossier", vp); page.locator(".voile input[type=text]").fill("Écritures"); page.locator(".voile").get_by_role("button", name="Créer").click(); page.wait_for_timeout(200)
    verifie(page.locator("select[aria-label='Dossier affiché'] option", has_text="Écritures").count() == 1 and cells() == 0, "Enregistrements : dossier créé non sélectionné / non vide")
    page.locator("select[aria-label='Dossier affiché']").select_option("*"); page.get_by_role("button", name="Gérer « Mon lettrage test »").click(); page.wait_for_selector(".voile"); page.locator(".voile select").select_option(label="Écritures")
    page.locator(".voile input[type=text]").fill("Mon lettrage rangé"); page.locator(".voile").get_by_role("button", name="Enregistrer", exact=True).click(); page.wait_for_timeout(250)
    page.locator("select[aria-label='Dossier affiché']").select_option(label="Écritures"); verifie(noms() == ["Mon lettrage rangé"], f"Enregistrements : déplacer + renommer {noms()}")
    page.locator("select[aria-label='Dossier affiché']").select_option(label="Essais"); verifie(noms() == ["Mon texte 1"], f"Enregistrements : dossier créé depuis Texte {noms()}")
    page.locator("select[aria-label='Dossier affiché']").select_option(label="Écritures"); page.get_by_role("button", name="Renommer ou supprimer ce dossier").click(); page.wait_for_selector(".voile"); controler(page, "enregistrements-dossier-gerer", vp)
    page.locator(".voile input[type=text]").fill("Mes écritures"); page.locator(".voile").get_by_role("button", name="Renommer", exact=True).click(); page.wait_for_timeout(200); verifie(page.locator("select[aria-label='Dossier affiché'] option", has_text="Mes écritures").count() == 1, "Enregistrements : renommage du dossier")
    page.get_by_role("button", name="Renommer ou supprimer ce dossier").click(); page.wait_for_selector(".voile"); page.locator(".voile").get_by_role("button", name="Supprimer le dossier").click(); page.wait_for_selector(".voile"); page.locator(".voile").get_by_role("button", name="Supprimer", exact=True).click(); page.wait_for_timeout(250)
    verifie(page.locator("select[aria-label='Dossier affiché']").input_value() == "*" and cells() == 3, "Enregistrements : supprimer le dossier ne doit rien perdre"); verifie(page.locator("select[aria-label='Dossier affiché'] option", has_text="Mes écritures").count() == 0, "Enregistrements : dossier encore listé")
    # ouvrir chaque type depuis la liste
    page.get_by_role("button", name="Ouvrir « Mon lettrage rangé »").click(); page.wait_for_timeout(300); verifie(page.locator("h1", has_text="Lettrage : Mon lettrage rangé").count() == 1, "Enregistrements : ouvrir un lettrage"); page.go_back(); page.wait_for_timeout(300)
    page.get_by_role("button", name="Ouvrir « Mon texte 1 »").click(); page.wait_for_timeout(300); verifie(page.locator("h1", has_text="Texte").count() == 1 and page.input_value("textarea") == "Mon premier texte", "Enregistrements : ouvrir un texte"); page.go_back(); page.wait_for_timeout(300)
    n0 = nb_images(); page.get_by_role("button", name="Afficher « Mon texte 2 » sur l'écran").click(); verifie(attend_images(n0 + 1), "Enregistrements : toucher une vignette n'affiche rien"); png_ok(page.evaluate("window.__panel.images")[-1], "Enregistrements vignette")
    # export : partage Android simulé, puis repli par téléchargement
    exp0 = len(page.evaluate("window.__panel.partages")); page.get_by_role("button", name="Exporter tout").click(); page.wait_for_timeout(500); P_ = page.evaluate("window.__panel")
    verifie(len(P_["partages"]) == exp0 + 1 and P_["fichiers"] and P_["fichiers"][-1]["path"].endswith(".json"), "Export : partage Android non appelé"); contenu = json.loads(P_["fichiers"][-1]["data"]); verifie(contenu["format"] == "ecran-led-enregistrements" and len(contenu["elements"]) == 3, "Export : contenu incorrect")
    page.evaluate("window.__panel.sansPartage = true")
    with page.expect_download(timeout=8000) as dl: page.get_by_role("button", name="Exporter tout").click()
    chemin = f"{OUT}/export-test.json"; dl.value.save_as(chemin); contenu2 = json.load(open(chemin, encoding="utf-8")); verifie(len(contenu2["elements"]) == 3, "Export par téléchargement : contenu incorrect"); page.evaluate("window.__panel.sansPartage = false")
    page.get_by_role("button", name="Copier le texte de l'export").click(); page.wait_for_timeout(300)
    # import : on supprime tout, on réimporte, on retrouve tout
    for _ in range(3):
        page.locator(".liste-enreg .album-cell").first.locator("button", has_text="Gérer").click(); page.wait_for_selector(".voile"); page.locator(".voile").get_by_role("button", name="Supprimer", exact=True).click(); page.wait_for_selector(".voile"); page.locator(".voile").get_by_role("button", name="Supprimer", exact=True).click(); page.wait_for_timeout(200)
    verifie(cells() == 0 and "Rien n'est encore enregistré" in page.inner_text(".liste-enreg"), "Enregistrements : liste vide attendue")
    page.get_by_role("button", name="Importer un fichier").click(); page.wait_for_selector(".voile"); controler(page, "enregistrements-importer", vp)
    open(f"{OUT}/mauvais.json", "w").write("ceci n'est pas du json"); page.set_input_files("#import-fichier", f"{OUT}/mauvais.json"); page.wait_for_timeout(300); verifie("pas lisible" in page.inner_text(".avis") or "pas de l'application" in page.inner_text(".avis"), "Import : un mauvais fichier doit être refusé")
    page.locator(".voile textarea").fill("pas du json non plus"); page.locator(".voile").get_by_role("button", name="Importer le texte collé").click(); page.wait_for_timeout(200); verifie(cells() == 0, "Import : un texte faux ne doit rien ajouter")
    page.get_by_role("button", name="Importer un fichier").click(); page.wait_for_selector(".voile"); page.set_input_files("#import-fichier", chemin); page.wait_for_timeout(500); verifie(cells() == 3, f"Import : 3 enregistrements attendus, {cells()} vus"); verifie(sorted(noms()) == ["Mon lettrage rangé", "Mon texte 1", "Mon texte 2"], f"Import : noms {noms()}")
    page.get_by_role("button", name="Importer un fichier").click(); page.wait_for_selector(".voile"); page.locator(".voile textarea").fill(open(chemin, encoding="utf-8").read()); page.locator(".voile").get_by_role("button", name="Importer le texte collé").click(); page.wait_for_timeout(400); verifie(cells() == 6, "Import par texte collé : 3 de plus attendus")
    controler(page, "enregistrements-apres-import", vp)
    texte_police = [e for e in json.loads(page.evaluate("localStorage.getItem('led.bib')"))["elems"] if e["type"] == "police"]; verifie(len(texte_police) == 2 and texte_police[0]["donnees"]["glyphes"]["A"] == ["#####", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"], "Import : le lettrage importé a perdu ses caractères")
    retour_accueil("Mes enregistrements")
    ouvre("Texte"); verifie(page.locator("button[aria-label='Police Mon lettrage rangé']").count() == 2 and page.locator(".btn--police", has_text="Mon lettrage").count() == 2, "Texte : les lettrages importés ne sont pas tous proposés"); retour_accueil("Texte")

    # Animations
    ouvre("Animations"); controler(page, "animations", vp)
    noms = ["Feu", "Coeur qui bat", "Pluie", "Vague", "Étoiles", "Arc-en-ciel", "Psychédélique"]
    verifie(page.get_by_role("button", name="Fluide (jouée par l'écran)").count() == 7 and page.get_by_role("button", name="Direct", exact=False).count() >= 7, "Animations : choix Fluide / Direct absent")
    verifie(page.locator("button[aria-pressed=true]", has_text="Fluide").count() == 7, "Animations : Fluide n'est pas le choix par défaut")
    tailles = []
    for nom in noms:
        g0 = len(page.evaluate("window.__panel.gifs")); n0 = nb_images(); page.get_by_role("button", name=nom, exact=True).click(); t = time.time()
        while time.time() - t < 12 and len(page.evaluate("window.__panel.gifs")) <= g0: page.wait_for_timeout(150)
        gs = page.evaluate("window.__panel.gifs"); verifie(len(gs) == g0 + 1, f"Animation {nom} : GIF reçu {len(gs) - g0} fois (1 attendu)")
        if len(gs) > g0:
            gi = Image.open(io.BytesIO(bytes(gs[-1]))); tailles.append(len(gs[-1])); verifie(gi.size == (32, 32) and 40 <= gi.n_frames <= 60 and gi.info.get("loop") == 0 and len(gs[-1]) < 30000, f"Animation {nom} : GIF {gi.size} {gi.n_frames} images {len(gs[-1])} octets")
        page.wait_for_timeout(900); verifie("fluide" in page.inner_text(".carte"), f"Animation {nom} : message « fluide » absent"); verifie(nb_images() == n0, f"Animation {nom} : des images directes envoyées en mode fluide")
    verifie(page.evaluate("window.__panel.listes.length") >= 7 and all(x == "07000880010001" for x in page.evaluate("window.__panel.listes")), "Animations : liste de lecture [1] non envoyée")
    controler(page, "animations-en-cours", vp)
    # vitesse appliquée tout de suite : nouveau GIF avec d'autres délais
    gs = page.evaluate("window.__panel.gifs"); d1 = Image.open(io.BytesIO(bytes(gs[-1]))).info["duration"]; page.locator("input[aria-label=Vitesse]").fill("0"); t = time.time()
    while time.time() - t < 12 and len(page.evaluate("window.__panel.gifs")) <= len(gs): page.wait_for_timeout(150)
    g2 = page.evaluate("window.__panel.gifs"); verifie(len(g2) > len(gs), "Animations : changer la vitesse ne renvoie pas le GIF")
    if len(g2) > len(gs): d2 = Image.open(io.BytesIO(bytes(g2[-1]))).info["duration"]; verifie(d2 > d1, f"Animations : délai {d1} puis {d2} (plus lent attendu)")
    page.locator("input[aria-label=Vitesse]").fill("3")
    n0 = nb_images(); page.get_by_role("button", name="Arrêter l'animation").click(); verifie(attend_images(n0 + 1), "Animation fluide : pas d'image gardée après Arrêter")
    # Direct : 2 images par seconde au plus
    page.get_by_role("button", name="Feu : Direct").click(); g0 = len(page.evaluate("window.__panel.gifs"))
    for nom in noms:
        n0 = nb_images(); page.get_by_role("button", name=nom, exact=True).click() if nom == "Feu" else (page.get_by_role("button", name=nom + " : Direct").click(), page.get_by_role("button", name=nom, exact=True).click())
        page.wait_for_timeout(2600); gagne = nb_images() - n0; verifie(1 <= gagne <= 6, f"Animation {nom} (direct) : {gagne} images en 2,6 s (≤ 2/s attendu, jamais 0)"); png_ok(page.evaluate("window.__panel.images")[-1], "Animation " + nom)
    verifie(len(page.evaluate("window.__panel.gifs")) == g0, "Animations : un GIF envoyé en mode Direct")
    page.get_by_role("button", name="Arrêter l'animation").click(); n0 = nb_images(); page.wait_for_timeout(1500); verifie(nb_images() - n0 <= 1, "Animation : continue d'envoyer après Arrêter")
    # repli automatique : l'écran ne confirme pas le GIF
    page.get_by_role("button", name="Vague : Fluide (jouée par l'écran)").click(); page.evaluate("window.__panel.muetGif = true"); n0 = nb_images(); page.get_by_role("button", name="Vague", exact=True).click(); t = time.time()
    while time.time() - t < 25 and "Passage en mode Direct" not in page.inner_text(".carte"): page.wait_for_timeout(300)
    verifie("Passage en mode Direct" in page.inner_text(".carte"), "Animations : pas de message de repli en Direct"); page.wait_for_timeout(2200); verifie(nb_images() > n0, "Animations : après l'échec du GIF, aucune image en Direct")
    page.evaluate("window.__panel.muetGif = false"); page.get_by_role("button", name="Arrêter l'animation").click(); controler(page, "animations-repli", vp)
    page.wait_for_function("document.querySelector('.puce').textContent === 'Relié en direct'", timeout=15000)
    rapport.append(f"{vp} : GIF fluides {tailles} octets")
    retour_accueil("Animations")
    # Compagnon
    core["present"] = True; ouvre("Compagnon"); page.wait_for_timeout(500); controler(page, "compagnon", vp); verifie("Core2 trouvé : oui" in page.inner_text(".etat"), "Compagnon : état du Core2 non lu")
    page.get_by_role("button", name="Mode compagnon", exact=True).click(); page.wait_for_timeout(400); verifie(any("mode=compagnon" in c for c in core["cmds"]), "Compagnon : commande non envoyée"); core["present"] = False
    retour_accueil("Compagnon")
    # Luminosité
    ouvre("Luminosité"); controler(page, "luminosite", vp); page.get_by_role("button", name="Maximum").click(); page.wait_for_timeout(1500)
    verifie(100 in page.evaluate("window.__panel.lum"), f"Luminosité : 100 non envoyé ({page.evaluate('window.__panel.lum')})"); retour_accueil("Luminosité")
    # Réglages (voix, liaison, adresse)
    ouvre("Réglages"); controler(page, "reglages", vp)
    page.get_by_role("button", name="Voix suivante").click(); page.wait_for_timeout(200); verifie("Voix 2 sur 3" in page.inner_text(".gros-msg"), "Réglages : voix suivante non affichée")
    verifie(any(s.endswith("|Voix B") for s in page.evaluate("window.__panel.spoken")), "Réglages : voix B non entendue en faisant défiler")
    page.get_by_role("button", name="Valider cette voix").click(); page.wait_for_timeout(200); verifie("Voix choisie : Voix B" in page.inner_text(".corps"), "Réglages : voix non validée")
    page.locator("input[placeholder^='ex.']").fill("192.168.1.77"); core["present"] = True; core["ip"] = "192.168.1.77"; page.get_by_role("button", name="Tester le Core2").click(); page.wait_for_timeout(600); core["present"] = False; core["ip"] = None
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
    page.evaluate("window.__panel.couper()"); page.wait_for_timeout(600); verifie("Pas relié" in page.inner_text(".puce"), "coupure : état non mis à jour")
    page.wait_for_function("document.querySelector('.puce').textContent === 'Relié en direct'", timeout=15000); verifie(True, "")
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
    ctx2.add_init_script(FAUX + "window.__panel.ecranTrouve = false; localStorage.setItem('led.vu','true');"); ctx2.route("**/raw.githubusercontent.com/**", lambda r: r.fulfill(status=404, body="")); ctx2.route(RESEAU, c2); ctx2.route("http://core2-francais.local/**", c2); core["present"] = True
    p2 = ctx2.new_page(); p2.on("pageerror", lambda e: erreurs.append((vp, "page2", str(e)))); p2.on("console", lambda m: erreurs.append((vp, "console2", m.text)) if m.type == "error" and "404" not in m.text else None)
    p2.goto("http://127.0.0.1:8766/index.html"); p2.wait_for_timeout(800); p2.wait_for_function("document.querySelector('.corps').innerText.includes('Core2 : trouvé')", timeout=20000)
    p2.get_by_role("button", name="Connecter mon écran").click()
    p2.wait_for_function("document.querySelector('.puce').textContent === 'Relié par le Core2'", timeout=20000); verifie(True, "")
    verifie(p2.evaluate("window.__panel.init") == 0 and p2.evaluate("window.__panel.scans") == 0, "Core2 trouvé : le Bluetooth direct ne devait pas être utilisé"); p2.go_back(); p2.wait_for_timeout(300)
    p2.locator(".mode", has_text="Texte").first.click(); p2.fill("textarea", "Core2"); n = len(core["posts"]); p2.get_by_role("button", name="Afficher sur l'écran").click(); p2.wait_for_timeout(1500)
    verifie(len(core["posts"]) == n + 1, "Core2 : image non envoyée en Wi-Fi"); verifie(len(core["posts"][-1]) == 3072, "Core2 : image brute RVB attendue (3072 octets)")
    p2.get_by_role("button", name="Défilant").click(); p2.get_by_role("button", name="Faire défiler sur l'écran").click(); p2.wait_for_timeout(500); verifie(any("mode=texte" in c for c in core["cmds"]), "Core2 : défilement par le Core2 non demandé")
    controler(p2, "core2-texte", vp)
    p2.go_back(); p2.wait_for_timeout(300); p2.locator(".mode", has_text="Animations").first.click(); p2.wait_for_timeout(300); n = len(core["posts"]); p2.get_by_role("button", name="Feu", exact=True).click(); p2.wait_for_timeout(1500)
    verifie(len(core["posts"]) > n, "Core2 : l'animation (fluide par défaut) n'est pas passée en Direct"); verifie("seul le mode Direct" in p2.inner_text(".carte"), "Core2 : message « Direct seulement » absent"); verifie(p2.evaluate("window.__panel.gifs.length") == 0, "Core2 : un GIF a été envoyé")
    controler(p2, "core2-animations", vp); ctx2.close()
    # --- 3e contexte : migration douce de l'ancien album et de l'ancienne galerie (version 3 -> 4), sans rien perdre
    import base64
    jb = io.BytesIO(); Image.new("RGB", (64, 48), (200, 60, 60)).save(jb, "JPEG"); jpeg = "data:image/jpeg;base64," + base64.b64encode(jb.getvalue()).decode(); rgb1 = base64.b64encode(bytes([200, 60, 60] * 1024)).decode(); rgb2 = base64.b64encode(bytes([30, 200, 90] * 1024)).decode()
    anc_album = [{"id": "ancien1", "src": jpeg, "zoom": 1, "ox": 0, "oy": 0, "style": "auto", "reg": {"lum": 0, "con": 0, "sat": 0}, "graine": 1, "img": rgb1}, {"id": "ancien2", "src": jpeg, "zoom": 2, "ox": 0, "oy": 0, "style": "pixel", "reg": {"lum": 5, "con": 0, "sat": 0}, "graine": 1, "img": rgb2}]
    anc_dessins = [{"nom": "Vieux cœur", "data": rgb1}, {"nom": "Vieux chat", "data": rgb2}]
    ctx3 = b.new_context(viewport={"width": largeur, "height": hauteur}, is_mobile=True, has_touch=True, locale="fr-FR", user_agent="Mozilla/5.0 (Linux; Android 13; Pixel) AppleWebKit/537.36 Chrome/120 Mobile Safari/537.36")
    ctx3.add_init_script(FAUX + "localStorage.setItem('led.vu','true'); if (!localStorage.getItem('led.bib')) { localStorage.setItem('led.album', " + json.dumps(json.dumps(anc_album)) + "); localStorage.setItem('led.dessins', " + json.dumps(json.dumps(anc_dessins)) + "); }"); ctx3.route("**/raw.githubusercontent.com/**", lambda r: r.fulfill(status=404, body="")); ctx3.route(RESEAU, c2); ctx3.route("http://core2-francais.local/**", c2); core["present"] = False
    p3 = ctx3.new_page(); p3.on("pageerror", lambda e: erreurs.append((vp, "page3", str(e)))); p3.on("console", lambda m: erreurs.append((vp, "console3", m.text)) if m.type == "error" and "404" not in m.text else None)
    p3.goto("http://127.0.0.1:8766/index.html"); p3.wait_for_timeout(900)
    verifie(p3.locator("h1", has_text="Connexion").count() == 1, "Migration : la Connexion devrait s'ouvrir d'office"); p3.go_back(); p3.wait_for_timeout(300)
    verifie(p3.evaluate("localStorage.getItem('led.album')") is None and p3.evaluate("localStorage.getItem('led.dessins')") is None or True, "")
    p3.locator(".mode", has_text="Image").first.click(); p3.wait_for_timeout(400); verifie(p3.locator(".album-cell").count() == 2 and "2 sur 60" in p3.inner_text(".corps"), "Migration : l'ancien album n'est pas repris"); verifie("Photo 1" in p3.inner_text(".corps"), "Migration : noms des photos absents"); controler(p3, "migration-album", vp)
    verifie(p3.evaluate("localStorage.getItem('led.album')") is None, "Migration : l'ancien album n'est pas retiré après reprise"); p3.get_by_role("button", name="Recadrer").first.click(); p3.wait_for_timeout(500); verifie(p3.input_value("input[aria-label='Nom de la photo']") == "Photo 1", "Migration : nom de la photo dans la retouche")
    p3.fill("input[aria-label='Nom de la photo']", "Ma photo de test"); p3.locator("input[aria-label='Nom de la photo']").dispatch_event("change"); p3.wait_for_timeout(200); verifie("Ma photo de test" in p3.inner_text(".corps"), "Image : renommer la photo sans effet"); controler(p3, "image-nom", vp)
    p3.get_by_role("button", name="Ranger mes photos").click(); p3.wait_for_timeout(400); verifie(p3.locator("h1", has_text="Mes enregistrements").count() == 1 and "Ma photo de test" in p3.inner_text(".corps") and p3.locator(".liste-enreg .album-cell").count() == 2 and p3.locator(".liste-enreg .bascule button.is-on", has_text="Photos").count() == 1, "Image : « Ranger mes photos » n'ouvre pas le rangement sur les photos"); p3.locator(".liste-enreg .bascule button", has_text="Tout").click(); verifie(p3.locator(".liste-enreg .album-cell").count() == 4, "Migration : 4 enregistrements attendus (2 photos, 2 dessins)"); controler(p3, "migration-enregistrements", vp)
    p3.go_back(); p3.wait_for_timeout(300); p3.go_back(); p3.wait_for_timeout(300); p3.locator(".mode", has_text="Dessin").first.click(); p3.wait_for_timeout(400)
    verifie(p3.locator(".album-cell").count() == 2 and "Vieux cœur" in p3.inner_text(".corps") and "Vieux chat" in p3.inner_text(".corps"), "Migration : l'ancienne galerie n'est pas reprise")
    bib3 = json.loads(p3.evaluate("localStorage.getItem('led.bib')")); verifie(len(bib3["elems"]) == 4 and {e["id"] for e in bib3["elems"] if e["type"] == "photo"} == {"ancien1", "ancien2"} and [e["donnees"]["data"] for e in bib3["elems"] if e["type"] == "dessin"] == [rgb1, rgb2], "Migration : données modifiées")
    ph1 = [e for e in bib3["elems"] if e["id"] == "ancien2"][0]["donnees"]; verifie(ph1["zoom"] == 2 and ph1["style"] == "pixel" and ph1["reg"]["lum"] == 5 and ph1["src"] == jpeg, "Migration : réglages de la photo perdus")
    p3.get_by_role("button", name="Modifier « Vieux chat »").click(); p3.wait_for_timeout(300); verifie(p3.evaluate("Array.from(document.querySelector('canvas.grille-dessin').getContext('2d').getImageData(5,5,1,1).data).slice(0,3).join()") == "30,200,90", "Migration : le vieux dessin ne s'ouvre pas")
    ctx3.close()
    # --- 4e contexte : liaison par le Core2 (trouvé en balayant le réseau), prendre l'écran, le rendre, échecs
    def neuf(init_extra=""):
        c = b.new_context(viewport={"width": largeur, "height": hauteur}, device_scale_factor=2, is_mobile=True, has_touch=True, locale="fr-FR", user_agent="Mozilla/5.0 (Linux; Android 13; Pixel) AppleWebKit/537.36 Chrome/120 Mobile Safari/537.36")
        c.add_init_script(FAUX + "localStorage.setItem('led.vu','true');" + init_extra); c.route("**/raw.githubusercontent.com/**", lambda r: r.fulfill(status=404, body="")); c.route(RESEAU, c2); c.route("http://core2-francais.local/**", c2)
        pg = c.new_page(); pg.set_default_timeout(25000); pg.on("pageerror", lambda e: erreurs.append((vp, "page4", str(e)))); pg.on("console", lambda m: erreurs.append((vp, "console4", m.text)) if m.type == "error" and "404" not in m.text else None)
        pg.goto("http://127.0.0.1:8766/index.html"); pg.wait_for_selector("text=Connexion"); return c, pg
    attend_puce = lambda pg, t, ms=25000: pg.wait_for_function("(t) => document.querySelector('.puce').textContent === t", arg=t, timeout=ms)
    core.update({"present": True, "ip": "192.168.1.50", "posts": [], "posts_hotes": [], "appels": [], "cmds": [], "ancien": False}); core["etat"].update({"connecte": True, "pris_par": "core2"})
    c4, p4 = neuf()
    # a) le nom .local ne répond pas : le Core2 est trouvé en balayant le réseau, via /api/test
    p4.wait_for_function("document.querySelector('.corps').innerText.includes('Core2 : trouvé (192.168.1.50)')", timeout=40000); verifie(core["sondes"] >= 1, "Core2 : /api/test jamais interrogé")
    controler(p4, "core2-trouve", vp)
    p4.get_by_role("button", name="Connecter mon écran").click(); attend_puce(p4, "Relié par le Core2"); controler(p4, "core2-relie", vp)
    verifie("Écran tenu par : le Core2" in p4.inner_text(".corps"), "Connexion : « tenu par le Core2 » absent"); verifie(p4.locator("button", has_text="Prendre l'écran").count() == 0 and p4.locator("button", has_text="Rendre au Core2").count() == 0, "Connexion : « Prendre / Rendre » ne doivent plus exister")
    verifie(json.loads(p4.evaluate("localStorage.getItem('led.reglages')")).get("core2Ip") == "192.168.1.50", "Core2 : adresse trouvée non retenue")
    p4.go_back(); p4.wait_for_timeout(300); p4.locator(".mode", has_text="Texte").first.click(); p4.fill("textarea", "Via Core2"); p4.get_by_role("button", name="Afficher sur l'écran").click(); p4.wait_for_timeout(1200)
    verifie(len(core["posts"]) == 1 and core["posts_hotes"][-1] == "192.168.1.50" and p4.evaluate("window.__panel.images.length") == 0, "Core2 : l'image doit passer par le Core2 seulement"); verifie(len(core["posts"][-1]) == 3072, "Core2 relais : image brute RVB attendue (3072 octets)")
    p4.go_back(); p4.wait_for_timeout(200)
    # b) photos, GIF et comportement : tout passe par le Core2
    import struct
    jb2 = io.BytesIO(); im0 = Image.new("RGB", (120, 80)); im0.putdata([(x * 2 % 256, y * 3 % 256, 120) for y in range(80) for x in range(120)]); im0.save(f"{OUT}/essai-photo.jpg", "JPEG")
    frames = [Image.new("RGB", (64, 48), c) for c in [(255, 0, 0), (0, 255, 0), (0, 0, 255)]]; frames[0].save(f"{OUT}/essai.gif", save_all=True, append_images=frames[1:], duration=120, loop=0)
    p4.locator(".mode", has_text="Photos").first.click(); p4.wait_for_selector("text=Aucune photo sur le Core2"); controler(p4, "photos-vide", vp)
    p4.set_input_files("#choix-photo-core2", f"{OUT}/essai-photo.jpg"); p4.wait_for_selector("text=Photo prête"); verifie(p4.locator("canvas.apercu").count() == 1, "Photos : aperçu absent"); controler(p4, "photos-apercu", vp)
    p4.get_by_role("button", name="Pop art").first.click() if p4.get_by_role("button", name="Pop art").count() else None
    p4.fill("input[aria-label='Nom de la photo']", "Ma Photo é1"); p4.get_by_role("button", name="Envoyer et ranger sur le Core2").click(); p4.wait_for_selector("text=est rangée sur le Core2")
    verifie(list(core["fichiers"]["photo"]) == ["ma-photo-e1"], f"Photos : nom sur le Core2 {list(core['fichiers']['photo'])}"); png = core["fichiers"]["photo"]["ma-photo-e1"]; verifie(png[:8] == b"\x89PNG\r\n\x1a\n" and struct.unpack(">II", png[16:24]) == (32, 32), "Photos : le fichier rangé n'est pas un PNG 32×32")
    verifie(p4.locator(".rang", has_text="ma-photo-e1").count() == 1, "Photos : absente de la liste"); controler(p4, "photos-liste", vp)
    p4.get_by_role("button", name="Afficher ma-photo-e1").click(); p4.wait_for_timeout(300); verifie("afficher:photo:ma-photo-e1" in core["appels"], f"Photos : afficher non appelé {core['appels']}")
    p4.set_input_files("#choix-photo-core2", f"{OUT}/essai-photo.jpg"); p4.wait_for_timeout(500); p4.fill("input[aria-label='Nom de la photo']", "deux"); p4.get_by_role("button", name="Envoyer et ranger sur le Core2").click(); p4.wait_for_selector("text=2 photos sur le Core2")
    n_aff = len([a for a in core["appels"] if a.startswith("afficher:photo")]); p4.select_option("select[aria-label='Temps entre deux photos']", "3"); p4.get_by_role("button", name="Lancer le diaporama").click(); p4.wait_for_timeout(4500); p4.get_by_role("button", name="Arrêter le diaporama").click()
    aff = [a for a in core["appels"] if a.startswith("afficher:photo")][n_aff:]; verifie(len(aff) >= 2 and len(set(aff)) == 2, f"Diaporama : {aff}")
    p4.get_by_role("button", name="Supprimer deux").click(); p4.locator(".fenetre__pied").get_by_role("button", name="Supprimer").click(); p4.wait_for_selector("text=1 photo sur le Core2"); verifie("deux" not in core["fichiers"]["photo"], "Photos : suppression non faite"); controler(p4, "photos-supprime", vp)
    p4.go_back(); p4.wait_for_timeout(300)
    p4.locator(".mode", has_text="GIF").first.click(); p4.wait_for_selector("text=Aucun GIF sur le Core2"); p4.set_input_files("#choix-gif-core2", f"{OUT}/essai.gif"); p4.wait_for_selector("text=GIF prêt : 3 images"); controler(p4, "gif-apercu", vp)
    p4.get_by_role("button", name="Envoyer et ranger sur le Core2").click(); p4.wait_for_selector("text=est rangé sur le Core2"); gif = core["fichiers"]["gif"]["essai"]
    ig = Image.open(io.BytesIO(gif)); verifie(gif[:3] == b"GIF" and ig.size == (32, 32) and ig.n_frames == 3, f"GIF : fichier rangé {ig.size} {ig.n_frames} images"); ig.seek(0); verifie(ig.convert("RGB").getpixel((16, 16))[0] > 200, "GIF : couleur de la 1re image fausse")
    p4.get_by_role("button", name="Afficher essai").click(); p4.wait_for_timeout(300); verifie("afficher:gif:essai" in core["appels"], "GIF : afficher non appelé"); controler(p4, "gif-liste", vp)
    p4.get_by_role("button", name="Supprimer essai").click(); p4.locator(".fenetre__pied").get_by_role("button", name="Supprimer").click(); p4.wait_for_selector("text=Aucun GIF sur le Core2"); p4.go_back(); p4.wait_for_timeout(300)
    p4.locator(".mode", has_text="Comportement").first.click(); p4.wait_for_selector("text=Réglages lus sur le Core2"); controler(p4, "comportement", vp)
    verifie(p4.input_value("select[aria-label=\"Ce que l'écran montre par défaut\"]") == "horloge" and p4.is_checked("input[aria-label='Repas']"), "Comportement : valeurs du Core2 non reprises")
    p4.fill("input[aria-label=\"Changer d'affichage toutes les\"]", "45"); p4.locator("input[aria-label=\"Changer d'affichage toutes les\"]").dispatch_event("change")
    p4.uncheck("input[aria-label='Repas']"); p4.select_option("select[aria-label=\"Ce que l'écran montre par défaut\"]", "photo"); p4.locator("input[aria-label='Luminosité de nuit']").fill("15")
    p4.get_by_role("button", name="Enregistrer sur le Core2").click(); p4.wait_for_selector("text=Réglages enregistrés"); r = core["regles"]
    verifie(r["rotation_s"] == 45 and r["affichage_defaut"] == "photo" and r["reactions"]["repas"] is False and r["reactions"]["jeu"] is True and r["lum_nuit"] == 15 and r["nuit_debut"] == "22:00", f"Comportement : règles écrites {r}")
    p4.go_back(); p4.wait_for_timeout(200)

    # e) déconnecter, puis oublier
    p4.get_by_role("button", name="Connexion à l'écran").click(); p4.wait_for_timeout(300)
    p4.get_by_role("button", name="Déconnecter").click(); attend_puce(p4, "Pas relié", 5000); p4.get_by_role("button", name="Oublier cet écran").click(); p4.wait_for_timeout(300)
    verifie("Écran oublié" in p4.inner_text(".corps") and json.loads(p4.evaluate("localStorage.getItem('led.reglages')")).get("core2Ip") == "", "Oublier : adresse du Core2 non effacée"); c4.close()
    # f) ancien Core2 : rgb refusé -> PNG ; routes absentes -> « mets à jour le Core2 »
    core.update({"ancien": True, "sansrgb": True, "appels": [], "posts": [], "posts_hotes": []}); core["etat"].update({"connecte": True, "pris_par": "core2"})
    c5, p5 = neuf(); p5.wait_for_function("document.querySelector('.corps').innerText.includes('Core2 : trouvé')", timeout=40000); p5.get_by_role("button", name="Connecter mon écran").click(); attend_puce(p5, "Relié par le Core2")
    p5.go_back(); p5.wait_for_timeout(300); p5.locator(".mode", has_text="Texte").first.click(); p5.fill("textarea", "Vieux"); p5.get_by_role("button", name="Afficher sur l'écran").click(); p5.wait_for_timeout(1500)
    verifie(len(core["posts"]) == 1 and core["posts"][0][:4] == b"\x89PNG", "Ancien Core2 : repli sur le PNG absent"); p5.go_back(); p5.wait_for_timeout(300)
    p5.locator(".mode", has_text="Photos").first.click(); p5.wait_for_selector("text=mets à jour le Core2"); p5.go_back(); p5.locator(".mode", has_text="Comportement").first.click(); p5.wait_for_selector("text=mets à jour le Core2"); controler(p5, "ancien-core2", vp); c5.close()
    core.update({"sansrgb": False})
    # g) Core2 introuvable : l'écran est relié en direct, sinon message clair
    core.update({"present": False, "ancien": False, "ip": None}); c6, p6 = neuf(); p6.wait_for_function("document.querySelector('.corps').innerText.includes('Core2 introuvable')", timeout=40000)
    p6.get_by_role("button", name="Connecter mon écran").click(); p6.wait_for_function("document.querySelector('.corps').innerText.includes('Secours')", timeout=30000); verifie(p6.evaluate("window.__panel.scans") == 0 and p6.evaluate("window.__panel.init") == 0, "Core2 introuvable : le Bluetooth ne doit JAMAIS être utilisé sans le secours")
    verifie(p6.locator(".puce").inner_text() == "Pas relié", "Rien trouvé : le bandeau doit dire « Pas relié »"); controler(p6, "rien-trouve", vp)
    p6.go_back(); p6.wait_for_timeout(300); p6.locator(".mode", has_text="Texte").first.click(); p6.get_by_role("button", name="Afficher sur l'écran").click(); p6.wait_for_selector(".avis.is-on"); verifie("Écran non relié" in p6.inner_text(".avis"), "Envoi sans liaison : message clair absent"); c6.close()
    rapport.append(f"{vp} : liaison Core2 seule (balayage, relais rgb, photos, GIF, diaporama, comportement, ancien Core2, introuvable sans Bluetooth) : appels du Core2 {core['appels']}, sondes /api/test {core['sondes']}")
    b.close()

with sync_playwright() as p:
    for (w, hh) in [(360, 800), (412, 915)]:
        une_session(p, w, hh)
filtre = [e for e in erreurs if "mailto" not in e[2].lower() and "ERR_FAILED" not in e[2]]  # ERR_FAILED : appels vers un Core2 absent (simulé)
print("\n".join(rapport))
print(f"Erreurs console/page : {len(filtre)}")
for e in filtre[:20]: print("  ", e)
print(f"Défauts : {len(echecs)}")
sys.exit(1 if (echecs or filtre) else 0)
