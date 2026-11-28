import { h, lire, ecrire, ecrireSur } from "../util";
import { afficher, etat } from "../led/lien";
import { depuisBase64, nouvelleImage, versBase64 } from "../led/image";
import { convertir, REGLAGE_DEFAUT, STYLES, trouverSujet, type Reglage, type StyleId } from "../led/convertir";
import { L, type Rgb } from "../led/png";
import { jouerFluide } from "../led/fluide";
import { curseurVitesse, delaiGif, intervalleDirect, secondesDiaporama } from "../led/vitesse";
import { ecrirePhotos, nomPhoto, photos, recharger, renommer as renommerElem } from "../led/bibliotheque";
import { apercu, avisLocal, crochets, fenetre, ouvrir, page, type Ecran } from "../ui";

const BASE = 256; // image de travail (recadrée) : 256 pixels
const GRANDE = 256; // photo gardée dans l'album : 256 pixels au plus sur le grand côté
const MAX_ALBUM = 60;
type Photo = { id: string; src: string; zoom: number; ox: number; oy: number; style: StyleId; reg: Reglage; graine: number; img: string };
const STYLES_OK = new Set<string>(STYLES.map((s) => s.id));
const valide = (p: unknown): p is Photo => { const q = p as Photo; return !!q && typeof q.id === "string" && typeof q.src === "string" && typeof q.img === "string" && STYLES_OK.has(q.style); };
type Region = { s: number; sx: number; sy: number };
function region(w: number, hh: number, zoom: number, ox: number, oy: number): Region {
  const s = Math.min(w, hh) / zoom, mx = (w - s) / 2, my = (hh - s) / 2;
  return { s, sx: Math.max(0, Math.min(w - s, (w - s) / 2 + Math.max(-mx, Math.min(mx, ox)))), sy: Math.max(0, Math.min(hh - s, (hh - s) / 2 + Math.max(-my, Math.min(my, oy)))) };
}
const lancerChoix = (e: HTMLInputElement) => () => { e.value = ""; e.click(); };
export function ecranImage(opt: { photo?: string } = {}): Ecran {
  recharger(); let album = photos<Photo>().filter(valide);
  let editId: string | null = null, source: HTMLCanvasElement | HTMLImageElement | null = null, sw = 1, sh = 1, zoom = 1, ox = 0, oy = 0;
  let style: StyleId = lire<StyleId>("styleImage", "auto"), reg: Reglage = { ...REGLAGE_DEFAUT }, graine = 1, courante: Rgb = nouvelleImage();
  if (!STYLES_OK.has(style)) style = "auto";
  const ap = apercu(), cv = h("canvas", { class: "recadrage", width: 288, height: 288, "aria-label": "Recadrage carré de la photo" });
  const g = cv.getContext("2d")!, tmp = document.createElement("canvas"); tmp.width = tmp.height = BASE; const gt = tmp.getContext("2d", { willReadFrequently: true })!;
  const rgbaRecadre = (el: CanvasImageSource, w: number, hh: number, z: number, x: number, y: number) => {
    const { s, sx, sy } = region(w, hh, z, x, y); gt.fillStyle = "#000"; gt.fillRect(0, 0, BASE, BASE); gt.imageSmoothingQuality = "high"; gt.drawImage(el, sx, sy, s, s, 0, 0, BASE, BASE);
    return gt.getImageData(0, 0, BASE, BASE).data;
  };
  const fabriquer = (el: CanvasImageSource, w: number, hh: number, z: number, x: number, y: number, st: StyleId, rg: Reglage, gr: number) => convertir(rgbaRecadre(el, w, hh, z, x, y), BASE, BASE, st, rg, { graine: gr });
  const sauverAlbum = (): boolean => { if (ecrirePhotos(album)) return true; avisLocal("La mémoire du téléphone est pleine : l'album ne peut pas garder ce changement. Supprime des photos."); return false; };
  const courant = () => album.find((p) => p.id === editId) ?? null;

  // ---------------------------------------------------------------- album
  const grille = h("div", { class: "grille-album" }), titreAlbum = h("h2", {}, "Mon album"), noteAlbum = h("p", { class: "note" });
  const dessinerVignette = (cvs: HTMLCanvasElement, img: Rgb) => { const gg = cvs.getContext("2d")!, d = gg.createImageData(L, L); for (let i = 0, j = 0; i < img.length; i += 3, j += 4) { d.data[j] = img[i]; d.data[j + 1] = img[i + 1]; d.data[j + 2] = img[i + 2]; d.data[j + 3] = 255; } gg.putImageData(d, 0, 0); };
  const redessinerAlbum = () => {
    titreAlbum.textContent = `Mon album (${album.length} sur ${MAX_ALBUM})`; grille.replaceChildren();
    if (!album.length) { grille.append(h("p", { class: "note" }, "L'album est vide. Touche « Choisir des photos » ou « Prendre une photo ».")); return; }
    album.forEach((p, i) => {
      const vg = h("canvas", { class: "vignette", width: L, height: L }) as HTMLCanvasElement; dessinerVignette(vg, depuisBase64(p.img));
      grille.append(h("div", { class: "album-cell" + (p.id === editId ? " is-on" : ""), "data-id": p.id },
        h("button", { class: "vignette-btn", type: "button", "aria-label": `Afficher la photo ${i + 1} sur l'écran`, onclick: () => { arreterDia(); afficher(depuisBase64(p.img)); noteAlbum.textContent = `La photo ${i + 1} est affichée sur l'écran.`; } }, vg),
        h("p", { class: "note centre nom-elem" }, nomPhoto(p.id) || `Photo ${i + 1}`),
        h("button", { class: "btn btn--petit", type: "button", onclick: () => ouvrirEditeur(p.id) }, "Recadrer"),
        h("button", { class: "btn btn--petit", type: "button", onclick: () => confirmerSuppression(p, i) }, "Supprimer")));
    });
  };
  const confirmerSuppression = (p: Photo, i: number) => fenetre("Supprimer cette photo ?", h("p", {}, `La photo ${i + 1} sera retirée de l'album. Tu ne pourras pas la récupérer.`), [["Garder", () => {}], ["Supprimer", () => {
    const avant = album; album = album.filter((q) => q.id !== p.id); if (!ecrirePhotos(album)) { album = avant; avisLocal("Suppression impossible : mémoire du téléphone pleine."); return; }
    if (editId === p.id) fermerEditeur(); redessinerAlbum(); avisLocal("Photo supprimée.");
  }]]);

  // ---------------------------------------------------------------- ajout de photos
  const charger = (f: File) => new Promise<{ c: HTMLCanvasElement }>((ok, ko) => {
    const url = URL.createObjectURL(f), im = new Image();
    im.onload = () => { URL.revokeObjectURL(url); const k = Math.min(1, GRANDE / Math.max(im.naturalWidth, im.naturalHeight)), c = document.createElement("canvas"); c.width = Math.max(1, Math.round(im.naturalWidth * k)); c.height = Math.max(1, Math.round(im.naturalHeight * k)); c.getContext("2d")!.drawImage(im, 0, 0, c.width, c.height); ok({ c }); };
    im.onerror = () => { URL.revokeObjectURL(url); ko(new Error("illisible")); }; im.src = url;
  });
  const cadrageSujet = (c: HTMLCanvasElement) => {
    const k = Math.min(1, 80 / Math.max(c.width, c.height)), pw = Math.max(2, Math.round(c.width * k)), ph = Math.max(2, Math.round(c.height * k)), p = document.createElement("canvas"); p.width = pw; p.height = ph;
    const gp = p.getContext("2d", { willReadFrequently: true })!; gp.drawImage(c, 0, 0, pw, ph); const r = trouverSujet(gp.getImageData(0, 0, pw, ph).data, pw, ph), m = Math.min(c.width, c.height), s = Math.max(m * 0.35, r.t * m), z = Math.min(4, m / s);
    const sx = Math.max(0, Math.min(c.width - s, r.x * c.width - s / 2)), sy = Math.max(0, Math.min(c.height - s, r.y * c.height - s / 2));
    return { zoom: z, ox: sx - (c.width - s) / 2, oy: sy - (c.height - s) / 2 };
  };
  const ajouter = async (fichiers: File[]) => {
    let n = 0, dernier: Photo | null = null;
    for (const f of fichiers) {
      if (album.length >= MAX_ALBUM) { avisLocal(`L'album est plein (${MAX_ALBUM} photos au maximum). Supprime une photo pour en ajouter.`); break; }
      try {
        const { c } = await charger(f), cad = style === "auto" ? cadrageSujet(c) : { zoom: 1, ox: 0, oy: 0 }, r = { ...REGLAGE_DEFAUT };
        const img = fabriquer(c, c.width, c.height, cad.zoom, cad.ox, cad.oy, style, r, graine);
        const p: Photo = { id: Date.now().toString(36) + Math.random().toString(36).slice(2, 6), src: c.toDataURL("image/jpeg", 0.85), zoom: cad.zoom, ox: cad.ox, oy: cad.oy, style, reg: r, graine, img: versBase64(img) };
        const suite = [...album, p]; if (!ecrirePhotos(suite)) { avisLocal("La mémoire du téléphone est pleine : supprime des photos de l'album pour en ajouter."); break; }
        album = suite; n++; dernier = p;
      } catch { avisLocal(`La photo « ${f.name} » n'a pas pu s'ouvrir.`); }
    }
    redessinerAlbum(); if (dernier) { ouvrirEditeur(dernier.id); avisLocal(n === 1 ? "Photo ajoutée à l'album." : `${n} photos ajoutées à l'album.`); }
  };
  const entree = h("input", { type: "file", accept: "image/*", multiple: true, hidden: true, id: "choix-photo" }) as HTMLInputElement;
  const entreeCam = h("input", { type: "file", accept: "image/*", capture: "environment", hidden: true, id: "prendre-photo" }) as HTMLInputElement;
  entree.onchange = () => { const l = Array.from(entree.files ?? []); if (l.length) ajouter(l); };
  entreeCam.onchange = () => { const l = Array.from(entreeCam.files ?? []); if (l.length) ajouter(l); };

  // ---------------------------------------------------------------- éditeur (recadrage, style, réglages)
  const info = h("p", { class: "note" }), zoomEl = h("input", { type: "range", min: 1, max: 4, step: 0.05, value: 1, "aria-label": "Zoom" }) as HTMLInputElement;
  const boutonsStyle = h("div", { class: "grille-styles", role: "group", "aria-label": "Style de conversion" }), resumeStyle = h("p", { class: "note" });
  const vignettesStyle = new Map<StyleId, HTMLCanvasElement>();
  STYLES.forEach((s) => { const v = h("canvas", { class: "mini", width: L, height: L }) as HTMLCanvasElement; vignettesStyle.set(s.id, v);
    boutonsStyle.append(h("button", { class: "btn btn--style", type: "button", "data-s": s.id, "aria-pressed": "false", onclick: () => { style = s.id; ecrire("styleImage", style); marquerStyle(); rendre(true); sauverCourant(); } }, v, h("span", {}, s.titre))); });
  const marquerStyle = () => { boutonsStyle.querySelectorAll("button").forEach((b) => { const on = (b as HTMLElement).dataset.s === style; b.classList.toggle("is-on", on); b.setAttribute("aria-pressed", String(on)); }); resumeStyle.textContent = STYLES.find((s) => s.id === style)!.resume; autres.style.display = style === "popplein" ? "" : "none"; animer.style.display = style === "popquatre" ? "" : "none"; };
  const curseur = (titre: string, cle: keyof Reglage) => { const r = h("input", { type: "range", min: -100, max: 100, step: 5, value: reg[cle], "aria-label": titre }) as HTMLInputElement; r.oninput = () => { reg[cle] = Number(r.value); rendre(true); }; r.onchange = () => sauverCourant(); return { r, el: h("label", { class: "champ" }, h("span", {}, titre), r) }; };
  const cLum = curseur("Luminosité", "lum"), cCon = curseur("Contraste", "con"), cSat = curseur("Saturation", "sat");
  const majCurseurs = () => { cLum.r.value = String(reg.lum); cCon.r.value = String(reg.con); cSat.r.value = String(reg.sat); zoomEl.value = String(zoom); };
  const rendre = (vignettes = false) => {
    g.fillStyle = "#000"; g.fillRect(0, 0, 288, 288); if (!source) return;
    const { s, sx, sy } = region(sw, sh, zoom, ox, oy); g.drawImage(source, sx, sy, s, s, 0, 0, 288, 288);
    courante = fabriquer(source, sw, sh, zoom, ox, oy, style, reg, graine); ap.dessiner(courante);
    if (vignettes) majVignettes();
  };
  let minV: ReturnType<typeof setTimeout> | null = null;
  const majVignettes = () => { if (minV) clearTimeout(minV); minV = setTimeout(() => { if (!source) return; const d = rgbaRecadre(source, sw, sh, zoom, ox, oy); for (const s of STYLES) dessinerVignette(vignettesStyle.get(s.id)!, convertir(d, BASE, BASE, s.id, reg, { graine })); }, 30); };
  const sauverCourant = () => {
    const p = courant(); if (!p || !source) return; p.zoom = zoom; p.ox = ox; p.oy = oy; p.style = style; p.reg = { ...reg }; p.graine = graine; p.img = versBase64(courante);
    if (!sauverAlbum()) return; const vg = grille.querySelector(`[data-id="${p.id}"] canvas`) as HTMLCanvasElement | null; if (vg) dessinerVignette(vg, courante);
  };
  const editeur = h("div", { class: "carte", style: { display: "none" } });
  const fermerEditeur = () => { editId = null; source = null; editeur.style.display = "none"; arretFluide(); redessinerAlbum(); };
  function ouvrirEditeur(id: string) {
    const p = album.find((q) => q.id === id); if (!p) return; editId = id; arretFluide();
    zoom = p.zoom; ox = p.ox; oy = p.oy; style = p.style; reg = { ...p.reg }; graine = p.graine ?? 1; majCurseurs(); marquerStyle(); nomChamp.value = nomPhoto(id);
    editeur.style.display = ""; info.textContent = "Fais glisser la photo avec le doigt pour la déplacer, et règle le zoom. Tes changements sont gardés tout seuls.";
    const im = new Image(); im.onload = () => { if (editId !== id) return; source = im; sw = im.naturalWidth; sh = im.naturalHeight; rendre(true); }; im.onerror = () => avisLocal("Cette photo n'a pas pu s'ouvrir."); im.src = p.src;
    grille.querySelectorAll(".album-cell").forEach((c) => c.classList.toggle("is-on", (c as HTMLElement).dataset.id === id)); editeur.scrollIntoView?.({ block: "nearest" });
  }
  zoomEl.oninput = () => { zoom = Number(zoomEl.value); rendre(true); }; zoomEl.onchange = () => sauverCourant();
  let depart: { x: number; y: number; ox: number; oy: number } | null = null;
  cv.addEventListener("pointerdown", (e) => { if (!source) return; cv.setPointerCapture(e.pointerId); depart = { x: e.clientX, y: e.clientY, ox, oy }; });
  cv.addEventListener("pointermove", (e) => { if (!depart || !source) return; const r = cv.getBoundingClientRect(), { s } = region(sw, sh, zoom, ox, oy); ox = depart.ox - ((e.clientX - depart.x) / r.width) * s; oy = depart.oy - ((e.clientY - depart.y) / r.height) * s; rendre(false); });
  const fin = () => { if (!depart) return; depart = null; rendre(true); sauverCourant(); }; cv.addEventListener("pointerup", fin); cv.addEventListener("pointercancel", fin);
  const centrer = () => { zoom = 1; ox = oy = 0; majCurseurs(); rendre(true); sauverCourant(); };
  const viser = () => { if (!source) return; const c = source as HTMLCanvasElement, k = Math.min(1, 80 / Math.max(sw, sh)), pw = Math.max(2, Math.round(sw * k)), ph = Math.max(2, Math.round(sh * k)), p = document.createElement("canvas"); p.width = pw; p.height = ph; const gp = p.getContext("2d", { willReadFrequently: true })!; gp.drawImage(c, 0, 0, pw, ph);
    const r = trouverSujet(gp.getImageData(0, 0, pw, ph).data, pw, ph), m = Math.min(sw, sh), s = Math.max(m * 0.35, r.t * m); zoom = Math.min(4, m / s);
    const sx = Math.max(0, Math.min(sw - s, r.x * sw - s / 2)), sy = Math.max(0, Math.min(sh - s, r.y * sh - s / 2)); ox = sx - (sw - s) / 2; oy = sy - (sh - s) / 2; majCurseurs(); rendre(true); sauverCourant(); };
  const autres = h("button", { class: "btn btn--petit", type: "button", onclick: () => { graine = (graine % 9999) + 1 + Math.floor(Math.random() * 50); rendre(true); sauverCourant(); } }, "Autres couleurs");
  // pop art animé : les couleurs des 4 cases tournent (fluide si possible)
  let jeton = 0, minuteurDirect: ReturnType<typeof setTimeout> | null = null, mesF = h("p", { class: "note" });
  let minVit: ReturnType<typeof setTimeout> | null = null;
  const vitesseAnim = curseurVitesse("popart", () => { if (!animeEnCours) return; if (minVit) clearTimeout(minVit); minVit = setTimeout(lancerAnim, 400); });
  let animeEnCours = false;
  const arretFluide = () => { jeton++; animeEnCours = false; if (minuteurDirect) clearTimeout(minuteurDirect); minuteurDirect = null; animer.textContent = "Animer les couleurs"; mesF.textContent = ""; };
  async function lancerAnim() {
    if (!source) return; const mon = ++jeton; if (minuteurDirect) clearTimeout(minuteurDirect); animeEnCours = true; animer.textContent = "Arrêter l'animation";
    const d = rgbaRecadre(source, sw, sh, zoom, ox, oy), N = 16, frames: Rgb[] = []; for (let k = 0; k < N; k++) frames.push(convertir(d, BASE, BASE, "popquatre", reg, { phase: k / N }));
    mesF.textContent = "Envoi de l'animation à l'écran…";
    const direct = (msg?: string) => { let k = 0; if (msg) { mesF.textContent = msg; avisLocal(msg); } else mesF.textContent = "Animation en direct sur l'écran."; const pas = () => { if (mon !== jeton) return; const im = frames[k++ % N]; ap.dessiner(im); afficher(im); minuteurDirect = setTimeout(pas, intervalleDirect(vitesseAnim.valeur())); }; pas(); };
    if (etat().mode !== "bluetooth") { direct(etat().mode === "core2" ? "Par le Core2, seul le mode Direct existe : animation lancée en Direct." : undefined); return; }
    const r = await jouerFluide(frames, delaiGif(10, vitesseAnim.valeur())); if (mon !== jeton) return;
    if (r.ok) mesF.textContent = `Animation fluide jouée par l'écran (${r.images} images, ${Math.max(1, Math.round(r.octets / 1024))} Ko).`; else direct(`Animation fluide impossible (${r.raison}). Passage en mode Direct.`);
  }
  const animer = h("button", { class: "btn btn--petit", type: "button", onclick: () => { if (animeEnCours) { arretFluide(); } else lancerAnim(); } }, "Animer les couleurs");
  const reinit = h("button", { class: "btn btn--petit", type: "button", onclick: () => { reg = { ...REGLAGE_DEFAUT }; majCurseurs(); rendre(true); sauverCourant(); } }, "Réglages à zéro");
  const nomChamp = h("input", { type: "text", maxlength: 40, "aria-label": "Nom de la photo" }) as HTMLInputElement;
  nomChamp.onchange = () => { if (!editId) return; if (renommerElem(editId, nomChamp.value)) { nomChamp.value = nomPhoto(editId); redessinerAlbum(); avisLocal("Photo enregistrée sous le nom « " + nomChamp.value + " »."); } else avisLocal("La mémoire du téléphone est pleine."); };
  editeur.append(h("h2", {}, "Retoucher la photo"), info, h("label", { class: "champ" }, h("span", {}, "Nom de la photo (elle est gardée toute seule dans l'album)"), nomChamp), h("div", { class: "grille-boite" }, cv), h("label", { class: "champ" }, h("span", {}, "Zoom"), zoomEl),
    h("div", { class: "rangee" }, h("button", { class: "btn btn--petit", type: "button", onclick: centrer }, "Recentrer"), h("button", { class: "btn btn--petit", type: "button", onclick: viser }, "Viser le sujet")),
    h("h2", {}, "Choisir le style"), boutonsStyle, resumeStyle, h("div", { class: "rangee" }, autres, animer), vitesseAnim.el, mesF,
    cLum.el, cCon.el, cSat.el, h("div", { class: "rangee" }, reinit),
    h("h2", {}, "Ce que l'écran affichera"), ap.el,
    h("div", { class: "actions" }, h("button", { class: "btn btn--or btn--grand", type: "button", onclick: () => { arreterDia(); afficher(courante); } }, "Afficher sur l'écran"), h("button", { class: "btn btn--grand", type: "button", onclick: fermerEditeur }, "Fermer la retouche")));
  marquerStyle();

  // ---------------------------------------------------------------- diaporama
  let dia: ReturnType<typeof setTimeout> | null = null, iDia = 0;
  const msgDia = h("p", { class: "note" }, "Le diaporama fait défiler tout l'album sur l'écran."), stopDia = h("button", { class: "btn btn--grand", type: "button", disabled: true, onclick: () => { arreterDia(); msgDia.textContent = "Diaporama arrêté."; } }, "Arrêter");
  const vitDia = curseurVitesse("diaporama", () => {}, (c) => secondesDiaporama(c) + " s par photo");
  function arreterDia() { if (dia) clearTimeout(dia); dia = null; stopDia.disabled = true; }
  const lancerDia = () => {
    if (!album.length) { avisLocal("L'album est vide : ajoute d'abord des photos."); return; } arreterDia(); iDia = 0; stopDia.disabled = false;
    const pas = () => { const n = album.length; if (!n) { arreterDia(); return; } const i = iDia % n; afficher(depuisBase64(album[i].img)); msgDia.textContent = `Diaporama : photo ${i + 1} sur ${n}, ${secondesDiaporama(vitDia.valeur())} s par photo.`; iDia++; dia = setTimeout(pas, Math.max(intervalleDirect(6), secondesDiaporama(vitDia.valeur()) * 1000)); };
    pas();
  };
  redessinerAlbum(); if (opt.photo && album.some((q) => q.id === opt.photo)) ouvrirEditeur(opt.photo);
  return page("Image", [
    h("div", { class: "carte" }, h("p", { class: "note" }, "Ajoute des photos : elles sont réduites à 32 par 32 points et gardées dans ton album. Touche une photo de l'album pour l'afficher sur l'écran."),
      h("div", { class: "actions" }, h("button", { class: "btn btn--or btn--grand", type: "button", onclick: lancerChoix(entree) }, "Choisir des photos"), h("button", { class: "btn btn--or btn--grand", type: "button", onclick: lancerChoix(entreeCam) }, "Prendre une photo")), entree, entreeCam),
    editeur,
    h("div", { class: "carte" }, titreAlbum, noteAlbum, grille, h("div", { class: "actions" }, h("button", { class: "btn btn--grand", type: "button", onclick: () => { const b = crochets.bibliotheque; if (b) ouvrir(b(["photo"])); } }, "Ranger mes photos (dossiers, tri, export)"))),
    h("div", { class: "carte" }, h("h2", {}, "Diaporama"), vitDia.el, msgDia, h("div", { class: "actions" }, h("button", { class: "btn btn--or btn--grand", type: "button", onclick: lancerDia }, "Diaporama"), stopDia)),
  ], { detruire: () => { arreterDia(); arretFluide(); if (minV) clearTimeout(minV); } });
}
