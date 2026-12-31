// Molette DJ, by White Ritual (Ricardo Gomes) - https://www.whiteritual.fr/ - MIT licence
// Analyse d'avance les morceaux livrés : precuire DOSSIER_DU_PLUGIN. Écrit Content/analyses/NN.mdj, que la régie sait lire.
#include "../src/regie.hpp"
#include <fstream>
#include <thread>
#include <sys/stat.h>
#include <unistd.h>
int main(int c, char** v) {
  std::string pl = v[1]; mdj::Regie x; x.lieu(pl); bool fini = false; std::vector<float> l(256), r(256);
  std::thread a([&] { while (!fini) { x.audio(l.data(), r.data(), 128); usleep(500); } }); for (int d = 0; d < 2; d++) x.charge(d);
  std::string s = pl + "/Content/analyses"; mkdir(s.c_str(), 0755); for (int d = 0; d < 2; d++) { auto m = x.surPlatine(d); auto f = x.fiche(d); if (!m || f->onde.empty()) return 1; std::string n = s + "/" + dq::base(m->chemin).substr(0, 2) + ".mdj"; std::ofstream(n, std::ios::binary) << x.enFiche(*f); printf("%s : %.2f BPM, tonalité %d, premier temps %.0f, %zu octets\n", m->titre.c_str(), f->bpm, f->ton, f->t0, f->onde.size()); }
  fini = true; a.join(); x.stop = true; return 0;
}
