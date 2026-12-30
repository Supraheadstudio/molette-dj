// Charge du moteur seul : 10 s de mix, deux platines calées, note fixe, filtre et un effet. À lancer aussi sur le processeur ARM.
#include <chrono>
#include <cstdio>
#include "../src/analyse.hpp"
#include "../src/demo.hpp"
#include "../src/moteur.hpp"
using namespace mdj;
int main(int c, char**) { static int16_t a[44100 * 30 * 2]; std::vector<int16_t> x((size_t)44100 * 30 * 2); labo::Hasard h; for (size_t i = 0; i < x.size(); i++) a[i] = x[i] = (int16_t)(8000 * sinf((float)i * .01f) + 3000 * h.b()); static Moteur m; m.charger(0, a, 44100 * 30, 122, 0, 1); m.charger(1, x.data(), 44100 * 30, 126, 0, 1); m.p[0].dispo = m.p[1].dispo = 44100 * 30; if (c < 3) { m.lecture(0); m.synchro(1); m.lecture(1); } if (c == 2) { m.t[0].filtre = .4f; m.t[1].fx.appui(11); } float L[128], R[128], p[128], q[128]; double s = 0; int n = 44100 * 10 / 128; auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < n; i++) { m.rendre(L, R, p, q, 128); s += L[5]; } printf("%.2f ms pour 10 s (%.6f)\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(), s); }
