#!/usr/bin/env python3
"""Essai hors matériel du chemin de mise à jour du Core2 (3.1.70).

Refait, sur un ordinateur, ce que fait le programme du Core2 (telechargerMaj dans core2_francais.ino), contre la vraie adresse :
  1. lit version.json (adresse unique avec ?t=, lecture par morceaux, filtre des seules clés utiles) ;
  2. contrôle l'adresse du programme, l'empreinte et la taille annoncées ;
  3. télécharge le .bin par morceaux de 4096 octets, avec coupures simulées de la connexion et reprise par l'en-tête Range ;
  4. refuse un fichier dont l'en-tête n'est pas celui d'un programme ESP32 (mêmes octets contrôlés que M11) ;
  5. écrit dans une fausse partition par secteurs de 4096 octets (comme Update : les 16 premiers octets sont gardés de côté), puis relit et compare l'empreinte ;
  6. compare la taille à la partition d'application de la table utilisée par la compilation (default_16MB : 0x640000 octets).

Usage : essai_maj.py [--canal corbeau|main] [--coupures N] [--partition OCTETS]
Code de sortie : 0 tout est bon, 1 un contrôle a échoué.
Limite : c'est une réécriture fidèle de la logique, pas le programme du Core2 lui-même : la mémoire, le Wi-Fi et la flash réels ne sont pas essayés.
"""
import argparse, hashlib, json, random, sys, time, urllib.request

DEBUT_BIN = "https://raw.githubusercontent.com/hadesdray-crypto/core2-francais/"
TAILLE_BIN_MAX = 6553600
SECTEUR = 4096


class Compte(urllib.request.HTTPRedirectHandler):
    nb = 0

    def redirect_request(self, *a, **k):
        Compte.nb += 1
        return super().redirect_request(*a, **k)


ouvreur = urllib.request.build_opener(Compte())


def demander(url, debut=0):
    en_tetes = {"User-Agent": "core2-essai", "Accept-Encoding": "identity"}      # le Core2 n'accepte aucune compression
    if debut:
        en_tetes["Range"] = "bytes=%d-" % debut
    return ouvreur.open(urllib.request.Request(url, headers=en_tetes), timeout=30)


def empreinte_valide(s):
    return len(s) == 64 and all(c in "0123456789abcdefABCDEF" for c in s)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--canal", default="corbeau")
    ap.add_argument("--coupures", type=int, default=3)
    ap.add_argument("--partition", type=int, default=TAILLE_BIN_MAX)
    ap.add_argument("--attendre", type=int, default=0, help="secondes à attendre si la version publiée n'est pas encore celle attendue")
    ap.add_argument("--version", default="")
    a = ap.parse_args()
    ok = True

    def verif(nom, bon, detail=""):
        nonlocal ok
        print(("  OK    " if bon else "  ECHEC ") + nom + (" : " + detail if detail else ""))
        ok = ok and bon
        return bon

    url_json = DEBUT_BIN + a.canal + "/version.json?t=" + str(int(time.time() * 1000))
    print("1. version.json :", url_json)
    fin = time.time() + a.attendre
    while True:
        r = demander(url_json)
        corps = r.read()
        taille_ann = int(r.headers.get("Content-Length", "-1"))
        doc = json.loads(corps)
        if not a.version or doc.get("version") == a.version or time.time() > fin:
            break
        print("   version publiée %s, j'attends %s..." % (doc.get("version"), a.version)); time.sleep(20)
        url_json = DEBUT_BIN + a.canal + "/version.json?t=" + str(int(time.time() * 1000))
    verif("statut 200 et Content-Length présent", r.status == 200 and taille_ann > 0, "%d octets" % taille_ann)
    verif("lu en entier", len(corps) == taille_ann, "%d/%d" % (len(corps), taille_ann))
    v, b, sha, size = doc.get("version", ""), doc.get("bin", ""), doc.get("sha256", "").lower(), int(doc.get("size", 0))
    verif("version, bin, sha256, size présents", bool(v and b and sha and size), "version %s" % v)
    verif("adresse du programme commence par le dépôt autorisé", b.startswith(DEBUT_BIN))
    verif("empreinte valide (64 caractères hexadécimaux)", empreinte_valide(sha))
    verif("taille annoncée plausible (1 000 000 à %d)" % TAILLE_BIN_MAX, 1000000 <= size <= TAILLE_BIN_MAX, "%d" % size)

    print("2. téléchargement du programme :", b)
    Compte.nb = 0
    h = hashlib.sha256()
    donnees = bytearray(); fait = 0; total = size; coupures = 0
    points = sorted(random.sample(range(100000, max(200000, total - 100000)), a.coupures)) if a.coupures else []
    tentative = 0
    while fait < total and tentative < 8:
        tentative += 1
        r = demander(b, fait)
        if fait == 0:
            verif("statut 200", r.status == 200, str(r.status))
            restant = int(r.headers.get("Content-Length", "-1"))
            verif("taille reçue = taille annoncée (M7, M8)", restant == total, "%d" % restant)
            verif("pas de compression (Content-Encoding absent)", not r.headers.get("Content-Encoding"))
            premiers = r.read(40)
            e = premiers
            entete = (e[0] == 0xE9 and e[12] == 0 and e[13] == 0 and 1 <= e[1] <= 16 and e[32:36] == bytes([0x32, 0x54, 0xCD, 0xAB]))
            verif("en-tête de programme ESP32 (M11)", entete)
            h.update(premiers); donnees += premiers; fait = 40
        else:
            verif("reprise : statut 206 (M6)", r.status == 206, str(r.status))
            restant = int(r.headers.get("Content-Length", "-1"))
            verif("reprise : taille restante cohérente (M9)", restant == total - fait, "%d" % restant)
        while fait < total:
            n = min(SECTEUR, total - fait)
            morceau = r.read(n)
            if not morceau:
                break
            h.update(morceau); donnees += morceau; fait += len(morceau)
            if points and fait >= points[0]:      # coupure simulée
                points.pop(0); coupures += 1; r.close(); print("   coupure simulée à %d octets (%d %%), reprise..." % (fait, 100 * fait // total)); break
    verif("fichier complet", fait == total, "%d/%d octets, %d coupures reprises, %d redirections" % (fait, total, coupures, Compte.nb))
    verif("empreinte reçue = empreinte publiée", h.hexdigest() == sha, h.hexdigest()[:16] + "... / " + sha[:16] + "...")
    verif("aucune redirection (adresse directe)", Compte.nb == 0, "%d" % Compte.nb)

    print("3. écriture simulée dans la partition et relecture (comme Update)")
    part = bytearray(b"\xff" * a.partition)
    prem = bytes(donnees[:16])
    for off in range(0, total, SECTEUR):
        bloc = donnees[off:off + SECTEUR]
        if off == 0:
            part[16:len(bloc)] = bloc[16:]      # les 16 premiers octets sont gardés de côté
        else:
            part[off:off + len(bloc)] = bloc
    verif("avant la fin, la partition n'est pas démarrable (octet 0 = 0xFF)", part[0] == 0xFF)
    h2 = hashlib.sha256(prem); h2.update(bytes(part[16:total]))
    verif("relecture : empreinte identique avant de basculer", h2.hexdigest() == sha)
    part[0:16] = prem
    verif("après la fin, l'octet 0 vaut 0xE9", part[0] == 0xE9)

    print("4. place dans la partition d'application")
    verif("le programme tient dans la partition", total <= a.partition,
          "%d octets sur %d (%.1f %%), reste %d octets" % (total, a.partition, 100.0 * total / a.partition, a.partition - total))
    print("\nRESULTAT :", "TOUT EST BON" if ok else "ECHEC")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
