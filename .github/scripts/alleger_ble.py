# Allège NimBLE : une seule connexion (le Core2 est seulement client de l'écran LED).
import glob, os, sys
fs = glob.glob(os.path.expanduser('~/Arduino/libraries/NimBLE-Arduino/src/nimconfig.h'))
if not fs: print('nimconfig.h introuvable'); sys.exit(1)
p = fs[0]; s = open(p).read(); a = '// #define CONFIG_BT_NIMBLE_MAX_CONNECTIONS 3'
if a not in s: print('ligne MAX_CONNECTIONS introuvable : rien change'); sys.exit(0)
open(p, 'w').write(s.replace(a, '#define CONFIG_BT_NIMBLE_MAX_CONNECTIONS 1')); print(p, ': une seule connexion Bluetooth')
