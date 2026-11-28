import { h, lire, ecrire, ecrireSur } from "../util";
import { compter as listeCompte } from "../led/bibliotheque";
import { afficher, etat } from "../led/lien";
import { depuisBase64, hexVersRgb, nouvelleImage, pixel, remplir, versBase64, type Couleur } from "../led/image";
import { L, type Rgb } from "../led/png";
import { MODELES, imageModele } from "../led/modeles";
import { jouerFluide } from "../led/fluide";
import { curseurVitesse, delaiGif, intervalleDirect } from "../led/vitesse";
import { modifier, reglages } from "../reglages";
import type { Elem } from "../led/bibliotheque";
import { fenetreEnregistrer, listeEnregistrements } from "../biblio-ui";
import { apercu, avisLocal, fenetre, page, type Ecran } from "../ui";

type DonneesDessin = { data: string };
type DonneesAnim = { frames: string[]; vitesse?: number };
const valideDessin = (d: unknown): d is DonneesDessin => typeof (d as DonneesDessin)?.data === "string";
const valideAnim = (d: unknown): d is DonneesAnim => Array.isArray((d as DonneesAnim)?.frames) && (d as DonneesAnim).frames.length > 0 && (d as DonneesAnim).frames.every((f) => typeof f === "string");
type Outil = "crayon" | "gomme" | "ligne" | "rect" | "cercle" | "pot" | "pipette" | "deplacer";
type Miroir = "aucun" | "gd" | "hb" | "quatre";
const COULEURS: [string, string][] = [["#ff2020", "Rouge"], ["#ff5a4a", "Corail"], ["#ff8000", "Orange"], ["#ffb000", "Ambre"], ["#ffe000", "Jaune"], ["#d8ff00", "Citron"], ["#80ff20", "Vert clair"], ["#20e040", "Vert"], ["#00f090", "Vert menthe"], ["#00e0c0", "Turquoise"], ["#00d0ff", "Cyan"], ["#20a0ff", "Bleu ciel"],
  ["#2060ff", "Bleu"], ["#4040ff", "Bleu roi"], ["#7030ff", "Indigo"], ["#b030ff", "Violet"], ["#d060ff", "Mauve"], ["#ff30e0", "Magenta"], ["#ff40a0", "Rose vif"], ["#ff80b0", "Rose"], ["#ffffff", "Blanc"], ["#c0c0c0", "Gris clair"], ["#808080", "Gris"], ["#b06a30", "Marron"]];
const NOIR: Couleur = [0, 0, 0];
export function ecranDessin(opt: { elem?: Elem } = {}): Ecran {
  let couleur = reglages().couleur, outil: Outil = "crayon", taille = 1, plein = false, miroir: Miroir = "aucun", live = true, onion = false;
  let frames: Rgb[] = lire<string[]>("dessinImages", []).map(depuisBase64); if (!frames.length) frames = [nouvelleImage()];
  let cur = 0, img: Rgb = frames[0], histo: Rgb[] = [], refaire: Rgb[] = [], recentes = lire<string[]>("couleursRecentes", []);
  const cv = h("canvas", { class: "grille-dessin", width: L, height: L, "aria-label": "Zone de dessin 32 par 32" }), g = cv.getContext("2d")!;
  const rendre = () => {
    const d = g.createImageData(L, L), prev = onion && cur > 0 ? frames[cur - 1] : null;
    for (let i = 0, j = 0; i < img.length; i += 3, j += 4) {
      let r = img[i], gg = img[i + 1], b = img[i + 2];
      if (prev && r + gg + b === 0 && prev[i] + prev[i + 1] + prev[i + 2] > 0) { r = prev[i] * 0.35; gg = prev[i + 1] * 0.35 + 20; b = prev[i + 2] * 0.35 + 40; } // pelure d'oignon : image précédente en transparence
      d.data[j] = r; d.data[j + 1] = gg; d.data[j + 2] = b; d.data[j + 3] = 255;
    }
    g.putImageData(d, 0, 0);
  };
  // ------------------------------------------------ envoi en direct (2 images par seconde au plus)
  let dernierEnvoi = 0, tEnvoi: ReturnType<typeof setTimeout> | null = null;
  const envoyer = () => afficher(img);
  const enDirect = () => { if (!live) return; const dt = Date.now() - dernierEnvoi; if (dt >= 500) { dernierEnvoi = Date.now(); envoyer(); } else if (!tEnvoi) tEnvoi = setTimeout(() => { tEnvoi = null; dernierEnvoi = Date.now(); envoyer(); }, 500 - dt); };
  const sauverImages = () => { frames[cur] = img; ecrireSur("dessinImages", frames.map(versBase64)); majBande(); };
  const sauverEtat = () => { histo.push(new Uint8ClampedArray(img)); if (histo.length > 30) histo.shift(); refaire = []; };
  const finGeste = () => { sauverImages(); enDirect(); };
  // ------------------------------------------------ dessin avec symétrie
  const poser = (x: number, y: number, c: Couleur) => {
    pixel(img, x, y, c); if (miroir === "gd" || miroir === "quatre") pixel(img, L - 1 - x, y, c); if (miroir === "hb" || miroir === "quatre") pixel(img, x, L - 1 - y, c); if (miroir === "quatre") pixel(img, L - 1 - x, L - 1 - y, c);
  };
  const decal = () => (taille === 1 ? [0] : taille === 2 ? [0, 1] : [-1, 0, 1]);
  const pinceau = (x: number, y: number) => { const c = outil === "gomme" ? NOIR : hexVersRgb(couleur); for (const dy of decal()) for (const dx of decal()) poser(x + dx, y + dy, c); };
  const ligne = (a: readonly [number, number], b: readonly [number, number]) => { let [x0, y0] = a; const [x1, y1] = b, dx = Math.abs(x1 - x0), dy = -Math.abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1; let err = dx + dy; for (;;) { pinceau(x0, y0); if (x0 === x1 && y0 === y1) break; const e2 = 2 * err; if (e2 >= dy) { err += dy; x0 += sx; } if (e2 <= dx) { err += dx; y0 += sy; } } };
  const rect = (a: readonly [number, number], b: readonly [number, number]) => {
    const x0 = Math.min(a[0], b[0]), x1 = Math.max(a[0], b[0]), y0 = Math.min(a[1], b[1]), y1 = Math.max(a[1], b[1]);
    if (plein) { const c = hexVersRgb(couleur); for (let y = y0; y <= y1; y++) for (let x = x0; x <= x1; x++) poser(x, y, c); } else { ligne([x0, y0], [x1, y0]); ligne([x1, y0], [x1, y1]); ligne([x1, y1], [x0, y1]); ligne([x0, y1], [x0, y0]); }
  };
  const cercle = (a: readonly [number, number], b: readonly [number, number]) => {
    const r = Math.round(Math.hypot(b[0] - a[0], b[1] - a[1])), c = hexVersRgb(couleur);
    if (plein) { for (let y = -r; y <= r; y++) for (let x = -r; x <= r; x++) if (x * x + y * y <= r * r + r * 0.8) poser(a[0] + x, a[1] + y, c); return; }
    let x = r, y = 0, e = 1 - r; const sauve = outil; outil = "crayon";
    while (x >= y) { for (const [px, py] of [[x, y], [y, x], [-y, x], [-x, y], [-x, -y], [-y, -x], [y, -x], [x, -y]]) pinceau(a[0] + px, a[1] + py); y++; if (e < 0) e += 2 * y + 1; else { x--; e += 2 * (y - x) + 1; } }
    outil = sauve;
  };
  const cellule = (e: PointerEvent) => { const r = cv.getBoundingClientRect(); return [Math.max(0, Math.min(L - 1, Math.floor(((e.clientX - r.left) / r.width) * L))), Math.max(0, Math.min(L - 1, Math.floor(((e.clientY - r.top) / r.height) * L)))] as const; };
  let dernier: readonly [number, number] | null = null, depart: readonly [number, number] | null = null, base: Rgb | null = null;
  const retenirCouleur = () => { recentes = [couleur, ...recentes.filter((c) => c !== couleur)].slice(0, 8); ecrire("couleursRecentes", recentes); majRecentes(); };
  const formes = (c: readonly [number, number]) => { img.set(base!); if (outil === "ligne") ligne(depart!, c); else if (outil === "rect") rect(depart!, c); else cercle(depart!, c); };
  cv.addEventListener("pointerdown", (e) => {
    e.preventDefault(); cv.setPointerCapture(e.pointerId); const c = cellule(e);
    if (outil === "pipette") { const i = (c[1] * L + c[0]) * 3, hx = "#" + [img[i], img[i + 1], img[i + 2]].map((v) => Math.round(v).toString(16).padStart(2, "0")).join(""); couleur = hx; modifier({ couleur: hx }); majPalette(); outil = "crayon"; marquerOutil(); avisLocal("Couleur prise : " + hx); return; }
    sauverEtat(); if (outil !== "gomme" && outil !== "pot" && outil !== "deplacer") retenirCouleur();
    if (outil === "pot") { const col = hexVersRgb(couleur); retenirCouleur(); const pts: [number, number][] = [[c[0], c[1]]]; if (miroir === "gd" || miroir === "quatre") pts.push([L - 1 - c[0], c[1]]); if (miroir === "hb" || miroir === "quatre") pts.push([c[0], L - 1 - c[1]]); if (miroir === "quatre") pts.push([L - 1 - c[0], L - 1 - c[1]]); for (const p of pts) remplir(img, p[0], p[1], col); rendre(); finGeste(); return; }
    depart = c; base = new Uint8ClampedArray(img); dernier = c;
    if (outil === "crayon" || outil === "gomme") pinceau(c[0], c[1]); rendre();
  });
  cv.addEventListener("pointermove", (e) => {
    if (!dernier || !depart) return; const c = cellule(e);
    if (outil === "crayon" || outil === "gomme") ligne(dernier, c);
    else if (outil === "deplacer") { const dx = c[0] - depart[0], dy = c[1] - depart[1]; img.fill(0); for (let y = 0; y < L; y++) for (let x = 0; x < L; x++) { const nx = x + dx, ny = y + dy; if (nx >= 0 && ny >= 0 && nx < L && ny < L) for (let k = 0; k < 3; k++) img[(ny * L + nx) * 3 + k] = base![(y * L + x) * 3 + k]; } }
    else formes(c);
    dernier = c; rendre(); enDirect();
  });
  const fin = () => { if (!dernier) return; dernier = null; depart = null; base = null; finGeste(); };
  cv.addEventListener("pointerup", fin); cv.addEventListener("pointercancel", fin);
  // ------------------------------------------------ outils
  const bout = (t: string, f: () => void, cl = "") => h("button", { class: "btn btn--petit " + cl, type: "button", onclick: f }, t);
  const bascule = <T extends string>(titre: string, options: [T, string][], val: () => T, f: (v: T) => void) => {
    const boite = h("div", { class: "bascule", role: "group", "aria-label": titre });
    const marquer = () => boite.querySelectorAll("button").forEach((b) => { const on = (b as HTMLElement).dataset.v === val(); b.classList.toggle("is-on", on); b.setAttribute("aria-pressed", String(on)); });
    options.forEach(([v, t]) => boite.append(h("button", { type: "button", class: "btn btn--petit", "data-v": v, onclick: () => { f(v); marquer(); } }, t))); marquer(); return h("div", { class: "champ" }, h("span", {}, titre), boite);
  };
  const outils = h("div", { class: "grille-outils", role: "group", "aria-label": "Outils" });
  const marquerOutil = () => outils.querySelectorAll("button").forEach((b) => { const on = (b as HTMLElement).dataset.v === outil; b.classList.toggle("is-on", on); b.setAttribute("aria-pressed", String(on)); });
  ([["crayon", "Crayon"], ["gomme", "Gomme"], ["ligne", "Ligne"], ["rect", "Rectangle"], ["cercle", "Cercle"], ["pot", "Pot de peinture"], ["pipette", "Pipette"], ["deplacer", "Déplacer"]] as [Outil, string][])
    .forEach(([v, t]) => outils.append(h("button", { type: "button", class: "btn", "data-v": v, onclick: () => { outil = v; marquerOutil(); } }, t)));
  marquerOutil();
  const annuler = () => { const p = histo.pop(); if (!p) { avisLocal("Rien à annuler."); return; } refaire.push(new Uint8ClampedArray(img)); img = p; frames[cur] = img; rendre(); finGeste(); };
  const refaireFn = () => { const p = refaire.pop(); if (!p) { avisLocal("Rien à refaire."); return; } histo.push(new Uint8ClampedArray(img)); img = p; frames[cur] = img; rendre(); finGeste(); };
  const effacer = () => { sauverEtat(); img = nouvelleImage(); frames[cur] = img; rendre(); finGeste(); };
  // ------------------------------------------------ couleurs
  const boitePal = h("div", { class: "palette", role: "group", "aria-label": "Couleurs" }), boiteRec = h("div", { class: "palette", role: "group", "aria-label": "Couleurs récentes" });
  const libre = h("input", { type: "color", class: "teinte-libre", value: /^#[0-9a-f]{6}$/i.test(couleur) ? couleur : "#ff0000", "aria-label": "Choisir une autre couleur" }) as HTMLInputElement;
  const choisirCouleur = (c: string) => { couleur = c; modifier({ couleur: c }); if (outil === "gomme" || outil === "pipette") { outil = "crayon"; marquerOutil(); } majPalette(); };
  COULEURS.forEach(([c, nom]) => boitePal.append(h("button", { type: "button", class: "teinte", "data-c": c, style: { background: c }, "aria-label": nom + " " + c, title: nom, onclick: () => choisirCouleur(c) })));
  libre.oninput = () => choisirCouleur(libre.value);
  function majPalette() { boitePal.querySelectorAll("button").forEach((b) => b.classList.toggle("is-on", (b as HTMLElement).dataset.c === couleur)); boiteRec.querySelectorAll("button").forEach((b) => b.classList.toggle("is-on", (b as HTMLElement).dataset.c === couleur)); }
  function majRecentes() { boiteRec.replaceChildren(...recentes.map((c) => h("button", { type: "button", class: "teinte teinte--petite", "data-c": c, style: { background: c }, "aria-label": "Couleur récente " + c, onclick: () => choisirCouleur(c) }))); majPalette(); }
  majRecentes();
  // ------------------------------------------------ rangement (Mes enregistrements)
  const mini = (data: string) => { const c = h("canvas", { class: "vignette", width: L, height: L }) as HTMLCanvasElement, gg = c.getContext("2d")!, im = depuisBase64(data), d = gg.createImageData(L, L); for (let i = 0, j = 0; i < im.length; i += 3, j += 4) { d.data[j] = im[i]; d.data[j + 1] = im[i + 1]; d.data[j + 2] = im[i + 2]; d.data[j + 3] = 255; } gg.putImageData(d, 0, 0); return c; };
  // ------------------------------------------------ animation image par image
  const bande = h("div", { class: "bande", role: "group", "aria-label": "Images de l'animation" }), apAnim = apercu(), msgAnim = h("p", { class: "note" }, "Ajoute des images, dessine sur chacune, puis joue l'animation sur l'écran.");
  function majBande() {
    bande.replaceChildren(...frames.map((f, i) => { const c = mini(versBase64(f)); return h("button", { class: "vignette-btn vignette-btn--bande" + (i === cur ? " is-on" : ""), type: "button", "aria-label": "Image " + (i + 1) + (i === cur ? " (en cours)" : ""), onclick: () => allerA(i) }, c, h("span", { class: "num" }, String(i + 1))); }));
    compteur.textContent = `Image ${cur + 1} sur ${frames.length}`;
  }
  const compteur = h("p", { class: "gros-msg" });
  const allerA = (i: number) => { frames[cur] = img; cur = i; img = frames[cur]; histo = []; refaire = []; rendre(); majBande(); ecrireSur("dessinImages", frames.map(versBase64)); enDirect(); };
  const ajouterImage = () => { if (frames.length >= 40) { avisLocal("40 images au maximum."); return; } frames[cur] = img; frames.splice(cur + 1, 0, nouvelleImage()); allerA(cur + 1); };
  const dupliquerImage = () => { if (frames.length >= 40) { avisLocal("40 images au maximum."); return; } frames[cur] = img; frames.splice(cur + 1, 0, new Uint8ClampedArray(img)); allerA(cur + 1); };
  const supprimerImage = () => { if (frames.length <= 1) { avisLocal("Il faut garder au moins une image."); return; } fenetre("Supprimer cette image ?", h("p", {}, `L'image ${cur + 1} sera retirée de l'animation.`), [["Garder", () => {}], ["Supprimer", () => { frames.splice(cur, 1); cur = Math.max(0, Math.min(cur, frames.length - 1)); img = frames[cur]; histo = []; refaire = []; rendre(); majBande(); ecrireSur("dessinImages", frames.map(versBase64)); }]]); };
  let jeton = 0, tDirect: ReturnType<typeof setTimeout> | null = null, tApercu: ReturnType<typeof setInterval> | null = null, minVit: ReturnType<typeof setTimeout> | null = null, enLecture = false, enFluide = false;
  const vit = curseurVitesse("dessin-anim", () => { if (!enLecture) return; if (minVit) clearTimeout(minVit); minVit = setTimeout(jouer, 400); });
  const arretLecture = () => { jeton++; enLecture = false; enFluide = false; if (tDirect) clearTimeout(tDirect); if (tApercu) clearInterval(tApercu); if (minVit) clearTimeout(minVit); tDirect = tApercu = minVit = null; btnJouer.textContent = "Jouer sur l'écran"; };
  async function jouer() {
    frames[cur] = img; const mon = ++jeton; if (tDirect) clearTimeout(tDirect); if (tApercu) clearInterval(tApercu); enLecture = true; btnJouer.textContent = "Arrêter l'animation"; const copie = frames.map((f) => new Uint8ClampedArray(f)), delai = delaiGif(10, vit.valeur());
    let k = 0; tApercu = setInterval(() => apAnim.dessiner(copie[k++ % copie.length]), delai * 10);
    const direct = (m?: string) => { if (tApercu) clearInterval(tApercu); tApercu = null; msgAnim.textContent = m ?? "Animation en direct sur l'écran."; if (m) avisLocal(m); let j = 0; const pas = () => { if (mon !== jeton) return; const im = copie[j++ % copie.length]; apAnim.dessiner(im); afficher(im); tDirect = setTimeout(pas, intervalleDirect(vit.valeur())); }; pas(); };
    if (copie.length < 2) { msgAnim.textContent = "Une seule image : ajoute-en d'autres pour animer."; direct(); return; }
    if (etat().mode !== "bluetooth") { direct(etat().mode === "core2" ? "Par le Core2, seul le mode Direct existe : animation lancée en Direct." : undefined); return; }
    msgAnim.textContent = "Envoi de l'animation à l'écran…";
    const r = await jouerFluide(copie, delai); if (mon !== jeton) return;
    if (r.ok) { enFluide = true; msgAnim.textContent = `Animation fluide jouée par l'écran (${r.images} images, ${Math.max(1, Math.round(r.octets / 1024))} Ko).`; } else direct(`Animation fluide impossible (${r.raison}). Passage en mode Direct.`);
  }
  const btnJouer = h("button", { class: "btn btn--or btn--grand", type: "button", onclick: () => { if (enLecture) { const fl = enFluide; arretLecture(); if (fl) afficher(img); msgAnim.textContent = "Animation arrêtée."; } else jouer(); } }, "Jouer sur l'écran");
  const caseOnion = h("input", { type: "checkbox", id: "pelure", "aria-label": "Pelure d'oignon" }) as HTMLInputElement; caseOnion.onchange = () => { onion = caseOnion.checked; rendre(); };
  const caseLive = h("input", { type: "checkbox", id: "auto-dessin", checked: true }) as HTMLInputElement; caseLive.onchange = () => { live = caseLive.checked; if (live) enDirect(); };
  rendre(); majBande();
  let elemDessin: string | null = null, elemAnim: string | null = null;
  const chargerDessin = (e: Elem) => { if (!valideDessin(e.donnees)) { avisLocal("Ce dessin enregistré est abîmé."); return; } sauverEtat(); img = depuisBase64(e.donnees.data); frames[cur] = img; rendre(); finGeste(); elemDessin = e.id; avisLocal("Dessin « " + e.nom + " » ouvert : tu peux le modifier."); };
  const chargerAnim = (e: Elem) => {
    if (!valideAnim(e.donnees)) { avisLocal("Cette animation enregistrée est abîmée."); return; }
    const d = e.donnees; arretLecture(); frames = d.frames.slice(0, 40).map(depuisBase64); cur = 0; img = frames[0]; histo = []; refaire = []; elemAnim = e.id; if (Number.isFinite(d.vitesse)) vit.fixer(d.vitesse as number);
    rendre(); majBande(); ecrireSur("dessinImages", frames.map(versBase64)); enDirect(); avisLocal("Animation « " + e.nom + " » ouverte : " + frames.length + " images.");
  };
  const ouvrirElem = (e: Elem, confirmer: boolean) => {
    if (e.type === "dessin") { chargerDessin(e); return; }
    if (!confirmer) { chargerAnim(e); return; }
    fenetre("Ouvrir cette animation ?", h("p", {}, "Les images de ton animation en cours seront remplacées par celles de « " + e.nom + " ». Enregistre-la d'abord si tu veux la garder."), [["Garder la mienne", () => {}], ["Ouvrir", () => chargerAnim(e)]]);
  };
  const liste = listeEnregistrements({ types: ["dessin", "animation"], vide: "Tu n'as encore enregistré aucun dessin ni aucune animation.", ouvrir: (e) => ouvrirElem(e, true), libelleOuvrir: "Modifier" });
  const enregistrer = () => fenetreEnregistrer({ type: "dessin", nomDefaut: "Dessin " + (listeCompte("dessin") + 1), donnees: () => ({ data: versBase64(img) }), apercu: () => versBase64(img), existant: elemDessin ? { id: elemDessin } as Elem : null, apres: (e) => { elemDessin = e.id; liste.rafraichir(); }, titre: "Enregistrer le dessin" });
  const enregistrerAnim = () => { frames[cur] = img; fenetreEnregistrer({ type: "animation", nomDefaut: "Animation " + (listeCompte("animation") + 1), donnees: () => ({ frames: frames.map(versBase64), vitesse: vit.valeur() }), apercu: () => versBase64(frames[0]), existant: elemAnim ? { id: elemAnim } as Elem : null, apres: (e) => { elemAnim = e.id; liste.rafraichir(); }, titre: "Enregistrer l'animation" }); };
  if (opt.elem) ouvrirElem(opt.elem, false);
  const modeles = h("div", { class: "grille-outils" }, ...MODELES.map((m) => h("button", { type: "button", class: "btn", onclick: () => { sauverEtat(); img = imageModele(m); frames[cur] = img; rendre(); finGeste(); avisLocal("Modèle « " + m.titre + " » posé : à toi de le modifier."); } }, m.titre)));
  return page("Dessin", [
    h("div", { class: "carte" }, h("div", { class: "grille-boite grille-large" }, cv), h("p", { class: "note" }, "Dessine avec le doigt sur la grille : chaque carré est un point de l'écran.")),
    h("div", { class: "carte" }, h("h2", {}, "Outils"), outils,
      bascule("Taille du crayon et de la gomme", [["1", "1 point"], ["2", "2 points"], ["3", "3 points"]], () => String(taille) as "1", (v) => { taille = Number(v); }),
      bascule("Rectangle et cercle", [["vide", "Vide"], ["plein", "Plein"]], () => (plein ? "plein" : "vide"), (v) => { plein = v === "plein"; }),
      bascule("Symétrie miroir", [["aucun", "Aucune"], ["gd", "Gauche-droite"], ["hb", "Haut-bas"], ["quatre", "4 coins"]], () => miroir, (v) => { miroir = v; }),
      h("div", { class: "rangee" }, bout("Annuler", annuler), bout("Refaire", refaireFn), bout("Tout effacer", effacer))),
    h("div", { class: "carte" }, h("h2", {}, "Couleurs"), boitePal, h("div", { class: "rangee rangee--centre" }, h("span", { class: "petit" }, "Autre couleur"), libre), h("p", { class: "petit" }, "Couleurs récentes"), boiteRec),
    h("div", { class: "carte" }, h("label", { class: "case", for: "auto-dessin" }, caseLive, " En direct : l'écran suit mon dessin"), h("p", { class: "note" }, "Deux images par seconde au plus.")),
    h("div", { class: "actions" }, h("button", { class: "btn btn--or btn--grand", type: "button", onclick: envoyer }, "Envoyer à l'écran"), bout("Enregistrer dans ma galerie", enregistrer, "btn--grand")),
    h("div", { class: "carte" }, h("h2", {}, "Modèles de départ"), modeles),
    h("div", { class: "carte" }, h("h2", {}, "Ma galerie"), h("p", { class: "note" }, "Touche un dessin pour l'afficher sur l'écran."), liste.el),
    h("div", { class: "carte" }, h("h2", {}, "Petite animation"), compteur, bande,
      h("div", { class: "rangee" }, bout("Ajouter une image", ajouterImage), bout("Dupliquer l'image", dupliquerImage), bout("Supprimer l'image", supprimerImage)),
      h("label", { class: "case", for: "pelure" }, caseOnion, " Pelure d'oignon (image d'avant en transparence)"), vit.el, apAnim.el, msgAnim, btnJouer, bout("Enregistrer l'animation", enregistrerAnim, "btn--grand")),
  ], { detruire: () => { arretLecture(); if (tEnvoi) clearTimeout(tEnvoi); } });
}
