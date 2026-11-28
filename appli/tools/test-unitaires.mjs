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
writeFileSync(entree, `export * from "${ROOT}/app/src/led/trame"; export * from "${ROOT}/app/src/led/png"; export * from "${ROOT}/app/src/led/image"; export * from "${ROOT}/app/src/led/session"; export * from "${ROOT}/app/src/led/animations"; export * from "${ROOT}/app/src/led/gif"; export * from "${ROOT}/app/src/led/convertir"; export * from "${ROOT}/app/src/led/vitesse"; export * from "${ROOT}/app/src/led/modeles";`);
const r = await build({ entryPoints: [entree], bundle: true, write: false, format: "esm", platform: "node", logLevel: "warning" });
const fichier = join(OUT, "modules.mjs"); writeFileSync(fichier, r.outputFiles[0].text);
const M = await import(fichier);
const hex = (d) => Buffer.from(d).toString("hex");
let ok = 0; const test = (nom, f) => Promise.resolve(f()).then(() => { ok++; console.log("ok  " + nom); }, (e) => { console.error("ECHEC " + nom + " : " + e.message); process.exitCode = 1; });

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
writeFileSync(join(OUT, "fluides.json"), JSON.stringify(fluides));
writeFileSync(join(OUT, "vecteurs.json"), JSON.stringify(vecteurs));
console.log(`${ok} tests node passés`);
