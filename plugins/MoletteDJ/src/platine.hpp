// Molette DJ, by White Ritual (Ricardo Gomes) - https://www.whiteritual.fr/ - MIT licence
// Une platine : lecture d'un morceau en mémoire (16 bits, stéréo, 44,1 kHz), tempo, tonalité, boucles, repères, scratch.
// Aucune allocation dans le fil audio. Code écrit pour Molette DJ (MIT).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace mdj {
constexpr double SR = 44100;
constexpr int BLOC = 32, NREP = 8;
template <class T> inline T borne(T x, T a, T b) { return x < a ? a : x > b ? b : x; }
inline double replie(double x) { return x - std::round(x); }  // ramène un écart de temps entre -0,5 et 0,5

class Platine {
 public:
  const int16_t* pcm = nullptr;
  int64_t n = 0, dispo = 0;       // longueur totale, et partie déjà reçue
  double bpm = 0, temps0 = 0;     // grille : tempo d'origine, position du premier temps
  double pos = 0, taux = 1;       // position (échantillons du morceau), vitesse réglée
  double correction = 0;          // petit rattrapage de phase décidé par la synchro
  double pousse = 0;              // poussée momentanée sur le bord de la molette
  double decalage = 0;            // écart de phase voulu par le DJ, en temps
  float demiTons = 0;
  bool joue = false, sync = false, cale = true, tonalite = true, glisse = false;
  bool boucle = false, main_ = false, cueTenu = false;
  double debut = -1, fin = -1, cue = 0, repere[NREP];

  Platine() { std::fill(repere, repere + NREP, -1.); }

  // ---- morceau
  void charger(const int16_t* p, int64_t longueur, double b, double t0) {
    pcm = p; n = longueur; dispo = 0; bpm = b; temps0 = t0;
    pos = gx = 0; joue = boucle = main_ = cueTenu = false; debut = fin = -1; env = 0; fondu = 0;
    correction = pousse = decalage = 0; demiTons = 0; taux = 1; vitesse = 0;
    std::fill(repere, repere + NREP, -1.); cue = std::max(0., t0);
    poser(cue);
  }
  void vider() { charger(nullptr, 0, 0, 0); }
  bool sonne() const { return env > 0; }
  bool plein() const { return pcm && n > 0; }

  // ---- grille
  double battement() const { return bpm > 0 ? 60 * SR / bpm : SR / 2; }
  double tempsA(double x) const { return (x - temps0) / battement(); }
  double posDe(double t) const { return temps0 + t * battement(); }
  double accroche(double x) const { return cale && bpm > 0 ? posDe(std::round(tempsA(x))) : x; }
  double bpmReel() const { return bpm * taux; }

  // ---- transport
  void lancer() { if (plein() && pos < n) { joue = true; } }
  void pause() { joue = false; cueTenu = false; }
  void sauter(double x) {
    x = borne(x, -4 * battement(), (double)n);
    if (boucle && x >= fin) boucle = false;
    poser(x); ombre = x;
  }
  // Bouton CUE : à l'arrêt il pose le repère ou l'écoute tant qu'on appuie ; en lecture il y revient.
  void cueAppui() {
    if (!plein()) return;
    if (joue && !cueTenu) { joue = false; sauter(cue); return; }
    if (std::fabs(pos - cue) > 2) { cue = std::max(0., accroche(pos)); sauter(cue); }
    else { cueTenu = true; joue = true; }
  }
  void cueLache() { if (cueTenu) { cueTenu = false; joue = false; sauter(cue); } }
  // Repères : un appui pose ou rejoint. Calé, le saut garde la phase : le mix ne décroche pas.
  void allerRepere(int i) {
    if (i < 0 || i >= NREP || !plein()) return;
    if (repere[i] < 0) { repere[i] = std::max(0., accroche(pos)); return; }
    allerEnPhase(repere[i]); if (!joue) { joue = true; }
  }
  void effacerRepere(int i) { if (i >= 0 && i < NREP) repere[i] = -1; }
  void sautTemps(double t) {
    if (!plein()) return; double d = t * battement();
    if (boucle) { debut += d; fin += d; }
    poser(borne(pos + d, -4 * battement(), (double)n)); ombre += d;
  }

  // ---- boucles
  void boucler(double t) {
    if (!plein()) return;
    if (boucle && std::fabs((fin - debut) / battement() - t) < 1e-3) { sortir(); return; }
    double g = std::min(1., t), a = boucle ? debut : cale ? posDe(std::floor(tempsA(pos) / g + 1e-6) * g) : pos;
    if (!boucle) ombre = pos;
    debut = a; fin = a + t * battement(); boucle = true; rentrer();
  }
  void sortir() { if (!boucle) return; boucle = false; if (glisse && joue) poser(ombre); }
  void reboucler() { if (boucle) { sortir(); return; } if (fin > debut && debut >= -1e9 && fin > 0) { ombre = pos; boucle = true; if (pos < debut || pos >= fin) poser(debut); } }
  void entree() { if (!plein()) return; debut = accroche(pos); fin = -1; boucle = false; }
  void sortie() { if (debut < 0) return; double f = accroche(pos); if (f <= debut) f = debut + battement(); fin = f; ombre = pos; boucle = true; rentrer(); }
  void taille(double k) {
    if (fin <= debut) return; double l = (fin - debut) * k, b = battement();
    if (l < b / 32 - 1 || l > b * 128 + 1) return;
    fin = debut + l; if (boucle) rentrer();
  }
  double longueur() const { return fin > debut ? (fin - debut) / battement() : 0; }

  // ---- molette : la main tient le disque, ou pousse le bord
  void saisir() { if (!plein() || main_) return; main_ = true; cible = pos; ombre = pos; }
  void tourner(double ech) { if (main_) cible += ech; }
  void lacher() { if (!main_) return; main_ = false; if (glisse && joue) poser(ombre); }

  double vitesseVue() const { return vitesse; }
  double ecartGrain() const { double d = gx - pos; if (boucle && fin > debut) { double l = fin - debut; d -= l * std::round(d / l); } return d; }

  // ---- son : remplit L et R (m <= BLOC)
  void rendre(float* L, float* R, int m) {
    if (!plein()) { std::fill(L, L + m, 0.f); std::fill(R, R + m, 0.f); return; }
    if (main_) { double v = borne((cible - pos) / (.012 * SR), -12., 12.); vitesse += (v - vitesse) * .35; }
    else vitesse = joue ? taux * (1 + correction + pousse) : (env > 0 ? vitesse : 0);
    bool actif = joue || main_; borneL = (double)std::min(n, dispo) - 3;
    double hauteur = std::exp2(demiTons / 12.), r = vitesse / hauteur;
    // L'étirement n'a de sens qu'à vitesse raisonnable ; sinon le disque « tourne » simplement.
    bool etire = !main_ && (tonalite ? r > .4 && r < 2.2 : false);
    double p = etire ? hauteur : vitesse * (tonalite ? 1 : hauteur);
    if (!tonalite && demiTons != 0) etire = true;
    const float pasEnv = 1 / (.004f * (float)SR);
    for (int i = 0; i < m; i++) {
      env = borne(env + (actif ? pasEnv : -pasEnv), 0.f, 1.f);
      if (env <= 0) { L[i] = R[i] = 0; if (!actif) { gx = pos; fondu = 0; } continue; }
      float a, b; lire(gx, a, b);
      if (fondu > 0) {
        float c, d, k = (float)fondu / (float)fonduN; k = k * k * (3 - 2 * k); lire(vx, c, d);
        a += (c - a) * k; b += (d - b) * k; vx += vp; fondu--;
      }
      L[i] = a * env; R[i] = b * env;
      gx += p; if (!actif) continue; // la platine s'arrête : le son s'éteint, la position ne bouge plus
      pos += vitesse; if (glisse) ombre += taux;
      if (boucle && fin > debut) {
        double l = fin - debut;
        if (pos >= fin) pos -= l; else if (main_ && pos < debut) { pos += l; cible += l; }
        if (gx >= fin && vitesse >= 0) { if (!fondu) debutFondu(p, 64); gx -= l; }
      }
      if (std::fabs(p - vitesse) > 1e-6) { if (--reste <= 0) raccorder(p); }
      else if (!fondu && std::fabs(ecartGrain()) > .5) { debutFondu(p, 256); gx = pos; reste = 0; }
    }
    if (main_ && boucle && fin > debut && cible >= fin && pos < fin - (fin - debut) / 2) cible -= fin - debut;
    if (joue && pos >= n) { joue = false; cueTenu = false; }
  }

 private:
  double gx = 0, vx = 0, vp = 1;          // tête de lecture du grain, tête sortante et sa vitesse
  double vitesse = 0, cible = 0, ombre = 0; // ombre : où l'on serait sans la boucle ou le scratch (mode glisse)
  double borneL = 0; int fondu = 0, fonduN = 1, reste = 0; float env = 0;

  void debutFondu(double p, int l) { vx = gx; vp = p; fondu = fonduN = l; }
  void poser(double x) { debutFondu(vitesse, 200); pos = gx = x; if (main_) cible = x; if (env <= 0) fondu = 0; }
  void rentrer() { double l = fin - debut; if (l > 0 && pos >= fin) poser(debut + std::fmod(pos - debut, l)); }
  void allerEnPhase(double x) {
    if (joue && cale && bpm > 0) { double f = replie(tempsA(pos) - tempsA(x)); sauter(x + f * battement()); }
    else sauter(x);
  }
  void lire(double x, float& l, float& r) const {  // interpolation cubique
    if (!(x >= 1) || x >= borneL) { l = r = 0; return; }
    int32_t i = (int32_t)x; float t = (float)(x - i); /* 32 bits : les MPC convertissent mal vers 64 */ const int16_t* q = pcm + 2 * (i - 1); constexpr float K = 1 / 32768.f;
    for (int c = 0; c < 2; c++) {
      float a = q[c], b = q[2 + c], d = q[4 + c], f = q[6 + c];
      float c1 = .5f * (d - a), c2 = a - 2.5f * b + 2 * d - .5f * f, c3 = .5f * (f - a) + 1.5f * (b - d);
      (c ? r : l) = (((c3 * t + c2) * t + c1) * t + b) * K;
    }
  }
  float mono(double x) const {
    if (boucle && x >= fin && fin > debut) x -= fin - debut;
    if (!(x >= 0) || x >= borneL) return 0; int32_t i = (int32_t)x; return (float)pcm[2 * i] + (float)pcm[2 * i + 1];
  }
  // Étirement : on enchaîne des morceaux de son, raccordés là où les ondes se ressemblent le plus.
  void raccorder(double p) {
    double ec = std::fabs(vitesse - p); int s = (int)borne(300 / std::max(ec, 1e-6), 1100., 8000.);
    double x0 = pos + (vitesse - p) * s / 2; constexpr int O = 512, C = 420;
    float ref[O / 4]; for (int i = 0; i < O / 4; i++) ref[i] = mono(gx + p * i * 4);
    double mieux = -1e30, best = 0;
    auto note = [&](double o, int pas) { double c = 0, e = 1e3; for (int i = 0; i < O / 4; i += pas) { float y = mono(x0 + o + p * i * 4); c += ref[i] * y; e += y * y; } return c / std::sqrt(e); };
    for (int o = -C; o <= C; o += 6) { double c = note(o, 2) * (1 - .0001 * std::abs(o)); if (c > mieux) { mieux = c; best = o; } }
    double b0 = best; mieux = -1e30; for (int o = -5; o <= 5; o++) { double c = note(b0 + o, 1); if (c > mieux) { mieux = c; best = b0 + o; } }
    debutFondu(p, O); gx = x0 + best; if (boucle && gx >= fin && fin > debut) gx -= fin - debut; reste = s;
  }
};
}
