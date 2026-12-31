// Molette DJ, by White Ritual (Ricardo Gomes) - https://www.whiteritual.fr/ - MIT licence
// Deux platines, la synchro, la table de mixage, les effets de Molette, le casque et le limiteur.
#pragma once
#include "dj.hpp"
#include "platine.hpp"
namespace mdj {
// filtre à variables d'état dont les coefficients sont calculés une fois : aucune division par échantillon (lente sur les MPC 32 bits)
struct Coef { float g, k, a1, a2; static Coef de(float g, float k) { float a = 1 / (1 + g * (g + k)); return {g, k, a, g * a}; } };
typedef float V4 __attribute__((vector_size(16))); // A gauche, A droite, B gauche, B droite : les quatre voies d'un coup (NEON)
template <class F> struct SveT { F a{}, b{}, lo{}, ha{}; void p(F x, const Coef& c) { F v3 = x - b, v1 = c.a1 * a + c.a2 * v3, v2 = b + c.g * v1; a = 2 * v1 - a; b = 2 * v2 - b; lo = v2; ha = x - c.k * v1 - v2; } };
typedef SveT<float> Sve;
struct Filtre2 { SveT<V4> a, b; };  // Linkwitz-Riley 24 dB/octave : deux étages Butterworth
struct Isolateur {                  // égaliseur 3 bandes : chaque bande peut être coupée entièrement
  Filtre2 b1, h1, b2, h2, pb, ph; V4 g[3] = {{1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 1}};
  static V4 bas(Filtre2& f, V4 x, const Coef& w) { f.a.p(x, w); f.b.p(f.a.lo, w); return f.b.lo; }
  static V4 haut(Filtre2& f, V4 x, const Coef& w) { f.a.p(x, w); f.b.p(f.a.ha, w); return f.b.ha; }
  V4 passe(V4 x, const Coef& w1, const Coef& w2) {
    V4 lo = bas(b1, x, w1), re = haut(h1, x, w1), mi = bas(b2, re, w2), ai = haut(h2, re, w2);
    lo = bas(pb, lo, w2) + haut(ph, lo, w2);  // même retard de phase que les deux autres bandes
    return lo * g[0] + mi * g[1] + ai * g[2];
  }
};
struct Tranche {
  float gain = 1, autoGain = 1, eq[3] = {1, 1, 1}, filtre = 0, volume = 1; bool coupe[3] = {}, casque = false;
  Sve fs[2]; int repos = 0; float vL = 1, fL = 0, xL = 1, vu = 0; dj::Etage fx;
};
class Moteur {
 public:
  Platine p[2]; Tranche t[2];
  float croise = .5f, maitreVol = .8f, casqueVol = .8f, casqueMix = 0; int courbe = 0, meneuse = 0; float vuG = 0, vuD = 0, reduction = 1;
  Moteur() { for (auto& x : t) x.fx.prepare((float)SR); }

  // ---- morceaux
  void charger(int d, const int16_t* pcm, int64_t n, double bpm, double t0, float ag) {
    bool suivre = p[1 - d].joue && (p[0].sync || p[1].sync);
    p[d].charger(pcm, n, bpm, t0); t[d].autoGain = ag; t[d].fx.tout();
    p[d].sync = suivre && bpm > 0; if (suivre) { p[1 - d].sync = true; meneuse = 1 - d; suivreTempo(d); }
  }
  // ---- transport, avec départ calé sur l'autre platine
  void lecture(int d) { if (p[d].cueTenu) { p[d].cueTenu = false; return; } if (p[d].joue) p[d].pause(); else { p[d].lancer(); aligner(d); } }
  void repere(int d, int i) { bool arret = !p[d].joue; bool pose = p[d].repere[borne(i, 0, NREP - 1)] < 0; p[d].allerRepere(i); if (arret && !pose) aligner(d); }
  void lacher(int d) { bool g = p[d].glisse; p[d].lacher(); if (!g) aligner(d); }
  void pousser(int d, double v) { bool fin = p[d].pousse != 0 && v == 0; p[d].pousse = v; if (fin && lie()) p[1 - meneuse].decalage = ecart(true); }

  // ---- synchro : la meneuse donne le tempo et la phase, l'autre suit
  void synchro(int d) {
    auto &a = p[d], &o = p[1 - d];
    if (a.sync) { a.sync = false; a.correction = 0; a.decalage = 0; return; }
    if (a.bpm <= 0 || o.bpm <= 0) return;
    a.sync = true; meneuse = 1 - d; a.decalage = 0; suivreTempo(d); aligner(d);
  }
  void tempo(int d, double r) {
    r = borne(r, .4, 2.); if (p[d].sync && d != meneuse && p[meneuse].bpm > 0) { p[meneuse].taux = r * p[d].bpm / facteur() / p[meneuse].bpm; suivreTempo(d); }
    else { p[d].taux = r; if (lie()) suivreTempo(1 - meneuse); }
  }
  bool lie() const { return p[1 - meneuse].sync && p[0].bpm > 0 && p[1].bpm > 0; }

  // ---- son : sortie générale (gL, gR) et casque (cL, cR)
  void rendre(float* gL, float* gR, float* cL, float* cR, int n) { for (int o = 0; o < n; o += BLOC) bloc(gL + o, gR + o, cL + o, cR + o, std::min(BLOC, n - o)); }

  // écart de phase entre la suiveuse et la meneuse, en temps de la suiveuse
  double ecart(bool brut = false) const { const auto &m = p[meneuse], &s = p[1 - meneuse]; return replie(s.tempsA(s.pos) - m.tempsA(m.pos) * facteur() - (brut ? 0 : s.decalage)); }

 private:
  float retL[64] = {}, retR[64] = {}; int ri = 0; float lim = 1;
  // un morceau à 170 suit un morceau à 85 : on choisit le rapport 1/2, 1 ou 2 le plus proche
  double facteur() const { const auto &m = p[meneuse], &s = p[1 - meneuse]; double r = m.bpmReel() / std::max(1., s.bpm), f = 1; while (r * f > 1.4143) f /= 2; while (r * f < .7071 && f < 8) f *= 2; return f; }
  void suivreTempo(int d) { if (p[1 - d].bpm > 0 && p[d].bpm > 0) p[d].taux = p[1 - d].bpmReel() * facteurDe(d) / p[d].bpm; }
  double facteurDe(int d) const { double r = p[1 - d].bpmReel() / std::max(1., p[d].bpm), f = 1; while (r * f > 1.4143) f /= 2; while (r * f < .7071 && f < 8) f *= 2; return f; }
  bool fractionnee(const Platine& q) const { return q.boucle && std::fabs(replie(q.longueur())) > 1e-3; }
  void aligner(int d) {
    auto& a = p[d]; if (!lie() || !a.joue || !p[1 - d].joue || !a.cale || fractionnee(a) || fractionnee(p[1 - d])) return;
    if (d == meneuse) { if (!a.sync) return; meneuse = 1 - d; suivreTempo(d); }
    double e = ecart(); a.sauter(a.pos - e * a.battement());
  }
  void suivre() {
    if (p[0].sync && p[1].sync) { if (!p[meneuse].joue && p[1 - meneuse].joue) { meneuse = 1 - meneuse; p[meneuse].correction = 0; p[meneuse].decalage = 0; } }
    else if (p[0].sync != p[1].sync) meneuse = p[0].sync ? 1 : 0;
    p[meneuse].correction = 0; auto &m = p[meneuse], &s = p[1 - meneuse]; if (!lie() || !m.joue) { s.correction = 0; return; }
    suivreTempo(1 - meneuse);
    bool libre = !s.joue || s.main_ || m.main_ || s.pousse != 0 || m.pousse != 0 || fractionnee(s) || fractionnee(m);
    s.correction = libre ? 0 : borne(-ecart() * s.battement() / (.35 * SR), -.03, .03);
  }
  static float bandeGain(float k, bool c) { return c ? 0 : k; }
  void bloc(float* gL, float* gR, float* cL, float* cR, int n) {
    suivre(); float a[2][BLOC], b[2][BLOC]; static const Coef w1 = Coef::de(tanf(3.14159265f * 250 / (float)SR), 1.41421356f), w2 = Coef::de(tanf(3.14159265f * 2500 / (float)SR), 1.41421356f);
    std::fill(gL, gL + n, 0.f); std::fill(gR, gR + n, 0.f); std::fill(cL, cL + n, 0.f); std::fill(cR, cR + n, 0.f); bool pre = t[0].casque || t[1].casque;
    bool vif[2];
    for (int d = 0; d < 2; d++) {
      auto& q = t[d]; bool vit = p[d].joue || p[d].main_ || p[d].sonne() || q.fx.actif(); q.repos = vit ? 0 : std::min(q.repos + n, 1 << 20);
      vif[d] = q.repos <= 22050; if (vif[d]) p[d].rendre(a[d], b[d], n); else { q.vu *= .98f; std::fill(a[d], a[d] + n, 0.f); std::fill(b[d], b[d] + n, 0.f); } // arrêtée depuis une demi-seconde : aucun calcul
    }
    if (vif[0] || vif[1]) {
      V4 cible[3]; for (int k = 0; k < 3; k++) { float x = bandeGain(t[0].eq[k], t[0].coupe[k]), y = bandeGain(t[1].eq[k], t[1].coupe[k]); cible[k] = V4{x, x, y, y}; }
      float ga = t[0].gain * t[0].autoGain, gb = t[1].gain * t[1].autoGain; V4 gc = {ga, ga, gb, gb};
      for (int i = 0; i < n; i++) { gL4 += (gc - gL4) * .004f; for (int k = 0; k < 3; k++) iso.g[k] += (cible[k] - iso.g[k]) * .006f; V4 x = {a[0][i], b[0][i], a[1][i], b[1][i]}; x = iso.passe(x * gL4, w1, w2); a[0][i] = x[0]; b[0][i] = x[1]; a[1][i] = x[2]; b[1][i] = x[3]; }
    }
    for (int d = 0; d < 2; d++) {
      auto& q = t[d]; if (!vif[d]) continue;
      float x = croise * 2 - 1, cx = d ? x : -x; // courbe douce : somme constante en puissance ; courbe franche : pour couper net
      float xf = courbe ? borne((cx + 1) * 12.f, 0.f, 1.f) : cx >= 0 ? 1.f : cosf(cx * 1.5707963f);
      q.fx.bpm.store((float)(p[d].bpm > 0 ? p[d].bpmReel() : 120), std::memory_order_relaxed); float pic = 0;
      q.fL += (q.filtre - q.fL) * .08f; float f = q.fL, af = std::fabs(f);
      { // un seul bouton : à gauche on enlève les aigus, à droite les graves
        if (af < .001f) { q.fs[0] = q.fs[1] = Sve(); } else {
        float hz = f < 0 ? 18000 * powf(.0045f, af) : 22 * powf(330, af), g = tanf(3.14159265f * std::min(hz, 19000.f) / (float)SR), m = borne((af - .02f) * 25, 0.f, 1.f); const Coef cf = Coef::de(g, .85f);
        for (int i = 0; i < n; i++) { q.fs[0].p(a[d][i], cf); q.fs[1].p(b[d][i], cf); if (m > 0) { a[d][i] += ((f < 0 ? q.fs[0].lo : q.fs[0].ha) - a[d][i]) * m; b[d][i] += ((f < 0 ? q.fs[1].lo : q.fs[1].ha) - b[d][i]) * m; } } }
      }
      q.fx.rend(a[d], b[d], n);
      for (int i = 0; i < n; i++) {
        q.vL += (q.volume * q.volume - q.vL) * .006f; q.xL += (xf - q.xL) * .02f;
        float l = a[d][i], r = b[d][i]; pic = std::max(pic, std::max(std::fabs(l), std::fabs(r))); if (q.casque) { cL[i] += l; cR[i] += r; }
        gL[i] += l * q.vL * q.xL; gR[i] += r * q.vL * q.xL;
      }
      q.vu = std::max(pic, q.vu * .996f);
    }
    float pg = 0, pd = 0;
    for (int i = 0; i < n; i++) { // limiteur : 64 échantillons d'avance, plafond à -0,3 dB
      float l = gL[i] * maitreVol, r = gR[i] * maitreVol, e = std::max(std::fabs(l), std::fabs(r)), c = e > .966f ? .966f / e : 1; lim = c < lim ? c : lim + (1 - lim) * .00025f; lisse += (lim - lisse) * (lim < lisse ? .09f : .01f);
      float sl = retL[ri], sr = retR[ri]; retL[ri] = l; retR[ri] = r; ri = (ri + 1) & 63;
      gL[i] = borne(sl * lisse, -.99f, .99f); gR[i] = borne(sr * lisse, -.99f, .99f); pg = std::max(pg, std::fabs(gL[i])); pd = std::max(pd, std::fabs(gR[i]));
      float k = pre ? casqueMix : 1; cL[i] = borne((cL[i] * (1 - k) + gL[i] * k) * casqueVol, -1.f, 1.f); cR[i] = borne((cR[i] * (1 - k) + gR[i] * k) * casqueVol, -1.f, 1.f);
    }
    reduction = lisse; vuG = std::max(pg, vuG * .996f); vuD = std::max(pd, vuD * .996f);
  }
  float lisse = 1; Isolateur iso; V4 gL4 = {1, 1, 1, 1};
};
}
