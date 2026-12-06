// Liaison avec l'écran, en cascade : par le Core2 (Wi-Fi) quand il est trouvé, sinon Bluetooth direct. Gère la connexion, la reconnexion, le passage de l'écran du Core2 au téléphone et l'envoi des images.
import { modifier, reglages } from "../reglages";
import { attendre } from "../util";
import { parler } from "../voix";
import * as ble from "./ble";
import * as core2 from "./core2";
import { Session } from "./session";
import { eclaircirSombres, empreinte, nouvelleImage } from "./image";
import { encoderPng, type Rgb } from "./png";
export type ModeLien = "bluetooth" | "core2" | "aucun";
export type InfoCore2 = { trouve: boolean; hote: string; version: string; pris: core2.PrisPar | "inconnu"; connecte: boolean; ecran: string; cherche: boolean };
export type EtatLien = { mode: ModeLien; nom: string; occupe: boolean; message: string; trouves: ble.EcranTrouve[]; core2: InfoCore2 };
let etatCourant: EtatLien = { mode: "aucun", nom: "", occupe: false, message: "Écran non relié.", trouves: [], core2: { trouve: false, hote: "", version: "", pris: "inconnu", connecte: false, ecran: "", cherche: false } };
const abonnes = new Set<(e: EtatLien) => void>(), abonnesImage = new Set<(i: Rgb) => void>(), abonnesAvis = new Set<(t: string) => void>();
const maj = (p: Partial<EtatLien>) => { etatCourant = { ...etatCourant, ...p }; abonnes.forEach((f) => f(etatCourant)); };
export const etat = () => etatCourant;
export const surEtat = (f: (e: EtatLien) => void) => { abonnes.add(f); f(etatCourant); return () => { abonnes.delete(f); }; };
export const surImage = (f: (i: Rgb) => void) => { abonnesImage.add(f); f(derniere); return () => { abonnesImage.delete(f); }; };
export const surAvis = (f: (t: string) => void) => { abonnesAvis.add(f); return () => { abonnesAvis.delete(f); }; };
const avis = (t: string) => abonnesAvis.forEach((f) => f(t));
export const libelle = (m: ModeLien) => (m === "bluetooth" ? "Relié en direct" : m === "core2" ? "Relié par le Core2" : "Pas relié");
const majCore2 = (p: Partial<InfoCore2>) => maj({ core2: { ...etatCourant.core2, ...p } });

let session: Session | null = null, fermerBle: (() => Promise<void>) | null = null;
let derniere: Rgb = nouvelleImage(), enAttente: Rgb | null = null, dernierEnvoye = "", boucle = false, echecs = 0;
let envoiGif = false;
let liberee = false; // vrai : le Core2 a lâché l'écran pour le téléphone (il faut le lui rendre)
let annuleRecherche = false;
let voulu = false, minuteurReco: ReturnType<typeof setTimeout> | null = null, essaisReco = 0, coupureVolontaire = false;
const erreurTexte = (e: unknown) => (e instanceof Error ? e.message : String(e));

// ------------------------------------------------------------------ connexion
async function essaiBle(choisi?: ble.EcranTrouve): Promise<boolean> {
  if (!ble.bleDisponible()) { maj({ message: "Le Bluetooth n'est pas disponible ici (version navigateur)." }); return false; }
  try {
    await ble.initialiser();
    if (!(await ble.bluetoothAllume())) { await ble.demanderAllumer(); if (!(await ble.bluetoothAllume())) { maj({ message: "Le Bluetooth du téléphone est éteint. Allume-le puis réessaie." }); return false; } }
  } catch (e) { maj({ message: "Accès Bluetooth refusé : autorise l'application dans les réglages du téléphone (" + erreurTexte(e) + ")." }); return false; }
  let cible = choisi ?? (reglages().ecran ? { id: reglages().ecran!.id, nom: reglages().ecran!.nom } : undefined);
  if (cible && !choisi) { // écran mémorisé : on tente tout de suite, puis après une recherche
    maj({ message: `Connexion à ${cible.nom || "l'écran"}…` });
    if (await ouvrirEcran(cible)) return true;
    const m = cible; maj({ message: "Recherche de l'écran…" });
    const l = await ble.chercher(6000, (e) => maj({ trouves: [...etatCourant.trouves.filter((x) => x.id !== e.id), e] }), (e) => e.id === m.id || (!!m.nom && e.nom === m.nom));
    const t = l.find((e) => e.id === m.id) ?? l.find((e) => e.nom === m.nom);
    if (t) return ouvrirEcran(t);
    maj({ message: "Écran mémorisé introuvable. Vérifie qu'il est allumé et proche." }); return false;
  }
  if (!cible) {
    maj({ message: "Recherche de l'écran…", trouves: [] });
    const l = await ble.chercher(7000, (e) => maj({ trouves: [...etatCourant.trouves.filter((x) => x.id !== e.id), e] }));
    if (l.length === 0) { maj({ message: await diagnostic(), trouves: ble.derniereRecherche.autres.slice(0, 30) }); return false; }
    if (l.length > 1) { maj({ message: "Plusieurs écrans trouvés : choisis le tien dans la liste." }); return false; }
    cible = l[0];
  }
  return ouvrirEcran(cible);
}
async function ouvrirEcran(e: { id: string; nom: string }): Promise<boolean> {
  try {
    await fermerLien(false);
    const { transport, fermer } = await ble.ouvrir(e.id, () => surCoupure());
    fermerBle = fermer; session = new Session(transport);
    await session.poigneeDeMain();
    modifier({ ecran: { id: e.id, nom: e.nom } });
    dernierEnvoye = ""; echecs = 0; essaisReco = 0;
    maj({ mode: "bluetooth", nom: e.nom, message: "Relié en direct.", trouves: etatCourant.trouves });
    return true;
  } catch (er) { await fermerLien(false); maj({ message: "Connexion Bluetooth impossible : " + erreurTexte(er) }); return false; }
}
/** Lit l'état du Core2 à l'adresse connue (ou core2-francais.local) et le met dans l'état de la liaison. Rend null s'il ne répond pas. */
async function lireCore2(): Promise<core2.EtatCore2 | null> {
  try {
    const s = await core2.etat();
    majCore2({ trouve: true, hote: core2.hoteActuel() ?? etatCourant.core2.hote, pris: core2.prisPar(s), connecte: !!s.connecte, ecran: s.nom || "" });
    return s;
  } catch { return null; }
}
/** Cherche le Core2 (nom .local, adresse retenue, puis balayage du réseau). Rend vrai s'il est trouvé. */
export async function chercherCore2(): Promise<boolean> {
  if (etatCourant.core2.cherche) return etatCourant.core2.trouve;
  majCore2({ cherche: true }); annuleRecherche = false; maj({ message: "Recherche du Core2…" });
  try {
    let s = await lireCore2();
    if (!s) {
      const i = await core2.trouver((t) => maj({ message: t }), () => annuleRecherche);
      if (!i) { majCore2({ trouve: false, pris: "inconnu", connecte: false }); maj({ message: "Core2 introuvable sur le Wi-Fi. Vérifie qu'il est allumé et sur le même Wi-Fi que le téléphone, ou saisis son adresse dans les Réglages." }); return false; }
      majCore2({ version: i.version }); s = await lireCore2();
      if (!s) { majCore2({ trouve: false }); maj({ message: "Le Core2 a été vu mais ne répond plus. Réessaie." }); return false; }
    }
    const p = core2.prisPar(s);
    maj({ message: `Core2 trouvé (${etatCourant.core2.hote}). ` + (s.connecte ? (p === "telephone" ? "Il a lâché l'écran pour le téléphone." : "Il est relié à l'écran.") : "Il n'est pas relié à l'écran.") });
    return true;
  } finally { majCore2({ cherche: false }); }
}
export const annulerRechercheCore2 = () => { annuleRecherche = true; };
/** Active la liaison par le Core2 si l'écran y est relié. Rend « core2 » (c'est fait), « libre » (le Core2 est là mais ne tient pas l'écran : le direct est possible) ou faux (Core2 introuvable). */
async function essaiCore2(): Promise<"core2" | "libre" | false> {
  maj({ message: "Recherche du Core2 par Wi-Fi…" });
  if (!(await chercherCore2())) return false;
  let s = await lireCore2(); if (!s) return false;
  if (s.connecte && core2.prisPar(s) !== "telephone") return prendreModeCore2(s);
  if (core2.prisPar(s) === "telephone") return "libre";
  maj({ message: "Core2 trouvé : il cherche l'écran…" }); core2.commande({ chercher: true }).catch(() => {});
  for (let i = 0; i < 8; i++) { await attendre(1500); s = await lireCore2(); if (!s) return false; if (s.connecte) return prendreModeCore2(s); }
  return "libre";
}
function prendreModeCore2(s: core2.EtatCore2): "core2" {
  dernierEnvoye = ""; echecs = 0; essaisReco = 0;
  maj({ mode: "core2", nom: "Core2" + (s.nom ? " (" + s.nom + ")" : ""), message: "Relié par le Core2." }); return "core2";
}
/** Connecte l'écran en cascade selon le réglage « Liaison » : Core2 d'abord (s'il est trouvé), sinon Bluetooth direct. Retourne vrai si la liaison marche. */
export async function connecter(opt: { ecran?: ble.EcranTrouve; liaison?: "auto" | "bluetooth" | "core2"; silencieux?: boolean } = {}): Promise<boolean> {
  if (etatCourant.occupe) return false;
  const pref = opt.liaison ?? reglages().liaison; voulu = true; coupureVolontaire = false;
  maj({ occupe: true });
  let ok = false;
  try {
    if (pref !== "bluetooth" && !opt.ecran) {
      const c = await essaiCore2();
      if (c === "core2") ok = true;
      else if (pref === "core2") { if (c === "libre") maj({ message: "Le Core2 est trouvé mais il ne voit pas l'écran. Vérifie que l'écran est allumé et proche du Core2." }); }
      else if (c === "libre") { // le Core2 ne tient pas l'écran : on le lui fait lâcher pour de bon, puis on se connecte en direct
        if (core2.prisPar((await lireCore2()) ?? {}) !== "telephone") { try { await core2.liberer(); await attendre(1500); } catch { /* ancien Core2 : on essaie quand même */ } }
        ok = await essaiBle();
        if (ok) liberee = true; else { core2.reprendre().catch(() => {}); maj({ message: "Le Core2 ne voit pas l'écran et la connexion en direct échoue non plus. " + etatCourant.message }); }
      }
    }
    if (!ok && (!!opt.ecran || pref === "bluetooth" || (pref === "auto" && !etatCourant.core2.trouve))) { const m = etatCourant.message; ok = await essaiBle(opt.ecran); if (!ok && pref === "auto" && m) maj({ message: m + " " + etatCourant.message }); if (ok) liberee = false; }
  } catch (e) { maj({ message: "Connexion impossible : " + erreurTexte(e) }); }
  maj({ occupe: false });
  if (ok) { parler("Écran connecté"); if (enAttente) lancerBoucle(); }
  else { if (!opt.silencieux) parler("Connexion impossible"); planifierReconnexion(); }
  return ok;
}
/** Le téléphone prend l'écran en direct : le Core2 le lâche (/api/led/liberer), on attend, puis connexion Bluetooth. Si ça échoue, le Core2 le reprend. */
export async function prendreEcran(): Promise<boolean> {
  if (etatCourant.occupe) return false;
  voulu = true; coupureVolontaire = false; maj({ occupe: true, message: "Je demande au Core2 de lâcher l'écran…" });
  let ok = false;
  try {
    const s0 = await lireCore2();
    if (!s0) { maj({ message: "Le Core2 ne répond pas : impossible de lui prendre l'écran." }); return false; }
    try { await core2.liberer(); } catch (e) { maj({ message: "Impossible de prendre l'écran : " + erreurTexte(e) + "." }); return false; }
    for (let i = 0; i < 10; i++) { await attendre(800); const s = await lireCore2(); if (s && core2.prisPar(s) !== "core2") break; }
    await attendre(1500);
    await fermerLien(); majCore2({ pris: "telephone" });
    maj({ message: "Connexion en direct…" });
    const cible = reglages().ecran ?? (s0.adresse ? { id: s0.adresse.toUpperCase(), nom: s0.nom || "Écran" } : undefined);
    ok = cible ? await ouvrirEcran(cible) : false;
    if (!ok) ok = await essaiBle();
    if (ok) { liberee = true; majCore2({ pris: "telephone" }); maj({ message: "Relié en direct. Le Core2 a lâché l'écran : pense à le lui rendre ensuite." }); }
    else {
      const m = etatCourant.message, fin = "Je n'ai pas réussi à prendre l'écran en direct (" + m + "). ";
      maj({ message: fin + "Le Core2 reprend l'écran…" }); try { await core2.reprendre(); } catch { /* ancien Core2 */ }
      majCore2({ pris: "core2" }); let repris = false;
      for (let i = 0; i < 10 && !repris; i++) { await attendre(1000); const s = await lireCore2(); if (s?.connecte && core2.prisPar(s) !== "telephone") { prendreModeCore2(s); repris = true; } }
      maj({ message: fin + (repris ? "Le Core2 a repris l'écran." : "Le Core2 ne retrouve pas l'écran : touche « Connecter mon écran » dans un instant.") });
    }
  } finally { maj({ occupe: false }); }
  if (ok) { parler("Écran pris en direct"); if (enAttente) lancerBoucle(); }
  else parler("Connexion impossible");
  return ok;
}
/** Le téléphone quitte le direct et rend l'écran au Core2 (/api/led/reprendre), puis on repasse par le Core2. */
export async function rendreAuCore2(): Promise<boolean> {
  if (etatCourant.occupe) return false;
  maj({ occupe: true, message: "Je rends l'écran au Core2…" }); coupureVolontaire = true; voulu = true;
  let ok = false;
  try {
    await fermerLien();
    try { await core2.reprendre(); } catch (e) { maj({ message: "Le Core2 n'a pas repris l'écran : " + erreurTexte(e) + "." }); return false; }
    liberee = false;
    for (let i = 0; i < 15; i++) { await attendre(1000); const s = await lireCore2(); if (s?.connecte && core2.prisPar(s) !== "telephone") { prendreModeCore2(s); ok = true; break; } }
    if (!ok) maj({ message: "Le Core2 a repris l'écran mais ne l'a pas encore retrouvé. Attends un instant, puis touche « Connecter mon écran »." });
  } finally { coupureVolontaire = false; maj({ occupe: false }); }
  if (ok) parler("Écran rendu au Core2");
  return ok;
}
/** Regarde le Core2 pendant que la page Connexion est ouverte : l'état reste vrai en direct. Rend la fonction qui arrête. */
export function surveillerCore2(): () => void {
  let stop = false;
  const tour = async () => {
    if (stop || etatCourant.occupe || etatCourant.core2.cherche) return;
    if (!etatCourant.core2.trouve && !core2.hoteActuel()) return;
    const s = await lireCore2();
    if (stop || etatCourant.occupe) return;
    if (!s) { if (etatCourant.core2.trouve) majCore2({ trouve: false, pris: "inconnu", connecte: false }); if (etatCourant.mode === "core2") perdreLien("Le Core2 ne répond plus."); return; }
    if (etatCourant.mode === "core2" && (!s.connecte || core2.prisPar(s) === "telephone")) { fermerLien().then(() => maj({ message: "Le Core2 n'est plus relié à l'écran." })); }
  };
  const t = setInterval(() => { tour(); }, 2500); tour();
  return () => { stop = true; clearInterval(t); };
}
async function fermerLien(vider = true) {
  const f = fermerBle; fermerBle = null; session = null; if (f) { try { await f(); } catch { /* rien */ } }
  if (vider) maj({ mode: "aucun", nom: "" });
}
export async function deconnecter() {
  voulu = false; coupureVolontaire = true; if (minuteurReco) clearTimeout(minuteurReco);
  const rendre = liberee && etatCourant.mode === "bluetooth";
  await fermerLien();
  if (rendre) { liberee = false; core2.reprendre().catch(() => {}); majCore2({ pris: "core2" }); }
  maj({ message: rendre ? "Écran déconnecté et rendu au Core2." : "Écran déconnecté." }); parler("Écran déconnecté");
}
function surCoupure() {
  if (coupureVolontaire || etatCourant.mode !== "bluetooth") return;
  session = null; fermerBle = null; maj({ mode: "aucun", nom: "", message: "La liaison Bluetooth s'est coupée." }); parler("Écran déconnecté"); planifierReconnexion();
}
function planifierReconnexion() {
  if (!voulu || !reglages().reconnexion || etatCourant.mode !== "aucun") return;
  if (!(reglages().ecran || reglages().adresseCore2 || reglages().core2Ip)) return;
  if (minuteurReco) clearTimeout(minuteurReco);
  essaisReco++; if (essaisReco > 8) { avis("Reconnexion automatique arrêtée. Touche l'état en haut pour réessayer."); return; }
  minuteurReco = setTimeout(() => { if (etatCourant.mode === "aucun" && !etatCourant.occupe) connecter({ silencieux: true }); }, Math.min(30000, 5000 * essaisReco));
}
export async function chercherEcrans(): Promise<ble.EcranTrouve[]> {
  if (etatCourant.mode === "core2") { maj({ message: "L'écran est tenu par le Core2 : touche « Prendre l'écran » pour le prendre en direct, ou « Rendre au Core2 » plus tard.", trouves: [] }); return []; }
  if (!ble.bleDisponible()) { maj({ message: "Le Bluetooth n'est pas disponible ici (version navigateur)." }); return []; }
  maj({ occupe: true, message: "Recherche des écrans…", trouves: [] });
  try {
    await ble.initialiser();
    if (!(await ble.bluetoothAllume())) await ble.demanderAllumer();
    const l = await ble.chercher(7000, (e) => maj({ trouves: [...etatCourant.trouves.filter((x) => x.id !== e.id), e] }));
    if (l.length) maj({ message: `${l.length} écran${l.length > 1 ? "s" : ""} trouvé${l.length > 1 ? "s" : ""}.` });
    else maj({ message: await diagnostic(), trouves: ble.derniereRecherche.autres.slice(0, 30) });
    return l;
  } catch (e) { maj({ message: "Recherche impossible : " + erreurTexte(e) }); return []; } finally { maj({ occupe: false }); }
}
/** Explique pourquoi rien n'a été trouvé, d'après ce que le téléphone a vu. */
async function diagnostic(): Promise<string> {
  const vus = ble.derniereRecherche.vus;
  if (vus === 0) {
    if (!(await ble.positionActive())) return "Le téléphone ne voit aucun appareil Bluetooth : la Position du téléphone est coupée. Touche « Activer la position », puis cherche à nouveau.";
    return "Le téléphone ne voit aucun appareil Bluetooth autour. Vérifie que l'application a l'accès « Appareils à proximité » et « Position » (réglages du téléphone > Applications > Écran LED > Autorisations), puis cherche à nouveau.";
  }
  return `Le téléphone voit ${vus} appareil${vus > 1 ? "s" : ""} Bluetooth, mais aucun ne porte le nom d'un écran LED. Ferme l'application d'origine de l'écran (elle le garde pour elle), débranche et rebranche l'écran, puis cherche à nouveau. Si ton écran a un autre nom, il est dans la liste ci-dessous : touche « Se connecter ».`;
}
export const activerPosition = () => ble.ouvrirReglagesPosition();
export async function oublierEcran() {
  if (etatCourant.mode === "bluetooth") await deconnecter();
  modifier({ ecran: null, core2Ip: "" }); core2.oublierHote(); majCore2({ trouve: false, hote: "", pris: "inconnu", connecte: false }); maj({ message: "Écran oublié. Touche « Connecter mon écran » pour en relier un." });
}
export const estConnecte = () => etatCourant.mode !== "aucun";

// ------------------------------------------------------------------ images
/** Demande l'affichage d'une image 32×32. La plus récente passe devant ; jamais deux fois la même image de suite. */
export function afficher(img: Rgb) {
  derniere = new Uint8ClampedArray(img); abonnesImage.forEach((f) => f(derniere));
  enAttente = derniere;
  if (!estConnecte()) { avis("Écran non relié : touche le bandeau en haut pour ouvrir la Connexion."); return; }
  lancerBoucle();
}
export const imageAffichee = () => derniere;
async function lancerBoucle() {
  if (boucle || envoiGif) return; boucle = true;
  try {
    while (enAttente && estConnecte()) {
      const img = enAttente; enAttente = null;
      const aEnvoyer = eclaircirSombres(img), emp = empreinte(aEnvoyer);
      if (emp === dernierEnvoye) continue; // identique : on ne renvoie pas
      try {
        const png = await encoderPng(aEnvoyer);
        if (etatCourant.mode === "bluetooth") await session!.envoyerPng(png); else await core2.envoyerPng(png);
        dernierEnvoye = emp; echecs = 0;
      } catch (e) {
        echecs++; if (!enAttente) enAttente = img;
        if (echecs >= 3) { echecs = 0; await perdreLien("Trois envois ont échoué : " + erreurTexte(e)); break; }
        avis("L'écran n'a pas confirmé l'image, nouvel essai…"); await new Promise((r) => setTimeout(r, 400));
      }
    }
  } finally { boucle = false; }
}
async function perdreLien(raison: string) {
  const etait = etatCourant.mode; await fermerLien(); maj({ message: raison });
  if (etait === "bluetooth") parler("Écran déconnecté"); planifierReconnexion();
}
export type ResultatGif = { ok: boolean; raison?: string };
/** Envoie une animation GIF que l'écran joue tout seul (Bluetooth direct seulement). En cas d'échec : raison claire, liaison remise en état. */
let chaineGif: Promise<unknown> = Promise.resolve();
export function jouerGif(gif: Uint8Array): Promise<ResultatGif> { const p = chaineGif.then(() => jouerGifSeul(gif)); chaineGif = p.catch(() => {}); return p; }
async function jouerGifSeul(gif: Uint8Array): Promise<ResultatGif> {
  if (etatCourant.mode === "core2") return { ok: false, raison: "par le Core2, seul le mode Direct existe" };
  if (etatCourant.mode !== "bluetooth" || !session) return { ok: false, raison: "écran non connecté en Bluetooth" };
  enAttente = null; envoiGif = true;
  try {
    while (boucle) await new Promise((r) => setTimeout(r, 40));
    await session!.envoyerGif(gif, 1, 10000); dernierEnvoye = ""; return { ok: true };
  } catch (e) {
    const raison = erreurTexte(e), cible = reglages().ecran;
    try { if (cible) { if (!(await ouvrirEcran(cible))) await fermerLien(); } else await fermerLien(); } catch { await fermerLien(); }
    return { ok: false, raison };
  } finally { envoiGif = false; if (enAttente) lancerBoucle(); }
}
export async function luminosite(n: number): Promise<boolean> {
  modifier({ luminosite: n });
  if (!estConnecte()) { avis("Écran non relié : touche le bandeau en haut pour ouvrir la Connexion."); return false; }
  try {
    if (etatCourant.mode === "bluetooth") await session!.luminosite(n); else await core2.commande({ lum: n });
    return true;
  } catch (e) { avis("Luminosité non confirmée : " + erreurTexte(e)); return false; }
}
/** Démarrage : si un écran ou un Core2 est mémorisé, on se reconnecte tout seul. */
export function demarrerLien(): Promise<boolean> {
  if (reglages().ecran || reglages().adresseCore2 || reglages().core2Ip) return connecter({ silencieux: true });
  return Promise.resolve(false);
}
