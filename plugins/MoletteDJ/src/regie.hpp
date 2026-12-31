// Molette DJ, by White Ritual (Ricardo Gomes) - https://www.whiteritual.fr/ - MIT licence
// Régie de Molette DJ pour la MPC : paramètres, gestes, pads, chargement, écran. Sans dépendance au SDK.
//   audio()    fil audio : applique les ordres en attente, rend le son. Aucune allocation, aucun verrou.
//   tic()      fil « régie », toutes les 10 ms : molettes tactiles, listes, textes, écran
//   charge(d)  un fil par platine : lit et analyse le morceau demandé
//   scruter()  fil « bibliothèque » : lit les disques
#pragma once
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include "analyse.hpp"
#include "biblio.hpp"
#include "decode.hpp"
#include "demo.hpp"
#include "moteur.hpp"
#include "pads.hpp"
namespace mdj {
typedef std::lock_guard<std::mutex> Garde;
// Deux langues : l'anglais par défaut, le français si Content/langue.txt dit « fr »
inline std::string trad(const std::string& f) {
  static const std::unordered_map<std::string, const char*> D = {{"Salle","Master"},{"Casque mix","Cue mix"},{"Casque","Headphones"},{"Commande","Command"},{"Liste","List"},{"Charger","Load"},{"Morceaux","Tracks"},{"Dossiers","Folders"},{"Tri","Sort"},{"Effacer","Clear"},{"Bague","Wheel mode"},{"Plage tempo","Tempo range"},{"Courbe","Curve"},{"Sortie","Output"},{"Lumière pads","Pad lights"},{"Banque","Bank"},{"Aigus","High"},{"Médiums","Mid"},{"Graves","Low"},{"Filtre","Filter"},{"Effet","Effect"},{"Note fixe","Key lock"},{"Calé","Quantize"},{"Glisse","Slip"},{"Neutre","Neutral"},{"Coupé","Off"},{"Oui","Yes"},{"Non","No"},{"Titre","Title"},{"Artiste","Artist"},{"Tonalité","Key"},
    {"Morceau illisible","This file can't be read"},{"Mémoire pleine","Not enough memory"},{"Morceau long : 12 premières minutes","Long track: first 12 minutes loaded"},{"Démonstration","Demo"},{"Lecture","Play"},{"Boucle","Loop"},{"Boucle 4","Loop 4"},{"Boucle ÷2","Loop ÷2"},{"Boucle ×2","Loop ×2"},{"−4 temps","−4 beats"},{"+4 temps","+4 beats"},{"Roulé","Roll"},{"Repère","Cue"},{"Écho","Echo"},{"Cathédrale","Cathedral"},{"Étouffe","Muffle"},{"Allège","Thin out"},{"Hachoir","Chopper"},{"Frein","Brake"},{"Montée","Riser"},{"Lecture des disques…","Reading the drives…"},{"Tous les morceaux","All tracks"},{"Compatibles","Good matches"},{"Rien de compatible parmi les morceaux déjà analysés","No match among the analysed tracks"},{"Choisis un morceau dans MORCEAUX","Pick a track on the TRACKS page"},{"Analyse en cours…","Analysing…"},{"Position","Position"},{"Artiste inconnu","Unknown artist"},{"Une platine joue : appuie encore pour remplacer","A deck is playing: press again to replace it"}};
  if (!mol::EN()) return f; auto i = D.find(f); return i == D.end() ? f : i->second;
}
enum { REEL, PAS, OUI };
struct Desc { std::string id, nom; int genre, n; float def; bool autom; };
constexpr int COL = 64, LIG = 8, SRC = 8, HAUT = 25, TPAS = 500; // 64 colonnes = 16 temps ; 8 lignes de morceaux ; 25 hauteurs par teinte
// réglages, puis témoins, puis textes. Le paramètre 0 ne fait rien : la MPC le secoue à chaque STOP.
enum G { LIB, CRO, SAL, CMX, CVO, FXX, FXY, CMD, DEF, ENT, ASC, ASG, TRI, EFF, POU, PLA, CRB, SOR, LUM, PAD, BQ, PHA, VUG, VUD, SELI, GSEL, MSG, NG };
enum D { TEM, GAI, EQH, EQM, EQL, FIL, VOLU, FXF, JX, JY, CHE, CAS, NOT, CAL, GLI, PLY, CUE, SYN, BOU, ANG, VU, TETE, ND };
constexpr int D0 = NG, LU = D0 + 2 * ND, ETA = LU + 16, ON = ETA + LIG, TX = ON + 2 * COL;
enum T { TIT, ART, TON, TPS, BPM, PCT, LON, NTD }; // textes de platine
constexpr int TL = TX + 2 * NTD, NCH = 5, TG = TL + NCH * LIG, TNB = TG + SRC, TMS = TNB + 1, TPN = TMS + 1, NB = TPN + 16;
constexpr int pd(int d, int k) { return D0 + d * ND + k; }
constexpr int tx(int d, int k) { return TX + d * NTD + k; }
// commandes des boutons de l'écran ; pour les platines : numéro + 20 pour B
enum K { kPlay, kCue, kSync, kBoucle, kDiv, kMul, kMoins, kPlus, kCharge, kDemi, kDouble, kIci, kGMoins, kGPlus, kNMoins, kNPlus, kZero, kB2 = 20, kLigne = 40, kSource = 48, kScan = 56, kDuo = 57, kRien = 63 };
enum Ordre { LECTURE, CUE_A, CUE_L, CUE_T, SYNCHRO, REPERE, EFFACE, SAUT, BOUCLER, REBOUCLER, TAILLE, ROULE, ROULE_F, SAISIR, TOURNER, LACHER, POUSSER, ALLER, TEMPO, EFFET, CHARGER, RECU, LONGUEUR, GRILLE, POSEREP, POSECUE, DEMITON };
struct Cmd { int o = 0, d = 0; double a = 0, b = 0, c = 0; const int16_t* p = nullptr; int64_t n = 0; };
// file d'ordres à plusieurs émetteurs et un seul lecteur, sans verrou
class File {
  static constexpr uint32_t N = 512; struct Case { std::atomic<uint32_t> s; Cmd c; }; std::unique_ptr<Case[]> v{new Case[N]}; std::atomic<uint32_t> w{0}; uint32_t r = 0;
 public:
  File() { for (uint32_t i = 0; i < N; i++) v[i].s = i; }
  bool mettre(const Cmd& c) { uint32_t p = w.load(std::memory_order_relaxed); for (;;) { Case& k = v[p % N]; int32_t e = (int32_t)(k.s.load(std::memory_order_acquire) - p); if (e == 0) { if (w.compare_exchange_weak(p, p + 1, std::memory_order_relaxed)) { k.c = c; k.s.store(p + 1, std::memory_order_release); return true; } } else if (e < 0) return false; else p = w.load(std::memory_order_relaxed); } }
  bool prendre(Cmd& c) { Case& k = v[r % N]; if (k.s.load(std::memory_order_acquire) != r + 1) return false; c = k.c; k.s.store(r + N, std::memory_order_release); r++; return true; }
};
struct Etat { std::atomic<double> pos{0}, taux{1}, bpm{0}, bpm0{0}, t0{0}, debut{-1}, fin{-1}, cue{0}, rep[NREP], recu{0}, n{0}; std::atomic<float> vu{0}; std::atomic<uint32_t> fx{0}; std::atomic<bool> joue{false}, sync{false}, boucle{false}, tenu{false}, plein{false}; };
struct Fiche { double bpm = 0, t0 = 0, cue = -1, rep[NREP]; int ton = -1, main = 0; float gain = 1; int64_t n = 0; std::vector<uint8_t> onde; Fiche() { std::fill(rep, rep + NREP, -1.); } };
struct Connu { float bpm; int ton; };

class Regie {
 public:
  std::vector<Desc> desc; std::unique_ptr<std::atomic<float>[]> val; std::function<void(int)> notif; std::atomic<bool> stop{false};
  Moteur m; File file; Etat e[2]; lum::Pads lumiere;

  Regie() {
    auto aj = [&](const std::string& id, const char* nom, int g, int n, float def, bool a = false) { desc.push_back({id, trad(nom), g, n, def, a}); };
    aj("libre", "Molette DJ", REEL, 0, 0); aj("croise", "Crossfader", REEL, 0, .5f, true); aj("salle", "Salle", REEL, 0, .8f, true); aj("casquemix", "Casque mix", REEL, 0, 0); aj("casque", "Casque", REEL, 0, .7f); aj("padx", "Pad X", REEL, 0, 0); aj("pady", "Pad Y", REEL, 0, 0); aj("cmd", "Commande", PAS, 64, 1); aj("defiler", "Liste", PAS, 101, .5f); aj("entree", "Charger", OUI, 2, 0); aj("ascenseur", "Morceaux", REEL, 0, 1); aj("ascsource", "Dossiers", REEL, 0, 1);
    aj("tri", "Tri", PAS, 4, 0); aj("effacer", "Effacer", OUI, 2, 0); aj("bague", "Bague", OUI, 2, 0); aj("plage", "Plage tempo", PAS, 3, 0); aj("courbe", "Courbe", OUI, 2, 0); aj("sortie", "Sortie", OUI, 2, 0); aj("lumieres", "Lumière pads", OUI, 2, 1); aj("pads", "Pads", OUI, 2, 1); aj("banque", "Banque", PAS, 4, 0); aj("phase", "Phase", REEL, 0, .5f); aj("vug", "Niveau G", PAS, 17, 0); aj("vud", "Niveau D", PAS, 17, 0); aj("sel", "Ligne", PAS, LIG + 1, 0); aj("selsource", "Source", PAS, SRC + 1, 0); aj("message", "Message", OUI, 2, 0);
    for (int d = 0; d < 2; d++) { std::string s = d ? "b_" : "a_"; const char* L = d ? " B" : " A"; auto x = [&](const char* id, const char* nom, int g, int n, float def, bool a = false) { aj(s + id, (trad(nom) + L).c_str(), g, n, def, a); };
      x("tempo", "Tempo", REEL, 0, .5f, true); x("gain", "Gain", REEL, 0, .5f, true); x("aigus", "Aigus", REEL, 0, .5f, true); x("mediums", "Médiums", REEL, 0, .5f, true); x("graves", "Graves", REEL, 0, .5f, true); x("filtre", "Filtre", REEL, 0, .5f, true); x("volume", "Volume", REEL, 0, 1, true); x("fxforce", "Effet", REEL, 0, .5f, true); x("jx", "Molette X", REEL, 0, 0); x("jy", "Molette Y", REEL, 0, 0); x("chercher", "Position", REEL, 0, 0); x("pfl", "Casque", OUI, 2, 0); x("notefixe", "Note fixe", OUI, 2, 1); x("cale", "Calé", OUI, 2, 1); x("glisse", "Glisse", OUI, 2, 0);
      x("t_lecture", "Lecture", OUI, 2, 0); x("t_cue", "Cue", OUI, 2, 0); x("t_sync", "Sync", OUI, 2, 0); x("t_boucle", "Boucle", OUI, 2, 0); x("t_angle", "Angle", PAS, 24, 0); x("t_vu", "Niveau", PAS, 17, 0); x("t_tete", "Tête", REEL, 0, 0); }
    auto suite = [&](const char* id, int n, int ty, int k) { for (int i = 0; i < n; i++) aj(id + std::to_string(i), id, ty, k, 0); };
    suite("pad", 16, OUI, 2); suite("etat", LIG, PAS, 4); suite("onde", 2 * COL, PAS, 4 * HAUT); suite("texte", NB - TX, PAS, TPAS);
    if ((int)desc.size() != NB) { fprintf(stderr, "décalage %d %d\n", (int)desc.size(), NB); abort(); }
    val.reset(new std::atomic<float>[NB]); touche.reset(new std::atomic<bool>[TX]); for (int i = 0; i < NB; i++) { val[i] = desc[(size_t)i].def; if (i < TX) touche[i] = false; }
    for (auto& x : e) for (auto& r : x.rep) r = -1.; for (auto& x : fi) x = std::make_shared<Fiche>(); sources(); banque(0);
  }
  ~Regie() { for (auto p : tampon) free(p); }
  void lieu(const std::string& plugin) { plug = plugin; rac = bib::lieux(plugin).racine; lireConnus(); duo(false); }
  // les deux morceaux de White Ritual livrés avec le plugin : un sur chaque platine, prêts à être mixés
  bool duo(bool dire_) { bib::M v[2]; for (int d = 0; d < 2; d++) { std::string q = plug + ALBUM + (d ? "07 In & Out.mp3" : "06 Blue Shadow.mp3"); dq::Info i; if (!dq::info(q, i) || i.dossier) return false; auto x = std::make_shared<bib::Morceau>(bib::decrire(q, i)); bib::finir(*x); v[d] = x; } if (dire_ && (e[0].joue || e[1].joue) && !(confirme == -7 && t - tConf < 3)) { confirme = -7; tConf = t; message(trad("Une platine joue : appuie encore pour remplacer")); return false; } confirme = -1; for (int d = 0; d < 2; d++) { demi[d] = 0; demander(d, v[d]); } if (dire_) { message("A : Blue Shadow   B : In & Out"); lance = t + 20; } return true; }
  double lance = 0; // la page À propos démarre la platine A dès que son morceau est là
  static constexpr const char* ALBUM = "/Content/Album/White Ritual - In & Out/";

  // ---- paramètres : ce que la MPC change arrive dans change(), ce que la régie change part par ecrire()
  int pas(int i) const { return (int)lroundf(val[i] * (float)(desc[(size_t)i].n - 1)); }
  bool on(int i) const { return val[i] > .5f; }
  void change(int i, float v) {
    if (i <= 0 || i >= TX || (i >= PHA && i < NG) || (i >= LU)) return; if (i >= D0) { int k = (i - D0) % ND; if (k >= PLY) return; }
    for (int k = 0; k < 3; k++) { int x = k < 2 ? pd(k, JX) : FXX; if (v > 1e-4f) { if (i == x) dernX[k] = v; if (i == x + 1) { dernY[k] = v; tap[k] = true; } } }
    val[i] = v; touche[i].store(true, std::memory_order_release);
  }
  std::string disp(int i) {
    if (i >= TX) { Garde g(mt); return txt[i - TX]; } char b[40]; float v = val[i];
    if (i >= D0 && i < LU) { int k = (i - D0) % ND; if (k == TEM) { snprintf(b, sizeof b, "%+.1f %%", (v - .5) * 2 * plage()); return b; } if (k == FIL) { int f = (int)lroundf((v - .5f) * 200); if (!f) return trad("Neutre"); snprintf(b, sizeof b, f < 0 ? mol::EN() ? "Low-pass %d" : "Bas %d" : mol::EN() ? "High-pass %d" : "Haut %d", abs(f)); return b; } if (k >= GAI && k <= EQL) { float g = niveau(v); if (g < .001f) return trad("Coupé"); snprintf(b, sizeof b, "%+.1f dB", 20 * log10f(g)); return b; } }
    if (desc[(size_t)i].genre == OUI) return trad(on(i) ? "Oui" : "Non"); if (i == DEF) return ""; if (i == TRI) { static const char* N[] = {"Titre", "Artiste", "BPM", "Tonalité"}; return trad(N[pas(i)]); } if (i == PLA) { snprintf(b, sizeof b, "±%.0f %%", plage()); return b; } if (i == BQ) return std::string(1, (char)('A' + pas(i)));
    snprintf(b, sizeof b, "%d %%", (int)lroundf(v * 100)); return b;
  }

  // ================================================================ fil audio
  void audio(float* L, float* R, int n) {
    Cmd c; int k = 0; while (k++ < 64 && file.prendre(c)) executer(c);
    m.croise = val[CRO]; m.maitreVol = val[SAL] * val[SAL]; m.casqueVol = val[CVO]; m.casqueMix = val[CMX]; m.courbe = on(CRB); bool part = on(SOR);
    for (int d = 0; d < 2; d++) { auto& t = m.t[d]; auto& p = m.p[d]; t.gain = niveau(val[pd(d, GAI)]); t.eq[0] = niveau(val[pd(d, EQL)]); t.eq[1] = niveau(val[pd(d, EQM)]); t.eq[2] = niveau(val[pd(d, EQH)]); t.filtre = (val[pd(d, FIL)] - .5f) * 2; t.volume = val[pd(d, VOLU)]; t.casque = on(pd(d, CAS)); t.fx.intensite = val[pd(d, FXF)].load(); p.tonalite = on(pd(d, NOT)); p.cale = on(pd(d, CAL)); p.glisse = on(pd(d, GLI)); }
    while (n > 0) { int q = std::min(n, 128); float cl[128], cr[128]; m.rendre(L, R, cl, cr, q); if (part) for (int i = 0; i < q; i++) { float g = (L[i] + R[i]) * .5f; L[i] = (cl[i] + cr[i]) * .5f; R[i] = g; } L += q; R += q; n -= q; }
    for (int d = 0; d < 2; d++) { auto& p = m.p[d]; auto& x = e[d]; const auto r = std::memory_order_relaxed; x.pos.store(p.pos, r); x.taux.store(p.taux, r); x.bpm.store(p.bpmReel(), r); x.bpm0.store(p.bpm, r); x.t0.store(p.temps0, r); x.debut.store(p.debut, r); x.fin.store(p.fin, r); x.cue.store(p.cue, r); for (int i = 0; i < NREP; i++) x.rep[i].store(p.repere[i], r); x.n.store((double)p.n, r); x.recu.store((double)p.dispo, r); x.vu.store(m.t[d].vu, r); x.fx.store(m.t[d].fx.allumes, r); x.joue.store(p.joue && !p.cueTenu, r); x.tenu.store(p.cueTenu, r); x.sync.store(p.sync, r); x.boucle.store(p.boucle, r); x.plein.store(p.plein(), r); }
    ecartVu.store((float)(m.lie() && m.p[0].joue && m.p[1].joue ? m.ecart(true) : 0), std::memory_order_relaxed); vuG.store(m.vuG, std::memory_order_relaxed); vuD.store(m.vuD, std::memory_order_relaxed);
  }
  bool dire(int o, int d, double a = 0, double b = 0, double c = 0) { Cmd x; x.o = o; x.d = d; x.a = a; x.b = b; x.c = c; return file.mettre(x); }

  // ---- pads : une banque = les deux platines côte à côte, A à gauche, B à droite
  void noteOn(int n, float) { if (!on(PAD)) return; int k = n - 36; if (k < 0 || k > 63) return; vuBanque = k >> 4; padAppui(k); }
  void noteOff(int n) { int k = n - 36; if (k >= 0 && k < 64) padLache(k); }
  void pression(int n, float v) { int k = n - 36; for (int d = 0; d < 2; d++) if (n < 0 || (k >= 48 && k < 64 && (k & 3) / 2 == d)) m.t[d].fx.pression(n < 0 ? -1 : FXPAD[(k & 15) / 4 * 2 + (k & 1)], v); }

  // ================================================================ fil régie
  void tic(double dt) {
    t += dt; { Garde g(mb); if (nouvelle) { b = nouvelle; nouvelle.reset(); sources(); saleL = true; } } if (connusNeufs.exchange(false)) saleL = true;
    commandes(); for (int d = 0; d < 2; d++) { anneau(d); reglages(d); } doigtPads(); listes(); int v = vuBanque.exchange(-1); if (v >= 0) banque(v); if (touche[BQ].exchange(false)) banque(pas(BQ));
    if (lance > 0) { auto x = surPlatine(0); if (t > lance) lance = 0; else if (!occupee(0) && x && livre(*x) && e[0].plein && e[0].recu > SR * 5) { lance = 0; if (!e[0].joue) dire(LECTURE, 0); } }
    if (t >= tEcran) { tEcran = t + .04; ecran(); } if (t >= tLum) { tLum = t + .1; lumieres(); } if (msgFin > 0 && t > msgFin) { msgFin = 0; ecrire(MSG, 0); }
    for (int d = 0; d < 2; d++) if (tMem[d] > 0 && t > tMem[d]) { tMem[d] = 0; memoriser(d); }
  }

  // ================================================================ fils de fond
  bool charge(int d) { // renvoie vrai s'il y avait quelque chose à faire
    bib::M x; uint32_t v; { Garde g(md); if (!demande[d]) return false; x = demande[d]; v = version[d]; demande[d].reset(); } int dm = x->chemin.compare(0, 5, "demo:") == 0 ? atoi(x->chemin.c_str() + 5) : -1;
    dec::Flux f; if (dm < 0 && !f.ouvrir(x->chemin, x->dur)) { echec(d, v, "Morceau illisible"); return true; } double du = dm >= 0 ? (double)dureeDemo(dm) / SR : f.dur(); if (!(du > 0)) du = 600; bool coupe = du > MAXI; int64_t cap = (int64_t)((std::min(du, (double)MAXI) + 2) * SR);
    int16_t* pcm = (int16_t*)malloc((size_t)cap * 4); if (!pcm) { echec(d, v, "Mémoire pleine"); return true; }
    auto fc = std::make_shared<Fiche>(); bool connue = lireFiche(*x, *fc); { Garde g(md); fi[d] = fc; joue[d] = x; } calcul[d] = !connue; onde0[d] = -999;
    Cmd c; c.o = CHARGER; c.d = d; c.p = pcm; c.n = cap; c.a = fc->bpm; c.b = fc->t0; c.c = fc->gain; uint32_t at = accuse[d] + 1; while (!stop && !file.mettre(c)) dort(5); while (!stop && accuse[d] != at) dort(3); if (stop) { free(pcm); return true; } free(tampon[d]); tampon[d] = pcm;
    if (connue) { Connu z; if (livre(*x) && !connu(*x, z)) noterConnu(*x, *fc); for (int i = 0; i < NREP; i++) if (fc->rep[i] >= 0) dire(POSEREP, d, i, fc->rep[i]); if (fc->cue >= 0) dire(POSECUE, d, fc->cue); }
    int64_t n = 0; if (dm >= 0) { demo(dm, pcm); n = std::min(cap, dureeDemo(dm)); } else { std::vector<float> bl(2 * 4096); int tour = 0; while (n < cap && !stop) { size_t k = f.lire(bl.data(), (size_t)std::min<int64_t>(4096, cap - n)); if (!k) break; for (size_t i = 0; i < 2 * k; i++) { float y = bl[i] * 32767; pcm[2 * n + (int64_t)i] = (int16_t)(y > 32767 ? 32767 : y < -32768 ? -32768 : y == y ? y : 0); } n += (int64_t)k; if (++tour % 16 == 0) { recu(d, n); if (neuf(d, v)) return true; } } }
    if (stop) return true; recu(d, n); if (n < 4096) { echec(d, v, "Morceau illisible"); return true; } c = Cmd(); c.o = LONGUEUR; c.d = d; c.n = n; while (!stop && !file.mettre(c)) dort(5); if (coupe) dit(trad("Morceau long : 12 premières minutes"));
    if (!connue) { Analyse a; a.faire(pcm, n); if (neuf(d, v) || stop) return true; auto nf = std::make_shared<Fiche>(); nf->bpm = a.r.bpm; nf->t0 = a.r.temps0; nf->ton = a.r.ton; nf->gain = a.r.gain; nf->n = n; nf->cue = std::max(0., a.r.temps0); nf->onde.swap(a.onde); { Garde g(md); fi[d] = nf; } dire(GRILLE, d, nf->bpm, nf->t0, nf->gain); dire(POSECUE, d, nf->cue); ecrireFiche(*x, *nf); noterConnu(*x, *nf); calcul[d] = false; onde0[d] = -999; }
    return true;
  }
  void scruter() {
    if (!scanner.exchange(false)) return; std::string fi_ = mem() + "/bibliotheque.idx"; std::vector<uint8_t> d; std::vector<std::shared_ptr<bib::Morceau>> anc; if (dq::lireTout(fi_, d, 30000000) || dq::lireTout(rac + "/Molette/bibliotheque.idx", d, 30000000)) anc = bib::lireIndex(d, rac); if (!anc.empty()) publier(anc);
    bib::Lieux ici = bib::lieux(plug); std::unordered_map<std::string, std::shared_ptr<bib::Morceau>> par; for (auto& x : anc) par[x->chemin] = x; std::vector<std::shared_ptr<bib::Morceau>> v; size_t neufs = 0, pub = 0; std::string rejet = "|";
    for (int tour = 0; tour < 2; tour++) { auto& rr = tour ? ici.disques : ici.musique; std::vector<std::pair<std::string, int>> pi; for (auto i = rr.rbegin(); i != rr.rend(); ++i) pi.push_back({*i, 0});
      while (!pi.empty() && !stop && v.size() < bib::MAX_MORCEAUX) { auto x = pi.back(); pi.pop_back(); auto l = dq::lister(x.first); std::sort(l.begin(), l.end(), [](const dq::Entree& a, const dq::Entree& c) { return a.nom < c.nom; });
        for (auto i = l.rbegin(); i != l.rend(); ++i) if (i->dossier && x.second < 10) { std::string p = x.first + "/" + i->nom; if (tour && (bib::ecarte(i->nom) || dq::plier(i->nom) == "molette dj" || std::find(ici.musique.begin(), ici.musique.end(), p) != ici.musique.end())) continue; pi.push_back({p, x.second + 1}); }
        for (auto& y : l) { if (stop || v.size() >= bib::MAX_MORCEAUX) break; if (y.dossier || !dq::audio(y.nom)) continue; std::string p = x.first + "/" + y.nom; dq::Info i; if (!dq::info(p, i)) continue; auto a = par.find(p); if (a != par.end() && a->second->taille == i.taille && a->second->date == i.date) { v.push_back(a->second); continue; }
          auto q = std::make_shared<bib::Morceau>(bib::decrire(p, i, x.first)); if (tour && q->dur < 60) continue; bib::finir(*q); v.push_back(q); neufs++; }
        if (anc.empty() && v.size() >= pub + 300) { pub = v.size(); publier(v); } } }
    if (stop) return; publier(v); scanFini = true; if (neufs || v.size() != anc.size()) { std::string o = bib::ecrireIndex(v, rac); dq::creer(mem()); dq::ecrire(fi_, o.data(), o.size()); }
  }
  std::atomic<bool> scanner{true}, scanFini{false};
  void demander(int d, bib::M x) { Garde g(md); demande[d] = x; version[d]++; }
  bool occupee(int d) { Garde g(md); return demande[d] || calcul[d]; }

  // ---- le projet MPC retient les deux morceaux
  void sauver(std::vector<uint8_t>& o) { std::string s = "DJ1\n"; { Garde g(md); for (int d = 0; d < 2; d++) s += (joue[d] ? cle(*joue[d]) : "") + "\n"; } o.assign(s.begin(), s.end()); }
  void charger(const uint8_t* p, size_t n) { std::string s((const char*)p, n); if (s.compare(0, 4, "DJ1\n")) return; size_t a = 4; for (int d = 0; d < 2; d++) { size_t f = s.find('\n', a); if (f == std::string::npos) return; std::string c = s.substr(a, f - a); a = f + 1; if (c.empty()) continue; auto x = std::make_shared<bib::Morceau>(); if (c.compare(0, 5, "demo:") == 0) x = morceauDemo(atoi(c.c_str() + 5) & 3); else { std::string q = c[0] == '~' ? rac + c.substr(1) : c; dq::Info i; if (!dq::info(q, i) || i.dossier) continue; *x = bib::decrire(q, i); bib::finir(*x); } demander(d, x); } }
  std::vector<bib::M> vue; bib::M surPlatine(int d) { Garde g(md); return joue[d]; } std::shared_ptr<Fiche> fiche(int d) { Garde g(md); return fi[d]; }

 private:
  static constexpr double MAXI = 720; // 12 minutes, environ 127 Mo
  static constexpr int FXPAD[8] = {11, 14, 4, 5, 7, 12, 9, 6}; // écho, cathédrale, étouffe, allège, hachoir, phaser, frein, montée
  std::unique_ptr<std::atomic<bool>[]> touche; std::atomic<float> dernX[3] = {}, dernY[3] = {}, ecartVu{0}, vuG{0}, vuD{0}; std::atomic<bool> tap[3] = {}; std::atomic<int> vuBanque{-1};
  std::string txt[NB - TX], plug, rac; std::mutex mt, mb, md, mc; bib::B b = std::make_shared<bib::Biblio>(), nouvelle; std::unordered_map<uint32_t, Connu> connus; std::atomic<bool> connusNeufs{false};
  double t = 0, tEcran = 0, tLum = 0, msgFin = 0, tMem[2] = {}, tCmd = -9, tDef = -9, tTem[2] = {-9, -9}, tChe[2] = {-9, -9}, tConf = -9; int cyc = 0, confirme = -1; std::string msgF; std::mutex mg;
  bib::M demande[2], joue[2]; uint32_t version[2] = {}; std::shared_ptr<Fiche> fi[2]; int16_t* tampon[2] = {}; std::atomic<uint32_t> accuse[2] = {}; std::atomic<bool> calcul[2] = {}; std::atomic<int> onde0[2] = {{-999}, {-999}};

  static float niveau(float v) { return v <= .5f ? v * v * 4 : 1 + (v - .5f) * 2; }
  double plage() const { static const double P[] = {8, 16, 50}; return P[pas(PLA)]; }
  static void dort(int ms) { timespec q{ms / 1000, (ms % 1000) * 1000000L}; nanosleep(&q, nullptr); }
  bool neuf(int d, uint32_t v) { Garde g(md); return version[d] != v; }
  void recu(int d, int64_t n) { Cmd c; c.o = RECU; c.d = d; c.n = n; while (!stop && !file.mettre(c)) dort(2); }
  void echec(int d, uint32_t v, const char* s) { calcul[d] = false; if (!neuf(d, v)) dit(trad(s)); }
  void dit(const std::string& s) { Garde g(mg); msgF = s; }
  std::string mem() const { return rac + "/Molette DJ"; }
  std::string cle(const bib::Morceau& x) const { return !rac.empty() && x.chemin.compare(0, rac.size() + 1, rac + "/") == 0 ? "~" + x.chemin.substr(rac.size()) : x.chemin; }
  uint32_t numero(const bib::Morceau& x) const { return dq::empreinte(cle(x) + "|" + std::to_string((long long)x.taille)); }
  static std::shared_ptr<bib::Morceau> morceauDemo(int i) { auto x = std::make_shared<bib::Morceau>(); x->chemin = "demo:" + std::to_string(i); x->titre = DEMOS[i].titre; x->artiste = trad("Démonstration"); x->dur = (float)((double)dureeDemo(i) / SR); x->taille = i + 1; bib::finir(*x); return x; }

  // ---- fiches d'analyse gardées sur le disque : un morceau connu est prêt tout de suite
  std::string fFiche(const bib::Morceau& x) const { char s[24]; snprintf(s, sizeof s, "/%08x.mdj", numero(x)); return mem() + "/analyses" + s; }
  bool lireFiche(const bib::Morceau& x, Fiche& f) { std::vector<uint8_t> d; constexpr size_t H = 4 + 8 * (3 + NREP) + 16 + 8; if ((!dq::lireTout(fFiche(x), d, 4000000) && !(livre(x) && dq::lireTout(plug + "/Content/analyses/" + dq::base(x.chemin).substr(0, 2) + ".mdj", d, 4000000))) || d.size() < H || memcmp(d.data(), "MDJ1", 4)) return false; const uint8_t* p = d.data() + 4; auto r = [&](void* o, size_t n) { memcpy(o, p, n); p += n; }; int32_t k[4]; r(&f.bpm, 8); r(&f.t0, 8); r(&f.cue, 8); r(f.rep, 8 * NREP); r(k, 16); r(&f.n, 8); f.ton = k[0]; f.main = k[1]; memcpy(&f.gain, &k[2], 4); f.onde.assign(d.begin() + (long)H, d.end()); return f.bpm >= 0 && f.bpm < 400 && f.gain > .01f && f.gain < 10; }
  bool livre(const bib::Morceau& x) const { std::string a = plug + ALBUM; return x.chemin.compare(0, a.size(), a) == 0; } // analysé d'avance, à la fabrication
 public:
  static std::string enFiche(const Fiche& f) { std::string o = "MDJ1"; auto w = [&](const void* p, size_t n) { o.append((const char*)p, n); }; int32_t k[4] = {f.ton, f.main, 0, 0}; memcpy(&k[2], &f.gain, 4); w(&f.bpm, 8); w(&f.t0, 8); w(&f.cue, 8); w(f.rep, 8 * NREP); w(k, 16); w(&f.n, 8); w(f.onde.data(), f.onde.size()); return o; }
 private:
  void ecrireFiche(const bib::Morceau& x, const Fiche& f) { std::string o = enFiche(f); dq::creer(mem()); dq::creer(mem() + "/analyses"); dq::ecrire(fFiche(x), o.data(), o.size()); }
  void lireConnus() { std::vector<uint8_t> d; if (!dq::lireTout(mem() + "/tempos.txt", d, 4000000)) return; d.push_back(0); const char* p = (const char*)d.data(); unsigned h; float q; int k, l; while (sscanf(p, " %x %f %d%n", &h, &q, &k, &l) == 3) { connus[h] = {q, k}; p += l; } }
  void noterConnu(const bib::Morceau& x, const Fiche& f) { std::string o; { Garde g(mc); connus[numero(x)] = {(float)f.bpm, f.ton}; for (auto& c : connus) { char s[48]; snprintf(s, sizeof s, "%x %.3f %d\n", c.first, c.second.bpm, c.second.ton); o += s; } dq::creer(mem()); dq::ecrire(mem() + "/tempos.txt", o.data(), o.size()); } connusNeufs = true; }
  bool connu(const bib::Morceau& x, Connu& c) { Garde g(mc); auto i = connus.find(numero(x)); if (i == connus.end()) return false; c = i->second; return true; }
  void memoriser(int d) { bib::M x; std::shared_ptr<Fiche> f; { Garde g(md); x = joue[d]; f = std::make_shared<Fiche>(*fi[d]); } if (!x || calcul[d] || f->onde.empty()) return; for (int i = 0; i < NREP; i++) f->rep[i] = e[d].rep[i]; f->cue = e[d].cue; double b0 = f->bpm; f->bpm = e[d].bpm0; f->t0 = e[d].t0; { Garde g(md); if (joue[d] != x) return; fi[d] = f; } ecrireFiche(*x, *f); if (b0 != f->bpm) noterConnu(*x, *f); onde0[d] = -999; }
  void aGarder(int d) { tMem[d] = t + 1.5; }
  void publier(std::vector<std::shared_ptr<bib::Morceau>>& v) { std::vector<std::shared_ptr<bib::Morceau>> c; for (auto& x : v) c.push_back(std::make_shared<bib::Morceau>(*x)); auto n = bib::classer(c); Garde g(mb); nouvelle = n; }

  // ---- ordres, exécutés par le fil audio
  void executer(const Cmd& c) {
    int d = c.d & 1; auto& p = m.p[d];
    switch (c.o) {
      case LECTURE: m.lecture(d); break; case CUE_A: p.cueAppui(); break; case CUE_L: p.cueLache(); break; case CUE_T: if (p.joue || std::fabs(p.pos - p.cue) > 2) p.cueAppui(); break; case SYNCHRO: m.synchro(d); break;
      case REPERE: m.repere(d, (int)c.a); break; case EFFACE: p.effacerRepere((int)c.a); break; case SAUT: p.sautTemps(c.a); break; case BOUCLER: p.boucler(c.a); break; case REBOUCLER: if (p.fin > p.debut && p.debut >= 0) p.reboucler(); else p.boucler(4); break; case TAILLE: p.taille(c.a); break;
      case ROULE: { bool g = p.glisse; p.boucle = false; p.glisse = true; p.boucler(c.a); p.glisse = g; } break; case ROULE_F: { bool g = p.glisse; p.glisse = true; p.sortir(); p.glisse = g; } break;
      case SAISIR: p.saisir(); break; case TOURNER: p.tourner(c.a); break; case LACHER: m.lacher(d); break; case POUSSER: m.pousser(d, c.a); break; case ALLER: p.sauter(c.a); break; case TEMPO: m.tempo(d, c.a); break;
      case EFFET: if (c.b > 0) m.t[d].fx.appui((int)c.a); else m.t[d].fx.lache((int)c.a); break; case CHARGER: m.charger(d, c.p, c.n, c.a, c.b, (float)c.c); accuse[d]++; break; case RECU: p.dispo = c.n; break; case LONGUEUR: p.n = c.n; break;
      case GRILLE: p.bpm = c.a; p.temps0 = c.b; p.decalage = 0; if (c.c > 0 && !p.joue) m.t[d].autoGain = (float)c.c; break; case POSEREP: if (c.a >= 0 && c.a < NREP) p.repere[(int)c.a] = c.b; break; case POSECUE: p.cue = c.a; if (!p.joue) p.sauter(c.a); break; case DEMITON: p.demiTons = (float)borne(p.demiTons + c.a, -6., 6.); break;
    }
  }
  void padAppui(int k) {
    int bq = k >> 4, i = k & 15, d = (i & 3) / 2, q = i / 4 * 2 + (i & 1);
    if (bq == 0) switch (q) { case 0: dire(CUE_A, d); break; case 1: dire(LECTURE, d); break; case 2: dire(SYNCHRO, d); break; case 3: dire(BOUCLER, d, 4); break; case 4: dire(TAILLE, d, .5); break; case 5: dire(TAILLE, d, 2); break; case 6: dire(SAUT, d, -4); break; case 7: dire(SAUT, d, 4); break; }
    else if (bq == 1) { if (on(EFF)) { dire(EFFACE, d, q); desarme = true; } else dire(REPERE, d, q); aGarderP[d] = true; }
    else if (bq == 2) { static const double R[] = {.0625, .125, .25, .5, 1, 2, 4, 8}; dire(ROULE, d, R[q]); } else dire(EFFET, d, FXPAD[q], 1);
  }
  void padLache(int k) { int bq = k >> 4, i = k & 15, d = (i & 3) / 2, q = i / 4 * 2 + (i & 1); if (bq == 0 && q == 0) { dire(CUE_L, d); aGarderP[d] = true; } else if (bq == 2) dire(ROULE_F, d); else if (bq == 3) dire(EFFET, d, FXPAD[q], 0); }
  std::atomic<bool> desarme{false}, aGarderP[2] = {}; int bqVue = -1;
  void banque(int k) { if (k == bqVue) return; bqVue = k; ecrireP(BQ, k); static const char* N[3][8] = {{"CUE", "Lecture", "SYNC", "Boucle 4", "Boucle ÷2", "Boucle ×2", "−4 temps", "+4 temps"}, {"Roulé 1/16", "Roulé 1/8", "Roulé 1/4", "Roulé 1/2", "Roulé 1", "Roulé 2", "Roulé 4", "Roulé 8"}, {"Écho", "Cathédrale", "Étouffe", "Allège", "Hachoir", "Phaser", "Frein", "Montée"}}; for (int i = 0; i < 16; i++) { int q = i / 4 * 2 + (i & 1); ecrireT(TPN + i, k == 1 ? trad("Repère") + " " + std::to_string(q + 1) : k == 2 ? trad("Roulé") + (N[1][q] + 6) : trad(N[k ? k - 1 : 0][q])); } }

  // ---- écriture vers l'écran
  void ecrire(int i, float v) { if (fabsf(val[i] - v) < 1e-6f) return; val[i] = v; if (notif) notif(i); }
  void ecrireP(int i, int k) { ecrire(i, (float)k / (float)(desc[(size_t)i].n - 1)); }
  void ecrireT(int i, const std::string& s0) { std::string s = s0; if (s.size() > 60) { size_t k = 57; while (k && ((uint8_t)s[k] & 0xC0) == 0x80) k--; s = s.substr(0, k) + "…"; } { Garde g(mt); if (txt[i - TX] == s) return; txt[i - TX].swap(s); } cyc = cyc % (TPAS - 1) + 1; int k = cyc; if (k == pas(i)) k = k % (TPAS - 1) + 1; val[i] = (float)k / (TPAS - 1); if (notif) notif(i); }
  static std::string duree(double s) { char x[24]; int k = (int)std::max(0., s); snprintf(x, sizeof x, "%d:%02d", k / 60, k % 60); return x; }
  static std::string camelot(int k) { if (k < 0) return ""; int n = ((k >= 12 ? k + 3 : k) % 12 * 7 % 12 + 7) % 12 + 1; return std::to_string(n) + (k >= 12 ? "A" : "B"); }
  static bool compatible(int a, int c) { if (a < 0 || c < 0) return false; auto n = [](int k) { return ((k >= 12 ? k + 3 : k) % 12 * 7 % 12 + 7) % 12; }; int d = (n(a) - n(c) + 12) % 12; return (a >= 12) == (c >= 12) ? d == 0 || d == 1 || d == 11 : d == 0; }

  // ---- boutons de l'écran
  void commandes() {
    if (desarme.exchange(false)) ecrire(EFF, 0); for (int d = 0; d < 2; d++) if (aGarderP[d].exchange(false)) aGarder(d);
    if (touche[CMD].exchange(false)) { int k = pas(CMD); if (k != kRien) { commande(k); tCmd = t; } } if (tCmd > 0 && t - tCmd > .08) { tCmd = -9; ecrireP(CMD, kRien); }
    if (touche[ENT].exchange(false) && on(ENT)) { chargerLibre(); ecrire(ENT, 0); } { std::string s; { Garde g(mg); s.swap(msgF); } if (!s.empty()) message(s); }
  }
  void commande(int k) {
    if (k >= kLigne && k < kLigne + LIG) { sel = haut + k - kLigne; saleL = true; return; } if (k >= kSource && k < kSource + SRC) { int i = hautS + k - kSource; if (i < (int)src.size()) { srcI = i; sel = haut = 0; saleL = true; } return; } if (k == kScan) { scanner = true; message(trad("Lecture des disques…")); return; }
    if (k == kDuo) { duo(true); return; }
    int d = k >= kB2; k -= d * kB2; double b0 = e[d].bpm0, t0 = e[d].t0;
    switch (k) { case kPlay: dire(LECTURE, d); break; case kCue: dire(CUE_T, d); aGarder(d); break; case kSync: dire(SYNCHRO, d); break; case kBoucle: dire(REBOUCLER, d); break; case kDiv: dire(TAILLE, d, .5); break; case kMul: dire(TAILLE, d, 2); break; case kMoins: dire(SAUT, d, -4); break; case kPlus: dire(SAUT, d, 4); break; case kCharge: poserSur(d); break; case kNMoins: demi[d] = std::max(-6, demi[d] - 1); dire(DEMITON, d, -1); break; case kNPlus: demi[d] = std::min(6, demi[d] + 1); dire(DEMITON, d, 1); break; case kZero: tTem[d] = t; dire(TEMPO, d, 1); tTem[d] = -9; break;
      default: if (b0 <= 0) break; double bt = 60 * SR / b0; if (k == kDemi) b0 /= 2; else if (k == kDouble) b0 *= 2; else if (k == kIci) t0 = fmod(e[d].pos, 4 * bt); else if (k == kGMoins) t0 -= bt / 50; else if (k == kGPlus) t0 += bt / 50; else break; if (b0 < 30 || b0 > 300) break; dire(GRILLE, d, b0, t0); aGarder(d); onde0[d] = -999; }
  }
  int demi[2] = {};
  void message(const std::string& s) { ecrireT(TMS, s); ecrire(MSG, 1); msgFin = t + 3; }
  void poserSur(int d) { if (sel < 0 || sel >= (int)vue.size()) return; if (e[d].joue && !(confirme == d * 100000 + sel && t - tConf < 3)) { confirme = d * 100000 + sel; tConf = t; message(mol::EN() ? std::string("Deck ") + (d ? "B" : "A") + " is playing: press again to replace it" : std::string("La platine ") + (d ? "B" : "A") + " joue : appuie encore pour remplacer"); return; } confirme = -1; demi[d] = 0; demander(d, vue[(size_t)sel]); message(std::string(d ? "B" : "A") + " : " + vue[(size_t)sel]->titre); }
  void chargerLibre() { int d = !e[0].plein ? 0 : !e[1].plein ? 1 : e[0].joue && !e[1].joue ? 1 : e[1].joue && !e[0].joue ? 0 : 1 - dernier; dernier = d; poserSur(d); }
  int dernier = 1;

  void reglages(int d) {
    if (touche[pd(d, TEM)].exchange(false)) { tTem[d] = t; float v = val[pd(d, TEM)]; if (fabsf(v - .5f) < .006f) v = .5f; dire(TEMPO, d, 1 + (v - .5) * 2 * plage() / 100); }
    if (touche[pd(d, CHE)].exchange(false)) { tChe[d] = t; double n = e[d].n; if (n > 0 && !calcul[d]) dire(ALLER, d, val[pd(d, CHE)] * n); }
  }
  // ---- la molette tactile : tourner la bague, ou appuyer sur ses quatre côtés
  struct Anneau { bool doigt = false, bouge = false, tenue = false, saisi = false; float ang = 0, ang0 = 0; double t0 = 0, tR = 0, tN = -9; float v = 0; } an[2];
  static float ecartA(float a, float c) { float d = a - c; while (d > (float)M_PI) d -= 2 * (float)M_PI; while (d < -(float)M_PI) d += 2 * (float)M_PI; return d; }
  void zone(int d, float a) { a *= 180 / (float)M_PI; if (fabsf(a) < 40) { dire(CUE_T, d); aGarder(d); } else if (fabsf(a) > 140) dire(LECTURE, d); else dire(SAUT, d, a > 0 ? 4 : -4); }
  void anneau(int d) {
    auto& q = an[d]; float x = val[pd(d, JX)], y = val[pd(d, JY)];
    if (q.tN > 0 && t > q.tN) { q.tN = -9; dire(POUSSER, d, 0); }
    if (!q.doigt && y < 1e-4f && fabsf(x - .5f) > 1e-4f && fabsf(x - .5f) < .06f) { int k = x > .5f ? 1 : -1; val[pd(d, JX)] = .5f; if (notif) notif(pd(d, JX)); tap[d] = false; if (e[d].joue) { dire(POUSSER, d, k * .03); q.tN = t + .12; } else if (e[d].bpm0 > 0) dire(SAUT, d, k / 32.); return; } // grosse molette de la MPC
    bool leve = (x < 1e-4f && y < 1e-4f) || (fabsf(x - .5f) < 1e-5f && y < 1e-4f);
    if (leve) { bool bref = tap[d].exchange(false) && !q.doigt; if (bref) { float dx = dernX[d] - .5f, dy = dernY[d] - .5f; if (dx * dx + dy * dy > .01f) zone(d, atan2f(dx, dy)); else dire(LECTURE, d); } if (q.doigt) { q.doigt = false; if (q.tenue) { dire(CUE_L, d); aGarder(d); } else if (q.saisi) dire(LACHER, d); else if (q.bouge) dire(POUSSER, d, 0); else if (t - q.t0 < .6) zone(d, q.ang0); } if (x != .5f) { val[pd(d, JX)] = .5f; if (notif) notif(pd(d, JX)); } return; }
    if (!q.doigt && y < 1e-4f) return; float dx = x - .5f, dy = y - .5f, r = sqrtf(dx * dx + dy * dy), a = atan2f(dx, dy);
    if (!q.doigt) { q = Anneau(); q.doigt = true; q.ang = q.ang0 = a; q.t0 = q.tR = t; tap[d] = false; return; }
    if (q.tenue) return; if (!q.bouge && t - q.t0 > .14 && fabsf(q.ang0) < .7f && r > .15f && !e[d].joue) { q.tenue = true; dire(CUE_A, d); return; }
    if (r < .1f) { q.ang = a; return; } float k = ecartA(a, q.ang); if (fabsf(k) > 2.2f) { q.ang = a; return; }
    if (!q.bouge) { if (fabsf(ecartA(a, q.ang0)) < .12f) return; q.bouge = true; q.ang = a; q.tR = t; if (!on(POU) || !e[d].joue) { q.saisi = true; dire(SAISIR, d); } return; }
    if (q.saisi) { if (k != 0) { q.ang = a; dire(TOURNER, d, k / (2 * M_PI) * 1.8 * SR); } } else { double g = std::max(.005, t - q.tR); q.tR = t; q.ang = a; q.v += ((float)(k / g) - q.v) * .3f; dire(POUSSER, d, borne(q.v * .02, -.08, .08)); }
  }
  int celE = -1; double tBref = -1;
  void doigtPads() { // les 16 cases de l'écran jouent comme les vrais pads
    float x = val[FXX], y = val[FXY]; bool leve = x < 1e-4f && y < 1e-4f; if (tBref > 0 && t > tBref) { tBref = -1; if (celE >= 0) { padLache(celE); celE = -1; } } if (leve && tBref < 0 && tap[2].exchange(false) && celE < 0) { x = dernX[2]; y = dernY[2]; leve = false; tBref = t + .12; } else if (tBref > 0) return;
    int c = leve ? -1 : bqVue * 16 + std::min(3, (int)(y * 4)) * 4 + std::min(3, (int)(x * 4)); if (!leve) tap[2] = false; if (c == celE) return; if (celE >= 0) padLache(celE); celE = c; if (c >= 0) padAppui(c);
  }

  // ---- listes : sources à gauche, morceaux à droite
  struct Source { std::string nom, chemin; int genre; }; std::vector<Source> src; int srcI = 0, hautS = 0, sel = 0, haut = 0; bool saleL = true; int tonVu = -2, meneurVu = -1;
  void sources() { std::string av = srcI < (int)src.size() ? src[(size_t)srcI].chemin + src[(size_t)srcI].nom : ""; src.clear(); src.push_back({trad("Tous les morceaux"), "", 0}); src.push_back({trad("Compatibles"), "", 1}); src.push_back({trad("Démonstration"), "", 2}); std::map<std::string, std::string> ds; for (auto& x : b->morceaux) { std::string p = dq::parent(x->chemin); ds[dq::plier(dq::base(p)) + p] = p; } for (auto& x : ds) src.push_back({dq::base(x.second), x.second, 3}); srcI = 0; for (size_t i = 0; i < src.size(); i++) if (src[i].chemin + src[i].nom == av) srcI = (int)i; hautS = std::max(0, std::min(hautS, (int)src.size() - SRC)); }
  int tonDe(int d) { return e[d].plein ? fiche(d)->ton : -1; }
  void listes() {
    if (touche[DEF].exchange(false)) { int k = pas(DEF); if (k != 50) { sel = std::max(0, std::min((int)vue.size() - 1, sel + (k - 50))); if (sel < haut) haut = sel; if (sel > haut + LIG - 1) haut = sel - LIG + 1; ecrireP(DEF, 50); saleL = true; } } if (touche[TRI].exchange(false)) { sel = haut = 0; saleL = true; }
    if (touche[ASC].exchange(false)) { haut = (int)lroundf((1 - val[ASC]) * (float)std::max(0, (int)vue.size() - LIG)); saleL = true; tDef = t; } if (touche[ASG].exchange(false)) { hautS = (int)lroundf((1 - val[ASG]) * (float)std::max(0, (int)src.size() - SRC)); saleL = true; tDef = t; }
    int mn = e[0].joue ? 0 : e[1].joue ? 1 : e[0].plein ? 0 : 1, tn = tonDe(mn); if (tn != tonVu || mn != meneurVu) { tonVu = tn; meneurVu = mn; saleL = true; } if (!saleL) return; saleL = false;
    vue.clear(); int g = src[(size_t)srcI].genre; double bm = e[mn].bpm; auto dedans = [&](const bib::M& x) { if (g == 1) { Connu c; if (!connu(*x, c) || !compatible(c.ton, tn)) return false; double r = bm > 0 && c.bpm > 0 ? c.bpm / bm : 9; return (r > .92 && r < 1.08) || (r > 1.84 && r < 2.16) || (r > .46 && r < .54); } return g != 3 || dq::parent(x->chemin) == src[(size_t)srcI].chemin; };
    if (g == 2 || (b->morceaux.empty() && g == 0)) for (int i = 0; i < 4; i++) vue.push_back(morceauDemo(i)); else for (auto& x : b->morceaux) if (dedans(x)) vue.push_back(x);
    int tr = pas(TRI); if (tr == 1) std::stable_sort(vue.begin(), vue.end(), [](const bib::M& x, const bib::M& y) { return dq::trier(x->artiste) < dq::trier(y->artiste); }); else if (tr >= 2) { std::unordered_map<const bib::Morceau*, float> k; for (auto& x : vue) { Connu c; k[x.get()] = connu(*x, c) ? tr == 2 ? c.bpm : (float)(atoi(camelot(c.ton).c_str()) * 2 + (c.ton < 12)) : 9999; } std::stable_sort(vue.begin(), vue.end(), [&](const bib::M& x, const bib::M& y) { return k[x.get()] < k[y.get()]; }); }
    sel = std::max(0, std::min(sel, (int)vue.size() - 1)); haut = std::max(0, std::min(haut, (int)vue.size() - LIG)); bib::M jo[2] = {surPlatine(0), surPlatine(1)};
    for (int i = 0; i < LIG; i++) { int k = haut + i; bool a = k < (int)vue.size(); Connu c{0, -1}; bool cn = a && connu(*vue[(size_t)k], c); auto z = [&](int q, const std::string& s) { ecrireT(TL + q * LIG + i, a ? s : ""); }; const bib::Morceau* x = a ? vue[(size_t)k].get() : nullptr; z(0, a ? x->titre : ""); z(1, a ? x->artiste : ""); char s[16]; snprintf(s, sizeof s, "%.1f", c.bpm); z(2, cn && c.bpm > 0 ? s : "–"); z(3, cn ? camelot(c.ton) : ""); z(4, a && x->dur > 0 ? duree(x->dur) : ""); int et = 0; if (a) { if (cn && compatible(c.ton, tn)) et = 1; for (int d = 0; d < 2; d++) if (jo[d] && jo[d]->chemin == x->chemin) et = 2 + d; } ecrireP(ETA + i, et); int si = hautS + i; ecrireT(TG + i, si < (int)src.size() ? src[(size_t)si].nom : ""); }
    ecrireP(SELI, sel >= haut && sel < haut + LIG && !vue.empty() ? sel - haut : LIG); ecrireP(GSEL, srcI >= hautS && srcI < hautS + SRC ? srcI - hautS : SRC); std::string nb = std::to_string(vue.size()) + (mol::EN() ? vue.size() > 1 ? " tracks" : " track" : vue.size() > 1 ? " morceaux" : " morceau"); if (!scanFini) nb = trad("Lecture des disques…"); if (g == 1 && vue.empty()) nb = trad("Rien de compatible parmi les morceaux déjà analysés"); ecrireT(TNB, nb);
    if (t - tDef > .5) { int r = std::max(0, (int)vue.size() - LIG), rs = std::max(0, (int)src.size() - SRC); ecrire(ASC, r ? 1 - (float)haut / (float)r : 1); ecrire(ASG, rs ? 1 - (float)hautS / (float)rs : 1); }
  }

  // ---- écran, 25 fois par seconde ; l'onde n'est redessinée que toutes les 4 mesures
  bool finVu = false; bib::M vuM[2];
  void ecran() {
    if (scanFini && !finVu) { finVu = true; saleL = true; }
    for (int d = 0; d < 2; d++) {
      auto& x = e[d]; bool pl = x.plein; bib::M mo = surPlatine(d); auto f = fiche(d); double pos = x.pos, bp = x.bpm0, bt = bp > 0 ? 60 * SR / bp : SR / 2, tm = (pos - x.t0) / bt;
      if (mo != vuM[d]) { vuM[d] = mo; saleL = true; } ecrireT(tx(d, TIT), mo ? mo->titre : trad("Choisis un morceau dans MORCEAUX")); ecrireT(tx(d, ART), mo ? calcul[d] ? trad("Analyse en cours…") : mo->artiste : ""); std::string to = pl ? camelot(f->ton) : ""; if (demi[d]) to += (demi[d] > 0 ? " +" : " −") + std::to_string(abs(demi[d])); ecrireT(tx(d, TON), to);
      double tx_ = std::max(.05, (double)x.taux), n = f->n > 0 ? (double)f->n : mo ? mo->dur * SR : 0; ecrireT(tx(d, TPS), pl && n > 0 ? "−" + duree((n - pos) / SR / tx_) : ""); char s[24]; snprintf(s, sizeof s, "%.2f", (double)x.bpm); ecrireT(tx(d, BPM), pl && bp > 0 ? s : "–"); snprintf(s, sizeof s, "%+.1f %%", (tx_ - 1) * 100); ecrireT(tx(d, PCT), s);
      double lb = x.fin > x.debut && x.debut >= 0 ? (x.fin - x.debut) / bt : 0; if (lb <= 0) ecrireT(tx(d, LON), trad("Boucle 4")); else { if (lb < .99) snprintf(s, sizeof s, "%s 1/%d", trad("Boucle").c_str(), (int)lround(1 / lb)); else snprintf(s, sizeof s, "%s %d", trad("Boucle").c_str(), (int)lround(lb)); ecrireT(tx(d, LON), s); }
      ecrire(pd(d, PLY), x.joue); ecrire(pd(d, CUE), x.tenu || (pl && !x.joue && fabs(pos - x.cue) < 3)); ecrire(pd(d, SYN), x.sync); ecrire(pd(d, BOU), x.boucle); double tr = pos / SR / 1.8; tr -= floor(tr); ecrireP(pd(d, ANG), (int)(tr * 24) % 24); ecrireP(pd(d, VU), barre(x.vu));
      if (t - tTem[d] > .4) ecrire(pd(d, TEM), (float)borne((tx_ - 1) * 100 / plage() / 2 + .5, 0., 1.)); if (t - tChe[d] > .4) ecrire(pd(d, CHE), n > 0 ? (float)borne(lround(pos / n * 500) / 500., 0., 1.) : 0);
      int w0 = (int)floor(tm / 16); ecrire(pd(d, TETE), pl ? (float)(lround((tm / 16 - w0) * 608) / 608.) : 0); if (w0 != onde0[d].load()) { onde0[d] = w0; prepare(d, *f, w0, bt, pl); } int k = 0; for (int i = 0; i < COL && k < 20; i++) if (pas(ON + d * COL + i) != col[d][i]) { ecrireP(ON + d * COL + i, col[d][i]); k++; }
      uint32_t fx = x.fx; for (int i = d * 2; i < 16; i += (i & 1) ? 3 : 1) { int q = i / 4 * 2 + (i & 1); bool o = false; if (bqVue == 0) o = q == 0 ? on(pd(d, CUE)) : q == 1 ? (bool)x.joue : q == 2 ? (bool)x.sync : q == 3 ? x.boucle && fabs(lb - 4) < .01 : false; else if (bqVue == 1) o = x.rep[q] >= 0; else if (bqVue == 2) o = x.boucle && celE == bqVue * 16 + i; else o = fx >> FXPAD[q] & 1; ecrire(LU + i, o); }
    }
    ecrire(PHA, (float)(lround((borne((double)ecartVu, -.5, .5) + .5) * 100) / 100.)); ecrireP(VUG, barre(vuG)); ecrireP(VUD, barre(vuD));
  }
  static int barre(float v) { return (int)lround(borne(1 + log10(std::max(1e-4, (double)v)) / 2.4, 0., 1.) * 16); }
  int col[2][COL] = {};
  void prepare(int d, const Fiche& f, int w0, double bt, bool pl) { // teinte 0 : graves, 1 : médiums, 2 : aigus, 3 : repère
    double g = std::min(2.f, f.gain); int64_t nc = (int64_t)f.onde.size() / 3; for (int i = 0; i < COL; i++) { double a = e[d].t0 + (w0 * 16 + i / 4.) * bt, z = a + bt / 4; int64_t k0 = std::max<int64_t>(0, (int64_t)(a / PAS_ONDE)), k1 = std::min<int64_t>(nc, (int64_t)(z / PAS_ONDE) + 1); int mx[3] = {}; if (pl && z > 0) for (int64_t k = k0; k < k1; k++) for (int c = 0; c < 3; c++) mx[c] = std::max(mx[c], (int)f.onde[(size_t)(k * 3 + c)]); int h = (int)lround(borne(std::max(mx[0], std::max(mx[1], mx[2] * 3 / 4)) / 255. * g, 0., 1.) * (HAUT - 1)), te = mx[0] >= mx[1] * 6 / 10 && mx[0] > 60 ? 0 : mx[2] > mx[1] ? 2 : 1; if (pl) for (int r = -1; r < NREP; r++) { double q = r < 0 ? (double)e[d].cue : (double)e[d].rep[r]; if (q >= a - 1 && q < z - 1) { te = 3; h = HAUT - 1; } } col[d][i] = te * HAUT + h; }
  }
  // ---- lumière des vrais pads
  bool lumOn = false; void lumieres() {
    bool ac = on(LUM) && (e[0].joue || e[1].joue || e[0].tenu || e[1].tenu); if (!ac) { if (lumOn) { for (int i = 0; i < 16; i++) lumiere.poser(i, 0, 0, 0); lumOn = false; } return; } if (!lumiere.ouvrir()) return; lumOn = true; static const int C[2][3] = {{72, 28, 127}, {0, 104, 96}};
    for (int i = 0; i < 16; i++) { int d = (i & 3) / 2; bool o = on(LU + i); if (bqVue == 0 && (i & 13) == 1 && e[d].joue && e[d].bpm0 > 0) { double q = (e[d].pos - e[d].t0) / (60 * SR / e[d].bpm0); o = q - floor(q) < .3; } int k = o ? 4 : 1; lumiere.poser(i, C[d][0] * k / 4, C[d][1] * k / 4, C[d][2] * k / 4); }
  }
};
constexpr int Regie::FXPAD[8];
}
