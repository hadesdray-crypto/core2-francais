# Résumé de la place prise dans l'IRAM (diagnostic de l'éditeur de liens) : lit la carte /tmp/carte.map
import re, collections
t = open('/tmp/carte.map', errors='ignore').read().split('\n')
tot = collections.Counter(); inside = False
for l in t:
    if re.match(r'^\.iram0\.text\s', l): inside = True; continue
    if inside and re.match(r'^\.\S', l): inside = False
    if not inside: continue
    m = re.match(r'^ (\.\S+)?\s+0x[0-9a-f]+\s+(0x[0-9a-f]+)\s+(\S.*)$', l)
    if m: tot[m.group(3).split('/')[-1][:60]] += int(m.group(2), 16)
print('IRAM par origine (octets) :')
for k, v in tot.most_common(90): print(v, k)
print('total', sum(tot.values()))
