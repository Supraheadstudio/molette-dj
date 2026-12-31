// Molette DJ, by White Ritual (Ricardo Gomes) - https://www.whiteritual.fr/ - MIT licence
// Étage d'effets façon DJ, joué aux pads. Ne fait aucune allocation dans le fil audio.
//   effets NOCT-DR (White Ritual, MIT), blocs Clouds, Rings et Warps de Mutable Instruments (Émilie Gillet, MIT),
//   moteurs Hidden Messagez, Bitbratz et DeadStarz de GreasyCratez (MIT). Roulement, inverse, frein, rembobinage et montée : écrits ici.
#pragma once
#include <atomic>
#include <memory>
#include <vector>
#ifndef TEST
#define TEST // version portable de stmlib, sans instructions Cortex-M
#endif
#include "libs/noct/effets.hpp"
#undef TEST
#include "libs/gc/hm_engine.h"
#include "libs/gc/bitbratz_engine.h"
#include "libs/gc/ds_engine.h"
namespace dj {
using labo::bo; using labo::th;
enum Genre { LABO, ROULE, RAFALE, INVERSE, FREIN, REMBOBINE, MONTEE, GRAVE, AIGU, MESSAGE, PUCE, ETOILE };
struct Def { const char* nom; const char* src; int genre, type; float a[4], b[4]; float mix; bool queue; float coupe; float temps; float gain; };
// a et b : les quatre réglages à intensité 0 et 1 ; temps : durée en temps pour les effets calés ; coupe : part du son direct retirée pendant l'appui
static const Def FX[32] = {
  {"Boucle 1/4", "Molette", ROULE, 0, {}, {}, 1, false, 1, 1, 1},
  {"Boucle 1/8", "Molette", ROULE, 0, {}, {}, 1, false, 1, .5f, 1},
  {"Boucle 1/16", "Molette", ROULE, 0, {}, {}, 1, false, 1, .25f, 1},
  {"Rafale", "Molette", RAFALE, 0, {}, {}, 1, false, 1, 1, 1},
  {"Étouffe", "Molette", GRAVE, 0, {}, {}, 1, false, 1, 1, 1},
  {"Allège", "Molette", AIGU, 0, {}, {}, 1, false, 1, 1, 1},
  {"Montée", "Molette", MONTEE, 0, {}, {}, 1, false, 1, 8, 1},
  {"Hachoir", "NOCT-DR", LABO, 17, {0, 0, .2f, .7f}, {0, 0, .75f, 1}, 1, false, 1, .25f, 1},
  {"Inverse", "Molette", INVERSE, 0, {}, {}, 1, false, 1, 2, 1},
  {"Frein", "Molette", FREIN, 0, {}, {}, 1, false, 1, 2, 1},
  {"Rembobine", "Molette", REMBOBINE, 0, {}, {}, 1, false, 1, 2, 1},
  {"Écho", "NOCT-DR", LABO, 20, {0, .45f, .7f, 1}, {0, .88f, .45f, 1}, .75f, true, .55f, .75f, 1},
  {"Phaser", "NOCT-DR", LABO, 14, {0, .5f, .3f, .45f}, {0, 1, .85f, .5f}, .6f, false, 1, 4, 1.05f},
  {"Broyeur", "NOCT-DR", LABO, 3, {.35f, .25f, 0, .9f}, {.85f, .8f, .1f, .8f}, .95f, false, 1, 0, .9f},
  {"Cathédrale", "NOCT-DR", LABO, 36, {.4f, .5f, .15f, .9f}, {.85f, .5f, .25f, 1}, .8f, true, .5f, 0, 1.3f},
  {"Gel", "NOCT-DR", LABO, 25, {1, .3f, .3f, .9f}, {1, .8f, .9f, .7f}, 1, false, 1, 0, 1},

  {"Miroitement", "NOCT-DR", LABO, 23, {.6f, .3f, 1, .5f}, {.9f, .8f, 1, .7f}, .8f, true, .4f, 0, 1.3f},
  {"Brume", "Clouds", LABO, 40, {.5f, .55f, .8f, .5f}, {.93f, .75f, .95f, .5f}, .8f, true, .4f, 0, 1},
  {"Flou", "Clouds", LABO, 41, {.6f, .2f, .9f, .5f}, {1, .85f, .7f, .8f}, .9f, false, 1, 0, 1},
  {"Ensemble", "Rings", LABO, 42, {.3f, .6f, 1, 0}, {1, 1, .9f, .3f}, .8f, false, 1, 0, 1.2f},
  {"Anneau", "Warps", LABO, 43, {.3f, .3f, .3f, .5f}, {.3f, .8f, .75f, .6f}, .85f, false, 1, 0, 1.6f},
  {"Repli", "Warps", LABO, 43, {.02f, .1f, .3f, .5f}, {.02f, .7f, .3f, .5f}, .8f, false, 1, 0, 1.3f},
  {"Grains", "NOCT-DR", LABO, 26, {.35f, .5f, 1, .2f}, {.5f, .9f, 1, 1}, .85f, false, 1, 0, 1},
  {"Résonances", "NOCT-DR", LABO, 11, {.4f, .16f, .4f, .4f}, {.4f, .16f, .9f, .8f}, .75f, true, .6f, 0, .8f},
  {"Voyelles", "NOCT-DR", LABO, 9, {.1f, .5f, .5f, .6f}, {.85f, .55f, .85f, .9f}, .95f, false, 1, 0, 1.1f},
  {"Robot", "NOCT-DR", LABO, 35, {.2f, .1f, .7f, .3f}, {.5f, .6f, .7f, .5f}, .95f, false, 1, 0, 1.4f},
  {"Décaleur", "NOCT-DR", LABO, 13, {.52f, .2f, .6f, .9f}, {.85f, .75f, 1, .9f}, .8f, false, 1, 0, 1},
  {"Acide", "NOCT-DR", LABO, 8, {.2f, .55f, .85f, .3f}, {.65f, .9f, .85f, .6f}, .95f, false, 1, 0, .9f},
  {"Bande usée", "NOCT-DR", LABO, 28, {.35f, .3f, .1f, .5f}, {1, .8f, .55f, .9f}, 1, false, 1, 0, 1},
  {"Messages", "GreasyCratez", MESSAGE, 0, {}, {}, 1, false, 1, 1, 1},
  {"Puce folle", "GreasyCratez", PUCE, 0, {}, {}, 1, false, 1, 0, 1},
  {"Étoile morte", "GreasyCratez", ETOILE, 0, {}, {}, 1, true, .35f, 0, 1}};
static const int NS = 4; static const uint32_t HL = 262144, HM = HL - 1;
inline float division(float temps) { int m = 0; float e = 1e9f; for (int i = 0; i < labo::NDIV; i++) { float d = fabsf(log2f(labo::DIVB[i] / temps)); if (d < e) { e = d; m = i; } } return (float)m / (labo::NDIV - 1); }
struct Place { int pad = -1; bool tenu = false, verrou = false; float re = 0, rs = 0, na = 1; float g = 0, press = 0, inten = .5f, silence = 0, age = 0; uint32_t w0 = 0, pos = 0, lg = 0; double lit = 0, vit = 1; float phase = 0; labo::Sv f[4]; labo::Fx fx; uint32_t ordre = 0; };
class Etage {
 public:
  std::atomic<float> intensite{.5f}, dosage{1}, bpm{120}; std::atomic<int> temps{2}; std::atomic<bool> verrou{false}; std::atomic<uint32_t> allumes{0}, touchesE{0}, coupe{0}; // touchesE : pads tenus à l'écran
  Etage() : hist(new float[HL * 2]()), tamp(new labo::Tampon[NS]()) { for (int i = 0; i < NS; i++) s[i].fx.b = &tamp[i]; }
  void prepare(float sr_) { sr = sr_; hm.prepare(sr); bt.prepare(sr); ds.prepare(sr); hm.reset(); bt.reset(); ds.reset(); }
  void appui(int pad) { if (pad < 0 || pad > 31) return; Place* p = trouve(pad); if (p && p->tenu && (verrou || p->verrou)) { p->tenu = p->verrou = false; return; } prendre(pad); }
  void lache(int pad) { Place* p = trouve(pad); if (p && !p->verrou) p->tenu = false; }
  void pression(int pad, float v) { for (auto& p : s) if (p.pad >= 0 && p.tenu && (pad < 0 || p.pad == pad)) p.press = v; }
  void tout() { for (auto& p : s) p.tenu = p.verrou = false; }
  bool actif() const { for (auto& p : s) if (p.pad >= 0) return true; return false; }
  void rend(float* L, float* R, int n) {
    uint32_t e = touchesE.load(std::memory_order_relaxed), d = e ^ vuE; if (d) { for (int i = 0; i < 32; i++) if (d >> i & 1) (e >> i & 1) ? appui(i) : lache(i); vuE = e; } uint32_t c = coupe.load(); if (c != vuC) { vuC = c; tout(); }
    for (int o = 0; o < n; o += 32) bloc(L + o, R + o, std::min(32, n - o));
    uint32_t a = 0; for (auto& p : s) if (p.pad >= 0 && p.tenu) a |= 1u << p.pad; allumes.store(a, std::memory_order_relaxed);
  }
 private:
  float sr = 44100; std::unique_ptr<float[]> hist; std::unique_ptr<labo::Tampon[]> tamp; uint32_t w = 0, vuE = 0, vuC = 0, compte = 0; double battue = 0; float env = 0; Place s[NS]; labo::Hasard h; hidden::Engine hm; btb::Engine bt; dse::Engine ds;
  Place* trouve(int pad) { for (auto& p : s) if (p.pad == pad) return &p; return nullptr; }
  float duree(float t) const { return t * powf(2, (float)(temps.load() - 2)); }
  float ech(float t) const { return std::max(256.f, std::min((float)labo::TL - 64, duree(t) * 60 / bpm.load() * sr)); }
  void prendre(int pad) {
    Place* p = trouve(pad); bool suite = p != nullptr; if (!p) { for (auto& q : s) if (q.pad < 0) { p = &q; break; } if (!p) for (auto& q : s) if (!q.tenu && (!p || q.ordre < p->ordre)) p = &q; if (!p) for (auto& q : s) if (!p || q.ordre < p->ordre) p = &q; }
    const Def& D = FX[pad]; p->tenu = true; p->verrou = verrou.load(); p->ordre = ++compte; p->press = 0; p->silence = 0; if (suite && D.queue) return;
    p->pad = pad; p->re = p->rs = 0; p->na = 1; p->g = 0; p->age = 0; p->inten = intensite; p->w0 = w; p->pos = 0; p->lit = 0; p->vit = 1; p->phase = 0; for (auto& f : p->f) f = labo::Sv();
    p->lg = (uint32_t)ech(D.temps > 0 ? D.temps : 1); if (D.genre == LABO) { float q[4]; regler(D, *p, q); p->fx.init(D.type, q); if (D.type == 25 || D.type == 26) for (uint32_t j = 0; j < (uint32_t)labo::TL; j++) { p->fx.b->l[(0u - j) & labo::TM_] = hist[2 * ((w - 1 - j) & HM)]; p->fx.b->r[(0u - j) & labo::TM_] = hist[2 * ((w - 1 - j) & HM) + 1]; } } if (D.genre == MESSAGE) hm.reset(); if (D.genre == PUCE) bt.reset(); if (D.genre == ETOILE) ds.reset(); if (actifs() == 1) battue = 0;
  }
  int actifs() const { int k = 0; for (auto& p : s) k += p.pad >= 0; return k; }
  void regler(const Def& D, const Place& p, float* q) const { for (int i = 0; i < 4; i++) q[i] = D.a[i] + (D.b[i] - D.a[i]) * p.inten; if (D.temps > 0) q[0] = division(duree(D.temps)); }
  float hl(double x, int c) const { uint32_t i = (uint32_t)(int64_t)floor(x); float f = (float)(x - floor(x)); float a = hist[2 * (i & HM) + c], b = hist[2 * ((i + 1) & HM) + c]; return a + (b - a) * f; }
  void bloc(float* L, float* R, int n) {
    for (int i = 0; i < n; i++) { hist[2 * ((w + i) & HM)] = L[i]; hist[2 * ((w + i) & HM) + 1] = R[i]; } bool la = actif();
    if (la) { float m = 0; for (int i = 0; i < n; i++) m = std::max(m, std::max(fabsf(L[i]), fabsf(R[i]))); env += (std::min(1.f, m) - env) * (m > env ? .5f : .06f); Place* t[NS]; int k = 0; for (auto& p : s) if (p.pad >= 0) t[k++] = &p; std::sort(t, t + k, [](Place* a, Place* b) { return a->ordre < b->ordre; }); for (int i = 0; i < k; i++) place(*t[i], L, R, n); battue += n * bpm.load() / 60. / sr; } else battue = 0;
    w += (uint32_t)n;
  }
  void place(Place& p, float* L, float* R, int n) {
    const Def& D = FX[p.pad]; float x[32], y[32], dt = (float)n / sr; p.age += dt; float ci = bo(intensite.load() + p.press * .5f, 0, 1); p.inten += (ci - p.inten) * .06f; float pas = 1 / (.006f * sr), g0 = p.g;
    for (int i = 0; i < n; i++) { p.g = bo(p.g + (p.tenu ? pas : -pas), 0, 1); float e = D.queue ? p.g : 1; x[i] = L[i] * e; y[i] = R[i] * e; }
    float ea = 0, sa = 0; for (int i = 0; i < n; i++) ea += L[i] * L[i] + R[i] * R[i]; rendre(D, p, x, y, n); for (int i = 0; i < n; i++) sa += x[i] * x[i] + y[i] * y[i];
    // aucun effet ne doit sauter plus fort que le morceau
    if (p.tenu) { ea /= (float)n; sa /= (float)n; p.re += (ea - p.re) * .004f; p.rs += (sa * D.gain * D.gain - p.rs) * (sa * D.gain * D.gain > p.rs ? .02f : .004f); float c = std::isfinite(p.rs) && p.rs > 1e-8f ? std::min(1.f, sqrtf((p.re + 1e-7f) / p.rs) * (D.queue ? .85f : 1.1f)) : 1; p.na += (c - p.na) * (c < p.na ? .1f : .01f); }
    float mx = D.mix * D.gain * p.na * dosage.load(), dc = D.coupe * std::min(1.f, dosage.load()), pic = 0;
    for (int i = 0; i < n; i++) { g0 = bo(g0 + (p.tenu ? pas : -pas), 0, 1); if (!std::isfinite(x[i])) x[i] = 0; if (!std::isfinite(y[i])) y[i] = 0; x[i] = bo(x[i], -2, 2); y[i] = bo(y[i], -2, 2); pic = std::max(pic, std::max(fabsf(x[i]), fabsf(y[i]))); float wg = (D.queue ? 1 : g0) * mx, dg = 1 - dc * (D.queue ? 1 : D.mix) * g0; L[i] = L[i] * dg + x[i] * wg; R[i] = R[i] * dg + y[i] * wg; }
    if (!p.tenu) { if (!D.queue) { if (p.g <= 0) p.pad = -1; } else { p.silence = pic < .0006f ? p.silence + dt : 0; if (p.age > 0) p.phase += dt; if (p.silence > .4f || p.phase > 9) p.pad = -1; } } else if (D.queue) p.phase = 0;
  }
  void rendre(const Def& D, Place& p, float* x, float* y, int n) {
    float in = p.inten;
    switch (D.genre) {
      case LABO: { float q[4]; regler(D, p, q); labo::Ctx c; c.sr = sr; c.bpm = bpm; c.temps = battue; c.joue = true; c.env = env; p.fx.rend(x, y, n, q, c); break; }
      case ROULE: case RAFALE: { auto* b = p.fx.b; if (D.genre == RAFALE && p.pos >= p.lg * 2 && p.lg > ech(1.f / 16)) { p.pos = p.lg; p.lg /= 2; } const float gh = tanf(3.14159f * bo(25 * powf(45, std::max(0.f, in - .5f) * 2) / sr, .0005f, .3f)); bool fi = in > .52f;
        for (int i = 0; i < n; i++) { uint32_t q = p.pos; if (q < p.lg && p.vit == 1) { b->l[q] = x[i]; b->r[q] = y[i]; } if (q >= p.lg) p.vit = 0; uint32_t k = q % p.lg; float f = p.vit == 1 ? 1 : std::min(1.f, std::min((float)k, (float)(p.lg - k)) / 90); if (p.vit != 1) { x[i] = b->l[k] * f; y[i] = b->r[k] * f; } p.pos++; if (fi) { p.f[0].p(x[i], gh, 1.2f); p.f[1].p(y[i], gh, 1.2f); x[i] = p.f[0].ha; y[i] = p.f[1].ha; } } break; }
      case INVERSE: { for (int i = 0; i < n; i++) { uint32_t k = p.pos % p.lg; if (!k) p.w0 = w + (uint32_t)i; float f = std::min(1.f, std::min((float)k, (float)(p.lg - k)) / 160); double q = (double)p.w0 - (double)k; x[i] = hl(q, 0) * f; y[i] = hl(q, 1) * f; p.pos++; } break; }
      case FREIN: { float T = (.35f + in * 1.6f) * std::max(.5f, std::min(2.f, duree(1))) * sr; for (int i = 0; i < n; i++) { float t = (float)p.pos / T; p.vit = t < 1 ? 1 - t : 0; double q = (double)p.w0 + p.lit; float f = bo((float)p.vit * 6, 0, 1); x[i] = hl(q, 0) * f; y[i] = hl(q, 1) * f; p.lit += p.vit; p.pos++; } break; }
      case REMBOBINE: { float T = (.5f + in * .9f) * sr, vm = 2.2f + in * 1.6f; for (int i = 0; i < n; i++) { float t = (float)p.pos / T; float v = t < 1 ? -vm * sinf(3.14159f * powf(t, .55f)) : 0; p.vit += (v - p.vit) * .004; p.lit += p.vit; if (p.lit < -170000) p.lit = -170000; double q = (double)p.w0 + std::min(0., p.lit); float f = bo((float)fabs(p.vit) * 5, 0, 1); x[i] = hl(q, 0) * f; y[i] = hl(q, 1) * f; p.pos++; } break; }
      case GRAVE: case AIGU: { float t = bo(p.age * bpm.load() / 60 / std::max(.25f, duree(1)), 0, 1), k = t * (.35f + .65f * in); float hz = D.genre == GRAVE ? 18000 * powf(.006f, k) : 25 * powf(200, k); float gg = labo::gtan(hz, sr); for (int i = 0; i < n; i++) { p.f[0].p(x[i], gg, .55f); p.f[1].p(y[i], gg, .55f); float a = D.genre == GRAVE ? p.f[0].lo : p.f[0].ha, b = D.genre == GRAVE ? p.f[1].lo : p.f[1].ha; p.f[2].p(a, gg, 1.4f); p.f[3].p(b, gg, 1.4f); x[i] = D.genre == GRAVE ? p.f[2].lo : p.f[2].ha; y[i] = D.genre == GRAVE ? p.f[3].lo : p.f[3].ha; } break; }
      case MONTEE: { float t = bo(p.age * bpm.load() / 60 / duree(8), 0, 1), gg = labo::gtan(30 * powf(70, t), sr), gb = labo::gtan(400 * powf(25, t), sr), am = t * t * (.05f + .2f * in) * std::min(1.f, env * 4), pr = powf(2, 1 + floorf(t * 3.99f)) * bpm.load() / 60 / sr; for (int i = 0; i < n; i++) { p.f[0].p(x[i], gg, .9f); p.f[1].p(y[i], gg, .9f); p.f[2].p(h.b(), gb, .5f); p.f[3].p(h.b(), gb, .5f); p.lit += pr; if (p.lit >= 1) p.lit -= 1; float tr = 1 - t * .7f * in * (float)p.lit; x[i] = p.f[0].ha * tr + p.f[2].ba * am; y[i] = p.f[1].ha * tr + p.f[3].ba * am; } break; }
      case MESSAGE: { hidden::Controls c; c.sizeMs = bo(duree(1) * 60000 / bpm.load(), 60, 1400); c.chaos = in; c.mix = 1; c.feedback = in * .5f; c.smear = .25f; c.jumpSemis = 12; hm.process(x, y, x, y, n, c); break; }
      case PUCE: { btb::Settings c; c.sampleRate = 60 - 35 * in; c.bits = 62 - 34 * in; c.filter = 112; c.mix = 127; c.level = 64; c.stutter = 20 + 70 * in; c.bpm = bpm; bt.set(c); bt.process(x, y, x, y, n); break; }
      case ETOILE: { dse::Settings c; c.pitch1 = 64; c.pitch2 = 100; c.decay = 60 + 50 * in; c.crush = 64 - 20 * in; c.mix = 127; c.filter = 70; c.trails = true; ds.set(c); ds.process(x, y, x, y, n); break; }
    }
  }
};
// Tempo : enveloppe des attaques au fil du décodage, puis autocorrélation.
struct Tempo {
  static const int N = 2048, SAUT = 256; float e[N] = {}, S[421] = {}, poids = 0; int k = 0, n = 0, dep = 0; float a = 0, b = 0, lb = 0, pb = 0, pa = 0; int c = 0;
  void vider() { k = n = dep = c = 0; poids = 0; std::fill(S, S + 421, 0.f); a = b = lb = pb = pa = 0; }
  void pousse(const float* x, size_t m) { for (size_t i = 0; i < m; i++) { float v = (x[2 * i] + x[2 * i + 1]) * .5f; if (!(fabsf(v) < 8)) v = 0; lb += (v - lb) * .02f; b += lb * lb; a += (v - lb) * (v - lb); if (++c == SAUT) { float q = logf(1e-6f + b), r = logf(1e-6f + a); e[k] = n ? std::max(0.f, q - pb) + .7f * std::max(0.f, r - pa) : 0; pb = q; pa = r; a = b = 0; c = 0; k = (k + 1) % N; if (n < N) n++; dep++; } } }
  bool pret() const { return n >= 1024 && dep >= 512; }
  float calcule() { dep = 0; std::vector<float> x((size_t)n); float m = 0; for (int i = 0; i < n; i++) { x[(size_t)i] = e[((k - n + i) % N + N) % N]; m += x[(size_t)i]; } m /= (float)n; for (float& v : x) v = std::min(v, m * 8) - m; auto ac = [&](int l) { float s = 0; for (int i = l; i < n; i++) s += x[(size_t)i] * x[(size_t)(i - l)]; return s / (float)(n - l); }; std::vector<float> r(720, 0.f); int mx = std::min(719, n * 2 / 3); for (int l = 24; l <= mx; l++) r[(size_t)l] = ac(l); float z = ac(0); if (z <= 1e-9f) return 0;
    const float fps = 44100.f / SAUT; float best = 0, tr = 0; for (int u = 0; u <= 420; u++) { float bp = 70 + .25f * (float)u; float L = 60 * fps / bp, s = 0; for (int j = 1; j <= 4; j++) { float q = L * (float)j; if (q > (float)mx - 1) break; int i = (int)q; float f = q - (float)i; s += (r[(size_t)i] * (1 - f) + r[(size_t)i + 1] * f) * (j == 4 ? 1.2f : j == 2 ? 1.f : .7f); } float p = log2f(bp / 122) / .9f; s *= expf(-.5f * p * p); S[u] = S[u] * .9f + s / z; if (S[u] > best) { best = S[u]; tr = bp; } } poids = poids * .9f + 1; return best > poids * .1f ? tr : 0; }
};
}
