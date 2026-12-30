// Accès aux fichiers : disque de la MPC, ou fichiers fournis par la page web du simulateur.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#ifndef MOLETTE_WEB
#include <dirent.h>
#include <fcntl.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
namespace dq {
struct Entree { std::string nom; bool dossier; };
struct Info { int64_t taille = 0; uint32_t date = 0; bool dossier = false; };
#ifdef MOLETTE_WEB
extern "C" {
__attribute__((import_module("js"), import_name("taille"))) double js_taille(const char*, int);
__attribute__((import_module("js"), import_name("lire"))) int js_lire(const char*, int, double, void*, int);
__attribute__((import_module("js"), import_name("lister"))) int js_lister(const char*, int, char*, int);
__attribute__((import_module("js"), import_name("ecrire"))) void js_ecrire(const char*, int, const void*, int);
}
inline bool info(const std::string& p, Info& i) { double t = js_taille(p.data(), (int)p.size()); if (t < -1.5) return false; i.dossier = t < 0; i.taille = (int64_t)t; i.date = 0; return true; }
inline std::vector<Entree> lister(const std::string& p) { std::vector<Entree> v; std::vector<char> b(200000); int n = js_lister(p.data(), (int)p.size(), b.data(), (int)b.size()); for (int i = 0; i < n;) { Entree e; e.dossier = b[i++] == 'd'; int d = i; while (i < n && b[i]) i++; e.nom.assign(&b[d], i - d); i++; v.push_back(e); } return v; }
inline bool ecrire(const std::string& p, const void* d, size_t n) { js_ecrire(p.data(), (int)p.size(), d, (int)n); return true; }
inline void creer(const std::string&) {}
#else
inline bool info(const std::string& p, Info& i) { struct stat s; if (stat(p.c_str(), &s)) return false; i.taille = s.st_size; i.date = (uint32_t)s.st_mtime; i.dossier = S_ISDIR(s.st_mode); return true; }
inline std::vector<Entree> lister(const std::string& p) {
  std::vector<Entree> v; DIR* h = opendir(p.c_str()); if (!h) return v;
  while (dirent* e = readdir(h)) {
    if (e->d_name[0] == '.' || e->d_name[0] == '$') continue;
    bool d = e->d_type == DT_DIR; if (e->d_type == DT_UNKNOWN || e->d_type == DT_LNK) { Info i; if (!info(p + "/" + e->d_name, i)) continue; d = i.dossier; }
    v.push_back({e->d_name, d});
  }
  closedir(h); return v;
}
// écrit à côté puis renomme : jamais de fichier à moitié écrit
inline bool ecrire(const std::string& p, const void* d, size_t n) { std::string t = p + ".tmp"; FILE* h = fopen(t.c_str(), "wb"); if (!h) return false; bool ok = fwrite(d, 1, n, h) == n; ok = fflush(h) == 0 && ok; fsync(fileno(h)); ok = fclose(h) == 0 && ok; if (ok) ok = rename(t.c_str(), p.c_str()) == 0; if (!ok) remove(t.c_str()); return ok; }
inline void creer(const std::string& p) { mkdir(p.c_str(), 0777); }
#endif

struct Fich {
  int64_t taille = 0, pos = 0;
  bool ouvrir(const std::string& p) {
    fermer(); chemin = p;
#ifdef MOLETTE_WEB
    Info i; if (!info(p, i) || i.dossier) return false; taille = i.taille; ok = true;
#else
    fd = ::open(p.c_str(), O_RDONLY
#ifdef O_LARGEFILE
      | O_LARGEFILE
#endif
      | O_CLOEXEC); if (fd < 0) return false; Info i; if (!info(p, i) || i.dossier) { fermer(); return false; } taille = i.taille; ok = true;
#endif
    if (tampon.empty()) tampon.resize(32768);
    pos = 0; tb = tn = 0; return true;
  }
  void fermer() {
#ifndef MOLETTE_WEB
    if (fd >= 0) ::close(fd);
    fd = -1;
#endif
    ok = false; tn = 0;
  }
  ~Fich() { fermer(); }
  Fich() = default; Fich(const Fich&) = delete; Fich& operator=(const Fich&) = delete;
  size_t lire(void* d, size_t n) {
    size_t t = 0; uint8_t* o = (uint8_t*)d;
    while (t < n && ok) {
      if (pos >= tb && pos < tb + tn) { size_t k = std::min<size_t>(n - t, (size_t)(tb + tn - pos)); memcpy(o + t, &tampon[(size_t)(pos - tb)], k); pos += k; t += k; continue; }
      if (n - t >= tampon.size()) { int k = brut(pos, o + t, (int)(n - t)); if (k <= 0) break; pos += k; t += (size_t)k; continue; }
      int k = brut(pos, tampon.data(), (int)tampon.size()); if (k <= 0) break; tb = pos; tn = k;
    }
    return t;
  }
  bool aller(int64_t p) { if (p < 0 || p > taille) return false; pos = p; return true; }
 private:
  int brut(int64_t p, void* d, int n) {
#ifdef MOLETTE_WEB
    return js_lire(chemin.data(), (int)chemin.size(), (double)p, d, n);
#elif defined(__linux__)
    return (int)::pread64(fd, d, (size_t)n, p);
#else
    return (int)::pread(fd, d, (size_t)n, p);
#endif
  }
  std::string chemin; std::vector<uint8_t> tampon; int64_t tb = 0; int64_t tn = 0; bool ok = false;
#ifndef MOLETTE_WEB
  int fd = -1;
#endif
};
inline bool lireTout(const std::string& p, std::vector<uint8_t>& o, int64_t max) { Fich f; if (!f.ouvrir(p) || f.taille > max) return false; o.resize((size_t)f.taille); return f.lire(o.data(), o.size()) == o.size(); }

#if defined(__linux__)
static_assert(sizeof(((struct stat*)nullptr)->st_size) == 8, "tailles sur 64 bits");
#endif
// ---- texte
inline void utf8(std::string& o, uint32_t c) { if (c < 0x80) o += (char)c; else if (c < 0x800) { o += (char)(0xC0 | c >> 6); o += (char)(0x80 | (c & 63)); } else if (c < 0x10000) { o += (char)(0xE0 | c >> 12); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); } else if (c < 0x110000) { o += (char)(0xF0 | c >> 18); o += (char)(0x80 | (c >> 12 & 63)); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); } }
inline uint32_t suivant(const std::string& s, size_t& i) { uint8_t c = (uint8_t)s[i++]; if (c < 0x80) return c; int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0; if (!n) return '?'; uint32_t v = c & (0x3F >> n); while (n--) { if (i >= s.size() || ((uint8_t)s[i] & 0xC0) != 0x80) return '?'; v = v << 6 | ((uint8_t)s[i++] & 63); } return v; }
// accents : lettre de base et signe, dans les deux sens (macOS écrit « e » puis « ´ »)
struct Acc { char b; uint16_t s, c; };
inline const std::vector<Acc>& accents() { static const std::vector<Acc>* t = [] { auto* v = new std::vector<Acc>; auto a = [&](const char* l, std::initializer_list<uint16_t> c, uint16_t s) { for (uint16_t x : c) v->push_back({*l++, s, x}); };
  a("AEIOUaeiou", {0xC0, 0xC8, 0xCC, 0xD2, 0xD9, 0xE0, 0xE8, 0xEC, 0xF2, 0xF9}, 0x300); a("AEIOUYaeiouyCcNnSsZz", {0xC1, 0xC9, 0xCD, 0xD3, 0xDA, 0xDD, 0xE1, 0xE9, 0xED, 0xF3, 0xFA, 0xFD, 0x106, 0x107, 0x143, 0x144, 0x15A, 0x15B, 0x179, 0x17A}, 0x301);
  a("AEIOUaeiou", {0xC2, 0xCA, 0xCE, 0xD4, 0xDB, 0xE2, 0xEA, 0xEE, 0xF4, 0xFB}, 0x302); a("ANOano", {0xC3, 0xD1, 0xD5, 0xE3, 0xF1, 0xF5}, 0x303); a("AEIOUaeiouy", {0xC4, 0xCB, 0xCF, 0xD6, 0xDC, 0xE4, 0xEB, 0xEF, 0xF6, 0xFC, 0xFF}, 0x308); a("Aa", {0xC5, 0xE5}, 0x30A); a("Uu", {0x16E, 0x16F}, 0x30A);
  a("CcSs", {0xC7, 0xE7, 0x15E, 0x15F}, 0x327); a("CcSsZzEeRr", {0x10C, 0x10D, 0x160, 0x161, 0x17D, 0x17E, 0x11A, 0x11B, 0x158, 0x159}, 0x30C); a("Oo", {0x150, 0x151}, 0x30B); return v; }(); return *t; }
inline std::string composer(const std::string& s) { bool acc = false; for (char c : s) if ((uint8_t)c == 0xCC || (uint8_t)c < 32) acc = true; if (!acc) return s; std::string o; uint32_t p = 0; for (size_t i = 0; i < s.size();) { uint32_t c = suivant(s, i); if (c < 32) c = ' '; if (c >= 0x300 && c < 0x370 && p) { for (auto& a : accents()) if (a.b == (char)p && a.s == c && p < 128) { c = a.c; p = 0; break; } if (!p) { utf8(o, c); continue; } } if (p) utf8(o, p); p = c; } if (p) utf8(o, p); return o; }
// clé de tri et de recherche : minuscules, sans accents
inline std::string plier(const std::string& s) { std::string o; for (size_t i = 0; i < s.size();) { uint32_t c = suivant(s, i); if (c >= 0x300 && c < 0x370) continue; if (c >= 0xC0 && c < 0x180) { if (c == 0xC6 || c == 0xE6) { o += "ae"; continue; } if (c == 0x152 || c == 0x153) { o += "oe"; continue; } if (c == 0xDF) { o += "ss"; continue; } if (c == 0xD8 || c == 0xF8) c = 'o'; for (auto& a : accents()) if (a.c == c) { c = (uint8_t)a.b; break; } } if (c < 128) o += (char)(c >= 'A' && c <= 'Z' ? c + 32 : c); else utf8(o, c); } return o; }
inline std::string trier(const std::string& s) { std::string k = plier(s); size_t i = 0; while (i < k.size() && !isalnum((unsigned char)k[i]) && (uint8_t)k[i] < 128) i++; k = k.substr(i); for (const char* a : {"the ", "les ", "le ", "la "}) if (k.compare(0, strlen(a), a) == 0 && k.size() > strlen(a)) return k.substr(strlen(a)); return k; }
inline std::string nu(std::string s) { while (!s.empty() && ((uint8_t)s.back() <= 32)) s.pop_back(); size_t i = 0; while (i < s.size() && (uint8_t)s[i] <= 32) i++; return s.substr(i); }
inline std::string extension(const std::string& p) { size_t k = p.find_last_of('.'); if (k == std::string::npos || p.size() - k > 6) return ""; std::string e = p.substr(k + 1); for (char& c : e) c = (char)tolower((unsigned char)c); return e; }
inline std::string base(const std::string& p) { size_t k = p.find_last_of('/'); return k == std::string::npos ? p : p.substr(k + 1); }
inline std::string parent(const std::string& p) { size_t k = p.find_last_of('/'); return k == std::string::npos ? "" : p.substr(0, k); }
inline bool audio(const std::string& p) { std::string e = extension(p); return e == "mp3" || e == "flac" || e == "wav" || e == "aif" || e == "aiff" || e == "aifc" || e == "ogg" || e == "oga"; }
inline uint32_t empreinte(const std::string& s) { uint32_t h = 2166136261u; for (char c : s) h = (h ^ (uint8_t)c) * 16777619u; return h; }
}
