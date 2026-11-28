# Écran LED — spécification commune (Core2, PC, appli)

Écran : B.K.Light ACT1026 (Action), 32×32 RGB, Bluetooth basse énergie, nom annoncé `LED_BLE_xxxxxxxx`.
Sources de référence (licence MIT) : /home/claude/ext/Bk-Light-AppBypass/bk_light/display_session.py
et /home/claude/ext/ha-bk-light-panel/custom_components/bk_light_panel/protocol.py (+ panel.py, render.py, gfx.py, font7.py, icons.py).

## 1. Protocole Bluetooth de l'écran
- Service : chercher la caractéristique d'écriture `0000fa02-0000-1000-8000-00805f9b34fb`, notifications `0000fa03-0000-1000-8000-00805f9b34fb` (service `0000fa00-…`).
- Après connexion : demander MTU 512, s'abonner aux notifications.
- Poignée de main (une fois par connexion) :
  1. écrire `08 00 01 80 0E 06 32 00` (sans réponse) → attendre notif commençant par `0C 00 01 80` (32×32) ou `0B 00 01 80` (64×16), 5 s max ;
  2. pause 200 ms ; écrire `04 00 05 80` → attendre notif `08 00 05 80 …` (facultatif : si rien en 5 s, continuer) ; pause 200 ms.
- Image : PNG 32×32 RGB. Trame = `len(png)+15` (2 octets petit-boutiste) | `02` | `00 00` | `len(png)` (4 octets LE) | CRC-32 du PNG (4 octets LE, même CRC que zlib/binascii.crc32) | `00` | `65` | PNG.
  Découper la trame en morceaux de (MTU−3) octets max (509 si MTU 512 ; 20 au pire), écrire chaque morceau SANS réponse avec 20 ms d'écart, puis attendre la notif `05 00 02 00 03` (5 s). Si pas de confirmation : refaire la poignée de main et renvoyer une fois ; 3 échecs → déconnexion/reconnexion.
  Variante de secours (si l'écran rate des images) : morceaux écrits AVEC réponse.
- Luminosité : `05 00 04 80 NN` (NN = 0..100), confirmée par `05 00 04 80 01`.
- Animation GIF gardée dans l'écran : trame type `03`, mode `02`, emplacement 1..n ; liste de lecture : `len(2 LE) 08 80 nb(2 LE) emplacements…`. (Facultatif.)
- Ne JAMAIS envoyer `05 00 00 01 00` (fait clignoter les animations de l'appli d'origine).
- Chaque image envoyée fait redessiner l'écran : ne pas renvoyer une image identique ; horloge = une image par minute ; animations ≤ 2 images/s.
- Pixels très sombres non allumés par l'écran : éviter les couleurs < ~20 % de luminosité.

## 2. Liaison USB série (PC → Core2), 115200 bauds, lignes texte terminées par `\n`
Le Core2 écrit aussi d'autres lignes de trace : le PC ne lit que les lignes qui commencent par `LED `.
Commandes envoyées par le PC (une par ligne) :
- `LED?` → réponse `LED ETAT {json}` (voir §4).
- `LED PNG <base64>` → affiche ce PNG 32×32 (le Core2 l'emballe et l'envoie). Réponse `LED OK` ou `LED ERREUR <message>`.
- `LED RGB <base64>` → 3072 octets RGB bruts 32×32 (ligne par ligne) ; le Core2 fabrique le PNG. Réponse idem.
- `LED TEXTE <couleur RRGGBB> <texte>` → texte défilant fait par le Core2.
- `LED MODE <horloge|meteo|compagnon|texte|image|eteint>`.
- `LED LUM <0..100>`.
- `LED CHERCHER` → recherche/reconnexion de l'écran.
Le Core2 répond à chaque commande par une ligne `LED OK …` ou `LED ERREUR …`.
Base64 standard (RFC 4648, avec `=`). Ligne max 8 Ko.

## 3. Liaison Wi-Fi (téléphone/PC → Core2), serveur web du Core2, port 80, adresse `core2-francais.local` ou son IP, CORS ouvert
- `GET /api/led/etat` → JSON §4.
- `POST /api/led/png` corps = PNG brut (Content-Type image/png) OU texte base64 → `{"ok":true}` / `{"ok":false,"erreur":"…"}`.
- `POST /api/led/rgb` corps = base64 de 3072 octets RGB.
- `GET /api/led/cmd?mode=…&texte=…&couleur=RRGGBB&lum=0..100&chercher=1` (paramètres facultatifs, combinables).
- `OPTIONS` sur ces chemins → 204 avec en-têtes CORS.

## 4. JSON d'état
`{"connecte":true,"nom":"LED_BLE_1A2B3C4D","adresse":"aa:bb:…","taille":"32x32","mode":"horloge","lum":80,"images":123,"erreurs":0,"version":"1"}`

## 5. Règles communes
Tout en français, sans emoji, boutons étiquetés, explications courtes. Rien de personnel écrit dans le code.
