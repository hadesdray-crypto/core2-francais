// Test hors appareil : fabrique avec le code du Core2 (ecran_led.h) la trame d'une image 32x32.
// Entrée : 3072 octets RVB sur l'entrée standard. Argument 1 : 1 PNG compressé, 0 PNG non compressé. Argument 2 : emplacement (101 par défaut).
// Sortie : la trame complète (octets exacts envoyés à l'écran). Argument 1 = "brute" : trame brute go-ipxl.
#define LED_HOTE
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <cmath>
#include <algorithm>
#include "../source/ecran_led.h"
int main(int argc, char** argv) {
  static uint8_t rvb[3072], png[LED_PNG_TAILLE], trav[LED_PNG_TRAVAIL], tr[LED_PNG_TAILLE + 20];
  if (fread(rvb, 1, 3072, stdin) != 3072) return 1;
  if (argc > 1 && !strcmp(argv[1], "brute")) { fwrite(tr, 1, led::trameBrute(rvb, tr, argc > 2 ? (uint32_t)atoi(argv[2]) : 1024u), stdout); return 0; }
  const int comp = argc > 1 ? atoi(argv[1]) : 1; const int empl = argc > 2 ? atoi(argv[2]) : 0x65;
  const size_t n = led::pngDepuis(rvb, png, comp != 0, trav);
  fwrite(tr, 1, led::trameDepuis(png, n, tr, (uint8_t)empl), stdout);
  return 0;
}
