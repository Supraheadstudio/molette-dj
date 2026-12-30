// La bibliothèque : repérage des disques, index, albums, pochettes.
#pragma once
#include <array>
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <unordered_map>
#include "langue.hpp"
#include "tags.hpp"
#define STBI_NO_STDIO
#include "libs/stb_image.h"
extern "C" unsigned char* stbi_write_png_to_mem(const unsigned char* pixels, int stride_bytes, int x, int y, int n, int* out_len);
namespace bib {
struct Morceau { std::string chemin, titre, artiste, aa, album, genre, tri; uint32_t date = 0; int64_t taille = 0; float dur = 0; int piste = 0, disque = 0, annee = 0; int al = -1; uint32_t cleAlbum = 0; };
typedef std::shared_ptr<const Morceau> M;
struct Album { std::string titre, artiste, tri; uint32_t cle = 0; int annee = 0; uint32_t date = 0; std::vector<M> m; };
struct Groupe { std::string nom, tri; std::vector<int> al; std::vector<M> m; };
struct Biblio { std::vector<M> morceaux; std::vector<Album> albums; std::vector<Groupe> artistes, genres; };
typedef std::shared_ptr<const Biblio> B;
constexpr int PAR = 45, CADRES = 2 * PAR, GENERIQUES = 8, C = 256, CC = 104, CM = 54, RW = 64, RH = 22; // aucune planche ne dépasse 13 800 pixels de haut, taille éprouvée sur la MPC
constexpr size_t MAX_MORCEAUX = 8000;

struct Lieux { std::string plugin, racine; std::vector<std::string> disques, musique; bool perso = false; };
inline Lieux lieux(const std::string& plugin) {
  Lieux l; l.plugin = plugin; l.racine = dq::parent(dq::parent(plugin));
#ifndef MOLETTE_WEB
  if (const char* e = getenv("MOLETTE_RACINE")) l.racine = e;
#endif
  if (!l.racine.empty()) l.disques.push_back(l.racine);
  std::string p = dq::parent(l.racine); if (p.compare(0, 6, "/media") == 0 || p.compare(0, 4, "/mnt") == 0 || p.compare(0, 4, "/run") == 0) for (auto& e : dq::lister(p)) if (e.dossier && p + "/" + e.nom != l.racine) l.disques.push_back(p + "/" + e.nom);
  for (auto& d : l.disques) for (auto& e : dq::lister(d)) if (e.dossier) { std::string k = dq::plier(e.nom); if (k == "musique" || k == "music" || k == "molette musique") l.musique.push_back(d + "/" + e.nom); }
  l.perso = !l.musique.empty(); { dq::Info i; if (dq::info(plugin + "/Content/Album", i) && i.dossier) l.musique.push_back(plugin + "/Content/Album"); }
  return l;
}
// banques de sons, projets et dossiers système : pas de la musique à écouter
inline bool ecarte(const std::string& nom) { std::string k = dq::plier(nom); for (const char* x : {"vst2 plugins", "splice", "samples", "sample", "expansions", "synths", "molette", "noct-dr sons", "noct-dr midi", "content", "system volume information", "lost+found", "loops", "one shots", "drums", "kits", "presets"}) if (k == x) return true; return k.find("[projectdata]") != std::string::npos || k.find("acvs") != std::string::npos || k.find("akai") != std::string::npos; }
inline Morceau decrire(const std::string& p, const dq::Info& i, const std::string& racine = "") {
  Morceau m; m.chemin = p; m.taille = i.taille; m.date = i.date; tags::T t; tags::lire(p, &t, nullptr);
  std::string n = dq::composer(tags::latin((const uint8_t*)dq::base(p).data(), dq::base(p).size())); n = n.substr(0, n.find_last_of('.'));
  if (t.titre.empty()) { size_t k = 0; while (k < n.size() && isdigit((unsigned char)n[k])) k++; if (k && k <= 3 && k < n.size() && strchr(" .-_", n[k])) { int num = atoi(n.c_str()); size_t j = k; while (j < n.size() && strchr(" .-_", n[j])) j++; if (j < n.size()) { n = n.substr(j); if (!t.piste) t.piste = num; } } size_t s = n.find(" - "); if (t.artiste.empty() && s != std::string::npos && s > 0) { t.artiste = n.substr(0, s); n = n.substr(s + 3); } t.titre = dq::nu(n); if (t.titre.empty()) t.titre = mol::tr("Sans titre"); }
  if (t.album.empty()) { std::string d = dq::base(dq::parent(p)); t.album = dq::composer(tags::latin((const uint8_t*)d.data(), d.size())); }
  // sans étiquette, l'arborescence Artiste/Album/morceau fait foi
  if (t.artiste.empty() && t.aa.empty() && !racine.empty()) { std::string g = dq::parent(dq::parent(p)); if (g.size() > racine.size()) { g = dq::base(g); t.aa = dq::composer(tags::latin((const uint8_t*)g.data(), g.size())); } }
  if (t.artiste.empty()) t.artiste = t.aa.empty() ? mol::tr("Artiste inconnu") : t.aa;
  if (t.aa.empty()) t.aa = t.artiste;
  m.titre = t.titre; m.artiste = t.artiste; m.aa = t.aa; m.album = t.album; m.genre = t.genre.empty() ? mol::tr("Sans genre") : t.genre; m.piste = t.piste; m.disque = t.disque; m.annee = t.annee; m.dur = (float)(t.dur > 0 && t.dur < 360000 ? t.dur : 0); return m;
}
inline void finir(Morceau& m) { m.tri = dq::trier(m.titre); m.cleAlbum = dq::empreinte(dq::plier(m.aa) + "|" + dq::plier(m.album)); }
inline B classer(std::vector<std::shared_ptr<Morceau>>& v) {
  auto b = std::make_shared<Biblio>(); std::unordered_map<uint32_t, int> al;
  std::sort(v.begin(), v.end(), [](const std::shared_ptr<Morceau>& x, const std::shared_ptr<Morceau>& y) { return x->tri != y->tri ? x->tri < y->tri : x->chemin < y->chemin; });
  for (auto& m : v) if (!al.count(m->cleAlbum)) { al[m->cleAlbum] = (int)b->albums.size(); Album a; a.titre = m->album; a.artiste = m->aa; a.tri = dq::trier(m->album) + "\1" + dq::trier(m->aa); a.cle = m->cleAlbum; b->albums.push_back(a); }
  std::sort(b->albums.begin(), b->albums.end(), [](const Album& x, const Album& y) { return x.tri < y.tri; });
  for (size_t i = 0; i < b->albums.size(); i++) al[b->albums[i].cle] = (int)i;
  std::map<std::string, Groupe> ar, ge;
  for (auto& m : v) { m->al = al[m->cleAlbum]; auto& a = b->albums[(size_t)m->al]; a.m.push_back(m); a.annee = std::max(a.annee, m->annee); a.date = std::max(a.date, m->date); b->morceaux.push_back(m); }
  for (size_t i = 0; i < b->albums.size(); i++) { auto& a = b->albums[i]; std::stable_sort(a.m.begin(), a.m.end(), [](const M& x, const M& y) { return x->disque != y->disque ? x->disque < y->disque : x->piste != y->piste ? x->piste < y->piste : x->chemin < y->chemin; }); std::string k = dq::trier(a.artiste); auto& g = ar[k]; if (g.nom.empty()) { g.nom = a.artiste; g.tri = k; } g.al.push_back((int)i); g.m.insert(g.m.end(), a.m.begin(), a.m.end()); for (auto& m : a.m) { std::string q = dq::plier(m->genre); auto& h = ge[q]; if (h.nom.empty()) { h.nom = m->genre; h.tri = q; } if (h.al.empty() || h.al.back() != (int)i) h.al.push_back((int)i); h.m.push_back(m); } }
  for (auto& x : ar) b->artistes.push_back(std::move(x.second));
  for (auto& x : ge) b->genres.push_back(std::move(x.second));
  return b;
}
// ---- index gardé sur le disque : la bibliothèque est là dès l'ouverture
inline void w32(std::string& o, uint32_t v) { o.append((char*)&v, 4); }
inline void ws(std::string& o, const std::string& s) { uint16_t n = (uint16_t)std::min<size_t>(s.size(), 2000); o.append((char*)&n, 2); o.append(s, 0, n); }
inline std::string ecrireIndex(const std::vector<std::shared_ptr<Morceau>>& v, const std::string& racine) { std::string o = "MOL1"; w32(o, (uint32_t)v.size()); for (auto& m : v) { std::string c = m->chemin.compare(0, racine.size(), racine) == 0 ? "~" + m->chemin.substr(racine.size()) : m->chemin; ws(o, c); ws(o, m->titre); ws(o, m->artiste); ws(o, m->aa); ws(o, m->album); ws(o, m->genre); w32(o, m->date); w32(o, (uint32_t)m->taille); w32(o, (uint32_t)(m->taille >> 32)); w32(o, (uint32_t)(m->dur * 100)); w32(o, (uint32_t)m->piste); w32(o, (uint32_t)m->disque); w32(o, (uint32_t)m->annee); } return o; }
inline std::vector<std::shared_ptr<Morceau>> lireIndex(const std::vector<uint8_t>& d, const std::string& racine) { std::vector<std::shared_ptr<Morceau>> v; size_t p = 8; if (d.size() < 8 || memcmp(d.data(), "MOL1", 4)) return v; uint32_t n; memcpy(&n, &d[4], 4); bool ok = true; auto s = [&] { std::string r; if (p + 2 > d.size()) { ok = false; return r; } uint16_t k; memcpy(&k, &d[p], 2); p += 2; if (p + k > d.size()) { ok = false; return r; } r.assign((const char*)&d[p], k); p += k; return r; }; auto u = [&] { uint32_t x = 0; if (p + 4 > d.size()) { ok = false; return x; } memcpy(&x, &d[p], 4); p += 4; return x; };
  for (uint32_t i = 0; i < n && i < MAX_MORCEAUX; i++) { auto m = std::make_shared<Morceau>(); m->chemin = s(); if (!m->chemin.empty() && m->chemin[0] == '~') m->chemin = racine + m->chemin.substr(1); m->titre = s(); m->artiste = s(); m->aa = s(); m->album = s(); m->genre = s(); m->date = u(); m->taille = u(); m->taille |= (int64_t)u() << 32; m->dur = (float)u() / 100.f; m->piste = (int)u(); m->disque = (int)u(); m->annee = (int)u(); if (!ok) break; finir(*m); v.push_back(m); } return v; }

// ---- pochettes : elles sont rangées dans une planche d'images que l'écran de la MPC lit à l'ouverture
inline void reduire(const uint8_t* s, int w, int h, uint8_t* o, int n) { int c = std::min(w, h), x0 = (w - c) / 2, y0 = (h - c) / 2; for (int y = 0; y < n; y++) { int ya = y0 + (int)((int64_t)y * c / n), yb = std::max(ya + 1, y0 + (int)((int64_t)(y + 1) * c / n)); for (int x = 0; x < n; x++) { int xa = x0 + (int)((int64_t)x * c / n), xb = std::max(xa + 1, x0 + (int)((int64_t)(x + 1) * c / n)); int sy = std::max(1, (yb - ya) / 4), sx = std::max(1, (xb - xa) / 4); uint32_t r = 0, g = 0, b = 0, k = 0; for (int j = ya; j < yb; j += sy) for (int i = xa; i < xb; i += sx) { const uint8_t* q = s + 3 * ((size_t)j * (size_t)w + (size_t)i); r += q[0]; g += q[1]; b += q[2]; k++; } *o++ = (uint8_t)(r / k); *o++ = (uint8_t)(g / k); *o++ = (uint8_t)(b / k); } } }
inline bool image(const std::vector<uint8_t>& d, uint8_t* o) { int w, h, n; if (d.size() < 32 || !stbi_info_from_memory(d.data(), (int)d.size(), &w, &h, &n) || w < 8 || h < 8 || (int64_t)w * h > 10500000) return false; uint8_t* p = stbi_load_from_memory(d.data(), (int)d.size(), &w, &h, &n, 3); if (!p) return false; reduire(p, w, h, o, C); stbi_image_free(p); return true; }
inline bool pochette(const Album& a, uint8_t* o) { std::vector<uint8_t> d; for (size_t i = 0; i < a.m.size() && i < 4; i++) { d.clear(); tags::lire(a.m[i]->chemin, nullptr, &d); if (image(d, o)) return true; } std::string dos = dq::parent(a.m[0]->chemin); int best = 9; std::string f; for (auto& e : dq::lister(dos)) { std::string x = dq::extension(e.nom); if (e.dossier || (x != "jpg" && x != "jpeg" && x != "png")) continue; std::string k = dq::plier(e.nom); int r = k.compare(0, 5, "cover") == 0 ? 0 : k.compare(0, 6, "folder") == 0 ? 1 : k.compare(0, 8, "pochette") == 0 ? 2 : k.compare(0, 5, "front") == 0 ? 3 : 5; if (r < best) { best = r; f = dos + "/" + e.nom; } } return best < 9 && dq::lireTout(f, d, 24000000) && image(d, o); }
// Cover Flow : la pochette tournée de côté, posée sur le sol (bas horizontal), déjà à la taille de l'écran
inline void cote(const uint8_t* s, uint8_t* o, bool gauche) {
  for (int x = 0; x < CC; x++) { double q = (x + .5) / CC; if (!gauche) q = 1 - q; auto uu = [](double k) { return k / (1 + .30 * (1 - k)); }; double ua = uu(q - .5 / CC), ub = uu(q + .5 / CC); if (!gauche) { double k = ua; ua = 1 - ub; ub = 1 - k; } int xa = std::max(0, std::min(C - 1, (int)(ua * C))), xb = std::max(xa + 1, std::min(C, (int)ceil(ub * C))); double h = C * (1 - .17 * q), y0 = C - h, lu = .90 - .36 * q;
    for (int y = 0; y < C; y++) { uint8_t* p = o + 4 * ((size_t)y * CC + (size_t)x); double v = (y + .5 - y0) / h, a = std::min(1., y + 1 - y0); if (a <= 0) { p[0] = p[1] = p[2] = p[3] = 0; continue; } int sy = std::max(0, std::min(C - 1, (int)(v * C))); int c[3] = {}; for (int k = xa; k < xb; k++) for (int i = 0; i < 3; i++) c[i] += s[3 * ((size_t)sy * C + (size_t)k) + (size_t)i]; for (int i = 0; i < 3; i++) p[i] = (uint8_t)(c[i] * lu / (xb - xa)); p[3] = (uint8_t)(255 * a); } }
}
inline void reflet(const uint8_t* s, uint8_t* o) { for (int y = 0; y < RH; y++) for (int x = 0; x < RW; x++) { int r[3] = {}, k = 0; for (int j = 0; j < 3; j++) for (int i = 0; i < C / RW; i++, k++) { const uint8_t* q = s + 3 * ((size_t)std::max(0, C - 1 - y * 3 - j) * C + (size_t)(x * C / RW + i)); for (int c = 0; c < 3; c++) r[c] += q[c]; } uint8_t* p = o + 4 * (y * RW + x); for (int c = 0; c < 3; c++) p[c] = (uint8_t)(r[c] / k); p[3] = (uint8_t)(88 * (1 - y / (double)RH) * (1 - y / (double)RH)); } }
inline void mini(const uint8_t* s, uint8_t* o) { for (int y = 0; y < CM; y++) for (int x = 0; x < CM; x++) { int r[3] = {}, k = 0; for (int v = y * C / CM; v < (y + 1) * C / CM; v++) for (int u = x * C / CM; u < (x + 1) * C / CM; u++, k++) for (int c = 0; c < 3; c++) r[c] += s[3 * ((size_t)v * C + (size_t)u) + (size_t)c]; for (int c = 0; c < 3; c++) *o++ = (uint8_t)(r[c] / k); } }
inline int64_t png(const std::string& p, const uint8_t* d, int w, int h, int n) { int l = 0; uint8_t* o = stbi_write_png_to_mem(d, w * n, w, h, n, &l); if (!o) return 0; bool ok = dq::ecrire(p, o, (size_t)l); free(o); return ok ? l : 0; }
inline bool lirePng(const std::string& f, uint8_t* o, int w, int h, int n) { std::vector<uint8_t> d; int a, b, c; if (!dq::lireTout(f, d, 60000000)) return false; uint8_t* p = stbi_load_from_memory(d.data(), (int)d.size(), &a, &b, &c, n); if (!p) return false; bool ok = a == w && b == h; if (ok) memcpy(o, p, (size_t)w * (size_t)h * (size_t)n); stbi_image_free(p); return ok; }
#include "motifs.inc"
#include "teintes.inc"
struct Apercu { uint16_t c[256], m[256]; };
struct Pochettes { std::string dossier, table; std::unordered_map<uint32_t, int> cadre;
  // La MPC garde en mémoire les images déjà chargées : une pochette posée pendant la séance n'est parfaitement nette qu'au redémarrage.
  // En attendant (et pour les albums au-delà de UTILES), l'écran en montre un aperçu : 16 x 16 carreaux, chacun avec sa teinte (1024) et son motif de lumière (512).
  std::unordered_map<uint32_t, Apercu> ap; std::vector<uint32_t> ses = std::vector<uint32_t>(CADRES);
  static uint32_t seance() { static uint32_t s = [] { std::vector<uint8_t> a, c; std::string k; FILE* f = fopen("/proc/sys/kernel/random/boot_id", "r"); char x[600]; if (f) { size_t n = fread(x, 1, 599, f); k.assign(x, n); fclose(f); } f = fopen("/proc/self/stat", "r"); if (f) { size_t n = fread(x, 1, 599, f); x[n] = 0; fclose(f); const char* p = strrchr(x, ')'); int q = 0; while (p && *p && q < 20) if (*p++ == ' ') q++; if (p) k += std::string(p, strcspn(p, " ")); } uint32_t h = dq::empreinte(k); return h ? h : 1u; }(); return s; }
  bool frais(int f) const {
#ifdef MOLETTE_WEB
    (void)f; return false;
#else
    return f >= GENERIQUES && f < CADRES && ses[(size_t)f] == seance();
#endif
  }
  const Apercu* apercu(uint32_t cle, int f) const { if (f >= GENERIQUES && !frais(f)) return nullptr; auto i = ap.find(cle); return i == ap.end() ? nullptr : &i->second; }
  std::string fAp() const { return dq::parent(table) + "/apercus.bin"; }
  void lireAp() { std::vector<uint8_t> d; ap.clear(); constexpr size_t T = 4 + sizeof(Apercu); if (!dq::lireTout(fAp(), d, 8000000) || d.size() < CADRES * 4) return; memcpy(ses.data(), d.data(), CADRES * 4); for (size_t i = CADRES * 4; i + T <= d.size(); i += T) { uint32_t k; memcpy(&k, &d[i], 4); Apercu& a = ap[k]; memcpy(&a, &d[i + 4], sizeof a); for (int j = 0; j < 256; j++) { a.c[j] &= 1023; a.m[j] &= 511; } } }
  bool ecrireAp(const std::unordered_map<uint32_t, Apercu>& a, const std::vector<uint32_t>& s) const { std::vector<uint8_t> z(CADRES * 4); memcpy(z.data(), s.data(), z.size()); z.reserve(z.size() + a.size() * (4 + sizeof(Apercu))); for (auto& x : a) { auto* p = (const uint8_t*)&x.first; z.insert(z.end(), p, p + 4); p = (const uint8_t*)&x.second; z.insert(z.end(), p, p + sizeof(Apercu)); } return dq::ecrire(fAp(), z.data(), z.size()); }
  // deux passes : les teintes d'abord (l'écran les fond entre elles), puis le motif de lumière qui rattrape le mieux l'écart
  static void resumer(const uint8_t* p, Apercu& o) {
    constexpr int T = C / 16; std::vector<float> y(25600), nb(25600), f(25600); float Y[256];
    for (int n = 0; n < 256; n++) { int s[3] = {}; float moy = 0; for (int v = 0; v < T; v++) for (int u = 0; u < T; u++) { const uint8_t* q = p + 3 * ((size_t)((n >> 4) * T + v) * C + (size_t)((n & 15) * T + u)); size_t k = (size_t)(((n >> 4) * 10 + v * 10 / T) * 160 + (n & 15) * 10 + u * 10 / T); float l = .299f * q[0] + .587f * q[1] + .114f * q[2]; y[k] += l; nb[k]++; moy += l; for (int c = 0; c < 3; c++) s[c] += q[c]; }
      moy /= T * T; float cb = 128 + ((float)s[2] / (T * T) - moy) * .564f, cr = 128 + ((float)s[0] / (T * T) - moy) * .713f, best = 1e9f; int kc = 0; for (int k = 0; k < 64; k++) { float e = (cb - TEINTES[k][0]) * (cb - TEINTES[k][0]) + (cr - TEINTES[k][1]) * (cr - TEINTES[k][1]); if (e < best) { best = e; kc = k; } } int yq = std::max(0, std::min(15, (int)lroundf(moy / 17))); o.c[n] = (uint16_t)(kc * 16 + yq); Y[n] = (float)yq * 17; }
    for (size_t k = 0; k < 25600; k++) { y[k] /= nb[k]; f[k] = Y[k / 1600 * 16 + k % 160 / 10]; }
    for (int n = 0; n < 256; n++) for (int v = -5; v < 15; v++) for (int u = -5; u < 15; u++) { int a = (n >> 4) * 10 + v, b = (n & 15) * 10 + u; if (a < 0 || b < 0 || a > 159 || b > 159) continue; float w = (1 - fabsf((float)v - 4.5f) / 10) * (1 - fabsf((float)u - 4.5f) / 10); float& z = f[(size_t)(a * 160 + b)]; z += (Y[n] - z) * w; }
    for (int n = 0; n < 256; n++) { float best = 1e18f; int km = 0; for (int k = 0; k < 512; k++) { float e = 0; for (int i = 0; i < 100 && e < best; i++) { size_t q = (size_t)(((n >> 4) * 10 + i / 10) * 160 + (n & 15) * 10 + i % 10); float m = MOTIFS[k][i], d = y[q] - f[q] - m * (m > 0 ? 255 - f[q] : f[q]) / 128; e += d * d; } if (e < best) { best = e; km = k; } } o.m[n] = (uint16_t)km; }
  }
  std::string fPl(const char* n, int b) const { return dossier + "/" + n + (b ? "_b.png" : "_a.png"); }
  int64_t tailleImg() { dq::Info i; int64_t t = 0; for (int b = 0; b < 2; b++) { if (!dq::info(fPl("pochettes", b), i)) return -1; t = t * 7 + i.taille; } return t; }
  void lire() { lireAp(); cadre.clear(); std::vector<uint8_t> d; if (!dq::lireTout(table, d, 100000)) return; std::string s(d.begin(), d.end()); long long t = 0; int k = 0; if (sscanf(s.c_str(), "%lld%n", &t, &k) != 1 || t != tailleImg()) return; const char* p = s.c_str() + k; unsigned h; int f, l; while (sscanf(p, " %x %d%n", &h, &f, &l) == 2) { if (f >= GENERIQUES && f < CADRES) cadre[h] = f; p += l; } }
  int pour(uint32_t cle) const { auto i = cadre.find(cle); return i != cadre.end() ? i->second : (int)(cle % GENERIQUES); }
  // les planches dérivées (côtés, vignettes, reflets) d'une moitié des pochettes
  bool deriver(const uint8_t* pl, int b, const std::atomic<bool>* stop) const { std::vector<uint8_t> q((size_t)CC * C * PAR * 4); for (int g = 0; g < 2; g++) { for (int i = 0; i < PAR; i++) cote(pl + (size_t)i * C * C * 3, &q[(size_t)i * CC * C * 4], g == 0); if ((stop && *stop) || !png(fPl(g ? "cote_d" : "cote_g", b), q.data(), CC, C * PAR, 4)) return false; } return true; }
  bool petites(const uint8_t* pl, int b, bool neuf) const { std::vector<uint8_t> m((size_t)CM * CM * (CADRES + 1) * 3), r((size_t)RW * RH * (CADRES + 1) * 4); if (!neuf) { lirePng(dossier + "/mini.png", m.data(), CM, CM * (CADRES + 1), 3); lirePng(dossier + "/reflet.png", r.data(), RW, RH * (CADRES + 1), 4); } for (int i = 0; i < PAR; i++) { mini(pl + (size_t)i * C * C * 3, &m[(size_t)(b * PAR + i) * CM * CM * 3]); reflet(pl + (size_t)i * C * C * 3, &r[(size_t)(b * PAR + i) * RW * RH * 4]); } return png(dossier + "/mini.png", m.data(), CM, CM * (CADRES + 1), 3) && png(dossier + "/reflet.png", r.data(), RW, RH * (CADRES + 1), 4); }
  // renvoie le nombre de nouvelles pochettes posées, -1 si le disque refuse l'écriture
  int completer(const Biblio& b, std::unordered_map<uint32_t, int>& nouv, std::vector<uint32_t>& sans, const std::atomic<bool>& stop, std::function<void(int, bool)> avance, uint32_t premier = 0) {
    nouv = cadre; auto a2 = ap; auto s2 = ses; bool pris[CADRES] = {}; for (int i = 0; i < GENERIQUES; i++) pris[i] = true; std::unordered_map<uint32_t, bool> la; for (auto& a : b.albums) la[a.cle] = true; for (auto i = nouv.begin(); i != nouv.end();) if (!la.count(i->first)) i = nouv.erase(i); else { pris[i->second] = true; ++i; } for (auto i = a2.begin(); i != a2.end();) if (!la.count(i->first)) i = a2.erase(i); else ++i;
    std::vector<const Album*> v; for (auto& a : b.albums) if (!nouv.count(a.cle)) v.push_back(&a); std::stable_sort(v.begin(), v.end(), [premier](const Album* x, const Album* y) { bool p = x->cle == premier, q = y->cle == premier; return p != q ? p : x->date > y->date; });
    std::vector<int> libres; for (int i = 0; i < CADRES; i++) if (!pris[i]) libres.push_back(i); std::reverse(libres.begin(), libres.end());
    std::vector<uint8_t> un((size_t)C * C * 3), pl[2]; std::unordered_map<uint32_t, int> poses; int vus = 0, neufs = 0; double tv = 0; auto heure = [] { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + t.tv_nsec * 1e-9; }; tv = heure();
    for (auto* a : v) { if (stop) return 0; bool place = !libres.empty(); if (!place && (a2.count(a->cle) || a2.size() >= 2000)) continue; if (!pochette(*a, un.data())) { sans.push_back(a->cle); continue; } if (!a2.count(a->cle)) { resumer(un.data(), a2[a->cle]); neufs++; } vus++;
      if (place) { int f = libres.back(), q = f / PAR; if (pl[q].empty()) { pl[q].resize((size_t)C * C * PAR * 3); if (!lirePng(fPl("pochettes", q), pl[q].data(), C, C * PAR, 3)) return -1; } libres.pop_back(); memcpy(&pl[q][(size_t)(f % PAR) * C * C * 3], un.data(), un.size()); poses[a->cle] = f; s2[(size_t)f] = seance(); }
      // les aperçus arrivent à l'écran au fur et à mesure, bien avant que les grandes planches soient écrites
      if (neufs && (neufs == 1 || heure() - tv > 2.5)) { if (!ecrireAp(a2, ses)) return -1; tv = heure(); avance(vus, true); } else avance(vus, false); }
    if (stop || !vus) return 0; if (neufs && !ecrireAp(a2, ses)) return -1; if (poses.empty()) return vus; avance(vus, neufs > 0);
    // les cadres déjà attribués ne changent jamais de place : l'écran ouvert reste juste
    for (int q = 0; q < 2; q++) if (!pl[q].empty()) { if (!deriver(pl[q].data(), q, &stop)) return stop ? 0 : -1; if (!petites(pl[q].data(), q, false)) return -1; }
    // d'abord les aperçus marqués de cette séance, puis les images, puis la table qui les rend visibles
    if (!ecrireAp(a2, s2)) return -1; for (int q = 0; q < 2; q++) if (!pl[q].empty() && !png(fPl("pochettes", q), pl[q].data(), C, C * PAR, 3)) return -1;
    for (auto& x : poses) nouv[x.first] = x.second; std::string o = std::to_string((long long)tailleImg()) + "\n"; dq::creer(dq::parent(table)); for (auto& x : nouv) { char k[40]; snprintf(k, sizeof k, "%x %d\n", x.first, x.second); o += k; } return dq::ecrire(table, o.data(), o.size()) ? vus : -1; }
};
}
