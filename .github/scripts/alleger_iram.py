# Fait de la place dans l'IRAM (mémoire d'instructions rapide, 128 Ko) pour le Bluetooth :
# les fonctions de la bibliothèque C qui servent seulement au programme normal (dates, fichiers, conversions) passent en mémoire flash.
# Les fonctions de copie et de chaînes (memcpy, strlen...) restent en IRAM : elles peuvent être appelées pendant les accès à la flash.
import glob, os, re, sys
bases = glob.glob(os.path.expanduser('~/.arduino15/packages/esp32/tools/esp32-arduino-libs/*/esp32/ld/sections.ld'))
if not bases: print('sections.ld introuvable'); sys.exit(1)
DEPLACER = set('''asctime asctime_r atoi atol creat ctime ctime_r fclose fflush findfp fputwc fvwrite fwalk fwrite getenv_r gettzinfo gmtime gmtime_r
itoa labs lcltime lcltime_r ldiv div makebuf mktime month_lengths quorem rand rand_r refill rshift sbrk sccl srand stdio strcasecmp strcasestr
strcoll strdup strdup_r strftime strlcat strlcpy strlwr strncasecmp strndup strndup_r strptime strsep strtok_r strtol strtoul strupr
sysclose sysopen sysread syssbrk system systimes syswrite time timelocal tzcalc_limits tzlock tzset tzset_r tzvars open close read isatty abs'''.split())
for p in bases:
    out = []; n = 0
    for l in open(p).read().split('\n'):
        m = re.match(r'^\s*\*libc\.a:libc_a-(\w+)\.\*\(\.literal \.literal\.\* \.text \.text\.\*\)\s*$', l)
        if m and m.group(1) in DEPLACER: n += 1; continue
        out.append(l)
    open(p, 'w').write('\n'.join(out)); print(p, 'regles retirees :', n)
