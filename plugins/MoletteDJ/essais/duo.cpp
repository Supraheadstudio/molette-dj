// Molette DJ, by White Ritual (Ricardo Gomes) - https://www.whiteritual.fr/ - MIT licence
// Les deux morceaux livrés : chargement tout seul, bouton de la page À propos, calage.
#include "../src/regie.hpp"
#include <cstdarg>
#include <unistd.h>
#include <thread>
using namespace mdj; static int ko = 0; static void V(bool b, const char* f, ...) { va_list a; va_start(a, f); printf(b ? "ok  " : "KO  "); vprintf(f, a); puts(""); va_end(a); if (!b) ko++; }
int main(int, char** v) {
  mol::EN() = true; Regie x; x.lieu(v[1]); std::thread c0([&] { while (!x.stop) if (!x.charge(0)) usleep(5000); }), c1([&] { while (!x.stop) if (!x.charge(1)) usleep(5000); });
  std::vector<float> l(441), r(441); std::vector<float> S; auto va = [&](double s, bool lent = false) { for (int i = 0; i < s * 100; i++) { x.audio(l.data(), r.data(), 441); x.tic(.01); for (int k = 0; k < 441; k++) S.push_back(l[k]); if (lent) usleep(10000); } };
  va(6, true); V(x.surPlatine(0) && x.surPlatine(0)->titre == "Blue Shadow" && x.surPlatine(1) && x.surPlatine(1)->titre == "In & Out", "les deux platines sont chargées au premier lancement"); V(!x.e[0].joue && !x.e[1].joue, "rien ne joue tout seul"); V(fabs(x.e[0].bpm0 - 92) < .01 && fabs(x.e[1].bpm0 - 90) < .01, "tempos %.2f et %.2f, connus d'avance", (double)x.e[0].bpm0, (double)x.e[1].bpm0);
  auto cmd = [&](int k) { x.change(CMD, k / 63.f); va(.1, true); }; cmd(kDuo); va(6, true); V(x.e[0].joue && !x.e[1].joue, "le bouton lance Blue Shadow seul"); cmd(kB2 + kSync); cmd(kB2 + kPlay); va(20); V(x.e[1].joue && fabs(x.e[1].bpm - x.e[0].bpm) < .01, "In & Out suit à %.2f BPM", (double)x.e[1].bpm);
  auto ph = [&](int d) { double b = x.e[d].bpm0 / 60 / SR; double q = (x.e[d].pos - x.e[d].t0) * b; return q - floor(q); }; double e = ph(0) - ph(1); e -= round(e); V(fabs(e) < .01, "temps alignés : écart de %.1f ms", e * 60000 / x.e[0].bpm); float pic = 0; for (float q : S) pic = std::max(pic, fabsf(q)); V(pic > .05f && pic < 1, "niveau %.2f", pic);
  cmd(kDuo); V(x.disp(TMS).find("again") != std::string::npos, "demande confirmation si une platine joue : %s", x.disp(TMS).c_str()); x.stop = true; c0.join(); c1.join(); puts(ko ? "ÉCHECS" : "TOUT EST BON"); return ko != 0; }
