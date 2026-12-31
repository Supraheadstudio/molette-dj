// Molette DJ, by White Ritual (Ricardo Gomes) - https://www.whiteritual.fr/ - MIT licence
// Quatre morceaux de démonstration, fabriqués par le programme : aucun droit à demander, et des tempos connus pour les essais.
#pragma once
#include <vector>
#include "labo.hpp"
namespace mdj {
struct DemoInfo { const char* titre; double bpm; int note; bool mineur; int mesures; };
static const DemoInfo DEMOS[4] = {{"Quai de nuit", 122, 57, true, 64}, {"Verre fumé", 126, 52, true, 64}, {"Néon froid", 118, 50, true, 60}, {"Dernier tram", 128, 55, true, 64}};
inline int64_t dureeDemo(int d) { return (int64_t)(DEMOS[d].mesures * 4 * 60 / DEMOS[d].bpm * 44100) + 44100; }
inline void demo(int d, int16_t* o) {
  const DemoInfo& F = DEMOS[d]; const double sr = 44100, st = 60 / F.bpm / 4 * sr; int64_t n = dureeDemo(d); labo::Hasard h; h.s += (uint32_t)d * 77771u;
  static const int AC[4][4] = {{0, 8, 3, 10}, {0, 5, 8, 7}, {0, 3, 10, 5}, {0, 10, 8, 5}}; static const int BA[4][16] = {{1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 0, 1, 0}, {0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1}, {1, 0, 1, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0, 1}, {0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1}};
  static const int AR[4][8] = {{0, 7, 12, 15, 12, 7, 3, 7}, {12, 0, 15, 7, 19, 7, 15, 3}, {0, 3, 7, 12, 7, 3, 7, 14}, {24, 12, 19, 15, 12, 19, 7, 15}};
  auto hz = [](double m) { return 440 * exp2((m - 69) / 12); }; int M = F.mesures; double pk = 0, pb = 0, pv[6] = {}, pa = 0, pv2[6] = {}; float ek = 0, ec = 0, eh = 0, eo = 0, eb = 0, ea = 0; double tk = 0, fb = 55, fa = 440; labo::Sv sb, sp[2], sh, sc, sa; std::vector<float> el(65536, 0.f), er(65536, 0.f); uint32_t w = 0; int dl = (int)(st * 3); int64_t pr = -1; float du = 1; int acc[3] = {0, 3, 7}; double voie[6] = {}; float ouv = 0;
  for (int64_t i = 0; i < n; i++) {
    int64_t s = (int64_t)((double)i / st); int me = (int)(s / 16), pas = (int)(s % 16); double q = (double)me / M; bool fini = me >= M;
    bool gr = q < .47 || q >= .56, bas = (q >= .125 && q < .47) || (q >= .56 && q < .9), nap = q >= .25 && q < .87, arp = (q >= .31 && q < .5) || (q >= .56 && q < .8), cha = q >= .06 && gr && q < .95;
    if (s != pr && !fini) { pr = s; int ac = AC[d][(me / 2) % 4]; bool vide = me % 8 == 7 && pas >= 12;
      if (pas == 0) { int ma = ac == 3 || ac == 8 || ac == 10 || ac == 5 ? (ac == 5 ? 3 : 4) : 3; acc[0] = ac; acc[1] = ac + ma; acc[2] = ac + 7; for (int v = 0; v < 6; v++) voie[v] = hz(F.note + 12 + acc[v % 3] - (acc[v % 3] > 7 ? 12 : 0)) * (1 + (v < 3 ? .0025 : -.0025)); }
      if (gr && pas % 4 == 0 && !vide) { ek = 1; tk = 0; pk = 0; } if (cha && pas % 8 == 4) ec = 1; if (cha && pas % 4 == 2) eo = 1; if (cha) eh = pas % 2 ? .35f : .6f;
      if (bas && BA[d][pas]) { eb = 1; fb = hz(F.note - 24 + ac + (pas % 8 == 6 ? 12 : 0)); if (fb < 38) fb *= 2; } if (arp) { ea = 1; fa = hz(F.note + 12 + AR[d][(pas + me * 16) % 8] + (ac == 8 || ac == 10 ? ac - 12 : ac)); } }
    float k = 0, b, no = h.b(); tk += 1 / sr; if (ek > 1e-4f) { pk += (46 + 190 * exp(-tk * 38)) / sr; k = sinf((float)(6.2831853 * pk)) * ek; ek *= .99988f; if (tk > .16) ek *= .9994f; } du = 1 - .72f * std::max(0.f, 1 - (float)(tk * F.bpm / 60 * 1.5));
    pb += fb / sr; pb -= floor(pb); float sw = (float)(2 * pb - 1); sb.p(sw + .5f * (pb < .5 ? 1 : -1), tanf(3.14159f * (120 + 1500 * eb * eb) / 44100), .45f); b = sb.lo * std::min(1.f, eb * 1.5f) * .5f; eb *= .99984f;
    ouv += (((float)(q < .5 ? q * 1.6 : q < .56 ? 1 : .55)) - ouv) * .00002f; float nl = 0, nr = 0; if (nap || q >= .47) for (int v = 0; v < 6; v++) { pv[v] += voie[v] / sr; pv[v] -= floor(pv[v]); pv2[v] += voie[v] * 1.004 / sr; pv2[v] -= floor(pv2[v]); nl += (float)(2 * pv[v] - 1); nr += (float)(2 * pv2[v] - 1); } if (i % 32 == 0) {} float gp = tanf(3.14159f * (300 + 2600 * ouv) / 44100); sp[0].p(nl, gp, .8f); sp[1].p(nr, gp, .8f); static float gn; if (i == 0) gn = 0; gn += ((nap ? 1.f : 0.f) - gn) * .00003f; nl = sp[0].lo * .055f * gn * du; nr = sp[1].lo * .055f * gn * du;
    pa += fa / sr; pa -= floor(pa); sa.p(pa < .3 ? 1 : -1, tanf(3.14159f * (500 + 3500 * ea) / 44100), .6f); float ar = sa.lo * ea * .11f; ea *= .9997f; uint32_t j = (w - (uint32_t)dl) & 65535, j2 = (w - (uint32_t)(dl * 4 / 3)) & 65535; float dg = el[j], dd = er[j2]; el[w & 65535] = ar + dd * .45f; er[w & 65535] = ar * .6f + dg * .45f; w++;
    sh.p(no, tanf(3.14159f * 8500 / 44100), .8f); float ha = sh.ha * (eh * .1f + eo * .16f); eh *= .9988f; eo *= .99975f; sc.p(no, tanf(3.14159f * 1700 / 44100), .7f); float cl = sc.ba * ec * .5f; ec *= .9997f;
    float L = k * .8f + b * du * .75f + nl + ar * .8f + dg * .5f + ha + cl, R = k * .8f + b * du * .75f + nr + ar * .8f + dd * .5f + ha * .9f + cl; if (fini) { float z = std::max(0.f, 1 - (float)((double)i - M * 16 * st) / 40000); L *= z; R *= z; }
    o[2 * i] = (int16_t)(labo::th(L * .95f) * 30000); o[2 * i + 1] = (int16_t)(labo::th(R * .95f) * 30000);
  }
}
}
