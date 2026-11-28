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
writeFileSync(entree, `export * from "${ROOT}/app/src/led/trame"; export * from "${ROOT}/app/src/led/png"; export * from "${ROOT}/app/src/led/image"; export * from "${ROOT}/app/src/led/session"; export * from "${ROOT}/app/src/led/animations";`);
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
    this.tampon.push(...d);
    if (this.attendu === 0 && this.tampon.length >= 2) this.attendu = this.tampon[0] | (this.tampon[1] << 8);
    if (this.attendu && this.tampon.length >= this.attendu) {
      const t = Uint8Array.from(this.tampon); this.tampon = []; this.attendu = 0;
      if (this.pertes > 0) { this.pertes--; return; } // image perdue : pas de confirmation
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
writeFileSync(join(OUT, "vecteurs.json"), JSON.stringify(vecteurs));
console.log(`${ok} tests node passés`);
