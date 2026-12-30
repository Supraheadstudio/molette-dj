// Lumières des 16 pads (allumées par défaut pendant la lecture) : le plugin parle au port MIDI interne de la MPC, comme la MPC elle-même,
// qui l'ouvre en mode partagé (O_APPEND). Message Akai : F0 47 7F <modèle> 65 00 04 <pad> <r> <v> <b> F7. Rien d'autre n'est envoyé.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#if defined(__linux__) && !defined(MOLETTE_WEB)
#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>
#endif
namespace lum {
#include "visuels.inc"
class Pads {
 public:
  ~Pads() { fermer(); }
  bool ouvert() const { return fd >= 0; }
  bool ouvrir() {
#if defined(__linux__) && !defined(MOLETTE_WEB)
    if (fd >= 0) return true; modele = lireModele(); if (!modele) return false;
    struct Info { unsigned dev, sub; int stream, card; unsigned flags; unsigned char id[64], name[80], subname[32]; unsigned count, avail; unsigned char r[64]; };
    for (int c = 0; c < 4; c++) for (int d = 0; d < 4; d++) { char p[48]; snprintf(p, sizeof p, "/dev/snd/controlC%d", c); int k = ::open(p, O_RDWR | O_CLOEXEC); if (k < 0) break; int n = 1;
      for (int s = 0; s < n && s < 8; s++) { Info i; memset(&i, 0, sizeof i); i.dev = (unsigned)d; i.sub = (unsigned)s; i.stream = 0; if (ioctl(k, _IOWR('U', 0x41, Info), &i) < 0) break; n = (int)i.count; i.subname[31] = 0; if (!strstr((const char*)i.subname, "Private")) continue;
        int v = s; if (ioctl(k, _IOW('U', 0x42, int), &v) < 0) break; snprintf(p, sizeof p, "/dev/snd/midiC%dD%d", c, d); fd = ::open(p, O_WRONLY | O_APPEND | O_NONBLOCK | O_CLOEXEC); if (fd >= 0) { Info j; memset(&j, 0, sizeof j); j.stream = 0; if (ioctl(fd, _IOR('W', 0x01, Info), &j) < 0 || (int)j.sub != s) { ::close(fd); fd = -1; } } if (fd >= 0) { ::close(k); memset(vu, 255, sizeof vu); return true; } }
      ::close(k); }
#endif
    return false;
  }
  void fermer() {
#if defined(__linux__) && !defined(MOLETTE_WEB)
    if (fd >= 0) ::close(fd);
#endif
    fd = -1;
  }
  void poser(int pad, int r, int v, int b) {
    r = r < 0 ? 0 : r > 127 ? 127 : r & ~3; v = v < 0 ? 0 : v > 127 ? 127 : v & ~3; b = b < 0 ? 0 : b > 127 ? 127 : b & ~3; uint8_t* u = vu[pad & 15]; if (u[0] == r && u[1] == v && u[2] == b) return; const uint8_t m[12] = {0xF0, 0x47, 0x7F, modele, 0x65, 0, 4, (uint8_t)(pad & 15), (uint8_t)r, (uint8_t)v, (uint8_t)b, 0xF7};
#if defined(__linux__) && !defined(MOLETTE_WEB)
    if (fd >= 0) { if (nr > 0) { ssize_t k = ::write(fd, reste, (size_t)nr); if (k <= 0) return; memmove(reste, reste + k, (size_t)(nr - k)); nr -= (int)k; if (nr) return; } ssize_t k = ::write(fd, m, 12); if (k <= 0) return; if (k < 12) { nr = 12 - (int)k; memcpy(reste, m + k, (size_t)nr); } } // un message entamé est toujours fini
#else
    (void)m;
#endif
    u[0] = (uint8_t)r; u[1] = (uint8_t)v; u[2] = (uint8_t)b;
  }
  uint8_t vu[16][3] = {};
 private:
  int fd = -1, nr = 0; uint8_t modele = 0, reste[12];
  static uint8_t lireModele() { char x[256] = {}; FILE* f = fopen("/proc/device-tree/compatible", "r"); if (!f) return 0; size_t n = fread(x, 1, 255, f); fclose(f); for (size_t i = 0; i < n; i++) if (!x[i]) x[i] = ' '; static const struct { const char* c; uint8_t m; } T[] = {{"acv5", 0x3A}, {"acv8", 0x3B}, {"acva", 0x46}, {"acvb", 0x47}}; for (auto& t : T) if (strstr(x, t.c)) return t.m; return 0; }
};
}
