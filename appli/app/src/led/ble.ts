// Bluetooth basse énergie du téléphone (module @capacitor-community/bluetooth-le, appelé par le pont de Capacitor).
import { appeler, ecouter, moduleDisponible } from "../natif";
import { UUID_ECRITURE, UUID_NOTIF, UUID_SERVICE, depuisHex, hex } from "./trame";
import type { Transport } from "./session";
const BLE = "BluetoothLe";
export type EcranTrouve = { id: string; nom: string; rssi?: number; probable?: boolean };
export const bleDisponible = () => moduleDisponible(BLE);
let pret = false;
const versionAndroid = () => Number(/Android (\d+)/.exec(navigator.userAgent)?.[1] ?? 0);
/** Demande les accès (une seule fois sur le téléphone). Android 11 et avant : la position est demandée aussi, c'est obligatoire pour chercher en Bluetooth. */
export async function initialiser(): Promise<void> {
  if (pret) return;
  // Position demandée aussi : sans elle, beaucoup de téléphones ne montrent aucun appareil pendant la recherche.
  try { await appeler(BLE, "initialize", { androidNeverForLocation: false }); }
  catch (e) { if (versionAndroid() >= 12) await appeler(BLE, "initialize", { androidNeverForLocation: true }); else throw e; }
  pret = true;
}
export async function bluetoothAllume(): Promise<boolean> {
  try { return !!(await appeler<{ value: boolean }>(BLE, "isEnabled")).value; } catch { return true; }
}
export async function demanderAllumer(): Promise<void> { try { await appeler(BLE, "requestEnable"); } catch { /* refusé */ } }
const estEcran = (n: string) => /^LED_BLE_/i.test(n);
/** Ressemble à un écran LED (autre nom possible selon la version de l'écran) ou annonce le service fa00 de l'écran. */
const probable = (n: string, uuids: string[]) => estEcran(n) || /led|pixel|bk.?light|ipix|matrix|bgl/i.test(n) || uuids.some((u) => u.toLowerCase().startsWith("0000fa00"));
type Resultat = { device?: { deviceId?: string; name?: string }; localName?: string; rssi?: number; uuids?: string[] };
/** Diagnostic de la dernière recherche : nombre d'appareils Bluetooth vus autour (même ceux qui ne sont pas des écrans). */
export const derniereRecherche = { vus: 0, autres: [] as EcranTrouve[] };
export async function positionActive(): Promise<boolean> { try { return !!(await appeler<{ value: boolean }>(BLE, "isLocationEnabled")).value; } catch { return true; } }
export async function ouvrirReglagesPosition(): Promise<void> { try { await appeler(BLE, "openLocationSettings"); } catch { /* indisponible */ } }
/** Cherche les écrans LED_BLE_* pendant `duree` ms (s'arrête plus tôt si `fin` répond vrai). */
export async function chercher(duree: number, surTrouve: (e: EcranTrouve) => void, fin?: (e: EcranTrouve) => boolean): Promise<EcranTrouve[]> {
  // après le premier écran trouvé, on laisse 2 secondes aux autres écrans éventuels, puis on arrête
  const vus = new Map<string, EcranTrouve>(); let stop: () => void = () => {};
  const termine = new Promise<void>((ok) => { stop = ok; });
  const tous = new Set<string>(); derniereRecherche.vus = 0; derniereRecherche.autres = [];
  const arret = await ecouter(BLE, "onScanResult", ((r: Resultat) => {
    const id = r.device?.deviceId, nom = r.localName || r.device?.name || "";
    if (!id) return;
    if (!tous.has(id)) { tous.add(id); derniereRecherche.vus = tous.size; }
    if (vus.has(id)) return;
    if (!probable(nom, r.uuids || [])) { if (nom && !derniereRecherche.autres.some((a) => a.id === id)) derniereRecherche.autres.push({ id, nom, rssi: r.rssi }); return; }
    const e = { id, nom: nom || "Écran sans nom", rssi: r.rssi, probable: true }; vus.set(id, e); surTrouve(e); if (fin?.(e)) stop(); else if (vus.size === 1) setTimeout(stop, 3000);
  }) as (d: never) => void);
  try {
    try { await appeler(BLE, "requestLEScan", { allowDuplicates: false, scanMode: 2 }); }
    catch { await appeler(BLE, "requestLEScan", { allowDuplicates: false }); }
    await Promise.race([termine, new Promise((ok) => setTimeout(ok, duree))]);
  } finally { try { await appeler(BLE, "stopLEScan"); } catch { /* déjà arrêtée */ } arret(); }
  return [...vus.values()];
}
type Service = { uuid: string; characteristics?: { uuid: string }[] };
/** Connexion à un écran : retourne le transport prêt (notifications abonnées, taille des morceaux connue). */
export async function ouvrir(id: string, surCoupure: () => void): Promise<{ transport: Transport; fermer: () => Promise<void> }> {
  const retraits: (() => void)[] = [];
  const fermer = async () => { retraits.splice(0).forEach((f) => { try { f(); } catch { /* rien */ } }); try { await appeler(BLE, "disconnect", { deviceId: id }); } catch { /* déjà coupé */ } };
  try {
    retraits.push(await ecouter(BLE, `disconnected|${id}`, (() => surCoupure()) as (d: never) => void));
    await appeler(BLE, "connect", { deviceId: id, timeout: 12000 });
    let service = UUID_SERVICE;
    try {
      const s = (await appeler<{ services: Service[] }>(BLE, "getServices", { deviceId: id })).services || [];
      const t = s.find((x) => (x.characteristics || []).some((c) => c.uuid.toLowerCase() === UUID_ECRITURE));
      if (t) service = t.uuid.toLowerCase();
      else if (s.length) throw new Error("cet appareil n'est pas un écran LED (pas de canal d'image fa02)");
    } catch (e) { if (e instanceof Error && e.message.startsWith("cet appareil")) throw e; /* sinon on garde le service connu */ }
    let morceau = 20;
    try { const m = (await appeler<{ value: number }>(BLE, "getMtu", { deviceId: id })).value; if (m && m > 23) morceau = Math.min(509, m - 3); } catch { /* MTU inconnue : 20 octets */ }
    let rappel: (p: Uint8Array) => void = () => {};
    retraits.push(await ecouter(BLE, `notification|${id}|${service}|${UUID_NOTIF}`, ((e: { value?: string }) => rappel(depuisHex(e?.value ?? ""))) as (d: never) => void));
    await appeler(BLE, "startNotifications", { deviceId: id, service, characteristic: UUID_NOTIF });
    const transport: Transport = {
      morceau: () => morceau,
      surNotification: (f) => { rappel = f; },
      ecrire: (d, avecReponse) => appeler(BLE, avecReponse ? "write" : "writeWithoutResponse", { deviceId: id, service, characteristic: UUID_ECRITURE, value: hex(d), timeout: 8000 }).then(() => {}),
    };
    return { transport, fermer };
  } catch (e) { await fermer(); throw e; }
}
