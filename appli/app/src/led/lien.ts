// Liaison avec l'écran, en cascade : Bluetooth direct, puis le Core2 par Wi-Fi. Gère la connexion, la reconnexion et l'envoi des images.
import { modifier, reglages } from "../reglages";
import { parler } from "../voix";
import * as ble from "./ble";
import * as core2 from "./core2";
import { Session } from "./session";
import { eclaircirSombres, empreinte, nouvelleImage } from "./image";
import { encoderPng, type Rgb } from "./png";
export type ModeLien = "bluetooth" | "core2" | "aucun";
export type EtatLien = { mode: ModeLien; nom: string; occupe: boolean; message: string; trouves: ble.EcranTrouve[] };
let etatCourant: EtatLien = { mode: "aucun", nom: "", occupe: false, message: "Écran non connecté.", trouves: [] };
const abonnes = new Set<(e: EtatLien) => void>(), abonnesImage = new Set<(i: Rgb) => void>(), abonnesAvis = new Set<(t: string) => void>();
const maj = (p: Partial<EtatLien>) => { etatCourant = { ...etatCourant, ...p }; abonnes.forEach((f) => f(etatCourant)); };
export const etat = () => etatCourant;
export const surEtat = (f: (e: EtatLien) => void) => { abonnes.add(f); f(etatCourant); return () => { abonnes.delete(f); }; };
export const surImage = (f: (i: Rgb) => void) => { abonnesImage.add(f); f(derniere); return () => { abonnesImage.delete(f); }; };
export const surAvis = (f: (t: string) => void) => { abonnesAvis.add(f); return () => { abonnesAvis.delete(f); }; };
const avis = (t: string) => abonnesAvis.forEach((f) => f(t));
export const libelle = (m: ModeLien) => (m === "bluetooth" ? "Bluetooth direct" : m === "core2" ? "Par le Core2" : "Déconnecté");

let session: Session | null = null, fermerBle: (() => Promise<void>) | null = null;
let derniere: Rgb = nouvelleImage(), enAttente: Rgb | null = null, dernierEnvoye = "", boucle = false, echecs = 0;
let envoiGif = false;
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
    maj({ mode: "bluetooth", nom: e.nom, message: "Connecté en Bluetooth direct.", trouves: etatCourant.trouves });
    return true;
  } catch (er) { await fermerLien(false); maj({ message: "Connexion Bluetooth impossible : " + erreurTexte(er) }); return false; }
}
async function essaiCore2(): Promise<boolean> {
  maj({ message: "Recherche du Core2 par Wi-Fi…" });
  try {
    const s = await core2.etat();
    dernierEnvoye = ""; echecs = 0; essaisReco = 0;
    maj({ mode: "core2", nom: "Core2" + (s.nom ? " (" + s.nom + ")" : ""), message: s.connecte === false ? "Core2 trouvé, mais il n'est pas relié à l'écran. Utilise « Chercher l'écran » dans Compagnon." : "Connecté par le Core2." });
    if (s.connecte === false) core2.commande({ chercher: true }).catch(() => {});
    return true;
  } catch (e) { maj({ message: "Core2 introuvable par Wi-Fi (" + erreurTexte(e) + "). Vérifie qu'il est allumé, sur le même Wi-Fi, ou saisis son adresse dans les Réglages." }); return false; }
}
/** Connecte l'écran en cascade selon le réglage « Liaison ». Retourne vrai si la liaison marche. */
export async function connecter(opt: { ecran?: ble.EcranTrouve; liaison?: "auto" | "bluetooth" | "core2"; silencieux?: boolean } = {}): Promise<boolean> {
  if (etatCourant.occupe) return false;
  const pref = opt.liaison ?? reglages().liaison; voulu = true; coupureVolontaire = false;
  maj({ occupe: true });
  let ok = false;
  try {
    if (pref !== "core2") ok = await essaiBle(opt.ecran);
    if (!ok && pref !== "bluetooth") { const m = etatCourant.message; ok = await essaiCore2(); if (!ok) maj({ message: m + " " + etatCourant.message }); }
  } catch (e) { maj({ message: "Connexion impossible : " + erreurTexte(e) }); }
  maj({ occupe: false });
  if (ok) { parler("Écran connecté"); if (enAttente) lancerBoucle(); }
  else { if (!opt.silencieux) parler("Connexion impossible"); planifierReconnexion(); }
  return ok;
}
async function fermerLien(vider = true) {
  const f = fermerBle; fermerBle = null; session = null; if (f) { try { await f(); } catch { /* rien */ } }
  if (vider) maj({ mode: "aucun", nom: "" });
}
export async function deconnecter() {
  voulu = false; coupureVolontaire = true; if (minuteurReco) clearTimeout(minuteurReco);
  await fermerLien(); maj({ message: "Écran déconnecté." }); parler("Écran déconnecté");
}
function surCoupure() {
  if (coupureVolontaire || etatCourant.mode !== "bluetooth") return;
  session = null; fermerBle = null; maj({ mode: "aucun", nom: "", message: "La liaison Bluetooth s'est coupée." }); parler("Écran déconnecté"); planifierReconnexion();
}
function planifierReconnexion() {
  if (!voulu || !reglages().reconnexion || etatCourant.mode !== "aucun") return;
  if (!(reglages().ecran || reglages().adresseCore2)) return;
  if (minuteurReco) clearTimeout(minuteurReco);
  essaisReco++; if (essaisReco > 8) { avis("Reconnexion automatique arrêtée. Touche l'état en haut pour réessayer."); return; }
  minuteurReco = setTimeout(() => { if (etatCourant.mode === "aucun" && !etatCourant.occupe) connecter({ silencieux: true }); }, Math.min(30000, 5000 * essaisReco));
}
export async function chercherEcrans(): Promise<ble.EcranTrouve[]> {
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
export function oublierEcran() { modifier({ ecran: null }); maj({ message: "Écran oublié." }); }
export const estConnecte = () => etatCourant.mode !== "aucun";

// ------------------------------------------------------------------ images
/** Demande l'affichage d'une image 32×32. La plus récente passe devant ; jamais deux fois la même image de suite. */
export function afficher(img: Rgb) {
  derniere = new Uint8ClampedArray(img); abonnesImage.forEach((f) => f(derniere));
  enAttente = derniere;
  if (!estConnecte()) { avis("Écran non connecté : touche l'état en haut pour le connecter."); return; }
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
  if (!estConnecte()) { avis("Écran non connecté : touche l'état en haut pour le connecter."); return false; }
  try {
    if (etatCourant.mode === "bluetooth") await session!.luminosite(n); else await core2.commande({ lum: n });
    return true;
  } catch (e) { avis("Luminosité non confirmée : " + erreurTexte(e)); return false; }
}
/** Démarrage : si un écran ou un Core2 est mémorisé, on se reconnecte tout seul. */
export function demarrerLien() {
  if (reglages().ecran || reglages().adresseCore2) connecter({ silencieux: true });
}
