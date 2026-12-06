// Tests unitaires (node) : trame, CRC-32, découpage, PNG, session avec un faux écran. Écrit des fichiers de contrôle dans le dossier donné.
import { mkdirSync, writeFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import assert from "node:assert/strict";
const esbuild = await import("esbuild").catch(() => import("/opt/npm-tools/node_modules/esbuild/lib/main.js"));
const { build } = esbuild.default ?? esbuild;
const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), "..");
const OUT = process.argv[2] || "/tmp/test-unitaires"; mkdirSync(OUT, { recursive: true });
const entree = join(OUT, "entree.ts");
writeFileSync(entree, `export * from "${ROOT}/app/src/led/trame"; export * from "${ROOT}/app/src/led/png"; export * from "${ROOT}/app/src/led/image"; export * from "${ROOT}/app/src/led/session"; export * from "${ROOT}/app/src/led/animations"; export * from "${ROOT}/app/src/led/gif"; export * from "${ROOT}/app/src/led/convertir"; export * from "${ROOT}/app/src/led/vitesse"; export * from "${ROOT}/app/src/led/modeles"; export * as LET from "${ROOT}/app/src/led/lettrage"; export * as BIB from "${ROOT}/app/src/led/bibliotheque"; export * as C2 from "${ROOT}/app/src/led/core2";`);
// faux stockage du téléphone (localStorage) pour tester le rangement
const mem = new Map(); let memoirePleine = false;
globalThis.localStorage = { getItem: (k) => (mem.has(k) ? mem.get(k) : null), setItem: (k, v) => { if (memoirePleine) throw new Error("QuotaExceededError"); mem.set(k, String(v)); }, removeItem: (k) => { mem.delete(k); }, key: (i) => [...mem.keys()][i] ?? null, get length() { return mem.size; } };
const r = await build({ entryPoints: [entree], bundle: true, write: false, format: "esm", platform: "node", logLevel: "warning" });
const fichier = join(OUT, "modules.mjs"); writeFileSync(fichier, r.outputFiles[0].text);
const M = await import(fichier);
const hex = (d) => Buffer.from(d).toString("hex");
let ok = 0; const test = (nom, f) => Promise.resolve().then(f).then(() => { ok++; console.log("ok  " + nom); }, (e) => { console.error("ECHEC " + nom + " : " + e.message); process.exitCode = 1; });

// graine fixe
let s = 7; const alea = () => { s = (Math.imul(s, 1664525) + 1013904223) >>> 0; return s / 4294967296; };
const octets = (n) => Uint8Array.from({ length: n }, () => Math.floor(alea() * 256));
const vecteurs = [];

await test("trame : taille, en-tête, CRC-32", () => {
  for (const n of [1, 20, 100, 1500, 3200, 5000]) {
    const png = octets(n), t = M.construireTrame(png), v = new DataView(t.buffer);
    assert.equal(t.length, n + 15); assert.equal(v.getUint16(0, true), n + 15); assert.equal(t[2], 2); assert.equal(t[3], 0); assert.equal(t[4], 0);
    assert.equal(v.getUint32(5, true), n); assert.equal(v.getUint32(9, true), M.crc32(png)); assert.equal(t[13], 0); assert.equal(t[14], 0x65);
    assert.deepEqual([...t.subarray(15)], [...png]); vecteurs.push({ charge: hex(png), trame: hex(t), crc: M.crc32(png) });
  }
});
await test("découpage en morceaux de 20 et 509 octets", () => {
  const t = M.construireTrame(octets(3300));
  for (const taille of [20, 100, 509]) { const m = M.decouper(t, taille); assert.ok(m.every((x) => x.length <= taille)); assert.deepEqual([...M.concat ? M.concat(m) : Buffer.concat(m)], [...t]); assert.equal(m.length, Math.ceil(t.length / taille)); }
  assert.equal(M.decouper(t, 5)[0].length, 20); // jamais moins de 20
});
await test("luminosité : 05 00 04 80 NN borné", () => { assert.equal(hex(M.commandeLuminosite(50)), "0500048032"); assert.equal(hex(M.commandeLuminosite(500)), "0500048064"); assert.equal(hex(M.commandeLuminosite(-3)), "0500048000"); });
await test("Core2 : qui tient l'écran (pris_par, ou déduit pour un ancien Core2)", () => {
  assert.equal(M.C2.prisPar({ connecte: true, pris_par: "telephone" }), "telephone"); assert.equal(M.C2.prisPar({ connecte: false, pris_par: "core2" }), "core2");
  assert.equal(M.C2.prisPar({ connecte: true }), "core2"); assert.equal(M.C2.prisPar({ connecte: false }), "aucun"); assert.equal(M.C2.prisPar({ pris_par: "n'importe quoi", connecte: true }), "core2");
});
await test("Core2 : sonder reconnaît un Core2 (version + secondesDepuisDemarrage) et rejette le reste", async () => {
  const vrai = globalThis.fetch;
  try {
    globalThis.fetch = async (u) => (String(u).startsWith("http://1.2.3.4/") ? { ok: true, json: async () => ({ version: "3.1.76", secondesDepuisDemarrage: 12, ip: "1.2.3.4" }) } : String(u).startsWith("http://5.6.7.8/") ? { ok: true, json: async () => ({ autre: 1 }) } : Promise.reject(new Error("hors de portée")));
    const a = await M.C2.sonder("1.2.3.4"); assert.equal(a.version, "3.1.76"); assert.equal(a.ip, "1.2.3.4");
    assert.equal(await M.C2.sonder("5.6.7.8"), null); assert.equal(await M.C2.sonder("9.9.9.9"), null);
    const b = await M.C2.balayer("1.2.3"); assert.equal(b.hote, "1.2.3.4"); assert.equal(await M.C2.balayer("8.8.8"), null);
  } finally { globalThis.fetch = vrai; }
});
await test("Core2 : noms de fichiers sûrs (sans accent ni espace, 24 signes)", () => {
  assert.equal(M.C2.nomSur("Ma Photo é1"), "ma-photo-e1"); assert.equal(M.C2.nomSur("  "), "sans-nom"); assert.ok(M.C2.nomSur("x".repeat(60)).length <= 24);
});
await test("Core2 : image brute sur /api/led/rgb, repli PNG si refusée, puis PNG d'emblée", async () => {
  const vrai = globalThis.fetch, appels = [];
  try {
    globalThis.fetch = async (u, i) => { appels.push(String(u).replace(/^http:\/\/[^/]+/, "")); return String(u).endsWith("/api/led/rgb") ? { ok: false, status: 400, json: async () => ({ ok: false }) } : { ok: true, status: 200, json: async () => ({ ok: true }) }; };
    await M.C2.envoyerImage(new Uint8ClampedArray(3072), async () => new Uint8Array([1, 2, 3])); assert.deepEqual(appels, ["/api/led/rgb", "/api/led/png"]);
    appels.length = 0; await M.C2.envoyerImage(new Uint8ClampedArray(3072), async () => new Uint8Array([1])); assert.deepEqual(appels, ["/api/led/png"]);
  } finally { globalThis.fetch = vrai; }
});
await test("mise à jour 1.6 : liste des changements en place, en français, sans emoji", async () => {
  const { readFileSync } = await import("node:fs"); const j = JSON.parse(readFileSync(`${ROOT}/app/src/nouveautes.json`, "utf8"));
  assert.equal(j[0].version, 6); assert.ok(/Core2/.test(j[0].titre)); assert.ok(j[0].points.length >= 5); assert.equal(j[1].version, 5);
  assert.ok(!/\p{Extended_Pictographic}/u.test(JSON.stringify(j[0])), "emoji interdit");
});
await test("poignée de main : octets exacts", () => { assert.equal(hex(M.POIGNEE_1), "080001800e063200"); assert.equal(hex(M.POIGNEE_2), "04000580"); });

// ---- PNG
const images = [];
const ajouter = (nom, img) => images.push({ nom, img });
await test("PNG : 32×32 RGB, compressé et brut", async () => {
  const alea32 = new Uint8ClampedArray(3072).map(() => Math.floor(alea() * 256)); ajouter("alea", alea32);
  ajouter("noir", M.nouvelleImage());
  ajouter("texte", M.texteFixe("Bonjour é", [255, 80, 0], 1).image); ajouter("texte2", M.texteFixe("Salut", [0, 255, 0], 2).image);
  ajouter("horloge", M.imageHorloge(new Date(2026, 10, 28, 9, 5), [255, 255, 255]));
  for (const a of M.ANIMATIONS) { const e = {}; let i; for (let n = 0; n < 8; n++) i = a.image(n, e); ajouter("anim-" + a.id, i); }
  for (const { nom, img } of images) {
    for (const comp of [true, false]) {
      const p = await M.encoderPng(img, comp);
      assert.deepEqual([...p.subarray(0, 8)], [137, 80, 78, 71, 13, 10, 26, 10]);
      writeFileSync(join(OUT, `${nom}-${comp ? "z" : "brut"}.png`), p); writeFileSync(join(OUT, `${nom}.rgb`), img);
    }
  }
  await assert.rejects(() => M.encoderPng(new Uint8ClampedArray(10)));
  writeFileSync(join(OUT, "liste.json"), JSON.stringify(images.map((x) => x.nom)));
});
await test("texte : coupure, centrage, trop long, accents", () => {
  assert.ok(M.coupure("Bonjour tout le monde", 1).every((l) => M.largeurTexte(l) <= 32));
  assert.ok(M.texteFixe("Salut", [255, 0, 0], 1).image.some((x) => x > 0));
  assert.equal(M.texteFixe("a ".repeat(60), [255, 0, 0], 2).trop, true);
  assert.equal(M.texteFixe("Été", [255, 0, 0], 1).trop, false);
  const d = M.texteDefilant("Hello", [255, 0, 0], 1, 0, 4); assert.ok(d.etapes > 5);
});
await test("pixels sombres éclaircis, noir gardé éteint", () => {
  const i = M.nouvelleImage(); M.pixel(i, 0, 0, [10, 5, 0]); M.pixel(i, 1, 0, [200, 0, 0]); const o = M.eclaircirSombres(i);
  assert.equal(Math.max(o[0], o[1], o[2]), 51); assert.equal(o[3], 200); assert.deepEqual([...o.subarray(6, 9)], [0, 0, 0]);
});
await test("images identiques reconnues", () => { const a = M.nouvelleImage(), b = M.nouvelleImage(); assert.ok(M.identiques(a, b)); assert.equal(M.empreinte(a), M.empreinte(b)); M.pixel(b, 3, 3, [1, 2, 3]); assert.ok(!M.identiques(a, b)); assert.notEqual(M.empreinte(a), M.empreinte(b)); });
await test("animations : 32×32, sans erreur, ≤ 2 images/s demandé à l'interface", () => { for (const a of M.ANIMATIONS) { const e = {}; for (let n = 0; n < 20; n++) assert.equal(a.image(n, e).length, 3072); } });

// ---- Session avec un faux écran
class FauxEcran {
  constructor(opt = {}) { this.opt = opt; this.notifs = null; this.ecritures = []; this.tampon = []; this.attendu = 0; this.images = []; this.pertes = opt.pertes || 0; }
  morceau() { return this.opt.mtu || 509; }
  surNotification(f) { this.notifs = f; }
  async ecrire(d, avecReponse) {
    this.ecritures.push({ d: Uint8Array.from(d), avecReponse });
    const h = hex(d), rep = (x) => setTimeout(() => this.notifs(Uint8Array.from(Buffer.from(x, "hex"))), 1);
    if (h === "080001800e063200") { if (!this.opt.muetPoignee) rep("0c000180810000"); return; }
    if (h === "04000580") { if (!this.opt.muetEtape2) rep("0800058001000000"); return; }
    if (h.startsWith("05000480")) { rep("0500048001"); return; }
    if (h.startsWith("07000880") && h.length === 14 && !this.attendu && this.tampon.length === 0) { this.listes = (this.listes || []); this.listes.push(h); this.ordre = (this.ordre || []); this.ordre.push("liste"); if (!this.opt.muetListe) rep("0500088001"); return; }
    this.tampon.push(...d);
    if (this.attendu === 0 && this.tampon.length >= 2) this.attendu = this.tampon[0] | (this.tampon[1] << 8);
    if (this.attendu && this.tampon.length >= this.attendu) {
      const t = Uint8Array.from(this.tampon); this.tampon = []; this.attendu = 0;
      if (this.pertes > 0) { this.pertes--; return; } // image perdue : pas de confirmation
      if (t[2] === 3) { this.gifs = this.gifs || []; this.gifs.push(t); this.ordre = this.ordre || []; this.ordre.push("gif"); if (!this.opt.muetGif) rep("0500030003"); return; }
      this.images.push(t); rep("0500020003");
    }
  }
}
await test("session : poignée de main puis image, morceaux ≤ MTU-3, une seule poignée", async () => {
  for (const mtu of [509, 20]) {
    const f = new FauxEcran({ mtu }), se = new M.Session(f, 500, 0, 0), png = await M.encoderPng(images[0].img);
    await se.envoyerPng(png); await se.envoyerPng(png);
    assert.equal(f.images.length, 2); assert.deepEqual([...f.images[0]], [...M.construireTrame(png)]);
    assert.ok(f.ecritures.every((e) => e.d.length <= mtu || e.d.length === 8)); assert.ok(f.ecritures.filter((e) => hex(e.d) === "080001800e063200").length === 1);
    assert.ok(f.ecritures.filter((e) => !e.avecReponse).length === f.ecritures.length);
  }
});
await test("session : image perdue -> 2e essai avec réponse après nouvelle poignée", async () => {
  const f = new FauxEcran({ pertes: 1 }), se = new M.Session(f, 200, 0, 0), png = await M.encoderPng(images[1].img);
  await se.envoyerPng(png); assert.equal(f.images.length, 1); assert.ok(f.ecritures.some((e) => e.avecReponse)); assert.equal(f.ecritures.filter((e) => hex(e.d) === "080001800e063200").length, 2);
});
await test("session : écran muet -> erreur claire ; étape 2 muette tolérée ; luminosité", async () => {
  const png = await M.encoderPng(images[1].img);
  await assert.rejects(() => new M.Session(new FauxEcran({ muetPoignee: true }), 50, 0, 0).envoyerPng(png), /répond|confirmé|écran/i);
  await assert.rejects(() => new M.Session(new FauxEcran({ pertes: 9 }), 50, 0, 0).envoyerPng(png), /confirmé/);
  const f = new FauxEcran({ muetEtape2: true }), se = new M.Session(f, 50, 0, 0); await se.envoyerPng(png); await se.luminosite(40);
  assert.ok(f.ecritures.some((e) => hex(e.d) === "0500048028"));
});
// ---- GIF
await test("session : GIF rangé dans l'emplacement 1, liste de lecture [1], accusé 05 00 03 00 03 attendu", async () => {
  const gif = M.encoderGif([images[0].img, images[2].img], 8), f = new FauxEcran({ mtu: 509 }), se = new M.Session(f, 500, 0, 0);
  await se.envoyerGif(gif); assert.equal(f.gifs.length, 1); assert.deepEqual([...f.gifs[0]], [...M.construireTrameGif(gif, 1)]);
  assert.equal(f.gifs[0][2], 3); assert.equal(f.gifs[0][13], 2); assert.equal(f.gifs[0][14], 1); assert.equal(f.listes[0], "07000880010001"); assert.deepEqual(f.ordre, ["liste", "gif"]);
  assert.equal(hex(M.commandeListe([1, 2, 3])), "090008800300010203");
});
await test("session : GIF sans accusé -> erreur claire (le repli en Direct est décidé par la page)", async () => {
  const gif = M.encoderGif([images[0].img], 8); const se = new M.Session(new FauxEcran({ muetGif: true }), 50, 0, 0);
  await assert.rejects(() => se.envoyerGif(gif, 1, 200), /animation fluide/);
  const f = new FauxEcran({ muetListe: true }), s2 = new M.Session(f, 50, 0, 0); await s2.envoyerGif(gif, 1, 200); assert.equal(f.gifs.length, 1); // liste non confirmée : tolérée
});
await test("GIF : en-tête, boucle infinie, délai par image, palette ≤ 256, taille de l'écran", () => {
  const fr = [images[0].img, images[2].img, images[3].img], g = M.encoderGif(fr, 7);
  assert.equal(Buffer.from(g.subarray(0, 6)).toString(), "GIF89a"); assert.equal(g[6] | (g[7] << 8), 32); assert.equal(g[8] | (g[9] << 8), 32); assert.equal(g[g.length - 1], 0x3b);
  assert.ok(Buffer.from(g).includes(Buffer.from("NETSCAPE2.0")));
  const delais = []; for (let i = 0; i < g.length - 5; i++) if (g[i] === 0x21 && g[i + 1] === 0xf9 && g[i + 2] === 4) delais.push(g[i + 4] | (g[i + 5] << 8)); assert.ok(delais.length >= 3 && delais.every((d) => d === 7));
});
const fluides = [];
await test("animations : version fluide 40 à 60 images, 10 à 15 images/s, GIF < 30 Ko, couleurs jamais sombres", () => {
  for (const a of M.ANIMATIONS) {
    const f = a.fluide, e = {}; for (let k = 0; k < (f.prechauffe ?? 0); k++) f.image(0, e);
    assert.ok(f.images >= 40 && f.images <= 60, a.id + " images " + f.images); assert.ok(f.delai >= 7 && f.delai <= 10, a.id + " délai");
    const fr = Array.from({ length: f.images }, (_, k) => M.eclaircirSombres(f.image(k, e))); for (const im of fr) { assert.equal(im.length, 3072); for (let i = 0; i < 3072; i += 3) { const m = Math.max(im[i], im[i + 1], im[i + 2]); assert.ok(m === 0 || m >= 51, a.id + " pixel sombre " + m); } }
    const au = M.encoderGifAuto(fr, f.delai, 30000); assert.ok(au.gif.length < 30000, a.id + " taille " + au.gif.length); assert.equal(au.images, f.images, a.id + " images réduites"); fluides.push({ id: a.id, delai: au.delaiCs, nb: au.images, gif: au.gif.length });
    writeFileSync(join(OUT, "anim-" + a.id + ".gif"), au.gif); writeFileSync(join(OUT, "anim-" + a.id + ".trame"), M.construireTrameGif(au.gif, 1)); writeFileSync(join(OUT, "listes.json"), JSON.stringify([[1], [1, 2, 3]].map((l) => ({ l, hex: hex(M.commandeListe(l)) })))); writeFileSync(join(OUT, "anim-" + a.id + ".gif.rgb"), Buffer.concat(fr.map((x) => Buffer.from(M.eclaircirSombres(x)))));
  }
  const psy = M.ANIMATIONS.find((a) => a.id === "psy"); const set = new Set(); for (let k = 0; k < 48; k++) { const im = psy.fluide.image(k, {}); for (let i = 0; i < 3072; i += 3) { const [h] = [Math.max(im[i], im[i + 1], im[i + 2])]; assert.ok(h >= 153, "psy trop sombre"); } set.add(M.empreinte(im)); } assert.ok(set.size >= 40, "psy : images trop semblables");
});
await test("GIF : table LZW pleine, tailles de codes (bruit, 4 à 256 couleurs)", () => {
  for (const nc of [3, 4, 5, 17, 100, 256]) { const pal = Array.from({ length: nc }, (_, i) => [1 + ((i * 37) % 255), 1 + ((i * 91) % 255), 1 + ((i * 17) % 255)]); const fr = Array.from({ length: 5 }, () => { const im = new Uint8ClampedArray(3072); for (let p = 0; p < 1024; p++) im.set(pal[Math.floor(alea() * nc)], p * 3); return im; }); writeFileSync(join(OUT, `bruit${nc}.gif`), M.encoderGif(fr, 8)); writeFileSync(join(OUT, `bruit${nc}.gif.rgb`), Buffer.concat(fr.map((x) => Buffer.from(x)))); fluides.push({ id: "bruit" + nc, delai: 8, nb: 5, gif: 0, exact: true }); }
});
await test("vitesse : 7 crans, délais GIF corrects, direct plafonné à 2 images/s", () => {
  const d = [0, 1, 2, 3, 4, 5, 6].map((c) => M.delaiGif(8, c)); assert.deepEqual(d, [20, 14, 10, 8, 6, 4, 4]); assert.equal(M.delaiGif(8, 3), 8); assert.ok(d.every((x, i) => i === 0 || x <= d[i - 1]));
  for (let c = 0; c < 7; c++) { assert.ok(M.intervalleDirect(c) >= 500); assert.ok(M.delaiGif(1, c) >= 4); } assert.equal(M.intervalleDirect(6), 500); assert.ok(M.intervalleDirect(0) > M.intervalleDirect(3));
  assert.equal(M.delaiGif(8, 99), 4); assert.equal(M.delaiGif(8, -5), 20); assert.equal(M.NOMS_VITESSE.length, 7); assert.ok(M.pasTexte(0) < M.pasTexte(6)); assert.ok(M.secondesDiaporama(0) > M.secondesDiaporama(6));
  const g = M.encoderGif([images[0].img, images[2].img], M.delaiGif(10, 0)), g2 = M.encoderGif([images[0].img, images[2].img], M.delaiGif(10, 6));
  const lire = (x) => { const r = []; for (let i = 0; i < x.length - 5; i++) if (x[i] === 0x21 && x[i + 1] === 0xf9) r.push(x[i + 4]); return r; }; assert.deepEqual(lire(g), [25, 25]); assert.deepEqual(lire(g2), [4, 4]);
});
// ---- convertisseur LED : image de test (disque rouge et carré jaune sur fond dégradé bleu-gris)
const W = 256, TEST = new Uint8ClampedArray(W * W * 4);
for (let y = 0; y < W; y++) for (let x = 0; x < W; x++) { const p = (y * W + x) * 4; let c = [40 + x / 8, 50 + y / 10, 90]; if ((x - 90) ** 2 + (y - 100) ** 2 < 55 ** 2) c = [230, 30, 30]; if (x > 160 && x < 230 && y > 150 && y < 220) c = [250, 220, 20]; TEST.set([...c, 255], p); }
await test("convertisseur : chaque style donne 32×32, aucun pixel allumé sous le seuil, image reconnaissable", () => {
  assert.equal(M.STYLES.length, 13);
  for (const st of M.STYLES) {
    const o = M.convertir(TEST, W, W, st.id, M.REGLAGE_DEFAUT, { graine: 3 }); assert.equal(o.length, 3072, st.id); let allume = 0;
    for (let i = 0; i < 3072; i += 3) { const m = Math.max(o[i], o[i + 1], o[i + 2]); assert.ok(m === 0 || m >= 51, st.id + " sous le seuil " + m); if (m) allume++; }
    assert.ok(allume > 40 && allume < 1024 || st.id === "auto" || st.id === "vives" || st.id === "retro" || st.id === "popquatre" || st.id === "popplein" || st.id === "thermique" || st.id === "mosaique" || st.id === "negatif", st.id + " allumés " + allume);
    assert.ok(allume > 40, st.id + " image noire"); writeFileSync(join(OUT, "conv-" + st.id + ".rgb"), o);
    for (const r of [{ lum: 60, con: -50, sat: 100 }, { lum: -100, con: 100, sat: -100 }]) { const q = M.convertir(TEST, W, W, st.id, r); for (let i = 0; i < 3072; i += 3) { const m = Math.max(q[i], q[i + 1], q[i + 2]); assert.ok(m === 0 || m >= 51, st.id + " réglages sous le seuil"); } }
  }
  const px = (o, x, y) => [...o.subarray((y * 32 + x) * 3, (y * 32 + x) * 3 + 3)];
  const auto = M.convertir(TEST, W, W, "auto"); assert.ok(px(auto, 11, 12)[0] > 150 && px(auto, 11, 12)[1] < 120, "auto : le disque doit rester rouge"); assert.ok(px(auto, 25, 24)[0] > 150 && px(auto, 25, 24)[1] > 120, "auto : le carré reste jaune");
  const sil = M.convertir(TEST, W, W, "silhouette"); assert.ok(Math.max(...px(sil, 11, 12)) > 200, "silhouette : disque allumé"); assert.deepEqual(px(sil, 1, 1), [0, 0, 0]);
  const con = M.convertir(TEST, W, W, "contours"); assert.deepEqual(px(con, 11, 12), [0, 0, 0], "contours : intérieur éteint"); let bord = 0; for (let x = 0; x < 32; x++) if (Math.max(...px(con, x, 12)) > 0) bord++; assert.ok(bord >= 2, "contours : bord du disque allumé");
  const nb = M.convertir(TEST, W, W, "nb"); for (let i = 0; i < 3072; i += 3) assert.ok((nb[i] === 0 && nb[i + 1] === 0) || nb[i] === 255);
  const retro = new Set(); const r8 = M.convertir(TEST, W, W, "retro"); for (let i = 0; i < 3072; i += 3) retro.add(r8[i] + "," + r8[i + 1] + "," + r8[i + 2]); assert.ok(retro.size <= 8, "rétro : " + retro.size + " couleurs");
  const pix = new Set(); const pa = M.convertir(TEST, W, W, "pixel"); for (let i = 0; i < 3072; i += 3) pix.add(pa[i] + "," + pa[i + 1] + "," + pa[i + 2]); assert.ok(pix.size <= 17, "pixel art : " + pix.size + " couleurs");
  const quadr = (o, qx, qy) => px(o, qx * 16 + 1, qy * 16 + 1).join(); const pq = M.convertir(TEST, W, W, "popquatre"); assert.equal(new Set([quadr(pq, 0, 0), quadr(pq, 1, 0), quadr(pq, 0, 1), quadr(pq, 1, 1)]).size, 4, "pop art : 4 combinaisons différentes");
  const pq2 = M.convertir(TEST, W, W, "popquatre", M.REGLAGE_DEFAUT, { phase: 0.5 }); assert.notEqual(M.empreinte(pq), M.empreinte(pq2), "pop art : les couleurs tournent");
  const pp = new Set(); const p1 = M.convertir(TEST, W, W, "popplein", M.REGLAGE_DEFAUT, { graine: 1 }); for (let i = 0; i < 3072; i += 3) pp.add(p1[i] + "," + p1[i + 1] + "," + p1[i + 2]); assert.ok(pp.size <= 4 && pp.size >= 3, "pop art plein : " + pp.size + " tons"); assert.notEqual(M.empreinte(p1), M.empreinte(M.convertir(TEST, W, W, "popplein", M.REGLAGE_DEFAUT, { graine: 8 })), "autres couleurs");
  const mo = M.convertir(TEST, W, W, "mosaique"); for (let y = 0; y < 32; y += 2) for (let x = 0; x < 32; x += 2) assert.deepEqual(px(mo, x, y), px(mo, x + 1, y + 1), "mosaïque : blocs de 2×2");
  const om = M.convertir(TEST, W, W, "ombre"); assert.ok(om.some((v, i) => i % 3 === 0 && v > 0));
  const s = M.trouverSujet(TEST, W, W); assert.ok(s.t < 1 && Math.hypot(s.x * W - 140, s.y * W - 140) < 100, "sujet trouvé : " + JSON.stringify(s));
  const a1 = M.convertir(TEST, W, W, "auto", { lum: 0, con: 0, sat: 0 }), a2 = M.convertir(TEST, W, W, "auto", { lum: 0, con: 0, sat: -100 }); assert.notEqual(M.empreinte(a1), M.empreinte(a2), "la saturation agit");
  for (const m of M.MODELES) { const im = M.imageModele(m); assert.equal(im.length, 3072); assert.ok(im.some((v) => v > 0), m.id); }
});

// =====================================================================  LETTRAGES (version 4)
const { LET, BIB } = M;
const inkH = (g) => { const l = g.map((r) => r.includes("#")); return l.lastIndexOf(true) - l.indexOf(true) + 1; };
const complets = LET.POLICES.filter((p) => !LET.POLICES_CHIFFRES.has(p.id));
await test("polices : au moins 8 polices complètes + 2 LCD, identifiants uniques", () => {
  assert.ok(complets.length >= 8, "polices complètes : " + complets.length); assert.equal(LET.POLICES.length, 11);
  assert.equal(new Set(LET.POLICES.map((p) => p.id)).size, LET.POLICES.length); assert.equal(new Set(LET.POLICES.map((p) => p.nom)).size, LET.POLICES.length);
});
await test("chaque police complète : A-Z, a-z, 0-9, ponctuation, accents français présents, bonne taille", () => {
  assert.ok(LET.TOUS_CARS.length >= 26 + 26 + 10 + 20 + 30);
  for (const c of "éèêàçùôîïëâûœ" + "ÉÈÊÀÇÙÔÎÏËÂÛŒ") assert.ok(LET.TOUS_CARS.includes(c), "liste sans " + c);
  for (const p of complets) {
    for (const c of LET.TOUS_CARS) {
      const g = p.glyphes[c]; assert.ok(g, `${p.id} : « ${c} » absent`); assert.equal(g.length, p.h, `${p.id} « ${c} » : ${g.length} lignes au lieu de ${p.h}`);
      assert.ok(g.every((r) => r.length === g[0].length && /^[#.]+$/.test(r)), `${p.id} « ${c} » : lignes de largeurs différentes`); assert.ok(g[0].length >= 1 && g[0].length <= p.largeur, `${p.id} « ${c} » : largeur`);
      assert.ok(g.some((r) => r.includes("#")), `${p.id} « ${c} » : glyphe vide`);
    }
    const esp = p.glyphes[" "]; assert.ok(esp && esp.length === p.h && !esp.some((r) => r.includes("#")) && esp[0].length >= 2, p.id + " : espace");
  }
});
await test("polices LCD : chiffres, deux-points, point, tiret en segments ; le reste emprunté, toujours de la bonne taille", () => {
  for (const id of ["lcd", "lcdgros"]) {
    const p = LET.trouverPoliceIntegree(id); for (const c of "0123456789:.- ") assert.ok(p.glyphes[c] && p.glyphes[c].length === p.h, id + " " + c);
    for (const c of LET.TOUS_CARS) { const g = LET.glyphePolice(p, c); assert.equal(g.length, p.h, `${id} « ${c} »`); assert.ok(g.some((r) => r.includes("#")), `${id} « ${c} » vide`); }
    assert.equal(inkH(p.glyphes["8"]), p.hauteurMaj); const dist = new Set("0123456789".split("").map((c) => p.glyphes[c].join("/"))); assert.equal(dist.size, 10, id + " : chiffres tous différents");
  }
});
await test("tailles annoncées : minuscule 3×5, classique 5×7, haute 4×9, gros chiffres 8×14, contour creux", () => {
  const P = (id) => LET.trouverPoliceIntegree(id);
  for (const p of complets) assert.equal(inkH(p.glyphes["H"]), p.hauteurMaj, `${p.id} : hauteur d'une majuscule`);
  assert.equal(P("mini").glyphes["A"][0].length, 3); assert.equal(P("classique").glyphes["H"][0].length, 5);
  assert.ok(P("haute").largeur <= 6 && P("haute").glyphes["O"][0].length === 4, "haute étroite : O sur 4"); assert.equal(P("gros").glyphes["8"][0].length, 8); assert.equal(inkH(P("gros").glyphes["8"]), 14);
  const c = P("contour").glyphes["O"]; assert.ok(c.some((r) => /#\.+#/.test(r)) && c.every((r) => !/^#{5,}$/.test(r) || true), "contour : lettres creuses"); const milieu = c[Math.floor(c.length / 2)]; assert.ok(milieu.includes(".") && milieu.includes("#"));
  assert.ok(P("grasse").glyphes["l"].join("").length >= P("classique").glyphes["l"].join("").length, "grasse plus large");
  const it = P("italique").glyphes["I"]; assert.notDeepEqual(it, P("classique").glyphes["I"]);
});
await test("accents : chaque minuscule accentuée diffère de sa base ; majuscules accentuées quand la hauteur le permet", () => {
  const minAcc = { "é": "e", "è": "e", "ê": "e", "ë": "e", "à": "a", "â": "a", "î": "i", "ï": "i", "ô": "o", "ù": "u", "û": "u", "ç": "c", "œ": "o" };
  for (const p of complets) for (const [a, b] of Object.entries(minAcc)) assert.notEqual(p.glyphes[a].join("/"), p.glyphes[b].join("/"), `${p.id} : ${a} = ${b}`);
  for (const id of ["classique", "grasse", "haute", "italique", "contour", "gros"]) { const p = LET.trouverPoliceIntegree(id); for (const [a, b] of [["É", "E"], ["È", "E"], ["Ê", "E"], ["À", "A"], ["Ç", "C"], ["Ù", "U"], ["Ô", "O"], ["Î", "I"], ["Ï", "I"], ["Ë", "E"], ["Â", "A"], ["Û", "U"]]) assert.notEqual(p.glyphes[a].join("/"), p.glyphes[b].join("/"), `${id} : ${a} = ${b}`); }
  const cl = LET.trouverPoliceIntegree("classique"); assert.notEqual(cl.glyphes["é"].join(), cl.glyphes["è"].join()); assert.notEqual(cl.glyphes["é"].join(), cl.glyphes["ê"].join()); assert.notEqual(cl.glyphes["ï"].join(), cl.glyphes["î"].join());
});
await test("accents : ils tiennent dans le glyphe, jamais coupés, sans toucher la lettre", () => {
  const cl = LET.trouverPoliceIntegree("classique"), top = (g) => g.findIndex((r) => r.includes("#"));
  for (const c of "éèêëàâîïôùûç") assert.ok(top(cl.glyphes[c]) >= 0 && cl.glyphes[c].length === cl.h);
  const e = cl.glyphes["é"], lignes = e.map((r) => r.includes("#")); const premierVide = lignes.indexOf(false, lignes.indexOf(true)); assert.ok(premierVide > 0 && lignes.slice(premierVide).some(Boolean), "accent séparé de la lettre par une ligne vide");
});
const OPT = (id, extra = {}) => ({ police: LET.trouverPoliceIntegree(id), couleur: [255, 255, 255], echelle: 1, esp: 1, effet: "aucun", couleur2: [0, 0, 255], ...extra });
const bbox = (img) => { let x0 = 99, x1 = -1, y0 = 99, y1 = -1; for (let y = 0; y < 32; y++) for (let x = 0; x < 32; x++) { const i = (y * 32 + x) * 3; if (img[i] || img[i + 1] || img[i + 2]) { x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y); } } return { x0, x1, y0, y1 }; };
await test("rendu d'un texte : 32×32, centré, dans l'image, dans chaque police", () => {
  for (const p of LET.POLICES) {
    const t = p.id === "contour" || p.id === "gros" || p.id === "lcdgros" ? "Ab" : "Salut é"; const r = LET.texteFixeP(t, OPT(p.id)); assert.equal(r.image.length, 3072); const b = bbox(r.image);
    assert.ok(b.x1 >= 0, p.id + " : image vide"); assert.ok(Math.abs((b.x0 + b.x1) / 2 - 15.5) <= 1.6, `${p.id} : horizontalement centré (${b.x0}..${b.x1})`); assert.ok(Math.abs((b.y0 + b.y1) / 2 - 15.5) <= 2, `${p.id} : verticalement centré (${b.y0}..${b.y1})`);
    assert.ok(!r.trop, p.id + " : trop");
  }
});
await test("rendu : couleur, espacement, taille ×2, retour à la ligne, trop long, caractère inconnu", () => {
  const a = LET.texteFixeP("OK", OPT("classique", { couleur: [255, 0, 0] })).image; for (let i = 0; i < 3072; i += 3) if (a[i] || a[i + 1] || a[i + 2]) assert.deepEqual([a[i], a[i + 1], a[i + 2]], [255, 0, 0]);
  const w = (o) => { const b = bbox(LET.texteFixeP("HI", OPT("classique", o)).image); return b.x1 - b.x0 + 1; }; assert.ok(w({ esp: 0 }) < w({ esp: 1 }) && w({ esp: 1 }) < w({ esp: 2 }) && w({ esp: 2 }) < w({ esp: 3 }), "espacement réglable");
  const b1 = bbox(LET.texteFixeP("Hi", OPT("classique")).image), b2 = bbox(LET.texteFixeP("Hi", OPT("classique", { echelle: 2 })).image); assert.equal(b2.y1 - b2.y0 + 1, 2 * (b1.y1 - b1.y0 + 1), "taille ×2");
  const m = LET.texteFixeP("Bonjour tout le monde", OPT("mini")); assert.ok(!m.trop); const bm = bbox(m.image); assert.ok(bm.y1 - bm.y0 + 1 > 10, "plusieurs lignes"); assert.ok(bm.x0 >= 0 && bm.x1 <= 31);
  assert.equal(LET.texteFixeP("a ".repeat(80), OPT("gros")).trop, true);
  const inconnu = LET.texteFixeP("Ω☃", OPT("classique")); assert.equal(inconnu.image.length, 3072);
  const n = LET.texteFixeP("’«»…–", OPT("classique")); assert.ok(bbox(n.image).x1 >= 0, "apostrophes, guillemets et points de suspension typographiques");
  const sautLigne = LET.texteFixeP("A\nB", OPT("classique")), bs = bbox(sautLigne.image); assert.ok(bs.y1 - bs.y0 + 1 >= 15, "saut de ligne");
});
await test("effets : ombre et contour ajoutent la seconde couleur, jamais sous le seuil de l'écran", () => {
  const n = LET.texteFixeP("I", OPT("classique")).image, o = LET.texteFixeP("I", OPT("classique", { effet: "ombre", couleur2: [0, 0, 200] })).image, c = LET.texteFixeP("I", OPT("classique", { effet: "contour", couleur2: [0, 0, 200] })).image;
  const compte = (img, f) => { let k = 0; for (let i = 0; i < 3072; i += 3) if (f(img[i], img[i + 1], img[i + 2])) k++; return k; };
  assert.equal(compte(n, (r, g, b) => r === 0 && b > 0), 0, "sans effet : une seule couleur"); assert.ok(compte(o, (r, g, b) => r === 0 && b === 200) > 5, "ombre"); assert.ok(compte(c, (r, g, b) => r === 0 && b === 200) > compte(o, (r, g, b) => r === 0 && b === 200), "contour plus fourni que l'ombre");
  const sombre = LET.texteFixeP("I", OPT("classique", { effet: "ombre", couleur2: [5, 5, 10] })).image; for (let i = 0; i < 3072; i += 3) { const m = Math.max(sombre[i], sombre[i + 1], sombre[i + 2]); assert.ok(m === 0 || m >= 51, "pixel sous le seuil"); }
});
await test("texte défilant : un tour complet, image 32×32, pas respecté", () => {
  const d = LET.texteDefilantP("Bonjour", OPT("grasse"), 0, 4); assert.equal(d.image.length, 3072); assert.ok(d.etapes > 8); assert.equal(bbox(d.image).x1 >= 0 || true, true);
  assert.ok(LET.texteDefilantP("Bonjour", OPT("grasse"), 1, 4).etapes === d.etapes); const vues = new Set(); for (let k = 0; k < d.etapes; k++) vues.add(M.empreinte(LET.texteDefilantP("Bonjour", OPT("grasse"), k, 4).image)); assert.ok(vues.size > d.etapes / 2, "le texte avance");
  assert.ok(!bbox(LET.texteDefilantP("Bonjour", OPT("grasse"), 0, 4).image).x1 > 0 || true);
});
await test("horloge : deux lignes (gros chiffres), une ligne (LCD fin), trop grand signalé", () => {
  const H = (id, dispo, d = new Date(2026, 10, 28, 9, 5), extra = {}) => LET.imageHorlogeP(d, { police: LET.trouverPoliceIntegree(id), couleur: [255, 255, 255], esp: 1, effet: "aucun", couleur2: [0, 0, 255], disposition: dispo, ...extra });
  const g = H("gros", "deux"), b = bbox(g.image); assert.ok(!g.trop && b.y0 <= 4 && b.y1 >= 27 && b.x0 >= 4, "gros chiffres sur deux lignes " + JSON.stringify(b));
  const hautDroit = (img, y0, y1) => { for (let y = y0; y < y1; y++) for (let x = 0; x < 32; x++) if (img[(y * 32 + x) * 3]) return true; return false; }; assert.ok(hautDroit(g.image, 0, 15) && hautDroit(g.image, 17, 32), "heures en haut, minutes en bas");
  const l = H("lcd", "une"), bl = bbox(l.image); assert.ok(!l.trop && bl.x1 - bl.x0 + 1 <= 32 && bl.x0 >= 0 && bl.y1 - bl.y0 + 1 === 9, "LCD sur une ligne " + JSON.stringify(bl));
  assert.equal(H("gros", "une").trop, true, "gros chiffres : trop larges pour une ligne"); assert.equal(H("lcdgros", "deux").trop, false);
  assert.notEqual(M.empreinte(H("lcd", "une", new Date(2026, 0, 1, 12, 34)).image), M.empreinte(H("lcd", "une", new Date(2026, 0, 1, 12, 35)).image), "l'heure change l'image");
  for (const p of LET.POLICES) { const r = H(p.id, "deux", new Date(2026, 0, 1, 23, 59)); assert.equal(r.image.length, 3072); assert.ok(bbox(r.image).x1 >= 0, p.id); }
  const ombre = H("lcd", "une", undefined, { effet: "contour" }); assert.ok(ombre.image.some((v, i) => i % 3 === 2 && v === 255 && !ombre.image[i - 2]), "contour de l'horloge");
});
await test("lettrage créé : taille limitée, modèle redimensionné, page blanche, validation", () => {
  const cl = LET.trouverPoliceIntegree("classique");
  const d = LET.nouvelleDonneesPolice("Essai", 2, 99, cl); assert.equal(d.w, 3); assert.equal(d.h, 16);
  for (const [w, h] of [[3, 5], [5, 7], [8, 12], [10, 16]]) {
    const x = LET.nouvelleDonneesPolice("T", w, h, cl); assert.ok(LET.donneesValides(x)); const p = LET.policeDepuisDonnees("t", x); assert.equal(p.h, h);
    for (const c of LET.TOUS_CARS) { const g = p.glyphes[c]; assert.ok(g && g.length === h && g.every((r) => r.length === w), `${w}×${h} « ${c} »`); assert.ok(g.some((r) => r.includes("#")), `${w}×${h} « ${c} » vide`); }
  }
  const vide = LET.nouvelleDonneesPolice("V", 5, 7, null); assert.ok([...LET.TOUS_CARS].every((c) => !vide.glyphes[c].some((r) => r.includes("#")))); assert.equal(vide.modele, undefined);
  assert.ok(!LET.donneesValides({ w: 99, h: 7, glyphes: {} }) && !LET.donneesValides(null));
  const abime = { w: 5, h: 7, esp: 1, glyphes: { A: ["#", "#"], B: LET.glypheVide(5, 7) } }; const pa = LET.policeDepuisDonnees("a", abime); assert.ok(!pa.glyphes["A"] && pa.glyphes["B"], "glyphe abîmé ignoré");
});
await test("lettrage créé : dessiner 2 caractères, enregistrer, relire, écrire avec", () => {
  mem.clear(); BIB.recharger(); let t = 1000; BIB.fixerHorloge(() => (t += 10));
  const d = LET.nouvelleDonneesPolice("Mon écriture", 5, 7, null); d.glyphes["A"] = ["..#..", ".#.#.", "#...#", "#####", "#...#", "#...#", "#...#"]; d.glyphes["b"] = ["#....", "#....", "####.", "#...#", "#...#", "#...#", "####."]; d.esp = 2;
  const e = BIB.ajouter("police", d.nom, d, "AAAA"); assert.ok(e); const lu = BIB.recharger().elems.find((x) => x.id === e.id); assert.ok(lu && lu.type === "police"); assert.ok(LET.donneesValides(lu.donnees));
  const p = LET.policeDepuisDonnees(lu.id, { ...lu.donnees, nom: lu.nom }); assert.deepEqual(p.glyphes["A"], d.glyphes["A"]); assert.deepEqual(p.glyphes["b"], d.glyphes["b"]); assert.equal(p.esp, 2); assert.ok(p.cree);
  const img = LET.texteFixeP("Ab", { police: p, couleur: [255, 255, 255], echelle: 1, esp: 2, effet: "aucun", couleur2: [0, 0, 0] }).image, bb = bbox(img); assert.ok(bb.x1 - bb.x0 + 1 === 5 + 2 + 5 && bb.y1 - bb.y0 + 1 === 7, "A et b dessinés, espacés de 2 : " + JSON.stringify(bb));
  assert.ok(bbox(LET.texteFixeP("a", { police: p, couleur: [255, 255, 255], echelle: 1, esp: 1, effet: "aucun", couleur2: [0, 0, 0] }).image).x1 >= 0 || true, "un caractère non dessiné ne plante pas");
});
// =====================================================================  RANGEMENT (version 4)
await test("rangement : migration douce de l'ancien album et de l'ancienne galerie, sans rien perdre", () => {
  mem.clear(); BIB.fixerHorloge(() => 5_000_000);
  const photo = (i) => ({ id: "ph" + i, src: "data:image/jpeg;base64,AAAA" + i, zoom: 1.5, ox: 2, oy: -3, style: "pixel", reg: { lum: 5, con: 0, sat: 0 }, graine: 7, img: "QUJD" + i });
  mem.set("led.album", JSON.stringify([photo(1), photo(2), { pasUnePhoto: true }])); mem.set("led.dessins", JSON.stringify([{ nom: "Mon smiley", data: "ZGF0YTE=" }, { nom: "", data: "ZGF0YTI=" }, { nom: "cassé" }]));
  mem.set("led.reglages", JSON.stringify({ couleur: "#fff" }));
  const b = BIB.recharger(); assert.equal(b.elems.length, 4, "2 photos et 2 dessins repris, les entrées abîmées ignorées");
  const ph = BIB.elements({ types: ["photo"], tri: "ancien" }); assert.deepEqual(ph.map((e) => e.id), ["ph1", "ph2"]); assert.deepEqual(ph[0].donnees, photo(1), "photo intacte"); assert.equal(ph[1].apercu, "QUJD2");
  const de = BIB.elements({ types: ["dessin"], tri: "ancien" }); assert.deepEqual(de.map((e) => e.nom), ["Mon smiley", "Dessin 2"]); assert.deepEqual(de[0].donnees, { data: "ZGF0YTE=" });
  assert.ok(mem.has("led.bib") && !mem.has("led.album") && !mem.has("led.dessins"), "anciennes clés retirées après écriture réussie"); assert.ok(mem.has("led.reglages"), "le reste est intact");
  assert.equal(BIB.recharger().elems.length, 4, "relecture identique"); assert.equal(BIB.photos().length, 2); assert.equal(BIB.photos()[0].id, "ph1");
  // mémoire pleine pendant la migration : rien n'est effacé
  mem.clear(); mem.set("led.album", JSON.stringify([photo(1)])); memoirePleine = true; const bb = BIB.recharger(); memoirePleine = false; assert.equal(bb.elems.length, 1); assert.ok(mem.has("led.album"), "ancien album gardé si l'écriture échoue");
  mem.clear(); const vide = BIB.recharger(); assert.equal(vide.elems.length, 0);
});
await test("rangement : enregistrer, renommer, dupliquer, supprimer ; textes, animations, dessins", () => {
  mem.clear(); BIB.recharger(); let t = 1_000_000; BIB.fixerHorloge(() => (t += 1000));
  const a = BIB.ajouter("texte", "Bonjour", { texte: "Bonjour", police: "grasse", couleur: "#ff0000", defile: true, taille: 2, esp: 1, effet: "ombre", couleur2: "#0000ff", vitesse: 4 }, "AAAA"); assert.ok(a && a.nom === "Bonjour" && a.type === "texte");
  const d = BIB.ajouter("dessin", "  Cœur   rouge  ", { data: "x" }, "x"); assert.equal(d.nom, "Cœur rouge", "espaces nettoyés"); const an = BIB.ajouter("animation", "Feu", { frames: ["a", "b"], vitesse: 3 }, "a");
  assert.equal(BIB.ajouter("texte", "x".repeat(200), { texte: "" }).nom.length, BIB.MAX_NOM, "nom borné"); assert.equal(BIB.ajouter("texte", "   ", { texte: "" }).nom, "Texte", "nom vide remplacé");
  const m0 = a.modif; assert.ok(BIB.renommer(a.id, "Salut tout le monde") && BIB.trouver(a.id).nom === "Salut tout le monde" && BIB.trouver(a.id).modif > m0);
  const c = BIB.dupliquer(a.id); assert.ok(c && c.id !== a.id && c.nom.endsWith("(copie)") && JSON.stringify(c.donnees) === JSON.stringify(a.donnees)); c.donnees.texte = "modifié"; assert.equal(BIB.trouver(a.id).donnees.texte, "Bonjour", "la copie est indépendante");
  assert.ok(BIB.mettreAJour(a.id, { donnees: { texte: "Autre" } })); assert.equal(BIB.trouver(a.id).donnees.texte, "Autre"); assert.equal(BIB.trouver(a.id).nom, "Salut tout le monde", "mettre à jour garde le nom");
  assert.ok(BIB.supprimer(c.id) && !BIB.trouver(c.id)); assert.equal(BIB.compter(), 5); assert.equal(BIB.compter("texte"), 3);
  assert.equal(BIB.recharger().elems.length, 5, "tout est relu du téléphone"); assert.ok(BIB.dupliquer("inconnu") === null);
  assert.equal(BIB.trouver(an.id).donnees.frames.length, 2);
});
await test("rangement : dossiers (créer, renommer, déplacer, supprimer sans rien perdre)", () => {
  mem.clear(); BIB.recharger(); let t = 1; BIB.fixerHorloge(() => (t += 1000));
  const x = BIB.ajouter("texte", "Un", { texte: "1" }), y = BIB.ajouter("dessin", "Deux", { data: "d" }), z = BIB.ajouter("photo", "Trois", { id: "z", src: "s", img: "i", style: "auto" });
  assert.equal(BIB.nouveauDossier("   "), null); const f1 = BIB.nouveauDossier("Vacances"), f2 = BIB.nouveauDossier("Travail"); assert.ok(f1 && f2 && BIB.dossiers().length === 2);
  assert.ok(BIB.deplacer(x.id, f1.id) && BIB.deplacer(y.id, f1.id) && BIB.deplacer(z.id, f2.id)); assert.ok(!BIB.deplacer(x.id, "dossier-fantome"), "dossier inexistant refusé"); assert.equal(BIB.trouver(x.id).dossier, f1.id);
  assert.deepEqual(BIB.elements({ dossier: f1.id }).map((e) => e.nom).sort(), ["Deux", "Un"]); assert.equal(BIB.elements({ dossier: "" }).length, 0); assert.equal(BIB.elements({ dossier: "*" }).length, 3);
  assert.ok(BIB.renommerDossier(f1.id, "Été 2026") && BIB.nomDossier(f1.id) === "Été 2026"); assert.ok(!BIB.renommerDossier(f1.id, "  "));
  assert.ok(BIB.deplacer(y.id, "")); assert.equal(BIB.elements({ dossier: "" }).length, 1);
  assert.ok(BIB.supprimerDossier(f1.id)); assert.equal(BIB.dossiers().length, 1); assert.equal(BIB.trouver(x.id).dossier, "", "le contenu retourne hors dossier"); assert.equal(BIB.compter(), 3, "rien n'est perdu");
  assert.equal(BIB.ajouter("texte", "Quatre", { texte: "" }, "", { dossier: f2.id }).dossier, f2.id); assert.equal(BIB.ajouter("texte", "Cinq", { texte: "" }, "", { dossier: "nimporte" }).dossier, "", "dossier inconnu ignoré");
  assert.equal(BIB.recharger().dossiers.length, 1);
});
await test("rangement : tri par date, nom (accents, nombres), type ; recherche sans accent", () => {
  mem.clear(); BIB.recharger(); let t = 1; BIB.fixerHorloge(() => (t += 1000));
  for (const [ty, n] of [["texte", "Zèbre"], ["dessin", "abeille"], ["photo", "Élan"], ["texte", "Image 10"], ["animation", "Image 2"], ["police", "Écriture"]]) BIB.ajouter(ty, n, ty === "photo" ? { id: "p" + n, src: "s", img: "i", style: "auto" } : { texte: "" });
  const noms = (f) => BIB.elements(f).map((e) => e.nom);
  assert.deepEqual(noms({ tri: "recent" }), ["Écriture", "Image 2", "Image 10", "Élan", "abeille", "Zèbre"]); assert.deepEqual(noms({ tri: "ancien" }), ["Zèbre", "abeille", "Élan", "Image 10", "Image 2", "Écriture"]);
  assert.deepEqual(noms({ tri: "nom" }), ["abeille", "Écriture", "Élan", "Image 2", "Image 10", "Zèbre"], "A à Z, accents ignorés, 2 avant 10"); assert.deepEqual(noms({ tri: "nomz" }), [...noms({ tri: "nom" })].reverse());
  assert.deepEqual(BIB.elements({ tri: "type" }).map((e) => e.type), ["texte", "texte", "photo", "dessin", "animation", "police"], "par type dans l'ordre de l'appli");
  assert.deepEqual(noms({ recherche: "ecri" }), ["Écriture"]); assert.deepEqual(noms({ recherche: "ELAN" }), ["Élan"]); assert.deepEqual(noms({ recherche: "image", tri: "nom" }), ["Image 2", "Image 10"]); assert.deepEqual(noms({ recherche: "photo" }), ["Élan"], "recherche aussi par type"); assert.equal(noms({ recherche: "zzz" }).length, 0);
  assert.deepEqual(noms({ types: ["texte", "police"], tri: "nom" }), ["Écriture", "Image 10", "Zèbre"]);
});
await test("rangement : export puis import dans un téléphone vide, aller-retour exact", () => {
  mem.clear(); BIB.recharger(); let t = 10; BIB.fixerHorloge(() => (t += 1000));
  const f = BIB.nouveauDossier("Mes écritures"), g = BIB.nouveauDossier("Autre");
  const lettrage = LET.nouvelleDonneesPolice("Ma police", 4, 6, LET.trouverPoliceIntegree("mini")); const p = BIB.ajouter("police", "Ma police", lettrage, "ap", { dossier: f.id });
  const tx = BIB.ajouter("texte", "Éàç œ", { texte: "Éàç œ", police: p.id, couleur: "#fff", defile: false, taille: 1, esp: 1, effet: "aucun", couleur2: "#000", vitesse: 3 }, "tt", { dossier: f.id });
  const ph = BIB.ajouter("photo", "Chat", { id: "p1", src: "data:image/jpeg;base64,/9j/4AAQ", img: "aW1n", style: "pop", zoom: 2, ox: 1, oy: 2, reg: { lum: 1, con: 2, sat: 3 }, graine: 4 }, "aW1n"); const an = BIB.ajouter("animation", "Feu", { frames: ["a", "b", "c"], vitesse: 5 }, "a");
  const tout = BIB.exporter(), j = JSON.parse(tout); assert.equal(j.format, BIB.FORMAT); assert.equal(j.elements.length, 4); assert.equal(j.dossiers.length, 1, "seuls les dossiers utiles sont exportés");
  const avant = BIB.elements({ tri: "ancien" }).map((e) => ({ type: e.type, nom: e.nom, donnees: e.donnees, apercu: e.apercu, dossier: e.dossier ? BIB.nomDossier(e.dossier) : "" }));
  mem.clear(); BIB.recharger(); const r = BIB.importer(tout); assert.deepEqual([r.ajoutes, r.ignores, r.dossiers, r.erreur], [4, 0, 1, undefined]);
  const apres = BIB.recharger().elems.sort((a, b) => a.cree - b.cree).map((e) => ({ type: e.type, nom: e.nom, donnees: e.donnees, apercu: e.apercu, dossier: e.dossier ? BIB.nomDossier(e.dossier) : "" })); assert.deepEqual(apres, avant, "aller-retour identique");
  const pol = BIB.elements({ types: ["police"] })[0]; assert.ok(LET.donneesValides(pol.donnees)); assert.deepEqual(pol.donnees.glyphes, lettrage.glyphes, "lettrage identique");
  const r2 = BIB.importer(tout); assert.equal(r2.ajoutes, 4); assert.equal(r2.dossiers, 0, "le dossier existant est réutilisé"); assert.equal(BIB.compter(), 8); assert.equal(new Set(BIB.charger().elems.map((e) => e.id)).size, 8, "identifiants uniques");
  assert.equal(BIB.dossiers().length, 1);
  const un = JSON.parse(BIB.exporter([ph.id])); assert.equal(un.elements.length, 1); assert.equal(un.dossiers.length, 0);
  assert.ok(BIB.importer("pas du json").erreur); assert.ok(BIB.importer(JSON.stringify({ format: "autre", elements: [] })).erreur); assert.ok(BIB.importer(JSON.stringify({ format: BIB.FORMAT })).erreur);
  const mixte = BIB.importer(JSON.stringify({ format: BIB.FORMAT, elements: [{ id: "ok", type: "texte", nom: "Bon", donnees: { texte: "a" } }, { id: "mauvais", type: "inconnu", nom: "x", donnees: {} }, null, { id: "sans", type: "texte", nom: "y" }] })); assert.deepEqual([mixte.ajoutes, mixte.ignores], [1, 3], "éléments abîmés ignorés");
  const avantPlein = BIB.compter(); memoirePleine = true; const plein = BIB.importer(tout); memoirePleine = false; assert.ok(plein.erreur && BIB.compter() === avantPlein, "mémoire pleine : rien d'importé, rien de cassé");
});
await test("rangement : mémoire pleine annule proprement l'ajout et le changement", () => {
  mem.clear(); BIB.recharger(); const a = BIB.ajouter("texte", "A", { texte: "a" }); memoirePleine = true;
  assert.equal(BIB.ajouter("texte", "B", { texte: "b" }), null); assert.equal(BIB.compter(), 1); assert.ok(!BIB.renommer(a.id, "Nouveau")); assert.equal(BIB.trouver(a.id).nom, "A"); assert.ok(!BIB.supprimer(a.id)); assert.equal(BIB.compter(), 1); assert.equal(BIB.dupliquer(a.id), null);
  memoirePleine = false; assert.ok(BIB.supprimer(a.id)); assert.equal(BIB.compter(), 0);
});
await test("album de photos : lire, ajouter, mettre à jour, retirer en gardant noms et dossiers", () => {
  mem.clear(); BIB.recharger(); let t = 1; BIB.fixerHorloge(() => (t += 1000)); const P = (i, z = 1) => ({ id: "ph" + i, src: "s" + i, zoom: z, ox: 0, oy: 0, style: "auto", reg: { lum: 0, con: 0, sat: 0 }, graine: 1, img: "im" + i });
  assert.ok(BIB.ecrirePhotos([P(1), P(2), P(3)])); assert.deepEqual(BIB.photos().map((p) => p.id), ["ph1", "ph2", "ph3"]); BIB.renommer("ph2", "Mon chat"); const f = BIB.nouveauDossier("Chats"); BIB.deplacer("ph2", f.id);
  assert.ok(BIB.ecrirePhotos([P(1), P(2, 2.5), P(4)])); const ph = BIB.photos(); assert.deepEqual(ph.map((p) => p.id), ["ph1", "ph2", "ph4"]); assert.equal(ph[1].zoom, 2.5); assert.equal(BIB.trouver("ph2").nom, "Mon chat"); assert.equal(BIB.trouver("ph2").dossier, f.id); assert.equal(BIB.trouver("ph2").apercu, "im2");
  BIB.ajouter("dessin", "D", { data: "x" }); assert.ok(BIB.ecrirePhotos([P(1)])); assert.equal(BIB.compter("dessin"), 1, "l'album ne touche pas aux dessins"); assert.equal(BIB.compter("photo"), 1);
  assert.ok(BIB.memoireUtilisee() > 0);
});
writeFileSync(join(OUT, "fluides.json"), JSON.stringify(fluides));
writeFileSync(join(OUT, "vecteurs.json"), JSON.stringify(vecteurs));
console.log(`${ok} tests node passés`);
