import { h } from "../util";
import * as B from "../led/bibliotheque";
import { afficher } from "../led/lien";
import { versBase64 } from "../led/image";
import { GROUPES_CARS, HAUTEUR_MAX, HAUTEUR_MIN, LARGEUR_MAX, LARGEUR_MIN, POLICES, TOUS_CARS, apercuPolice, donneesValides, glypheVide, nouvelleDonneesPolice, policeDepuisDonnees, texteFixeP, type DonneesPolice } from "../led/lettrage";
import { listeEnregistrements } from "../biblio-ui";
import { dessinerSur, toutesPolices } from "../polices-ui";
import { avisLocal, fenetre, ouvrir, page, type Ecran } from "../ui";
import { hexVersRgb } from "../led/image";

const BLANC = hexVersRgb("#ffffff");
const apercuDe = (id: string, d: DonneesPolice) => versBase64(apercuPolice(policeDepuisDonnees(id, d), "Abc 123", BLANC));
const sel = (valeur: string, options: [string, string][], etiquette: string) => { const s = h("select", { "aria-label": etiquette }, ...options.map(([v, t]) => h("option", { value: v }, t))) as HTMLSelectElement; s.value = valeur; return s; };

/** Page « Lettrages » : créer sa propre police, retrouver ses lettrages, voir les polices de l'application. */
export function ecranLettrages(): Ecran {
  const liste = listeEnregistrements({ types: ["police"], vide: "Tu n'as encore créé aucun lettrage.", ouvrir: (e) => ouvrir(ecranCreateur(e.id)), libelleOuvrir: "Modifier" });
  const nouveau = () => {
    const n = B.compter("police") + 1, nom = h("input", { type: "text", value: "Mon lettrage " + n, maxlength: B.MAX_NOM, "aria-label": "Nom du lettrage" }) as HTMLInputElement;
    const lar = sel("5", Array.from({ length: LARGEUR_MAX - LARGEUR_MIN + 1 }, (_, i) => [String(LARGEUR_MIN + i), `${LARGEUR_MIN + i} points de large`] as [string, string]), "Largeur des caractères");
    const hau = sel("7", Array.from({ length: HAUTEUR_MAX - HAUTEUR_MIN + 1 }, (_, i) => [String(HAUTEUR_MIN + i), `${HAUTEUR_MIN + i} points de haut`] as [string, string]), "Hauteur des caractères");
    const mod = sel("", [["", "Page blanche (je dessine tout)"], ...toutesPolices().map((p) => [p.id, "Partir de « " + p.nom + " »"] as [string, string])], "Modèle de départ");
    fenetre("Nouveau lettrage", h("div", {}, h("p", { class: "note" }, "Choisis la taille de chaque caractère. Partir d'une police existante te donne déjà toutes les lettres : tu retouches seulement celles que tu veux."),
      h("label", { class: "champ" }, h("span", {}, "Nom"), nom), h("label", { class: "champ" }, h("span", {}, "Largeur"), lar), h("label", { class: "champ" }, h("span", {}, "Hauteur"), hau), h("label", { class: "champ" }, h("span", {}, "Modèle"), mod)),
      [["Annuler", () => {}], ["Créer", () => {
        const modele = toutesPolices().find((p) => p.id === mod.value) ?? null, d = nouvelleDonneesPolice(nom.value.trim() || "Mon lettrage " + n, Number(lar.value), Number(hau.value), modele);
        const id = "p" + Date.now().toString(36) + Math.random().toString(36).slice(2, 5), e = B.ajouter("police", d.nom ?? "Mon lettrage", d, "", { id });
        if (!e) { avisLocal("La mémoire du téléphone est pleine : supprime des enregistrements."); return; }
        B.mettreAJour(e.id, { apercu: apercuDe(e.id, d) }); liste.rafraichir(); ouvrir(ecranCreateur(e.id));
      }]]);
  };
  // polices de l'application (aperçu)
  const mot = h("input", { type: "text", value: "Salut 123", maxlength: 14, "aria-label": "Texte d'essai" }) as HTMLInputElement, grille = h("div", { class: "grille-polices grille-polices--vue" });
  const maj = () => { grille.replaceChildren(...POLICES.map((p) => { const cv = h("canvas", { class: "mini mini--police", width: 32, height: 32, "aria-hidden": "true" }) as HTMLCanvasElement; dessinerSur(cv, apercuPolice(p, mot.value || " ", BLANC)); return h("div", { class: "btn btn--police btn--vue" }, cv, h("span", {}, p.nom)); })); };
  mot.oninput = maj; maj();
  return page("Lettrages", [
    h("div", { class: "carte" }, h("p", { class: "note" }, "Un lettrage est une écriture à toi : tu choisis la taille des caractères, tu dessines chaque lettre, chiffre ou accent avec le doigt, puis tu l'utilises dans Texte et Horloge."),
      h("div", { class: "actions" }, h("button", { class: "btn btn--or btn--grand", type: "button", onclick: nouveau }, "Nouveau lettrage"))),
    h("div", { class: "carte" }, h("h2", {}, "Mes lettrages"), liste.el),
    h("div", { class: "carte" }, h("h2", {}, "Les polices de l'application"), h("p", { class: "note" }, "Elles se choisissent dans les pages Texte et Horloge. Écris un mot pour les essayer."), h("label", { class: "champ" }, h("span", {}, "Texte d'essai"), mot), grille),
  ]);
}

type Outil = "crayon" | "gomme" | "remplir";
const FAIT = (rows: string[]) => rows.some((r) => r.includes("#"));
/** Atelier de création d'un lettrage : une grille par caractère, outils, aperçu en direct. */
export function ecranCreateur(id: string): Ecran {
  const e0 = B.trouver(id);
  if (!e0 || e0.type !== "police" || !donneesValides(e0.donnees)) return page("Lettrage", [h("div", { class: "carte" }, h("p", {}, "Ce lettrage n'existe plus ou est abîmé."))]);
  const d: DonneesPolice = JSON.parse(JSON.stringify(e0.donnees)) as DonneesPolice, w = d.w, hh = d.h;
  for (const c of TOUS_CARS) if (!d.glyphes[c] || d.glyphes[c].length !== hh || d.glyphes[c].some((r) => r.length !== w)) d.glyphes[c] = glypheVide(w, hh);
  let car = "A", groupe = GROUPES_CARS[0][0], outil: Outil = "crayon", histo: string[][] = [], mottest = "Abc 123", sale = false, minuteur: ReturnType<typeof setTimeout> | null = null;
  const cv = h("canvas", { class: "grille-dessin", width: w, height: hh, "aria-label": `Grille du caractère, ${w} par ${hh}` }) as HTMLCanvasElement, g = cv.getContext("2d")!;
  const boite = h("div", { class: "grille-boite grille-lettre", style: { "--cw": String(w), "--ch": String(hh), aspectRatio: `${w} / ${hh}`, maxWidth: `${Math.max(w * 44, 160)}px` } }, cv);
  const titreCar = h("p", { class: "gros-msg", role: "status" }), apPetit = h("canvas", { class: "mini mini--police", width: 32, height: 32, "aria-label": "Aperçu du mot de test" }) as HTMLCanvasElement;
  const lignes = (): string[] => d.glyphes[car];
  const rendre = () => {
    const im = g.createImageData(w, hh), l = lignes();
    for (let y = 0; y < hh; y++) for (let x = 0; x < w; x++) { const j = (y * w + x) * 4, on = l[y][x] === "#"; im.data[j] = on ? 255 : 0; im.data[j + 1] = on ? 255 : 0; im.data[j + 2] = on ? 255 : 0; im.data[j + 3] = 255; }
    g.putImageData(im, 0, 0);
  };
  const police = () => policeDepuisDonnees(id, d);
  const majApercu = () => { const p = police(), t = mottest || " "; dessinerSur(apPetit, texteFixeP(t, { police: p, couleur: BLANC, echelle: 1, esp: d.esp, effet: "aucun", couleur2: BLANC }).image); };
  // ---- enregistrement automatique
  const enregistrerMaintenant = (): boolean => { if (minuteur) clearTimeout(minuteur); minuteur = null; if (!sale) return true; const ok = B.mettreAJour(id, { donnees: d, apercu: apercuDe(id, d) }); if (ok) sale = false; else avisLocal("La mémoire du téléphone est pleine : le lettrage n'a pas pu être gardé."); return ok; };
  const planifier = () => { sale = true; if (minuteur) clearTimeout(minuteur); minuteur = setTimeout(() => { minuteur = null; enregistrerMaintenant(); }, 300); };
  const changer = (rows: string[], pousser = true) => { if (pousser) { histo.push([...lignes()]); if (histo.length > 40) histo.shift(); } d.glyphes[car] = rows; rendre(); majApercu(); majCar(); planifier(); };
  const mat = () => lignes().map((r) => [...r].map((c) => c === "#"));
  const rows = (m: boolean[][]) => m.map((r) => r.map((b) => (b ? "#" : ".")).join(""));
  // ---- dessin au doigt
  const cellule = (ev: PointerEvent) => { const r = cv.getBoundingClientRect(); return [Math.max(0, Math.min(w - 1, Math.floor(((ev.clientX - r.left) / r.width) * w))), Math.max(0, Math.min(hh - 1, Math.floor(((ev.clientY - r.top) / r.height) * hh)))] as const; };
  let dernier: readonly [number, number] | null = null, valeur = true, courant: boolean[][] | null = null;
  const poser = (x: number, y: number) => { if (courant) courant[y][x] = valeur; };
  const trait = (a: readonly [number, number], b: readonly [number, number]) => { let [x0, y0] = a; const [x1, y1] = b, dx = Math.abs(x1 - x0), dy = -Math.abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1; let err = dx + dy; for (;;) { poser(x0, y0); if (x0 === x1 && y0 === y1) break; const e2 = 2 * err; if (e2 >= dy) { err += dy; x0 += sx; } if (e2 <= dx) { err += dx; y0 += sy; } } };
  const remplir = (x: number, y: number) => {
    const m = mat(), cible = m[y][x], nouvelle = !cible; if (cible === nouvelle) return; const pile = [[x, y]];
    while (pile.length) { const [px, py] = pile.pop()!; if (px < 0 || py < 0 || px >= w || py >= hh || m[py][px] !== cible) continue; m[py][px] = nouvelle; pile.push([px + 1, py], [px - 1, py], [px, py + 1], [px, py - 1]); }
    changer(rows(m));
  };
  cv.addEventListener("pointerdown", (ev) => {
    ev.preventDefault(); cv.setPointerCapture(ev.pointerId); const c = cellule(ev);
    if (outil === "remplir") { remplir(c[0], c[1]); return; }
    histo.push([...lignes()]); if (histo.length > 40) histo.shift();
    valeur = outil === "crayon"; courant = mat(); dernier = c; poser(c[0], c[1]); d.glyphes[car] = rows(courant); rendre(); majApercu();
  });
  cv.addEventListener("pointermove", (ev) => { if (!dernier || !courant) return; const c = cellule(ev); trait(dernier, c); dernier = c; d.glyphes[car] = rows(courant); rendre(); majApercu(); });
  const fin = () => { if (!dernier) return; dernier = null; courant = null; majCar(); planifier(); };
  cv.addEventListener("pointerup", fin); cv.addEventListener("pointercancel", fin);
  // ---- outils
  const outils = h("div", { class: "grille-outils", role: "group", "aria-label": "Outils" });
  const marquerOutil = () => outils.querySelectorAll("button").forEach((b) => { const on = (b as HTMLElement).dataset.v === outil; b.classList.toggle("is-on", on); b.setAttribute("aria-pressed", String(on)); });
  ([["crayon", "Crayon"], ["gomme", "Gomme"], ["remplir", "Remplir"]] as [Outil, string][]).forEach(([v, t]) => outils.append(h("button", { type: "button", class: "btn", "data-v": v, onclick: () => { outil = v; marquerOutil(); } }, t))); marquerOutil();
  const bout = (t: string, f: () => void, cl = "") => h("button", { class: "btn btn--petit " + cl, type: "button", onclick: f }, t);
  const decaler = (dx: number, dy: number) => { const m = mat(), o = m.map((r) => r.map(() => false)); for (let y = 0; y < hh; y++) for (let x = 0; x < w; x++) if (m[y][x]) { const nx = x + dx, ny = y + dy; if (nx >= 0 && ny >= 0 && nx < w && ny < hh) o[ny][nx] = true; } changer(rows(o)); };
  const miroirH = () => changer(lignes().map((r) => [...r].reverse().join("")));
  const miroirV = () => changer([...lignes()].reverse());
  const effacer = () => changer(glypheVide(w, hh));
  const annuler = () => { const p = histo.pop(); if (!p) { avisLocal("Rien à annuler."); return; } d.glyphes[car] = p; rendre(); majApercu(); majCar(); planifier(); };
  const copier = () => {
    const corps = h("div", { class: "grille-cars" });
    const f = fenetre("Copier un caractère", h("div", {}, h("p", { class: "note" }, `Choisis le caractère à copier dans « ${car} » : son dessin le remplacera.`), corps), [["Annuler", () => {}]]);
    for (const c of TOUS_CARS) if (c !== car && FAIT(d.glyphes[c])) corps.append(h("button", { type: "button", class: "btn btn--petit btn--car", "aria-label": "Copier « " + c + " »", onclick: () => { f(); changer([...d.glyphes[c]]); avisLocal("« " + c + " » copié dans « " + car + " »."); } }, c));
    if (!corps.children.length) corps.append(h("p", { class: "note" }, "Aucun autre caractère n'est encore dessiné."));
  };
  // ---- choix du caractère
  const grilleCars = h("div", { class: "grille-cars", role: "group", "aria-label": "Caractère à dessiner" }), zoneGroupes = h("div", { class: "bascule", role: "group", "aria-label": "Sorte de caractères" });
  const majCar = () => {
    const n = [...TOUS_CARS].filter((c) => FAIT(d.glyphes[c])).length;
    titreCar.textContent = `Caractère : ${car === " " ? "espace" : car}   (${n} dessiné${n > 1 ? "s" : ""} sur ${TOUS_CARS.length})`;
    grilleCars.querySelectorAll("button").forEach((b) => { const c = (b as HTMLElement).dataset.c!; b.classList.toggle("is-on", c === car); b.classList.toggle("fait", FAIT(d.glyphes[c])); b.setAttribute("aria-pressed", String(c === car)); });
  };
  const choisirCar = (c: string) => { car = c; histo = []; rendre(); majCar(); };
  const construireCars = () => {
    const chars = [...(GROUPES_CARS.find((x) => x[0] === groupe)?.[2] ?? "")];
    grilleCars.replaceChildren(...chars.map((c) => h("button", { type: "button", class: "btn btn--petit btn--car", "data-c": c, "aria-label": "Dessiner « " + c + " »", onclick: () => choisirCar(c) }, c)));
    zoneGroupes.querySelectorAll("button").forEach((b) => { const on = (b as HTMLElement).dataset.v === groupe; b.classList.toggle("is-on", on); b.setAttribute("aria-pressed", String(on)); });
    majCar();
  };
  GROUPES_CARS.forEach(([v, t]) => zoneGroupes.append(h("button", { type: "button", class: "btn btn--petit", "data-v": v, onclick: () => { groupe = v; construireCars(); const premiere = [...(GROUPES_CARS.find((x) => x[0] === v)![2])][0]; choisirCar(premiere); } }, t)));
  const suivant = (delta: number) => { const chars = [...(GROUPES_CARS.find((x) => x[0] === groupe)![2])], i = (chars.indexOf(car) + delta + chars.length) % chars.length; choisirCar(chars[i]); };
  // ---- mot de test et espacement
  const champMot = h("input", { type: "text", value: mottest, maxlength: 16, "aria-label": "Mot de test" }) as HTMLInputElement; champMot.oninput = () => { mottest = champMot.value; majApercu(); };
  const espBoite = h("div", { class: "bascule", role: "group", "aria-label": "Espace entre les lettres" });
  const marquerEsp = () => espBoite.querySelectorAll("button").forEach((b) => { const on = (b as HTMLElement).dataset.v === String(d.esp); b.classList.toggle("is-on", on); b.setAttribute("aria-pressed", String(on)); });
  [["0", "Serré"], ["1", "Normal"], ["2", "Large"], ["3", "Très large"]].forEach(([v, t]) => espBoite.append(h("button", { type: "button", class: "btn btn--petit", "data-v": v, onclick: () => { d.esp = Number(v); marquerEsp(); majApercu(); planifier(); } }, t))); marquerEsp();
  const envoyer = () => { afficher(texteFixeP(mottest || " ", { police: police(), couleur: BLANC, echelle: 1, esp: d.esp, effet: "aucun", couleur2: BLANC }).image); };
  construireCars(); rendre(); majApercu();
  return page("Lettrage : " + e0.nom, [
    h("div", { class: "carte" }, h("p", { class: "note" }, `Lettrage « ${e0.nom} » : caractères de ${w} sur ${hh} points. Chaque trait est gardé tout seul.`), h("label", { class: "champ" }, h("span", {}, "Mot de test"), champMot),
      h("div", { class: "apercu-boite" }, apPetit), h("div", { class: "actions" }, h("button", { class: "btn btn--or btn--grand", type: "button", onclick: envoyer }, "Envoyer l'aperçu à l'écran"))),
    h("div", { class: "carte" }, h("h2", {}, "Choisir le caractère"), zoneGroupes, grilleCars),
    h("div", { class: "carte" }, titreCar, boite, h("p", { class: "note" }, "Touche les carrés pour allumer ou éteindre les points."), outils,
      h("div", { class: "rangee" }, bout("Annuler", annuler), bout("Effacer ce caractère", effacer), bout("Copier un caractère", copier)),
      h("p", { class: "petit" }, "Décaler le dessin"), h("div", { class: "rangee" }, bout("Vers le haut", () => decaler(0, -1)), bout("Vers le bas", () => decaler(0, 1)), bout("Vers la gauche", () => decaler(-1, 0)), bout("Vers la droite", () => decaler(1, 0))),
      h("p", { class: "petit" }, "Miroir"), h("div", { class: "rangee" }, bout("Miroir gauche-droite", miroirH), bout("Miroir haut-bas", miroirV)),
      h("div", { class: "rangee" }, bout("Caractère précédent", () => suivant(-1)), bout("Caractère suivant", () => suivant(1)))),
    h("div", { class: "carte" }, h("h2", {}, "Réglages du lettrage"), h("div", { class: "champ" }, h("span", {}, "Espace entre les lettres"), espBoite)),
    h("div", { class: "actions" }, h("button", { class: "btn btn--grand", type: "button", onclick: () => { if (enregistrerMaintenant()) avisLocal("Lettrage enregistré : tu le trouves dans les pages Texte et Horloge."); } }, "Enregistrer le lettrage")),
  ], { detruire: () => { enregistrerMaintenant(); } });
}
