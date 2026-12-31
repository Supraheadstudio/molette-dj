// Molette DJ, by White Ritual (Ricardo Gomes) - https://www.whiteritual.fr/ - MIT licence
// Molette DJ pour MPC : habillage de la régie avec le SDK Akai.
#define _FILE_OFFSET_BITS 64
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "mpc_plugin.h"
#include "regie.hpp"
#include <pthread.h>
#include <sched.h>
#if defined(__linux__)
#include <sys/resource.h>
#include <sys/syscall.h>
#endif
static thread_local int muet = 0;
// La langue se choisit avant de nommer les paramètres.
struct Langue { Langue() { std::vector<uint8_t> d; mol::EN() = !(dq::lireTout(mpc::pluginFolder() + "/Content/langue.txt", d, 100) && d.size() >= 2 && d[0] == 'f' && d[1] == 'r'); } };
struct MoletteDJ : mpc::Plugin {
  Langue langue; mdj::Regie x; std::atomic<bool> fin{false}; pthread_t f[4]; bool a[4] = {};
  static mpc::PluginInfo infos() { mpc::PluginInfo i; i.name = "Molette DJ"; i.vendor = "White Ritual"; i.uniqueId = MPC_FOURCC('W', 'r', 'M', 'D'); i.version = 300; i.isInstrument = true; i.numInputs = 0; i.numOutputs = 2; return i; }
  static void doux(int n) {
#if defined(__linux__)
    setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), n);
#else
    (void)n;
#endif
  }
  static void dort(int ms) { timespec t{ms / 1000, (ms % 1000) * 1000000L}; nanosleep(&t, nullptr); }
  static double heure() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + t.tv_nsec * 1e-9; }
  static bool lancer(pthread_t& f, void* (*g)(void*), void* a, size_t pile) { pthread_attr_t t; pthread_attr_init(&t); pthread_attr_setstacksize(&t, pile); pthread_attr_setinheritsched(&t, PTHREAD_EXPLICIT_SCHED); pthread_attr_setschedpolicy(&t, SCHED_OTHER); sched_param p{}; pthread_attr_setschedparam(&t, &p); bool ok = pthread_create(&f, &t, g, a) == 0; pthread_attr_destroy(&t); return ok; }
  static void* regie(void* q) { auto* s = (MoletteDJ*)q; doux(2); double h = heure(); while (!s->fin) { double n = heure(); s->x.tic(n - h); h = n; dort(10); } return nullptr; }
  template <int D> static void* charge(void* q) { auto* s = (MoletteDJ*)q; doux(8); while (!s->fin) if (!s->x.charge(D)) dort(40); return nullptr; }
  static void* biblio(void* q) { auto* s = (MoletteDJ*)q; doux(12); while (!s->fin) { s->x.scruter(); dort(200); } return nullptr; }
  MoletteDJ() : mpc::Plugin(infos()) {
    for (auto& d : x.desc) { mpc::Param q = d.genre == mdj::REEL ? mpc::floatParam(d.id.c_str(), d.nom.c_str(), 0, 1, d.def) : d.genre == mdj::OUI ? mpc::boolParam(d.id.c_str(), d.nom.c_str(), d.def > .5f) : mpc::intParam(d.id.c_str(), d.nom.c_str(), 0, d.n - 1, (int)lroundf(d.def * (float)(d.n - 1))); q.automatable = d.autom; addParam(q); }
    x.notif = [this](int i) { muet++; setNormalised(i, x.val[i]); muet--; notifyHostParameterChanged(i); };
    x.lieu(mpc::pluginFolder());
  }
  ~MoletteDJ() override { fin = true; x.stop = true; for (int i = 0; i < 4; i++) if (a[i]) pthread_join(f[i], nullptr); x.notif = nullptr; }
  void prepare(double, int) override { void* (*g[4])(void*) = {regie, charge<0>, charge<1>, biblio}; for (int i = 0; i < 4; i++) if (!a[i]) a[i] = lancer(f[i], g[i], this, 1024 * 1024); }
  void parameterChanged(int i, float) override { if (!muet) x.change(i, getNormalised(i)); }
  void process(mpc::ProcessContext& c) override {
    for (int i = 0; i < c.numMidiEvents; i++) { auto& e = c.midi[i]; int st = e.data[0] & 0xF0; if (e.size == 3 && st == 0x90 && e.data[2]) x.noteOn(e.data[1], e.data[2] / 127.f); else if (e.size == 3 && (st == 0x80 || st == 0x90)) x.noteOff(e.data[1]); else if (e.size == 3 && st == 0xA0) x.pression(e.data[1], e.data[2] / 127.f); else if (e.size >= 2 && st == 0xD0) x.pression(-1, e.data[1] / 127.f); }
    x.audio(c.outputs[0], c.outputs[1], c.numFrames);
  }
  bool formatValue(int i, float, std::string& o) override { o = x.disp(i); return true; }
  void saveExtraState(std::vector<uint8_t>& o) override { x.sauver(o); }
  void loadExtraState(const uint8_t* d, size_t n) override { x.charger(d, n); }
};
MPC_PLUGIN_ENTRY(MoletteDJ)
#if defined(__linux__) && (defined(__arm__) || defined(__aarch64__))
// La MPC peut décharger la bibliothèque avant de s'éteindre : aucun nettoyage différé ne doit y rester accroché.
extern "C" __attribute__((visibility("hidden"))) int __cxa_atexit(void (*)(void*), void*, void*) { return 0; }
#endif
