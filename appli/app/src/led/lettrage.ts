// Lettrages : polices pixel dessinées à la main (tableaux de bits), moteur de mise en page et rendu 32×32. Sans DOM : testable seul.
// Deux polices de base sont dessinées glyphe par glyphe (Minuscule 3×5 et Classique 5×7) ; les autres en sont déduites par des
// transformations simples (gras, italique, étirement, contour…). Aucune police protégée n'est recopiée.
import { eclaircirSombres, nouvelleImage, pixel, type Couleur } from "./image";
import { L, type Rgb } from "./png";

export type Police = {
  id: string; nom: string; resume: string;
  h: number; // nombre de lignes de chaque glyphe (identique pour tous les caractères)
  hauteurMaj: number; // hauteur d'une majuscule en points
  largeur: number; // largeur de la plus large lettre
  glyphes: Record<string, string[]>;
  repli?: string; // police de secours pour les caractères absents
  cree?: boolean; esp?: number;
};
export type DonneesPolice = { nom?: string; w: number; h: number; esp: number; glyphes: Record<string, string[]>; modele?: string };

// ------------------------------------------------------------------ listes de caractères
export const MAJUSCULES = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
export const MINUSCULES = "abcdefghijklmnopqrstuvwxyz";
export const CHIFFRES = "0123456789";
export const PONCTUATION = ".,;:!?'\"-+=/\\()*%_<>@#&°";
export const ACCENTS_MIN = "éèêëàâäîïôöùûüçœ";
export const ACCENTS_MAJ = "ÉÈÊËÀÂÄÎÏÔÖÙÛÜÇŒ";
export const TOUS_CARS = MAJUSCULES + MINUSCULES + CHIFFRES + PONCTUATION + ACCENTS_MIN + ACCENTS_MAJ;
export const GROUPES_CARS: [string, string, string][] = [["maj", "Majuscules", MAJUSCULES], ["min", "Minuscules", MINUSCULES], ["chi", "Chiffres", CHIFFRES], ["pon", "Ponctuation", PONCTUATION], ["acc", "Accents", ACCENTS_MIN + ACCENTS_MAJ]];

// ------------------------------------------------------------------ lecture des tableaux de bits
type Mat = boolean[][];
const versMat = (rows: string[]): Mat => rows.map((r) => [...r].map((c) => c === "#"));
const versRows = (m: Mat): string[] => m.map((r) => r.map((b) => (b ? "#" : ".")).join(""));
const vide = (w: number, h: number): Mat => Array.from({ length: h }, () => Array<boolean>(w).fill(false));
const largeurMat = (m: Mat) => (m.length ? m[0].length : 0);
const copie = (m: Mat): Mat => m.map((r) => [...r]);

type Mise = { ha: number; hc: number; hd: number };
/** Une ligne par caractère : « caractère  lignes séparées par /  [dN = N lignes sous la ligne de base | @T = ligne T depuis le haut des majuscules] ». */
function lire(spec: string, m: Mise): Record<string, Mat> {
  const out: Record<string, Mat> = {}, total = m.ha + m.hc + m.hd, base = m.ha + m.hc;
  for (const brut of spec.split("\n")) {
    const l = brut.trim(); if (!l) continue;
    const [car, rows, opt] = l.split(/\s+/);
    const r = rows.split("/"), w = Math.max(...r.map((x) => x.length)), g = vide(w, total);
    let haut: number;
    if (opt && opt[0] === "@") haut = m.ha + Number(opt.slice(1));
    else { const d = opt && opt[0] === "d" ? Number(opt.slice(1)) : 0; haut = base - (r.length - d); }
    r.forEach((row, i) => { for (let x = 0; x < w; x++) if (row[x] === "#") { const y = haut + i; if (y < 0 || y >= total) throw new Error("glyphe hors cadre : " + car); g[y][x] = true; } });
    out[car] = g;
  }
  return out;
}
const sansPoint = (g: Mat): Mat => {
  const o = copie(g), lignes = o.map((r) => r.some(Boolean));
  const debut = lignes.indexOf(true); if (debut < 0) return o;
  let fin = debut; while (fin + 1 < lignes.length && lignes[fin + 1]) fin++;
  if (lignes.slice(fin + 1).some(Boolean)) for (let y = debut; y <= fin; y++) o[y].fill(false);
  return o;
};
const hautEncre = (g: Mat) => g.findIndex((r) => r.some(Boolean));

/** Pose un accent (grave, aigu, circonflexe, tréma) ou une cédille sur un glyphe. Retourne null si la hauteur ne le permet pas. */
function accentuer(base: Mat, kind: "aigu" | "grave" | "circ" | "trema" | "cedille", m: Mise, sansPointI = false): Mat | null {
  const w = largeurMat(base), g = copie(base), l = Math.floor((w - 1) / 2), r = Math.ceil((w - 1) / 2);
  if (kind === "cedille") {
    const B = m.ha + m.hc - 1; if (m.hd < 1) return null;
    g[B + 1][r] = true; if (m.hd >= 2) g[B + 2][Math.max(0, r - 1)] = true; return g;
  }
  const top = hautEncre(base); if (top < 0) return null;
  const poser = (y: number, xs: number[]) => xs.forEach((x) => { if (x >= 0 && x < w) g[y][x] = true; });
  if (kind === "trema") { if (top < 2) return null; poser(top - 2, [Math.max(0, l - 1), Math.min(w - 1, r + 1)]); return g; }
  if (sansPointI && kind === "circ" && top >= 2) { poser(top - 2, [r]); poser(top - 1, [l - 1, r + 1]); return g; } // î : le chapeau touche la tige (sinon il ressemblerait au point du i)
  if (top >= 4) { // accent sur deux lignes
    const y = top - 3;
    if (kind === "aigu") { poser(y, [r + 1]); poser(y + 1, [r]); }
    else if (kind === "grave") { poser(y, [l - 1]); poser(y + 1, [l]); }
    else { poser(y, [l, r]); poser(y + 1, [l - 1, r + 1]); }
    return g;
  }
  if (top >= 2) { // accent sur une ligne
    const y = top - 2;
    if (kind === "aigu") poser(y, [r + 1]); else if (kind === "grave") poser(y, [l - 1]); else poser(y, [l, r].filter((x, i, a) => a.indexOf(x) === i));
    return g;
  }
  return null;
}
const COMPOSES: [string, string, "aigu" | "grave" | "circ" | "trema" | "cedille"][] = [
  ["é", "e", "aigu"], ["è", "e", "grave"], ["ê", "e", "circ"], ["ë", "e", "trema"], ["à", "a", "grave"], ["â", "a", "circ"], ["ä", "a", "trema"],
  ["î", "i", "circ"], ["ï", "i", "trema"], ["ô", "o", "circ"], ["ö", "o", "trema"], ["ù", "u", "grave"], ["û", "u", "circ"], ["ü", "u", "trema"], ["ç", "c", "cedille"],
  ["É", "E", "aigu"], ["È", "E", "grave"], ["Ê", "E", "circ"], ["Ë", "E", "trema"], ["À", "A", "grave"], ["Â", "A", "circ"], ["Ä", "A", "trema"],
  ["Î", "I", "circ"], ["Ï", "I", "trema"], ["Ô", "O", "circ"], ["Ö", "O", "trema"], ["Ù", "U", "grave"], ["Û", "U", "circ"], ["Ü", "U", "trema"], ["Ç", "C", "cedille"],
];
function completer(g: Record<string, Mat>, m: Mise) {
  const w = (c: string) => largeurMat(g[c]);
  g[" "] = vide(Math.max(2, Math.round(w("n") * 0.8)), m.ha + m.hc + m.hd);
  for (const [cible, src, kind] of COMPOSES) {
    let b = src === "i" ? sansPoint(g["i"]) : g[src];
    if (src === "i" && largeurMat(b) < 3) b = b.map((r) => [false, ...r, false]); // tige centrée pour poser l'accent
    g[cible] = accentuer(b, kind, m, src === "i") ?? copie(g[src]); // pas de place : on garde la lettre sans accent
  }
}

// ------------------------------------------------------------------ police de base 1 : Minuscule 3×5 (majuscules sur 5 lignes, minuscules sur 3)
const MINI = `
A .#./#.#/###/#.#/#.#
B ##./#.#/##./#.#/##.
C .##/#../#../#../.##
D ##./#.#/#.#/#.#/##.
E ###/#../##./#../###
F ###/#../##./#../#..
G .##/#../#.#/#.#/.##
H #.#/#.#/###/#.#/#.#
I ###/.#./.#./.#./###
J ..#/..#/..#/#.#/.#.
K #.#/#.#/##./#.#/#.#
L #../#../#../#../###
M #.#/###/###/#.#/#.#
N ##./#.#/#.#/#.#/#.#
O .#./#.#/#.#/#.#/.#.
P ##./#.#/##./#../#..
Q .#./#.#/#.#/##./.##
R ##./#.#/##./#.#/#.#
S .##/#../.#./..#/##.
T ###/.#./.#./.#./.#.
U #.#/#.#/#.#/#.#/###
V #.#/#.#/#.#/#.#/.#.
W #.#/#.#/###/###/#.#
X #.#/#.#/.#./#.#/#.#
Y #.#/#.#/.#./.#./.#.
Z ###/..#/.#./#../###
a .##/#.#/.##
b #../#../##./#.#/##.
c .##/#../.##
d ..#/..#/.##/#.#/.##
e .##/###/.##
f .##/#../###/#../#..
g .##/#.#/.##/..# d1
h #../#../##./#.#/#.#
i #/./#/#/#
j .#/../.#/.#/.#/#. d1
k #../#../#.#/##./#.#
l #./#./#./#./.#
m ##.#./#.#.#/#.#.#
n ##./#.#/#.#
o .#./#.#/.#.
p ##./#.#/##./#.. d1
q .##/#.#/.##/..# d1
r ##./#../#..
s .##/.#./##.
t .#./###/.#./.## @1
u #.#/#.#/.##
v #.#/#.#/.#.
w #...#/#.#.#/.#.#.
x #.#/.#./#.#
y #.#/#.#/.##/..# d1
z ##./.#./.##
œ .#.##/#.###/.#.##
Œ .####/#.#../#.###/#.#../.####
0 ###/#.#/#.#/#.#/###
1 .#./##./.#./.#./###
2 ##./..#/.#./#../###
3 ##./..#/.#./..#/##.
4 #.#/#.#/###/..#/..#
5 ###/#../##./..#/##.
6 .##/#../###/#.#/###
7 ###/..#/.#./.#./.#.
8 ###/#.#/###/#.#/###
9 ###/#.#/###/..#/##.
. #
, #/# d1
; #/./#/# d1
: #/./#
! #/#/#/./#
? ##./..#/.#./.../.#.
' #/# @0
" #.#/#.# @0
- ### @2
+ .#./###/.#. @1
= ###/.../### @1
/ ..#/..#/.#./#../#..
\\ #../#../.#./..#/..#
( .#/#./#./#./.#
) #./.#/.#/.#/#.
* #.#/.#./#.# @1
% #.#/..#/.#./#../#.#
_ ### @5
< ..#/.#./#../.#./..#
> #../.#./..#/.#./#..
@ ###/#.#/###/#../###
# #.#/###/#.#/###/#.#
& .#./#.#/.##/#.#/.##
° .#./#.#/.#. @0
`;

// ------------------------------------------------------------------ police de base 2 : Classique 5×7 (majuscules 7 lignes, minuscules 5 lignes, 2 lignes de place pour les accents, 2 sous la ligne)
const CLASSIQUE = `
A .###./#...#/#...#/#####/#...#/#...#/#...#
B ####./#...#/#...#/####./#...#/#...#/####.
C .####/#..../#..../#..../#..../#..../.####
D ####./#...#/#...#/#...#/#...#/#...#/####.
E #####/#..../#..../####./#..../#..../#####
F #####/#..../#..../####./#..../#..../#....
G .####/#..../#..../#..##/#...#/#...#/.###.
H #...#/#...#/#...#/#####/#...#/#...#/#...#
I #####/..#../..#../..#../..#../..#../#####
J ....#/....#/....#/....#/....#/#...#/.###.
K #...#/#..#./#.#../##.../#.#../#..#./#...#
L #..../#..../#..../#..../#..../#..../#####
M #...#/##.##/#.#.#/#...#/#...#/#...#/#...#
N #...#/##..#/#.#.#/#..##/#...#/#...#/#...#
O .###./#...#/#...#/#...#/#...#/#...#/.###.
P ####./#...#/#...#/####./#..../#..../#....
Q .###./#...#/#...#/#...#/#.#.#/#..#./.##.#
R ####./#...#/#...#/####./#.#../#..#./#...#
S .####/#..../#..../.###./....#/....#/####.
T #####/..#../..#../..#../..#../..#../..#..
U #...#/#...#/#...#/#...#/#...#/#...#/.###.
V #...#/#...#/#...#/#...#/#...#/.#.#./..#..
W #...#/#...#/#...#/#.#.#/#.#.#/##.##/#...#
X #...#/#...#/.#.#./..#../.#.#./#...#/#...#
Y #...#/#...#/.#.#./..#../..#../..#../..#..
Z #####/....#/...#./..#../.#.../#..../#####
a .###./....#/.####/#...#/.####
b #..../#..../#.##./##..#/#...#/##..#/#.##.
c .###./#...#/#..../#...#/.###.
d ....#/....#/.##.#/#..##/#...#/#..##/.##.#
e .###./#...#/#####/#..../.####
f ..##/.#../.#../###./.#../.#../.#..
g .####/#...#/#...#/#...#/.####/....#/.###. d2
h #..../#..../#.##./##..#/#...#/#...#/#...#
i .#./.../##./.#./.#./.#./###
j ..#/.../..#/..#/..#/..#/..#/..#/##. d2
k #..../#..../#..#./#.#../##.../#.#../#..#.
l ##./.#./.#./.#./.#./.#./.##
m ##.#./#.#.#/#.#.#/#.#.#/#.#.#
n #.##./##..#/#...#/#...#/#...#
o .###./#...#/#...#/#...#/.###.
p #.##./##..#/#...#/#...#/####./#..../#.... d2
q .##.#/#..##/#...#/#...#/.####/....#/....# d2
r #.##./##..#/#..../#..../#....
s .####/#..../.###./....#/####.
t .#.../###../.#.../.#.../.#..#/..##.
u #...#/#...#/#...#/#..##/.##.#
v #...#/#...#/#...#/.#.#./..#..
w #...#/#...#/#.#.#/#.#.#/.#.#.
x #...#/.#.#./..#../.#.#./#...#
y #...#/#...#/#...#/.####/....#/....#/.###. d2
z #####/...#./..#../.#.../#####
œ .##.##./#..#..#/#..####/#..#.../.##.### 
Œ .######/#..#.../#..#.../#..###./#..#.../#..#.../.######
0 .###./#...#/#..##/#.#.#/##..#/#...#/.###.
1 ..#../.##../..#../..#../..#../..#../.###.
2 .###./#...#/....#/...#./..#../.#.../#####
3 ####./....#/....#/.###./....#/....#/####.
4 ...#./..##./.#.#./#..#./#####/...#./...#.
5 #####/#..../####./....#/....#/#...#/.###.
6 .###./#..../#..../####./#...#/#...#/.###.
7 #####/....#/...#./..#../.#.../.#.../.#...
8 .###./#...#/#...#/.###./#...#/#...#/.###.
9 .###./#...#/#...#/.####/....#/....#/.###.
. #
, #/# d1
; #/././#/# d1
: #/././././#
! #/#/#/#/#/./#
? .###./#...#/....#/...#./..#../...../..#..
' #/# @0
" #.#/#.# @0
- #### @3
+ .#./###/.#. @2
= ####/..../#### @2
/ ...#/...#/..#./..#./.#../#.../#...
\\ #.../#.../.#../.#../..#./...#/...#
( ..#/.#./#../#../#../.#./..#
) #../.#./..#/..#/..#/.#./#..
* #.#/.#./###/.#./#.# @1
% ##..#/##..#/...#./..#../.#.../#..##/#..##
_ ##### @7
< ..#/.#./#../.#./..# @1
> #../.#./..#/.#./#.. @1
@ .###./#...#/#.###/#.#.#/#.###/#..../.#### 
# .#.#./.#.#./#####/.#.#./#####/.#.#./.#.#.
& .##../#..#./#..#./.##../#.#.#/#..#./.##.#
° .#./#.#/.#. @0
`;
const MISE_MINI: Mise = { ha: 0, hc: 5, hd: 1 }, MISE_CLASSIQUE: Mise = { ha: 2, hc: 7, hd: 2 };
function fabriquerBase(spec: string, m: Mise): Record<string, Mat> { const g = lire(spec, m); completer(g, m); return g; }

// ------------------------------------------------------------------ transformations
type Jeu = Record<string, Mat>;
const mapJeu = (j: Jeu, f: (g: Mat, c: string) => Mat): Jeu => { const o: Jeu = {}; for (const c of Object.keys(j)) o[c] = f(j[c], c); return o; };
function agrandir(g: Mat, kx: number, ky: number): Mat { const o: Mat = []; for (const r of g) { const l: boolean[] = []; for (const b of r) for (let i = 0; i < kx; i++) l.push(b); for (let i = 0; i < ky; i++) o.push([...l]); } return o; }
function gras(g: Mat): Mat { return g.map((r) => [...r, false].map((b, x) => b || (x > 0 && r[x - 1]))); }
/** Retire une colonne du milieu quand elle ressemble à sa voisine : lettres plus étroites. */
function etroit(g: Mat): Mat {
  const w = largeurMat(g); if (w < 5) return g;
  const col = (x: number) => g.map((r) => r[x]).join(), c = Math.floor(w / 2);
  for (const x of [c, c - 1, c + 1]) if (x > 0 && x < w - 1 && (col(x) === col(x - 1) || col(x) === col(x + 1))) return g.map((r) => r.filter((_, i) => i !== x));
  return g;
}
function etirer(g: Mat, lignes: number[]): Mat { const o: Mat = []; g.forEach((r, i) => { o.push([...r]); if (lignes.includes(i)) o.push([...r]); }); return o; }
function incliner(g: Mat, base: number): Mat {
  const dec = g.map((_, i) => Math.floor((base - i + 1) / 4)), mini = Math.min(...dec), w = largeurMat(g), maxi = Math.max(...dec);
  const o = g.map((r, i) => { const d = dec[i] - mini, l = Array<boolean>(w + (maxi - mini)).fill(false); r.forEach((b, x) => { if (b) l[x + d] = true; }); return l; });
  return rogner(o);
}
/** Retire les colonnes vides à gauche et à droite (en gardant une colonne). */
function rogner(g: Mat): Mat {
  const w = largeurMat(g); let a = 0, b = w - 1;
  while (a < b && g.every((r) => !r[a])) a++; while (b > a && g.every((r) => !r[b])) b--;
  return g.map((r) => r.slice(a, b + 1));
}
function arrondir(g: Mat): Mat {
  const h = g.length, w = largeurMat(g), o = copie(g), p = (x: number, y: number) => x >= 0 && y >= 0 && x < w && y < h && g[y][x];
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    if (!g[y][x]) continue;
    for (const [sx, sy] of [[1, 1], [-1, 1], [1, -1], [-1, -1]]) { // coin extérieur : voisins vers l'intérieur, rien vers l'extérieur
      if (p(x + sx, y) && p(x, y + sy) && p(x + sx, y + sy) && p(x + 2 * sx, y) && p(x, y + 2 * sy) && !p(x - sx, y) && !p(x, y - sy) && !p(x - sx, y - sy)) o[y][x] = false;
    }
  }
  return o;
}
/** Ajoute une ligne vide entre l'accent (ou le point) et la lettre ; ailleurs, une ligne vide en haut : toutes les lettres gardent la même ligne de base. */
function espacerAccent(g: Mat): Mat {
  const lignes = g.map((r) => r.some(Boolean)), debut = lignes.indexOf(true); let i = debut < 0 ? -1 : debut;
  if (i >= 0) { while (i + 1 < lignes.length && lignes[i + 1]) i++; }
  const w = largeurMat(g), o = copie(g), vi = Array<boolean>(w).fill(false);
  if (i >= 0 && lignes.slice(i + 1).some(Boolean)) o.splice(i + 1, 0, vi); else o.unshift(vi);
  return o;
}
function creux(g: Mat): Mat {
  const h = g.length + 2, w = largeurMat(g) + 2, d = vide(w, h);
  g.forEach((r, y) => r.forEach((b, x) => { if (b) for (let dy = 0; dy <= 2; dy++) for (let dx = 0; dx <= 2; dx++) d[y + dy][x + dx] = true; }));
  return d.map((r, y) => r.map((b, x) => b && (!r[x - 1] || !r[x + 1] || !(d[y - 1]?.[x]) || !(d[y + 1]?.[x]))));
}
/** Segments d'un afficheur à 7 segments : épaisseur t, largeur w, hauteur h. */
function segments(w: number, h: number, t: number): Jeu {
  const mil = Math.floor((h - t) / 2), horiz = (y: number, g: Mat) => { for (let i = 0; i < t; i++) for (let x = 1; x <= w - 2; x++) g[y + i][x] = true; };
  const vert = (x: number, y0: number, y1: number, g: Mat) => { for (let y = y0; y <= y1; y++) for (let i = 0; i < t; i++) g[y][x + i] = true; };
  const DEF: Record<string, string> = { "0": "abcdef", "1": "bc", "2": "abged", "3": "abgcd", "4": "fgbc", "5": "afgcd", "6": "afgedc", "7": "abc", "8": "abcdefg", "9": "abcdfg", "-": "g" };
  const j: Jeu = {};
  for (const [c, s] of Object.entries(DEF)) {
    const g = vide(w, h);
    if (s.includes("a")) horiz(0, g); if (s.includes("g")) horiz(mil, g); if (s.includes("d")) horiz(h - t, g);
    if (s.includes("f")) vert(0, t, mil - 1, g); if (s.includes("b")) vert(w - t, t, mil - 1, g); if (s.includes("e")) vert(0, mil + t, h - t - 1, g); if (s.includes("c")) vert(w - t, mil + t, h - t - 1, g);
    j[c] = g;
  }
  const pt = vide(t, h); for (let y = h - t; y < h; y++) for (let x = 0; x < t; x++) pt[y][x] = true; j["."] = pt;
  const deux = vide(t, h); for (const y0 of [Math.floor(h / 3) - 1, h - Math.floor(h / 3) - 1]) for (let y = y0; y < y0 + t; y++) for (let x = 0; x < t; x++) deux[y][x] = true; j[":"] = deux;
  j[" "] = vide(Math.max(2, Math.round(w * 0.6)), h);
  return j;
}
/** Caractères absents d'une police : on les emprunte à une autre, calée sur la ligne de base. */
function empruntLettres(cible: Jeu, source: Jeu, h: number, hBase: number, bas: number) {
  for (const c of Object.keys(source)) if (!cible[c]) {
    const g = source[c], w = largeurMat(g), o = vide(w, h), decal = bas - (hBase - 1 - 0); // la ligne de base de la source arrive sur la ligne `bas`
    g.forEach((r, y) => r.forEach((b, x) => { const yy = y + decal; if (b && yy >= 0 && yy < h) o[yy][x] = true; }));
    cible[c] = o;
  }
}

// ------------------------------------------------------------------ polices prêtes
function empaqueter(id: string, nom: string, resume: string, j: Jeu, hauteurMaj: number, repli?: string): Police {
  const h = j["A"].length; if (!id.startsWith("lcd")) j[" "] = vide(Math.max(2, Math.round(largeurMat(j["n"]) * 0.8)), h);
  const glyphes: Record<string, string[]> = {}; let largeur = 0;
  for (const c of Object.keys(j)) { glyphes[c] = versRows(j[c]); largeur = Math.max(largeur, largeurMat(j[c])); }
  return { id, nom, resume, h, hauteurMaj, largeur, glyphes, repli };
}
function construire(): Police[] {
  const mini = fabriquerBase(MINI, MISE_MINI), cla = fabriquerBase(CLASSIQUE, MISE_CLASSIQUE);
  const gra = mapJeu(cla, gras);
  const etr = mapJeu(mapJeu(cla, etroit), (g) => etirer(g, [3, 7]));
  const ita = mapJeu(cla, (g) => incliner(g, MISE_CLASSIQUE.ha + MISE_CLASSIQUE.hc - 1));
  const car = mapJeu(mini, (g) => agrandir(g, 2, 2));
  const arr = mapJeu(car, arrondir);
  const con = mapJeu(mapJeu(mapJeu(cla, etroit), espacerAccent), (g) => creux(agrandir(g, 2, 2))); // une ligne vide de plus sous les accents : ils ne se collent pas à la lettre
  // gros : le classique doublé, avec des chiffres plus étroits (4 × 7 doublés = 8 × 14)
  const gros = mapJeu(cla, (g) => agrandir(g, 2, 2));
  const CH4: Record<string, string> = {
    "0": ".##./#..#/#..#/#..#/#..#/#..#/.##.", "1": "..#./.##./..#./..#./..#./..#./.###", "2": ".##./#..#/...#/..#./.#../#.../####", "3": ".##./#..#/...#/..#./...#/#..#/.##.",
    "4": "..#./.##./#.#./#.#./####/..#./..#.", "5": "####/#.../###./...#/...#/#..#/.##.", "6": ".##./#.../#.../###./#..#/#..#/.##.", "7": "####/...#/..#./..#./.#../.#../.#..",
    "8": ".##./#..#/#..#/.##./#..#/#..#/.##.", "9": ".##./#..#/#..#/.###/...#/...#/.##.",
  };
  const hg = gros["A"].length, bg = MISE_CLASSIQUE.ha + MISE_CLASSIQUE.hc - 1; // ligne de base du gros = 2 × (ha + hc) − 1
  const baseGros = 2 * (bg + 1) - 1;
  for (const [c, s] of Object.entries(CH4)) { const g = agrandir(versMat(s.split("/")), 2, 2), o = vide(largeurMat(g), hg), dec = baseGros - (g.length - 1); g.forEach((r, y) => r.forEach((b, x) => { if (b) o[y + dec][x] = true; })); gros[c] = o; }
  // LCD : chiffres en segments, le reste emprunté au classique (ligne de base à 3 lignes du bas)
  const lcd = segments(5, 9, 1), lcdg = segments(8, 14, 2);
  empruntLettres(lcd, cla, 9, MISE_CLASSIQUE.ha + MISE_CLASSIQUE.hc, 6); empruntLettres(lcdg, cla, 14, MISE_CLASSIQUE.ha + MISE_CLASSIQUE.hc, 11);
  return [
    empaqueter("mini", "Minuscule 3×5", "Toute petite, pour beaucoup de texte", mini, 5),
    empaqueter("classique", "Classique 5×7", "Lettres nettes, faciles à lire", cla, 7),
    empaqueter("grasse", "Grasse 6×7", "Traits épais, bien visibles", gra, 7),
    empaqueter("haute", "Haute étroite 4×9", "Lettres hautes et serrées", etr, 9),
    empaqueter("italique", "Italique 5×7", "Lettres penchées", ita, 7),
    empaqueter("carree", "Carrée 6×10", "Grosses lettres en blocs", car, 10),
    empaqueter("arrondie", "Arrondie 6×10", "Blocs aux coins adoucis", arr, 10),
    empaqueter("contour", "Contour creux", "Lettres creuses (grandes)", con, 16),
    empaqueter("gros", "Gros 8×14", "Gros chiffres et grandes lettres", gros, 14),
    empaqueter("lcd", "LCD 5×9", "Chiffres à 7 segments, façon montre", lcd, 9),
    empaqueter("lcdgros", "LCD gros 8×14", "Gros chiffres à 7 segments", lcdg, 14),
  ];
}
// la construction des LCD ci-dessus n'a besoin que des chiffres : le reste est ajouté proprement ici
export const POLICES: Police[] = construire();
export const POLICE_DEFAUT = "classique";
export const POLICES_CHIFFRES = new Set(["lcd", "lcdgros"]);
export const trouverPoliceIntegree = (id: string) => POLICES.find((p) => p.id === id);

// ------------------------------------------------------------------ polices créées par l'utilisateur
export const LARGEUR_MIN = 3, LARGEUR_MAX = 10, HAUTEUR_MIN = 5, HAUTEUR_MAX = 16;
/** Redimensionne un glyphe (au plus proche voisin) vers largeur w × hauteur h : la forme est centrée, la hauteur suit. */
export function redimensionner(rows: string[], w: number, h: number): string[] {
  const H = rows.length, W = rows[0]?.length ?? 1, sy = h / H, tw = Math.min(w, Math.max(1, Math.round(W * sy))), g = vide(w, h), dec = Math.floor((w - tw) / 2);
  const encre = (x: number, y: number) => rows[y]?.[x] === "#";
  for (let y = 0; y < h; y++) for (let x = 0; x < tw; x++) {
    // un point est allumé si une partie de la zone d'origine qu'il recouvre l'est (les traits fins ne disparaissent pas en rétrécissant)
    const y0 = Math.floor((y * H) / h), y1 = Math.max(y0, Math.ceil(((y + 1) * H) / h) - 1), x0 = Math.floor((x * W) / tw), x1 = Math.max(x0, Math.ceil(((x + 1) * W) / tw) - 1);
    let on = false; for (let yy = y0; yy <= y1 && !on; yy++) for (let xx = x0; xx <= x1; xx++) if (encre(xx, yy)) { on = true; break; }
    if (on) g[y][x + dec] = true;
  }
  return versRows(g);
}
export const glypheVide = (w: number, h: number): string[] => Array.from({ length: h }, () => ".".repeat(w));
/** Nouvelle police : à partir d'une police existante (redimensionnée) ou vide. */
export function nouvelleDonneesPolice(nom: string, w: number, h: number, modele: Police | null): DonneesPolice {
  w = Math.max(LARGEUR_MIN, Math.min(LARGEUR_MAX, Math.round(w))); h = Math.max(HAUTEUR_MIN, Math.min(HAUTEUR_MAX, Math.round(h)));
  const glyphes: Record<string, string[]> = {};
  for (const c of TOUS_CARS) glyphes[c] = modele ? redimensionner(glyphePolice(modele, c), w, h) : glypheVide(w, h);
  return { nom, w, h, esp: 1, glyphes, modele: modele?.id };
}
export function policeDepuisDonnees(id: string, d: DonneesPolice): Police {
  const glyphes: Record<string, string[]> = {}, h = d.h;
  for (const c of Object.keys(d.glyphes)) { const g = d.glyphes[c]; if (Array.isArray(g) && g.length === h && g.every((r) => typeof r === "string" && r.length === d.w)) glyphes[c] = g; }
  glyphes[" "] = glypheVide(Math.max(2, Math.round(d.w * 0.6)), h);
  return { id, nom: d.nom || "Mon lettrage", resume: `Lettrage créé : ${d.w}×${d.h}`, h, hauteurMaj: h, largeur: d.w, glyphes, cree: true, esp: d.esp };
}
export const donneesValides = (d: unknown): d is DonneesPolice => { const q = d as DonneesPolice; return !!q && typeof q.w === "number" && typeof q.h === "number" && q.w >= LARGEUR_MIN && q.w <= LARGEUR_MAX && q.h >= HAUTEUR_MIN && q.h <= HAUTEUR_MAX && !!q.glyphes && typeof q.glyphes === "object"; };

// ------------------------------------------------------------------ glyphes d'un texte
const NORMALISE: Record<string, string> = { "’": "'", "‘": "'", "“": '"', "”": '"', "«": '"', "»": '"', "–": "-", "—": "-", " ": " ", "\t": " " };
export function normaliser(t: string): string { return t.replace(/…/g, "...").replace(/[’‘“”«»–— \t]/g, (c) => NORMALISE[c] ?? c); }
const REPLI_CAR = (ch: string): string[] => {
  const nfd = ch.normalize("NFD")[0], sens = ch === ch.toUpperCase() ? ch.toLowerCase() : ch.toUpperCase();
  return [nfd, sens, sens.normalize("NFD")[0]];
};
const marge = (p: Police) => p.glyphes[" "] ?? vide(2, p.h).map((r) => versRows([r])[0]);
const cacheRepli = new Map<string, Police>();
export function glyphePolice(p: Police, ch: string, profondeur = 0): string[] {
  if (p.glyphes[ch]) return p.glyphes[ch];
  if (p.repli && profondeur < 2) { const r = cacheRepli.get(p.repli) ?? POLICES.find((x) => x.id === p.repli); if (r) { cacheRepli.set(p.repli, r); const g = glyphePolice(r, ch, profondeur + 1); if (g.length === p.h) return g; } }
  for (const c of REPLI_CAR(ch)) if (c && p.glyphes[c]) return p.glyphes[c];
  return p.glyphes["?"] ?? marge(p);
}

// ------------------------------------------------------------------ mise en page
export type Effet = "aucun" | "ombre" | "contour";
export type OptionsTexte = { police: Police; couleur: Couleur; echelle: number; esp: number; effet: Effet; couleur2: Couleur };
type Masque = { w: number; h: number; d: Uint8Array };
const ECHELLES = [1, 2, 3];
void ECHELLES;
function masqueLigne(t: string, p: Police, e: number, esp: number): Masque {
  const car = [...normaliser(t)], gl = car.map((c) => glyphePolice(p, c)), gap = esp * e;
  const w = gl.reduce((s, g) => s + g[0].length * e, 0) + Math.max(0, gl.length - 1) * gap, h = p.h * e, d = new Uint8Array(Math.max(1, w) * h);
  let x0 = 0;
  for (const g of gl) {
    g.forEach((row, ry) => { for (let rx = 0; rx < row.length; rx++) if (row[rx] === "#") for (let dy = 0; dy < e; dy++) for (let dx = 0; dx < e; dx++) d[(ry * e + dy) * Math.max(1, w) + x0 + rx * e + dx] = 1; });
    x0 += g[0].length * e + gap;
  }
  return { w: Math.max(1, w), h, d };
}
const bornes = (m: Masque) => {
  let x0 = m.w, x1 = -1, y0 = m.h, y1 = -1;
  for (let y = 0; y < m.h; y++) for (let x = 0; x < m.w; x++) if (m.d[y * m.w + x]) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
  return x1 < 0 ? { x0: 0, x1: 0, y0: 0, y1: 0, vide: true } : { x0, x1, y0, y1, vide: false };
};
const clair = (c: Couleur): Couleur => { const o = eclaircirSombres(Uint8ClampedArray.from(c)); return [o[0], o[1], o[2]]; };
/** Peint un masque dans l'image, en x,y (décalage de l'encre déjà retiré par l'appelant). */
function peindre(img: Rgb, m: Masque, ox: number, oy: number, o: OptionsTexte) {
  const c2 = clair(o.couleur2);
  const encre = (x: number, y: number) => x >= 0 && y >= 0 && x < m.w && y < m.h && m.d[y * m.w + x] === 1;
  if (o.effet === "ombre") for (let y = 0; y < m.h; y++) for (let x = 0; x < m.w; x++) if (encre(x, y)) pixel(img, ox + x + 1, oy + y + 1, c2);
  if (o.effet === "contour") for (let y = -1; y <= m.h; y++) for (let x = -1; x <= m.w; x++) if (!encre(x, y)) { let v = false; for (let dy = -1; dy <= 1 && !v; dy++) for (let dx = -1; dx <= 1; dx++) if (encre(x + dx, y + dy)) { v = true; break; } if (v) pixel(img, ox + x, oy + y, c2); }
  for (let y = 0; y < m.h; y++) for (let x = 0; x < m.w; x++) if (encre(x, y)) pixel(img, ox + x, oy + y, o.couleur);
}
/** Largeur d'encre d'un texte (sur une ligne). */
export function largeurEncre(t: string, o: OptionsTexte): number { const m = masqueLigne(t, o.police, o.echelle, o.esp), b = bornes(m); return b.vide ? 0 : b.x1 - b.x0 + 1; }
function couper(t: string, o: OptionsTexte, largeur = L): string[] {
  const res: string[] = [], w = (s: string) => largeurEncre(s, o) + (o.effet === "aucun" ? 0 : 1);
  for (const para of normaliser(t).split("\n")) {
    let ligne = ""; const pousser = () => { res.push(ligne); ligne = ""; };
    for (const mot of para.replace(/ +/g, " ").trim().split(" ")) {
      if (!mot) continue;
      const essai = ligne ? ligne + " " + mot : mot;
      if (w(essai) <= largeur) { ligne = essai; continue; }
      if (ligne) pousser();
      if (w(mot) <= largeur) { ligne = mot; continue; }
      for (const ch of [...mot]) { if (ligne && w(ligne + ch) > largeur) pousser(); ligne += ch; }
    }
    pousser();
  }
  return res.length > 1 ? res.filter((l, i) => l || i < res.length - 1) : res;
}
/** Texte fixe : centré, plusieurs lignes si besoin. `trop` = vrai si tout ne tient pas. */
export function texteFixeP(t: string, o: OptionsTexte): { image: Rgb; trop: boolean } {
  const img = nouvelleImage(), lignes = couper(t, o), masques = lignes.map((l) => masqueLigne(l || " ", o.police, o.echelle, o.esp)), bs = masques.map(bornes);
  const haut = Math.min(...bs.filter((b) => !b.vide).map((b) => b.y0), 0 + o.police.h * o.echelle), bas = Math.max(...bs.map((b) => (b.vide ? 0 : b.y1)), 0);
  const hl = Math.max(1, bas - haut + 1), ecart = Math.max(1, o.echelle) + (o.effet === "aucun" ? 0 : 1), max = Math.max(1, Math.floor((L + ecart) / (hl + ecart))), vues = Math.min(lignes.length, max);
  const total = vues * hl + (vues - 1) * ecart; let y = Math.floor((L - total) / 2);
  for (let i = 0; i < vues; i++) { const b = bs[i]; if (!b.vide) peindre(img, masques[i], Math.floor((L - (b.x1 - b.x0 + 1)) / 2) - b.x0, y - haut, o); y += hl + ecart; }
  return { image: img, trop: lignes.length > max };
}
/** Bandeau défilant : image n°`etape`, `pas` points par image ; `etapes` = nombre d'images d'un tour. */
export function texteDefilantP(t: string, o: OptionsTexte, etape: number, pas: number): { image: Rgb; etapes: number } {
  const m = masqueLigne(normaliser(t).replace(/\n/g, " ") || " ", o.police, o.echelle, o.esp), b = bornes(m), lt = b.vide ? 0 : b.x1 - b.x0 + 1, total = lt + L, etapes = Math.max(1, Math.ceil(total / pas));
  const img = nouvelleImage(); if (!b.vide) peindre(img, m, L - (etape % etapes) * pas - b.x0, Math.floor((L - (b.y1 - b.y0 + 1)) / 2) - b.y0, o);
  return { image: img, etapes };
}
export type OptionsHorloge = { police: Police; couleur: Couleur; esp: number; effet: Effet; couleur2: Couleur; disposition: "deux" | "une" };
/** Horloge : deux lignes (heures puis minutes) ou une seule ligne HH:MM. `trop` = la police est trop grande pour cette disposition. */
export function imageHorlogeP(d: Date, o: OptionsHorloge): { image: Rgb; trop: boolean } {
  const img = nouvelleImage(), hh = String(d.getHours()).padStart(2, "0"), mm = String(d.getMinutes()).padStart(2, "0");
  const base: OptionsTexte = { police: o.police, couleur: o.couleur, echelle: 1, esp: o.esp, effet: o.effet, couleur2: o.couleur2 };
  if (o.disposition === "une") {
    const m = masqueLigne(hh + ":" + mm, o.police, 1, o.esp), b = bornes(m), lw = b.x1 - b.x0 + 1, lh = b.y1 - b.y0 + 1;
    peindre(img, m, Math.floor((L - lw) / 2) - b.x0, Math.floor((L - lh) / 2) - b.y0, base);
    return { image: img, trop: lw > L };
  }
  const m1 = masqueLigne(hh, o.police, 1, o.esp), m2 = masqueLigne(mm, o.police, 1, o.esp), b1 = bornes(m1), b2 = bornes(m2), hi = Math.max(b1.y1 - b1.y0, b2.y1 - b2.y0) + 1;
  const sp = Math.max(0, Math.floor((L - 2 * hi) / 3)), y1 = sp, y2 = L - sp - hi;
  peindre(img, m1, Math.floor((L - (b1.x1 - b1.x0 + 1)) / 2) - b1.x0, y1 - b1.y0, base); peindre(img, m2, Math.floor((L - (b2.x1 - b2.x0 + 1)) / 2) - b2.x0, y2 - b2.y0, base);
  return { image: img, trop: 2 * hi > L || Math.max(b1.x1 - b1.x0, b2.x1 - b2.x0) + 1 > L };
}
/** Aperçu d'un mot dans une police (pour les boutons de choix) : centré, une ou deux lignes. */
export function apercuPolice(p: Police, texte: string, couleur: Couleur): Rgb {
  return texteFixeP(texte, { police: p, couleur, echelle: 1, esp: p.esp ?? 1, effet: "aucun", couleur2: couleur }).image;
}
