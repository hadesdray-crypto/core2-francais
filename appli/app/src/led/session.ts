// Dialogue avec l'écran par-dessus un « transport » (le Bluetooth du téléphone, ou un faux en test) : poignée de main, images, luminosité.
import { POIGNEE_1, POIGNEE_2, commandeLuminosite, commandeListe, construireTrame, construireTrameGif, decouper, estAccuse1, estAccuse2, estAccuseGif, estAccuseImage, estAccuseListe, estAccuseLuminosite } from "./trame";
export interface Transport {
  ecrire(donnees: Uint8Array, avecReponse: boolean): Promise<void>;
  /** Taille maximale d'un morceau (MTU - 3, au moins 20). */
  morceau(): number;
  surNotification(rappel: (p: Uint8Array) => void): void;
}
const pause = (ms: number) => new Promise<void>((r) => setTimeout(r, ms));
export class Session {
  amorce = false; taille: [number, number] = [32, 32];
  private attentes = new Map<string, () => void>();
  private recus = new Set<string>();
  constructor(private t: Transport, private delaiAccuse = 5000, private ecart = 20, private pauseEtape = 200) { t.surNotification((p) => this.notif(p)); }
  private notif(p: Uint8Array) {
    let k = "";
    if (estAccuse1(p)) { k = "1"; this.taille = p[0] === 0x0b ? [64, 16] : [32, 32]; }
    else if (estAccuse2(p)) k = "2"; else if (estAccuseImage(p)) k = "image"; else if (estAccuseGif(p)) k = "gif"; else if (estAccuseListe(p)) k = "liste"; else if (estAccuseLuminosite(p)) k = "lum";
    if (!k) return;
    this.recus.add(k); this.attentes.get(k)?.();
  }
  /** À appeler AVANT d'écrire, pour ne pas rater une réponse très rapide. */
  private prevoir(k: string) {
    this.recus.delete(k);
    return (ms: number) => new Promise<boolean>((ok) => {
      if (this.recus.has(k)) return ok(true);
      const t = setTimeout(() => { this.attentes.delete(k); ok(false); }, ms);
      this.attentes.set(k, () => { clearTimeout(t); this.attentes.delete(k); ok(true); });
    });
  }
  async poigneeDeMain() {
    this.amorce = false;
    const a = this.prevoir("1"); await this.t.ecrire(POIGNEE_1, false);
    if (!(await a(this.delaiAccuse))) throw new Error("L'écran ne répond pas à la connexion");
    await pause(this.pauseEtape);
    const b = this.prevoir("2"); await this.t.ecrire(POIGNEE_2, false);
    await b(this.delaiAccuse); // certains écrans ne répondent pas à cette étape : on continue
    await pause(this.pauseEtape); this.amorce = true;
  }
  private async ecrireMorceaux(trame: Uint8Array, avecReponse: boolean) {
    const m = decouper(trame, this.t.morceau());
    for (let i = 0; i < m.length; i++) { await this.t.ecrire(m[i], avecReponse); if (!avecReponse && i < m.length - 1) await pause(this.ecart); }
  }
  /** Envoie une image PNG 32×32. 1er essai : écritures sans réponse ; 2e essai : nouvelle poignée de main puis écritures avec réponse. */
  async envoyerPng(png: Uint8Array): Promise<void> {
    const trame = construireTrame(png);
    for (let essai = 0; essai < 2; essai++) {
      try {
        if (!this.amorce || essai > 0) await this.poigneeDeMain();
        const ack = this.prevoir("image");
        await this.ecrireMorceaux(trame, essai === 1);
        if (await ack(this.delaiAccuse)) { await pause(this.pauseEtape); return; }
      } catch (e) { if (essai === 1) throw e; }
    }
    throw new Error("L'écran n'a pas confirmé l'image");
  }
  /** Range une animation GIF dans l'écran (emplacement 1) et lui demande de la jouer. Réponse attendue : 05 00 03 00 03 (délai plus long : le GIF est plus gros). */
  async envoyerGif(gif: Uint8Array, emplacement = 1, delaiGif = 10000): Promise<void> {
    if (!this.amorce) await this.poigneeDeMain();
    const liste = this.prevoir("liste"); await this.t.ecrire(commandeListe([emplacement]), false);
    await liste(this.delaiAccuse); // la confirmation de la liste est facultative
    await pause(this.pauseEtape);
    const ack = this.prevoir("gif"); await this.ecrireMorceaux(construireTrameGif(gif, emplacement), false);
    if (!(await ack(delaiGif))) { this.amorce = false; throw new Error("L'écran n'a pas confirmé l'animation fluide"); }
    await pause(this.pauseEtape);
  }
  async luminosite(n: number): Promise<void> {
    if (!this.amorce) await this.poigneeDeMain();
    const ack = this.prevoir("lum");
    await this.t.ecrire(commandeLuminosite(n), false);
    if (!(await ack(this.delaiAccuse))) throw new Error("L'écran n'a pas confirmé la luminosité");
    await pause(this.pauseEtape);
  }
}
