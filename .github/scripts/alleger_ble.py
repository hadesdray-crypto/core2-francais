# Allège NimBLE : hôte Bluetooth en PSRAM, une seule connexion, ni serveur ni annonce (le Core2 est seulement client de l'écran LED).
import glob, os, sys
fs = glob.glob(os.path.expanduser('~/Arduino/libraries/NimBLE-Arduino/src/nimconfig.h'))
if not fs: print('nimconfig.h introuvable'); sys.exit(1)
add = '\n'.join(['#define MYNEWT_VAL_NIMBLE_MEM_ALLOC_MODE_EXTERNAL 1', '#define MYNEWT_VAL_BLE_MAX_CONNECTIONS 1', '#define MYNEWT_VAL_BLE_ROLE_PERIPHERAL 0', '#define MYNEWT_VAL_BLE_ROLE_BROADCASTER 0']) + '\n'
p = fs[0]; s = open(p).read(); k = s.index('#define NIMCONFIG_H') + len('#define NIMCONFIG_H')
open(p, 'w').write(s[:k] + '\n' + add + s[k:]); print(p, 'modifie'); print(open(p).read()[:400])
