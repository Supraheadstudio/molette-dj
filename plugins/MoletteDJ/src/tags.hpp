// Lecture des étiquettes (ID3, FLAC, Ogg, WAV) et des pochettes embarquées. Écrit pour Molette.
#pragma once
#include <cmath>
#include "disque.hpp"
namespace tags {
struct T { std::string titre, artiste, aa, album, genre; int piste = 0, disque = 0, annee = 0; double dur = 0; };
typedef std::vector<uint8_t> Oct;
inline uint32_t be32(const uint8_t* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
inline uint32_t le32(const uint8_t* p) { return (uint32_t)p[3] << 24 | p[2] << 16 | p[1] << 8 | p[0]; }
inline uint32_t syn(const uint8_t* p) { return (uint32_t)(p[0] & 127) << 21 | (p[1] & 127) << 14 | (p[2] & 127) << 7 | (p[3] & 127); }
inline bool utf8ok(const uint8_t* p, size_t n) { for (size_t i = 0; i < n;) { uint8_t c = p[i++]; if (c < 128) continue; int k = c >= 0xF5 ? -1 : c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC2 ? 1 : -1; if (k < 0) return false; while (k--) if (i >= n || (p[i++] & 0xC0) != 0x80) return false; } return true; }
inline std::string latin(const uint8_t* p, size_t n) { if (utf8ok(p, n)) return std::string((const char*)p, n); std::string o; for (size_t i = 0; i < n; i++) { uint32_t c = p[i]; static const uint16_t w[32] = {0x20AC, 32, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160, 0x2039, 0x152, 32, 0x17D, 32, 32, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122, 0x161, 0x203A, 0x153, 32, 0x17E, 0x178}; dq::utf8(o, c >= 128 && c < 160 ? w[c - 128] : c); } return o; }
inline std::string texte(const uint8_t* p, size_t n) {
  if (!n) return ""; int enc = p[0]; p++; n--; std::string o;
  if (enc == 1 || enc == 2) { bool le = enc == 1; if (n >= 2 && p[0] == 0xFF && p[1] == 0xFE) { le = true; p += 2; n -= 2; } else if (n >= 2 && p[0] == 0xFE && p[1] == 0xFF) { le = false; p += 2; n -= 2; }
    for (size_t i = 0; i + 1 < n; i += 2) { uint32_t c = le ? p[i] | p[i + 1] << 8 : p[i] << 8 | p[i + 1]; if (!c) break; if (c >= 0xD800 && c < 0xDC00 && i + 3 < n) { i += 2; uint32_t d = le ? p[i] | p[i + 1] << 8 : p[i] << 8 | p[i + 1]; c = 0x10000 + ((c & 0x3FF) << 10) + (d & 0x3FF); } dq::utf8(o, c); } return o; }
  size_t k = 0; while (k < n && p[k]) k++; return latin(p, k);
}
inline int entier(const std::string& s) { size_t i = 0; while (i < s.size() && !isdigit((unsigned char)s[i])) i++; return i < s.size() ? atoi(s.c_str() + i) : 0; }
inline const char* genre1(int g) { static const char* G[] = {"Blues", "Classic Rock", "Country", "Dance", "Disco", "Funk", "Grunge", "Hip-Hop", "Jazz", "Metal", "New Age", "Oldies", "Other", "Pop", "R&B", "Rap", "Reggae", "Rock", "Techno", "Industrial", "Alternative", "Ska", "Death Metal", "Pranks", "Soundtrack", "Euro-Techno", "Ambient", "Trip-Hop", "Vocal", "Jazz+Funk", "Fusion", "Trance", "Classical", "Instrumental", "Acid", "House", "Game", "Sound Clip", "Gospel", "Noise", "Alternative Rock", "Bass", "Soul", "Punk", "Space", "Meditative", "Instrumental Pop", "Instrumental Rock", "Ethnic", "Gothic", "Darkwave", "Techno-Industrial", "Electronic", "Pop-Folk", "Eurodance", "Dream"}; return g >= 0 && g < (int)(sizeof(G) / sizeof(*G)) ? G[g] : ""; }
inline void ranger(T& t, const std::string& k, const std::string& v0) { std::string v = dq::composer(dq::nu(v0)); if (v.empty()) return; if (v.size() > 300) v.resize(300);
  if (k == "TITLE") { if (t.titre.empty()) t.titre = v; } else if (k == "ARTIST") { if (t.artiste.empty()) t.artiste = v; } else if (k == "ALBUMARTIST" || k == "ALBUM ARTIST") t.aa = v; else if (k == "ALBUM") { if (t.album.empty()) t.album = v; } else if (k == "TRACKNUMBER") t.piste = entier(v); else if (k == "DISCNUMBER") t.disque = entier(v); else if (k == "DATE" || k == "YEAR") { if (!t.annee) t.annee = entier(v.substr(0, 4)); }
  else if (k == "GENRE" && t.genre.empty()) { if (v[0] == '(' && v.size() > 2 && isdigit((unsigned char)v[1])) { size_t f = v.find(')'); std::string r = f == std::string::npos ? "" : v.substr(f + 1); v = r.empty() ? genre1(atoi(v.c_str() + 1)) : r; } else if (v.find_first_not_of("0123456789") == std::string::npos) v = genre1(atoi(v.c_str())); t.genre = v; } }
// ID3v2 : renvoie la taille totale de l'étiquette, 0 s'il n'y en a pas
inline int64_t id3(dq::Fich& f, int64_t d, T* t, Oct* img) {
  uint8_t h[10]; if (!f.aller(d) || f.lire(h, 10) != 10 || memcmp(h, "ID3", 3) || h[3] < 2 || h[3] > 4) return 0;
  int ver = h[3]; int64_t tot = (int64_t)syn(h + 6); int64_t fin = d + 10 + tot, p = d + 10; bool uns = h[5] & 128; int64_t retour = 10 + tot + (h[5] & 16 ? 10 : 0);
  if (fin > f.taille) fin = f.taille;
  if ((h[5] & 64) && ver > 2) { uint8_t e[4]; if (f.lire(e, 4) != 4) return retour; p += ver == 4 ? syn(e) : be32(e) + 4; }
  int genreImg = -1; int garde = 0;
  while (p + (ver == 2 ? 6 : 10) < fin && garde++ < 400) {
    uint8_t e[10]; if (!f.aller(p) || f.lire(e, ver == 2 ? 6 : 10) != (size_t)(ver == 2 ? 6 : 10) || !e[0]) break;
    std::string id((char*)e, ver == 2 ? 3 : 4); int64_t n; int fl = 0;
    if (ver == 2) { n = e[3] << 16 | e[4] << 8 | e[5]; p += 6; } else { n = ver == 4 ? syn(e + 4) : be32(e + 4); fl = e[9]; p += 10; }
    if (n <= 0 || p + n > fin) break;
    bool im = id == "APIC" || id == "PIC"; bool tx = id[0] == 'T';
    if ((tx && t && n < 20000) || (im && img && n < 24000000)) {
      Oct b((size_t)n); if (f.lire(b.data(), b.size()) != b.size()) break;
      if (uns || (ver == 4 && (fl & 2))) { size_t o = 0; for (size_t i = 0; i < b.size(); i++) { b[o++] = b[i]; if (b[i] == 0xFF && i + 1 < b.size() && !b[i + 1]) i++; } b.resize(o); }
      if (ver == 4 && (fl & 1) && b.size() > 4) b.erase(b.begin(), b.begin() + 4);
      if (tx) { static const char* M[][2] = {{"TIT2", "TITLE"}, {"TT2", "TITLE"}, {"TPE1", "ARTIST"}, {"TP1", "ARTIST"}, {"TPE2", "ALBUMARTIST"}, {"TP2", "ALBUMARTIST"}, {"TALB", "ALBUM"}, {"TAL", "ALBUM"}, {"TRCK", "TRACKNUMBER"}, {"TRK", "TRACKNUMBER"}, {"TPOS", "DISCNUMBER"}, {"TPA", "DISCNUMBER"}, {"TCON", "GENRE"}, {"TCO", "GENRE"}, {"TYER", "DATE"}, {"TYE", "DATE"}, {"TDRC", "DATE"}}; for (auto& m : M) if (id == m[0]) ranger(*t, m[1], texte(b.data(), b.size())); if (id == "TLEN" && t->dur <= 0) t->dur = atof(texte(b.data(), b.size()).c_str()) / 1000; }
      else if (b.size() > 8) { size_t i = 1; int enc = b[0]; if (ver == 2) i = 4; else { while (i < b.size() && b[i]) i++; i++; } if (i < b.size()) { int ty = b[i++]; if (enc == 1 || enc == 2) { while (i + 1 < b.size() && (b[i] || b[i + 1])) i += 2; i += 2; } else { while (i < b.size() && b[i]) i++; i++; } if (i < b.size() && (genreImg < 0 || ty == 3)) { genreImg = ty; img->assign(b.begin() + (long)i, b.end()); } } }
    }
    p += n;
  }
  return retour;
}
inline void vorbis(const uint8_t* b, size_t n, T* t, Oct* img) { if (n < 8) return; size_t p = 4 + (size_t)le32(b); if (p + 4 > n || p < 4) return; uint32_t c = le32(b + p); p += 4; while (c-- && p + 4 <= n) { size_t l = le32(b + p); p += 4; if (l > n - p) return; const uint8_t* s = b + p; size_t q = 0; while (q < l && s[q] != '=') q++; std::string k((const char*)s, q); for (char& x : k) x = (char)toupper((unsigned char)x); if (q < l) { if (t) ranger(*t, k, std::string((const char*)s + q + 1, std::min<size_t>(l - q - 1, 400)));
      if (img && k == "METADATA_BLOCK_PICTURE") { Oct o; uint32_t a = 0; int nb = 0; for (size_t i = q + 1; i < l; i++) { char h = (char)s[i]; int v = h >= 'A' && h <= 'Z' ? h - 'A' : h >= 'a' && h <= 'z' ? h - 71 : h >= '0' && h <= '9' ? h + 4 : h == '+' ? 62 : h == '/' ? 63 : -1; if (v < 0) continue; a = a << 6 | (uint32_t)v; nb += 6; if (nb >= 8) { nb -= 8; o.push_back((uint8_t)(a >> nb)); } } if (o.size() > 32) { size_t i = 4, m = be32(&o[i]); i += 4 + m; if (i + 4 < o.size()) { m = be32(&o[i]); i += 4 + m + 16 + 4; if (i < o.size()) img->assign(o.begin() + (long)i, o.end()); } } } } p += l; } }
inline void mp3Duree(dq::Fich& f, int64_t d, T& t) {
  std::vector<uint8_t> b(8192); if (!f.aller(d)) return; size_t n = f.lire(b.data(), b.size());
  for (size_t i = 0; i + 200 < n; i++) if (b[i] == 0xFF && (b[i + 1] & 0xE0) == 0xE0) {
    int v = b[i + 1] >> 3 & 3, l = b[i + 1] >> 1 & 3, br = b[i + 2] >> 4, sr = b[i + 2] >> 2 & 3; if (v == 1 || l != 1 || br == 0 || br == 15 || sr == 3) continue;
    static const int B1[] = {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320}, B2[] = {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160}, S[] = {44100, 48000, 32000};
    int k = (v == 3 ? B1 : B2)[br], s = S[sr] >> (v == 3 ? 0 : v == 2 ? 1 : 2), sp = v == 3 ? 1152 : 576; bool mono = (b[i + 3] >> 6) == 3;
    int len = (v == 3 ? 144 : 72) * k * 1000 / s + (b[i + 2] >> 1 & 1); if (i + (size_t)len + 1 < n && !(b[i + (size_t)len] == 0xFF && (b[i + (size_t)len + 1] & 0xE0) == 0xE0)) continue;
    size_t x = i + 4 + (v == 3 ? (mono ? 17 : 32) : (mono ? 9 : 17)); if (x + 12 < n && (!memcmp(&b[x], "Xing", 4) || !memcmp(&b[x], "Info", 4)) && (b[x + 7] & 1)) { t.dur = (double)be32(&b[x + 8]) * sp / s; return; }
    x = i + 36; if (x + 18 < n && !memcmp(&b[x], "VBRI", 4)) { t.dur = (double)be32(&b[x + 14]) * sp / s; return; }
    t.dur = (double)(f.taille - d) * 8 / (k * 1000.); return;
  }
}
inline void lire(const std::string& p, T* t, Oct* img) {
  dq::Fich f; if (!f.ouvrir(p)) return; std::string e = dq::extension(p); uint8_t h[64];
  if (e == "mp3") { T tmp; int64_t d = id3(f, 0, t, img); int64_t d2 = d ? id3(f, d, nullptr, nullptr) : 0; if (t) { double l = t->dur; mp3Duree(f, d + d2, *t); if (t->dur <= 0) t->dur = l; if (t->titre.empty() && f.taille > 128 && f.aller(f.taille - 128) && f.lire(h, 3) == 3 && !memcmp(h, "TAG", 3)) { uint8_t b[125]; if (f.lire(b, 125) == 125) { auto s = [&](int o, int n) { int k = 0; while (k < n && b[o + k]) k++; return latin(b + o, (size_t)k); }; ranger(*t, "TITLE", s(0, 30)); ranger(*t, "ARTIST", s(30, 30)); ranger(*t, "ALBUM", s(60, 30)); ranger(*t, "DATE", s(90, 4)); if (!b[122] && b[123]) t->piste = b[123]; if (t->genre.empty()) t->genre = genre1(b[124]); } } } return; }
  if (e == "flac") { int64_t d = id3(f, 0, t, img); if (!f.aller(d) || f.lire(h, 4) != 4 || memcmp(h, "fLaC", 4)) return; int64_t q = d + 4; for (int g = 0; g < 200; g++) { if (!f.aller(q) || f.lire(h, 4) != 4) return; int ty = h[0] & 127; bool der = h[0] & 128; int64_t n = h[1] << 16 | h[2] << 8 | h[3]; q += 4; if (ty == 0 && t && f.lire(h, 34) == 34) { double sr = h[10] << 12 | h[11] << 4 | h[12] >> 4; double s = (double)(h[13] & 15) * 4294967296. + be32(h + 14); if (sr > 0) t->dur = s / sr; } else if ((ty == 4 && n < 4000000) || (ty == 6 && img && img->empty())) { Oct b((size_t)n); if (f.lire(b.data(), b.size()) != b.size()) return; if (ty == 4) vorbis(b.data(), b.size(), t, img); else if (n > 32) { size_t i = 4, m = be32(&b[i]); if (m < b.size()) { i += 4 + m; if (i + 4 < b.size()) { m = be32(&b[i]); if (m < b.size()) { i += 4 + m + 16 + 4; if (i < b.size()) img->assign(b.begin() + (long)i, b.end()); } } } } } q += n; if (der) return; } return; }
  if (e == "ogg" || e == "oga") { Oct pk; int num = 0; int64_t q = 0; double sr = 0; bool fini = false; while (!fini && q + 27 < f.taille && pk.size() < 16000000) { if (!f.aller(q) || f.lire(h, 27) != 27 || memcmp(h, "OggS", 4)) break; int ns = h[26]; uint8_t sg[255]; if (f.lire(sg, (size_t)ns) != (size_t)ns) break; q += 27 + ns; for (int i = 0; i < ns && !fini; i++) { size_t a = pk.size(); pk.resize(a + sg[i]); if (f.lire(&pk[a], sg[i]) != sg[i]) { fini = true; break; } q += sg[i]; if (sg[i] < 255) { if (num == 0) { if (pk.size() > 16 && !memcmp(&pk[1], "vorbis", 6)) sr = le32(&pk[12]); } else if (num == 1) { if (pk.size() > 7) vorbis(&pk[7], pk.size() - 7, t, img); fini = true; } num++; pk.clear(); } } }
    if (t && sr > 0) { int64_t d = std::max<int64_t>(0, f.taille - 65536); Oct b((size_t)(f.taille - d)); f.aller(d); size_t n = f.lire(b.data(), b.size()); for (size_t i = n > 27 ? n - 27 : 0; i > 0; i--) if (!memcmp(&b[i], "OggS", 4)) { t->dur = (double)le32(&b[i + 6]) / sr; break; } } return; }
  if (e == "wav" && f.lire(h, 12) == 12 && !memcmp(h, "RIFF", 4)) { int64_t q = 12; double br = 0; for (int g = 0; g < 200 && q + 8 < f.taille; g++) { if (!f.aller(q) || f.lire(h, 8) != 8) break; int64_t n = le32(h + 4); if (!memcmp(h, "fmt ", 4) && n >= 16) { uint8_t b[16]; if (f.lire(b, 16) == 16) br = le32(b + 8); } else if (!memcmp(h, "data", 4)) { if (t && br > 0) t->dur = (double)std::min<int64_t>(n, f.taille - q - 8) / br; } else if (!memcmp(h, "id3 ", 4) || !memcmp(h, "ID3 ", 4)) id3(f, q + 8, t, img); else if (!memcmp(h, "LIST", 4) && t && n > 4 && n < 200000) { Oct b((size_t)n); if (f.lire(b.data(), b.size()) == b.size() && !memcmp(b.data(), "INFO", 4)) for (size_t i = 4; i + 8 <= b.size();) { size_t l = le32(&b[i + 4]); if (l > b.size() - i - 8) break; std::string v = latin(&b[i + 8], strnlen((char*)&b[i + 8], l)); const char* k = !memcmp(&b[i], "INAM", 4) ? "TITLE" : !memcmp(&b[i], "IART", 4) ? "ARTIST" : !memcmp(&b[i], "IPRD", 4) ? "ALBUM" : !memcmp(&b[i], "IGNR", 4) ? "GENRE" : ""; if (*k) ranger(*t, k, v); i += 8 + l + (l & 1); } } q += 8 + n + (n & 1); } return; }
  if (e.compare(0, 3, "aif") == 0 && f.lire(h, 12) == 12 && !memcmp(h, "FORM", 4)) { int64_t q = 12; for (int g = 0; g < 200 && q + 8 < f.taille; g++) { if (!f.aller(q) || f.lire(h, 8) != 8) break; int64_t n = be32(h + 4); if (!memcmp(h, "COMM", 4) && n >= 18 && t) { uint8_t b[18]; if (f.lire(b, 18) == 18) { int ex = ((b[8] & 127) << 8 | b[9]) - 16383; double sr = ldexp((double)be32(b + 10), ex - 31); if (sr > 1000) t->dur = be32(b + 2) / sr; } } else if (!memcmp(h, "ID3 ", 4)) id3(f, q + 8, t, img); q += 8 + n + (n & 1); } }
}
}
