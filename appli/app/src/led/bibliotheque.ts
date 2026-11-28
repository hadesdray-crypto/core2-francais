// Mes enregistrements : un seul rangement pour les textes, photos transformées, dessins, animations et lettrages.
// Dossiers, tri, recherche, renommer, dupliquer, supprimer, export/import (fichier JSON). Reprend sans rien perdre l'ancien album et l'ancienne galerie.
import { ecrireSur, lire } from "../util";

export type Type = "texte" | "photo" | "dessin" | "animation" | "police";
export const TYPES: { id: Type; nom: string; pluriel: string }[] = [
  { id: "texte", nom: "Texte", pluriel: "Textes" }, { id: "photo", nom: "Photo", pluriel: "Photos" }, { id: "dessin", nom: "Dessin", pluriel: "Dessins" },
  { id: "animation", nom: "Animation", pluriel: "Animations" }, { id: "police", nom: "Lettrage", pluriel: "Lettrages" },
];
export const nomType = (t: Type) => TYPES.find((x) => x.id === t)?.nom ?? t;
export type Elem = { id: string; type: Type; nom: string; dossier: string; cree: number; modif: number; donnees: unknown; apercu: string };
export type Dossier = { id: string; nom: string };
export type Biblio = { v: 1; elems: Elem[]; dossiers: Dossier[] };
export type Tri = "recent" | "ancien" | "nom" | "nomz" | "type";
export const TRIS: [Tri, string][] = [["recent", "Plus récent d'abord"], ["ancien", "Plus ancien d'abord"], ["nom", "Nom de A à Z"], ["nomz", "Nom de Z à A"], ["type", "Par type"]];
export const MAX_NOM = 40;
const CLE = "bib";
let B: Biblio | null = null;
let horloge = () => Date.now();
export const fixerHorloge = (f: () => number) => { horloge = f; };
const idUnique = () => horloge().toString(36) + Math.random().toString(36).slice(2, 7);
const nomPropre = (n: string, defaut: string) => (n ?? "").replace(/\s+/g, " ").trim().slice(0, MAX_NOM) || defaut;
const typeOk = (t: unknown): t is Type => TYPES.some((x) => x.id === t);

type PhotoAncienne = { id?: string; src?: string; img?: string; style?: string } & Record<string, unknown>;
/** Premier chargement : l'ancien album (« album ») et l'ancienne galerie de dessins (« dessins ») entrent dans le rangement ; les anciennes clés ne sont effacées qu'après relecture correcte. */
function migrer(): Biblio {
  const b: Biblio = { v: 1, elems: [], dossiers: [] };
  const album = lire<unknown[]>("album", []).filter((p) => !!p && typeof (p as PhotoAncienne).src === "string" && typeof (p as PhotoAncienne).img === "string") as PhotoAncienne[];
  const dessins = lire<{ nom?: string; data?: string }[]>("dessins", []).filter((d) => d && typeof d.data === "string");
  const t0 = horloge() - (album.length + dessins.length + 1) * 1000;
  album.forEach((p, i) => b.elems.push({ id: typeof p.id === "string" ? p.id : idUnique(), type: "photo", nom: "Photo " + (i + 1), dossier: "", cree: t0 + i * 1000, modif: t0 + i * 1000, donnees: p, apercu: p.img as string }));
  dessins.forEach((d, i) => b.elems.push({ id: idUnique(), type: "dessin", nom: nomPropre(d.nom ?? "", "Dessin " + (i + 1)), dossier: "", cree: t0 + (album.length + i) * 1000, modif: t0 + (album.length + i) * 1000, donnees: { data: d.data }, apercu: d.data as string }));
  return b;
}
const valideElem = (e: unknown): e is Elem => { const q = e as Elem; return !!q && typeof q.id === "string" && typeof q.nom === "string" && typeOk(q.type) && typeof q.donnees === "object" && q.donnees !== null; };
function normaliser(x: unknown): Biblio {
  const q = x as Biblio, elems = Array.isArray(q?.elems) ? q.elems.filter(valideElem).map((e) => ({ ...e, dossier: typeof e.dossier === "string" ? e.dossier : "", cree: Number(e.cree) || 0, modif: Number(e.modif) || Number(e.cree) || 0, apercu: typeof e.apercu === "string" ? e.apercu : "" })) : [];
  const dossiers = Array.isArray(q?.dossiers) ? q.dossiers.filter((d) => d && typeof d.id === "string" && typeof d.nom === "string") : [];
  return { v: 1, elems, dossiers };
}
export function charger(): Biblio {
  if (B) return B;
  const brut = lire<unknown>(CLE, null);
  if (brut && typeof brut === "object") { B = normaliser(brut); return B; }
  const m = migrer();
  if (ecrireSur(CLE, m) && lire<Biblio | null>(CLE, null)?.elems?.length === m.elems.length) { try { localStorage.removeItem("led.album"); localStorage.removeItem("led.dessins"); } catch { /* tant pis */ } }
  B = m; return B;
}
/** Pour les tests et après un import : on relit tout depuis le stockage. */
export function recharger() { B = null; return charger(); }
export function sauver(): boolean { return ecrireSur(CLE, charger()); }
/** Fait une modification ; si la mémoire est pleine, annule et retourne faux. */
function transaction(f: (b: Biblio) => void): boolean {
  const b = charger(), avant = JSON.stringify(b); f(b);
  if (ecrireSur(CLE, b)) return true;
  B = JSON.parse(avant) as Biblio; return false;
}

export type Filtre = { types?: Type[]; dossier?: string; recherche?: string; tri?: Tri };
const sansAccent = (s: string) => s.normalize("NFD").replace(/[̀-ͯ]/g, "").toLowerCase();
/** `dossier` : « * » = tous (par défaut), « » = hors dossier, sinon l'identifiant du dossier. */
export function elements(f: Filtre = {}): Elem[] {
  const q = sansAccent(f.recherche ?? "").trim();
  let l = charger().elems.filter((e) => (!f.types || f.types.includes(e.type)) && (f.dossier === undefined || f.dossier === "*" || e.dossier === f.dossier) && (!q || sansAccent(e.nom).includes(q) || sansAccent(nomType(e.type)).includes(q)));
  const cmpNom = (a: Elem, b: Elem) => sansAccent(a.nom).localeCompare(sansAccent(b.nom), "fr", { numeric: true });
  switch (f.tri ?? "recent") {
    case "ancien": l = l.sort((a, b) => a.cree - b.cree); break;
    case "nom": l = l.sort(cmpNom); break;
    case "nomz": l = l.sort((a, b) => cmpNom(b, a)); break;
    case "type": l = l.sort((a, b) => TYPES.findIndex((t) => t.id === a.type) - TYPES.findIndex((t) => t.id === b.type) || cmpNom(a, b)); break;
    default: l = l.sort((a, b) => b.cree - a.cree);
  }
  return l;
}
export const trouver = (id: string) => charger().elems.find((e) => e.id === id) ?? null;
export const dossiers = () => charger().dossiers;
export const nomDossier = (id: string) => charger().dossiers.find((d) => d.id === id)?.nom ?? "";
export const compter = (type?: Type) => charger().elems.filter((e) => !type || e.type === type).length;

export function ajouter(type: Type, nom: string, donnees: unknown, apercu = "", opt: { id?: string; dossier?: string } = {}): Elem | null {
  const t = horloge(), e: Elem = { id: opt.id ?? idUnique(), type, nom: nomPropre(nom, nomType(type)), dossier: opt.dossier && dossiers().some((d) => d.id === opt.dossier) ? opt.dossier : "", cree: t, modif: t, donnees, apercu };
  return transaction((b) => { b.elems.push(e); }) ? e : null;
}
/** Remplace le contenu d'un enregistrement (même nom, même dossier) ; pour « enregistrer » une seconde fois. */
export function mettreAJour(id: string, patch: { donnees?: unknown; apercu?: string; nom?: string }): boolean {
  return transaction((b) => { const e = b.elems.find((x) => x.id === id); if (!e) return; if (patch.donnees !== undefined) e.donnees = patch.donnees; if (patch.apercu !== undefined) e.apercu = patch.apercu; if (patch.nom !== undefined) e.nom = nomPropre(patch.nom, e.nom); e.modif = horloge(); });
}
export const renommer = (id: string, nom: string) => mettreAJour(id, { nom });
export function dupliquer(id: string): Elem | null {
  const e = trouver(id); if (!e) return null;
  const c: Elem = { ...JSON.parse(JSON.stringify(e)) as Elem, id: idUnique(), nom: nomPropre(e.nom + " (copie)", e.nom), cree: horloge(), modif: horloge() };
  return transaction((b) => { b.elems.push(c); }) ? c : null;
}
export function deplacer(id: string, dossier: string): boolean {
  if (dossier && !dossiers().some((d) => d.id === dossier)) return false;
  return transaction((b) => { const e = b.elems.find((x) => x.id === id); if (e) { e.dossier = dossier; e.modif = horloge(); } });
}
export const supprimer = (id: string) => transaction((b) => { b.elems = b.elems.filter((e) => e.id !== id); });
export function nouveauDossier(nom: string): Dossier | null {
  const n = nomPropre(nom, ""); if (!n) return null;
  const d: Dossier = { id: "d" + idUnique(), nom: n }; return transaction((b) => { b.dossiers.push(d); }) ? d : null;
}
export const renommerDossier = (id: string, nom: string) => { const n = nomPropre(nom, ""); return !!n && transaction((b) => { const d = b.dossiers.find((x) => x.id === id); if (d) d.nom = n; }); };
/** Supprime un dossier : ses enregistrements ne sont pas perdus, ils retournent « hors dossier ». */
export const supprimerDossier = (id: string) => transaction((b) => { b.dossiers = b.dossiers.filter((d) => d.id !== id); b.elems.forEach((e) => { if (e.dossier === id) e.dossier = ""; }); });

// ------------------------------------------------------------------ export / import
export const FORMAT = "ecran-led-enregistrements";
/** Texte JSON d'un export (tout, ou seulement les identifiants donnés), avec les dossiers utiles. */
export function exporter(ids?: string[]): string {
  const b = charger(), elems = b.elems.filter((e) => !ids || ids.includes(e.id)), utiles = new Set(elems.map((e) => e.dossier).filter(Boolean));
  return JSON.stringify({ format: FORMAT, version: 1, date: new Date(horloge()).toISOString(), dossiers: b.dossiers.filter((d) => utiles.has(d.id)), elements: elems });
}
export type BilanImport = { ajoutes: number; ignores: number; dossiers: number; erreur?: string };
/** Ajoute le contenu d'un fichier d'export (rien n'est écrasé : un identifiant déjà présent reçoit un nouvel identifiant). */
export function importer(texte: string): BilanImport {
  let j: { format?: string; dossiers?: Dossier[]; elements?: unknown[] };
  try { j = JSON.parse(texte); } catch { return { ajoutes: 0, ignores: 0, dossiers: 0, erreur: "Ce fichier n'est pas lisible." }; }
  if (!j || j.format !== FORMAT || !Array.isArray(j.elements)) return { ajoutes: 0, ignores: 0, dossiers: 0, erreur: "Ce fichier ne vient pas de l'application Écran LED." };
  const bilan: BilanImport = { ajoutes: 0, ignores: 0, dossiers: 0 };
  const ok = transaction((b) => {
    const carte = new Map<string, string>();
    for (const d of Array.isArray(j.dossiers) ? j.dossiers : []) {
      if (!d || typeof d.id !== "string" || typeof d.nom !== "string") continue;
      const deja = b.dossiers.find((x) => x.nom === d.nom);
      if (deja) carte.set(d.id, deja.id); else { const n = { id: "d" + idUnique(), nom: nomPropre(d.nom, "Dossier") }; b.dossiers.push(n); carte.set(d.id, n.id); bilan.dossiers++; }
    }
    for (const x of j.elements!) {
      if (!valideElem(x)) { bilan.ignores++; continue; }
      const id = b.elems.some((e) => e.id === x.id) ? idUnique() : x.id;
      b.elems.push({ ...x, id, nom: nomPropre(x.nom, nomType(x.type)), dossier: carte.get(x.dossier) ?? "", cree: Number(x.cree) || horloge(), modif: Number(x.modif) || horloge(), apercu: typeof x.apercu === "string" ? x.apercu : "" });
      bilan.ajoutes++;
    }
  });
  return ok ? bilan : { ajoutes: 0, ignores: 0, dossiers: 0, erreur: "La mémoire du téléphone est pleine : rien n'a été importé." };
}

// ------------------------------------------------------------------ album de photos (page Image) : mêmes enregistrements, type « photo »
export type PhotoAlbum = { id: string };
/** Lit les photos de l'album (dans l'ordre d'ajout). Chaque photo garde son identifiant. */
export function photos<T extends PhotoAlbum>(): T[] { return elements({ types: ["photo"], tri: "ancien" }).map((e) => ({ ...(e.donnees as T), id: e.id })); }
export function nomPhoto(id: string) { return trouver(id)?.nom ?? ""; }
/** Écrit l'album complet : ajoute, met à jour ou retire les photos ; les noms et dossiers sont conservés. */
export function ecrirePhotos<T extends PhotoAlbum & { img: string }>(liste: T[]): boolean {
  return transaction((b) => {
    const ids = new Set(liste.map((p) => p.id));
    b.elems = b.elems.filter((e) => e.type !== "photo" || ids.has(e.id));
    const t = horloge();
    liste.forEach((p, i) => {
      const e = b.elems.find((x) => x.id === p.id), { id, ...reste } = p; void id;
      if (e) { e.donnees = { ...reste, id: p.id }; e.apercu = p.img; e.modif = t; }
      else b.elems.push({ id: p.id, type: "photo", nom: "Photo " + (b.elems.filter((x) => x.type === "photo").length + 1), dossier: "", cree: t + i, modif: t, donnees: { ...reste, id: p.id }, apercu: p.img });
    });
  });
}

/** Mémoire utilisée par l'application dans le téléphone (en caractères, environ 5 millions possibles). */
export function memoireUtilisee(): number { let n = 0; try { for (let i = 0; i < localStorage.length; i++) { const k = localStorage.key(i) ?? ""; if (k.startsWith("led.")) n += k.length + (localStorage.getItem(k)?.length ?? 0); } } catch { /* illisible */ } return n; }
