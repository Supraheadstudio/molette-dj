// Molette DJ, by White Ritual (Ricardo Gomes) - https://www.whiteritual.fr/ - MIT licence
// Analyse d'un morceau : tempo, premier temps, tonalité, volume, forme d'onde. Se fait hors du fil audio.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "labo.hpp"
namespace mdj {
struct Resultat { double bpm = 0, temps0 = 0; int ton = -1; float gain = 1, confiance = 0; };
constexpr int PAS_ONDE = 294; // 150 colonnes par seconde
inline void fft(std::vector<float>& re, std::vector<float>& im) {
  size_t n = re.size(); for (size_t i = 1, j = 0; i < n; i++) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j |= b; if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); } }
  for (size_t l = 2; l <= n; l <<= 1) { double a = -2 * M_PI / (double)l; std::vector<float> c(l / 2), s(l / 2); for (size_t k = 0; k < l / 2; k++) { c[k] = (float)cos(a * (double)k); s[k] = (float)sin(a * (double)k); }
    for (size_t i = 0; i < n; i += l) for (size_t k = 0; k < l / 2; k++) { size_t p = i + k, q = p + l / 2; float x = re[q] * c[k] - im[q] * s[k], y = re[q] * s[k] + im[q] * c[k]; re[q] = re[p] - x; im[q] = im[p] - y; re[p] += x; im[p] += y; } }
}
class Analyse {
 public:
  Resultat r; std::vector<uint8_t> onde; // 3 octets par colonne : graves, médiums, aigus
  void faire(const int16_t* x, int64_t n) {
    r = Resultat(); enveloppes(x, n); tempo(x, n); tonalite(x, n);
  }
 private:
  static constexpr int H = 128; std::vector<float> eg, ea, et, bd; // attaques dans les graves et dans le reste, une valeur tous les 128 échantillons
  static double fps() { return 44100. / H; }
  void enveloppes(const int16_t* x, int64_t n) {
    onde.assign((size_t)((n + PAS_ONDE - 1) / PAS_ONDE) * 3, 0); size_t m = (size_t)(n / H); eg.assign(m, 0); ea.assign(m, 0);
    et.assign(m, 0); bd.assign(m * 6, 0); static const float FB[5] = {200, 500, 1200, 3000, 7000}; labo::Sv fb[5]; float gb[5], sx[6] = {}, px[6] = {}; for (int c = 0; c < 5; c++) gb[c] = tanf(3.14159f * FB[c] / 44100);
    labo::Sv f1, f2, f3; const float g1 = tanf(3.14159f * 150 / 44100), g2 = tanf(3.14159f * 2000 / 44100), ga = tanf(3.14159f * 110 / 44100); float pg = -14, pa = -14, sg = 0, sa = 0; float mx[3] = {}; double e = 0; int ne = 0; std::vector<float> blocs; double sb = 0; int nb = 0;
    for (int64_t i = 0; i < n; i++) {
      float v = ((float)x[2 * i] + (float)x[2 * i + 1]) * (.5f / 32768); f1.p(v, g1, 1.414f); f2.p(v, g2, 1.414f); f3.p(v, ga, 1.414f); float b = f1.lo, h = f2.ha, md = v - b - h;
      mx[0] = std::max(mx[0], fabsf(b)); mx[1] = std::max(mx[1], fabsf(md)); mx[2] = std::max(mx[2], fabsf(h)); sg += f3.lo * f3.lo; sa += (v - b) * (v - b); sb += v * v; nb++; { float rs = v; for (int c = 0; c < 5; c++) { fb[c].p(rs, gb[c], 1.414f); sx[c] += fb[c].lo * fb[c].lo; rs = fb[c].ha; } sx[5] += rs * rs; }
      if ((i + 1) % H == 0) { size_t k = (size_t)(i / H); float lg = logf(3e-5f + sg / H), la = logf(3e-5f + sa / H); if (k < m) { eg[k] = std::max(0.f, lg - pg); ea[k] = std::max(0.f, la - pa); } pg += (lg - pg) * .5f; pa += (la - pa) * .5f; sg = sa = 0; float at = 0; for (int c = 0; c < 6; c++) { float l = log1pf(sqrtf(sx[c] / H) * 300); if (k < m) bd[k * 6 + (size_t)c] = l; if (i >= H) at += std::max(0.f, l - px[c]); px[c] += (l - px[c]) * .5f; sx[c] = 0; } if (k < m) et[k] = at; }
      if ((i + 1) % PAS_ONDE == 0 || i + 1 == n) { size_t k = (size_t)(i / PAS_ONDE) * 3; for (int c = 0; c < 3; c++) { onde[k + (size_t)c] = (uint8_t)std::min(255.f, mx[c] * 255 * (c == 2 ? 1.6f : 1.f)); mx[c] = 0; } }
      if (nb == 17640) { blocs.push_back((float)(sb / nb)); sb = 0; nb = 0; }
    }
    { const int V = 170; double s = 0; std::vector<float> o(m); for (size_t i = 0; i < m; i++) { s += et[i]; if (i >= 2 * (size_t)V) s -= et[i - 2 * V]; if (i >= (size_t)V) o[i - V] = (float)(s / (2 * V)); } for (size_t i = 0; i < m; i++) et[i] = std::max(0.f, et[i] - o[i]); }
    (void)e; (void)ne; // volume : moyenne des passages forts, pour ne pas compter les silences
    std::sort(blocs.begin(), blocs.end()); double s = 0; int c = 0; for (size_t i = blocs.size() / 2; i < blocs.size(); i++) { s += blocs[i]; c++; } float db = c && s > 0 ? 10 * log10f((float)(s / c)) : -14; r.gain = powf(10, std::min(9.f, std::max(-9.f, -13 - db)) / 20);
  }
  static double energie(const std::vector<float>& e, double per) { // force d'une battue régulière sur tout le morceau
    double t = 0; for (int h = 1; h <= 4; h++) { double w = 2 * M_PI * h / per, cr = cos(w), ci = sin(w), a = 1, b = 0, x = 0, y = 0; int k = 0; for (float v : e) { x += v * a; y += v * b; double na = a * cr - b * ci; b = a * ci + b * cr; a = na; if (++k == 4096) { double q = 1 / sqrt(a * a + b * b); a *= q; b *= q; k = 0; } } t += sqrt(x * x + y * y) * (h == 1 ? 1 : h == 2 ? .7 : .5); } return t;
  }
  void tempo(const int16_t* x, int64_t n) {
    size_t m = eg.size(); if (m < 2000) return; std::vector<float> e(m); double mo = 0; for (size_t i = 0; i < m; i++) { e[i] = std::min(6.f, eg[i]) + .8f * std::min(6.f, ea[i]); mo += e[i]; } mo /= (double)m; if (mo < 1e-4) return; for (auto& v : e) v -= (float)mo;
    // 1. autocorrélation (sur l'enveloppe réduite 2x) : périodicités de 1 à 4 temps
    size_t q = m / 2; std::vector<float> d(q); for (size_t i = 0; i < q; i++) d[i] = e[2 * i] + e[2 * i + 1]; double f2 = fps() / 2, conf = 0;
    auto cherche = [&](size_t de, size_t n) { const float* g = d.data() + de; int mx = (int)std::min<size_t>(n / 2, 720); std::vector<double> ac((size_t)mx + 2, 0.); double z = 0; for (size_t i = 0; i < n; i++) z += g[i] * g[i]; if (z <= 0) return 0.;
      for (int l = 40; l <= mx; l++) { double s = 0; for (size_t i = (size_t)l; i < n; i++) s += g[i] * g[i - (size_t)l]; ac[(size_t)l] = s / z * (double)n / (double)(n - (size_t)l); }
      double best = -1e9, bp = 0, somme = 0; int nb = 0;
      for (double b = 68; b <= 190; b += .2) { double L = 60 * f2 / b, s = 0; for (int j = 1; j <= 4; j++) { double u = L * j; if (u >= mx) break; int i = (int)u; double t = u - i; s += (ac[(size_t)i] * (1 - t) + ac[(size_t)i + 1] * t) * (j == 1 ? 1 : j == 2 ? 1 : j == 4 ? 1.2 : .6); } double p = log2(b / 122) / .85; s *= exp(-.5 * p * p); somme += fabs(s); nb++; if (s > best) { best = s; bp = b; } }
      if (best <= 0) return 0.; conf = best / (somme / nb + 1e-9); return bp; };
    double bp = cherche(0, q); if (bp <= 0) return; r.confiance = (float)conf;
    // Le morceau entier peut tromper (un 11/8 du vrai tempo, par exemple) : trois passages votent, et deux voix d'accord l'emportent.
    if (q > 12000) { double v[3]; for (int k = 0; k < 3; k++) v[k] = cherche(q / 8 + q / 4 * (size_t)k, q / 4); auto pr = [](double x, double y) { return x > 0 && y > 0 && fabs(x - y) < .012 * y; };
      if (!pr(v[0], bp) && !pr(v[1], bp) && !pr(v[2], bp)) { if (pr(v[0], v[1]) || pr(v[1], v[2])) bp = v[1]; else if (pr(v[0], v[2])) bp = v[0]; } }
    // 2. réglage fin sur la durée entière, puis arrondi au tempo rond s'il convient aussi bien
    double c = bp, w = 1.6, pas = .05; for (int tour = 0; tour < 3; tour++) { double mei = -1, ou = c; for (double b = c - w; b <= c + w + 1e-9; b += pas) { double v = energie(e, 60 * fps() / b); if (v > mei) { mei = v; ou = b; } } c = ou; w = pas * 1.5; pas /= 6; }
    double ref = energie(e, 60 * fps() / c); for (double a : {1., .5, .1}) { double ro = round(c / a) * a; double tol = 9. / ((double)m / fps()) + .012; if (fabs(ro - c) < tol && energie(e, 60 * fps() / ro) > ref * (a == 1 ? .97 : .985)) { c = ro; break; } }
    r.bpm = c; double per = 60 * fps() / c;
    // 3. où tombent les temps. Trois rythmes emboîtés (temps, croche, double croche) donnent chacun leur phase :
    //    la double croche, la plus nette, fixe la position ; les deux autres et les coups eux-mêmes disent laquelle des quatre est le temps.
    auto phase = [&](const std::vector<float>& s, int h) { double w = 2 * M_PI * h / per, cr = cos(w), ci = sin(w), a = 1, b = 0, x = 0, y = 0, tt = 0; int k = 0; for (float v : s) { x += v * a; y += v * b; tt += fabsf(v); double na = a * cr - b * ci; b = a * ci + b * cr; a = na; if (++k == 4096) { double z = 1 / sqrt(a * a + b * b); a *= z; b *= z; k = 0; } } struct Z { double a, f; }; return Z{atan2(y, x), sqrt(x * x + y * y) / (tt + 1e-9)}; };
    auto z1 = phase(et, 1), z2 = phase(et, 2), z4 = phase(et, 4), g1 = phase(eg, 1); double fin = z4.a / (2 * M_PI) / 4 * per, ph = 0, mieux = -1e9;
    if (z4.f < .02 && z2.f > z4.f) fin = z2.a / (2 * M_PI) / 2 * per;
    for (int k = 0; k < 4; k++) { double q = fin + k * per / 4, u = 2 * M_PI * q / per, s = z1.f * cos(u - z1.a) + z2.f * cos(2 * u - z2.a) + .5 * g1.f * cos(u - g1.a); if (s > mieux) { mieux = s; ph = q; } } ph = fmod(ph + 2 * per, per);
    // 4. premier temps de la mesure : là où les accords et les sections changent, là où les graves appuient
    double cl[4] = {}; for (int k = 0; ph + k * per < (double)m; k++) { size_t i = (size_t)(ph + k * per); double s = 0; for (size_t j = i > 3 ? i - 3 : 0; j < std::min(m, i + 5); j++) s += std::min(6.f, ea[j]) * .4 + std::min(6.f, eg[j]); cl[k & 3] += s; }
    int nt = (int)std::min(2000., ((double)m - ph) / per); if (nt < 24) { r.temps0 = ph * H; return; } constexpr int NF = 2048, D = 8; std::vector<std::array<float, 12>> cr((size_t)nt); std::vector<std::array<float, 6>> en((size_t)nt); std::vector<float> re(NF), im(NF);
    for (int k = 0; k < nt; k++) { int64_t s = (int64_t)((ph + k * per) * H); auto& c = cr[(size_t)k]; c.fill(0); for (int i = 0; i < NF; i++) { int64_t q = s + i * D; float v = 0; if (q + D <= n) for (int l = 0; l < D; l++) v += (float)x[2 * (q + l)] + (float)x[2 * (q + l) + 1]; re[(size_t)i] = v * (.5f - .5f * cosf(6.2831853f * (float)i / NF)); im[(size_t)i] = 0; } fft(re, im); float tt = 1e-6f;
      for (int i = 20; i < 560; i++) { float g = powf(re[(size_t)i] * re[(size_t)i] + im[(size_t)i] * im[(size_t)i], .25f); double no = 69 + 12 * log2(i * 44100. / D / NF / 440); int q = (int)lround(no); if (fabs(no - q) > .4) continue; c[(size_t)(((q % 12) + 12) % 12)] += g; tt += g; } for (auto& v : c) v /= tt;
      auto& b = en[(size_t)k]; b.fill(0); size_t a = (size_t)(ph + k * per), z = std::min(m, (size_t)(ph + (k + 1) * per)); for (size_t i = a; i < z; i++) for (int l = 0; l < 6; l++) b[(size_t)l] += bd[i * 6 + (size_t)l]; for (auto& v : b) v /= (float)std::max<size_t>(1, z - a); }
    double ac_[4] = {}, se[4] = {}; for (int k = 1; k < nt; k++) { double s = 0; for (int q = 0; q < 12; q++) s += fabs(cr[(size_t)k][(size_t)q] - cr[(size_t)k - 1][(size_t)q]); ac_[k & 3] += s; }
    std::vector<double> nv((size_t)nt, 0.); for (int k = 4; k + 4 <= nt; k++) { double s = 0; for (int l = 0; l < 6; l++) { double u = 0, v = 0; for (int q = 0; q < 4; q++) { u += en[(size_t)(k + q)][(size_t)l]; v += en[(size_t)(k - 1 - q)][(size_t)l]; } s += fabs(u - v); } nv[(size_t)k] = s; }
    for (int k = 4; k + 4 < nt; k++) if (nv[(size_t)k] > nv[(size_t)k - 1] && nv[(size_t)k] >= nv[(size_t)k + 1]) se[k & 3] += nv[(size_t)k] * nv[(size_t)k];
    double no[4]; auto part = [](const double* v, int k) { double s = 0; for (int i = 0; i < 4; i++) s += v[i]; return s > 0 ? 4 * v[k] / s - 1 : 0.; }; for (int k = 0; k < 4; k++) no[k] = 2 * part(ac_, k) + part(se, k) + part(cl, k); int k1 = 0; for (int k = 1; k < 4; k++) if (no[k] > no[k1] + .01) k1 = k;
    r.temps0 = (ph + k1 * per) * H; double bat = per * H; while (r.temps0 - 4 * bat >= 0) r.temps0 -= 4 * bat;
  }
  void tonalite(const int16_t* x, int64_t n) { // notes présentes -> tonalité la plus proche (profils de Krumhansl)
    constexpr int N = 4096, D = 8; int64_t nd = n / D; if (nd < N) return; double ch[12] = {}; std::vector<float> re(N), im(N); int64_t pas = std::max<int64_t>(N, (nd - N) / 160); const double fs = 44100. / D;
    for (int64_t s = 0; s + N <= nd; s += pas) { for (int i = 0; i < N; i++) { int64_t k = (s + i) * D; float v = 0; for (int j = 0; j < D; j++) v += (float)x[2 * (k + j)] + (float)x[2 * (k + j) + 1]; re[(size_t)i] = v * (.5f - .5f * cosf(6.2831853f * (float)i / N)); im[(size_t)i] = 0; } fft(re, im); double loc[12] = {}, tt = 0; std::vector<float> mg(N / 2); for (int i = 1; i < N / 2; i++) mg[(size_t)i] = sqrtf(re[(size_t)i] * re[(size_t)i] + im[(size_t)i] * im[(size_t)i]);
      for (int i = 50; i < N / 2 - 2; i++) { double f = i * fs / N; if (f > 1500) break; if (mg[(size_t)i] < mg[(size_t)i - 1] || mg[(size_t)i] < mg[(size_t)i + 1]) continue; double a = mg[(size_t)i - 1], b = mg[(size_t)i], c = mg[(size_t)i + 1], dl = (a - c) / (2 * (a - 2 * b + c) + 1e-9); double no = 69 + 12 * log2((i + dl) * fs / N / 440); int k = (int)round(no); if (fabs(no - k) > .35) continue; double v = sqrt(b); loc[((k % 12) + 12) % 12] += v; tt += v; } if (tt > 0) for (int k = 0; k < 12; k++) ch[k] += loc[k] / tt; }
    static const double MA[12] = {6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88}, MI[12] = {6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17}; double me = -9;
    for (int g = 0; g < 24; g++) { const double* P = g < 12 ? MA : MI; double a = 0, b = 0, ab = 0, aa = 0, bb = 0; for (int k = 0; k < 12; k++) { a += ch[k]; b += P[k]; } a /= 12; b /= 12; for (int k = 0; k < 12; k++) { double u = ch[(k + g) % 12] - a, v = P[k] - b; ab += u * v; aa += u * u; bb += v * v; } double c = ab / sqrt(aa * bb + 1e-12); if (c > me) { me = c; r.ton = g; } } // 0-11 majeur, 12-23 mineur, à partir de do
  }
};
}
