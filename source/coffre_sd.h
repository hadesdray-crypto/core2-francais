#pragma once
// coffre_sd.h (3.1.74) : LA CARTE SD GARDE LA MÉMOIRE LONGUE DU MONDE. Elle n'est jamais nécessaire pour jouer : sans elle, tout reste dans la mémoire interne.
//   /Core2/Monde/chronique.txt              toutes les lignes du journal, pour toujours (date | personnage | texte)
//   /Core2/Monde/Sauvegardes/AAAA-MM-JJ/    une copie du monde par jour (rafraîchie toutes les heures s'il a changé), avec resume.txt
// Tout se fait dans la boucle principale (la même tâche que l'écran : le bus de la carte est partagé avec lui), un fichier par tour de boucle.
// Inclus après carte_sd.h (sdc::monter), fondateurs.h (FD, fbN), histoire.h (jrN, PSL) et les fiches (FI).

namespace cofsd {

static uint32_t tSuivant = 0, tMontage = 0, tCopie = 0, serieCopiee = 0, serieDebut = 0, tailleMo = 0;
static bool demande = false, copieFaite = false;
static int etape = 0;                         // 0 repos, 1 copie des fichiers en cours
static std::vector<String> aCopier; static String dossier;
static uint32_t nbCopies = 0, nbFichiers = 0, nbErr = 0, chronOctets = 0;
static char derniere[20] = ""; static char erreurTxt[56] = "";

static bool libre() { return !sdc::joue && !lectureEnCours; }      // jamais pendant une musique : la carte est alors lue par l'autre cœur
static void panne(const char* quoi) { nbErr++; strncpy(erreurTxt, quoi, sizeof(erreurTxt) - 1); erreurTxt[sizeof(erreurTxt) - 1] = 0; etape = 0; aCopier.clear(); demande = false; SD.end(); sdc::monte = 0; tMontage = millis() | 1; }
static bool cartePrete() {
  if (sdc::monte == 1) return true;
  const uint32_t m = millis();
  if (!demande && tMontage && m - tMontage < 1800000UL) return false;      // carte absente : un essai toutes les 30 minutes seulement (un essai raté bloque environ une seconde)
  tMontage = m | 1; sdc::monte = -1; return sdc::monter();
}
static bool dateDuJour(char* b, size_t n, const char* format) { const time_t t = time(nullptr); if (t < 1700000000) return false; struct tm tv; localtime_r(&t, &tv); strftime(b, n, format, &tv); return true; }
static bool preparerDossiers() {
  static const char* const D[3] = {"/Core2", "/Core2/Monde", "/Core2/Monde/Sauvegardes"};
  for (const char* d : D) if (!SD.exists(d) && !SD.mkdir(d)) return false;
  if (!SD.exists("/Core2/Monde/LISEZ-MOI.txt")) {
    File f = SD.open("/Core2/Monde/LISEZ-MOI.txt", FILE_WRITE);
    if (f) { f.print("LE MONDE DU CORE2\n\nCe dossier est tenu par le Core2 lui-meme.\n\nchronique.txt : toutes les lignes du journal depuis le debut, pour toujours.\nSauvegardes : une copie du monde par jour (personnages, sacs, relations, Fondateurs, corbeaux).\n\nNe rien effacer ici : c'est la memoire longue du monde.\nSans la carte, le Core2 continue de vivre : tout est aussi dans sa memoire interne.\n"); f.close(); }
  }
  tailleMo = (uint32_t)(SD.cardSize() / 1048576ULL);
  char j[16]; if (!dateDuJour(j, sizeof(j), "%Y-%m-%d")) strcpy(j, "sans-date");
  dossier = String("/Core2/Monde/Sauvegardes/") + j;
  return SD.exists(dossier.c_str()) || SD.mkdir(dossier.c_str());
}
static bool copier(const char* de, const char* vers) {      // un fichier de la mémoire interne vers la carte
  File a = LittleFS.open(de, "r"); if (!a) return false;
  const size_t n = a.size(); uint8_t* b = (uint8_t*)malloc(n ? n : 1); if (!b) { a.close(); return false; }
  const bool lu = (a.read(b, n) == n); a.close(); bool fait = false;
  if (lu) { File s = SD.open(vers, FILE_WRITE); if (s) { fait = (s.write(b, n) == n); s.close(); } }
  free(b); return fait;
}
static bool envoyerChronique() {      // la chronique de la mémoire interne part à la suite de celle de la carte, puis s'efface de la mémoire interne
  cof::chroniqueVider();
  static const char* const SRC[2] = {"/chronique.1", "/chronique.txt"};      // la plus ancienne d'abord
  for (const char* s : SRC) {
    if (!LittleFS.exists(s)) continue;
    File a = LittleFS.open(s, "r"); if (!a) continue;
    const size_t n = a.size(); if (!n) { a.close(); LittleFS.remove(s); continue; }
    File c = SD.open("/Core2/Monde/chronique.txt", FILE_APPEND); if (!c) { a.close(); return false; }
    uint8_t t[256]; size_t fait = 0; bool bon = true;
    while (fait < n) { const size_t lu = a.read(t, min((size_t)(n - fait), sizeof(t))); if (!lu || c.write(t, lu) != lu) { bon = false; break; } fait += lu; }
    c.close(); a.close(); if (!bon) return false;
    LittleFS.remove(s); chronOctets += (uint32_t)fait;
  }
  return true;
}
static void lister() {      // les blocs courants du coffre (pas les versions d'avant ni les fichiers provisoires)
  aCopier.clear(); File r = LittleFS.open("/"); if (!r) return;
  for (File e = r.openNextFile(); e; e = r.openNextFile()) { String n = e.name(); e.close(); if (n.startsWith("/")) n = n.substring(1); if (n.endsWith(".bin")) aCopier.push_back(n); }
  r.close();
}
static void ecrireResume() {
  File f = SD.open((dossier + "/resume.txt").c_str(), FILE_WRITE); if (!f) return;
  f.printf("Core2 francais, programme %s\nCopie du monde du %s\n\n", VERSION_PROGRAMME, derniere);
  for (int i = 0; i < NB_PERSOS; i++) { const Perso& q = (i == R.perso) ? P : PSL[i]; f.printf("%s : %lu minutes de vie\n", FI[i].nom, (unsigned long)q.ageMin); }
  f.printf("\nFondateurs : civilisation %d, age %d sur 9, population %d, %d batiments\n", (int)FD.civ, (int)FD.age, (int)FD.pop, fbN);
  f.printf("Journal : %d lignes en memoire ; tout l'historique est dans /Core2/Monde/chronique.txt\n", jrN);
  f.print("\nLes fichiers .bin de ce dossier sont les blocs du coffre (journal, relations, sacs, Fondateurs, fiches...).\n");
  f.close();
}

// 3.1.75 : la carte est refermée après usage (3 Ko de mémoire rapide rendus), sauf si la page Carte SD est ouverte ou qu'une musique joue
static void ranger() { if (sdc::monte == 1 && page != 44 && page != 50 && libre()) { SD.end(); sdc::monte = -1; tMontage = 0; } }

// appelée à chaque tour de la boucle principale
static void tick() {
  if (!cof::ok) return;
  const uint32_t m = millis();
  if (etape == 0) sdc::quitterFichiers();      // 3.1.76 : la page Fichiers vient d'être quittée : la carte est refermée
  if (etape == 1) {      // copie en cours : un fichier par tour
    if (!libre()) return;
    if (!aCopier.empty()) {
      const String n = aCopier.back(); aCopier.pop_back();
      if (!copier((String("/") + n).c_str(), (dossier + "/" + n).c_str())) { panne("copie impossible sur la carte"); return; }
      nbFichiers++; return;
    }
    if (!dateDuJour(derniere, sizeof(derniere), "%d/%m/%Y %H:%M")) strcpy(derniere, "sans date");
    ecrireResume(); serieCopiee = serieDebut; tCopie = m | 1; copieFaite = true; nbCopies++; etape = 0; demande = false; erreurTxt[0] = 0;
    ranger(); return;
  }
  if (!demande) { if (m < 90000UL || (int32_t)(m - tSuivant) < 0) return; }      // on laisse le démarrage se terminer, puis un coup d'œil par minute
  tSuivant = m + 60000UL;
  if (!libre()) return;
  const bool due = demande || !copieFaite || (cof::serie != serieCopiee && m - tCopie > 3600000UL);      // au démarrage, puis une fois par heure si le monde a changé
  if (!due) return;
  if (!cartePrete()) { demande = false; return; }
  if (!preparerDossiers()) { panne("dossier impossible sur la carte"); return; }
  if (!envoyerChronique()) { panne("chronique impossible sur la carte"); return; }      // la chronique part avec la copie
  serieDebut = cof::serie; lister(); etape = 1;
}

// état du coffre pour la page web et les essais : /api/coffre  (?archiver=1 : copie sur la carte tout de suite)
static String api() {
  JsonDocument d;
  d["version"] = VERSION_PROGRAMME;
  d["interne"]["ok"] = cof::ok;
  if (cof::ok) { d["interne"]["total"] = (uint32_t)LittleFS.totalBytes(); d["interne"]["utilise"] = (uint32_t)LittleFS.usedBytes(); }
  d["interne"]["ecritures"] = cof::nbEcr; d["interne"]["octetsEcrits"] = cof::octEcr; d["interne"]["erreurs"] = cof::nbErr; d["interne"]["derniereErreur"] = cof::derniereErreur;
  d["interne"]["reprisDesReglages"] = cof::nbRepris; d["interne"]["serie"] = cof::serie;
  JsonArray b = d["blocs"].to<JsonArray>();
  if (cof::ok) { File r = LittleFS.open("/"); if (r) { for (File e = r.openNextFile(); e; e = r.openNextFile()) { JsonObject o = b.add<JsonObject>(); o["nom"] = String(e.name()); o["taille"] = (uint32_t)e.size(); e.close(); } r.close(); } }
  nvs_stats_t st;
  if (nvs_get_stats(NULL, &st) == ESP_OK) { d["reglages"]["utilise"] = (uint32_t)st.used_entries; d["reglages"]["libre"] = (uint32_t)st.free_entries; d["reglages"]["total"] = (uint32_t)st.total_entries; }
  d["chronique"]["lignesDepuisDemarrage"] = cof::chronLignes; d["chronique"]["enAttente"] = (uint32_t)cof::chronAttente.length(); d["chronique"]["octetsEnvoyesSurCarte"] = chronOctets;
  d["carteSd"]["ouverte"] = (sdc::monte == 1); d["carteSd"]["tailleMo"] = tailleMo;
  d["carteSd"]["copies"] = nbCopies; d["carteSd"]["fichiersCopies"] = nbFichiers; d["carteSd"]["derniereCopie"] = derniere; d["carteSd"]["dossier"] = dossier;
  d["carteSd"]["erreurs"] = nbErr; d["carteSd"]["derniereErreur"] = erreurTxt; d["carteSd"]["copieEnCours"] = (etape == 1); d["carteSd"]["copieDemandee"] = demande;
  d["memoireLibre"] = ESP.getFreeHeap(); d["blocInterne"] = grosBloc();
  String r; serializeJson(d, r); return r;
}

}      // namespace cofsd
