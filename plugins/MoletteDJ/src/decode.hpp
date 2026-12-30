// Décodage en flux : MP3, FLAC, WAV, AIFF, Ogg Vorbis, vers 44,1 kHz stéréo. Rien n'est chargé en entier.
#pragma once
#include "tags.hpp"
#include "libs/dr_flac.h"
#include "libs/dr_mp3.h"
#include "libs/dr_wav.h"
#ifndef MOLETTE_WEB
#define STB_VORBIS_HEADER_ONLY
#include "libs/stb_vorbis.inc"
#undef STB_VORBIS_HEADER_ONLY
#endif
namespace dec {
struct Source { virtual ~Source() {} virtual size_t lire(float* st, size_t n) = 0; virtual bool aller(double s) = 0; double sr = 44100, dur = 0; };
template <class O> bool pos(void* u, int o, O org) { auto* f = (dq::Fich*)u; int k = (int)org; return f->aller(k == 0 ? o : k == 1 ? f->pos + o : f->taille + o); }
inline size_t lit(void* u, void* d, size_t n) { return ((dq::Fich*)u)->lire(d, n); }
template <class I> bool ou(void* u, I* c) { *c = (I)((dq::Fich*)u)->pos; return true; }
inline drmp3_bool32 pMp3(void* u, int o, drmp3_seek_origin g) { return pos(u, o, g == DRMP3_SEEK_SET ? 0 : g == DRMP3_SEEK_CUR ? 1 : 2); }
inline drflac_bool32 pFlac(void* u, int o, drflac_seek_origin g) { return pos(u, o, g == DRFLAC_SEEK_SET ? 0 : g == DRFLAC_SEEK_CUR ? 1 : 2); }
inline drwav_bool32 pWav(void* u, int o, drwav_seek_origin g) { return pos(u, o, g == DRWAV_SEEK_SET ? 0 : g == DRWAV_SEEK_CUR ? 1 : 2); }
inline drmp3_bool32 oMp3(void* u, drmp3_int64* c) { return ou(u, c); }
inline drflac_bool32 oFlac(void* u, drflac_int64* c) { return ou(u, c); }
inline drwav_bool32 oWav(void* u, drwav_int64* c) { return ou(u, c); }
inline void stereo(float* b, size_t n, int ch) { if (ch == 1) for (size_t i = n; i-- > 0;) b[2 * i] = b[2 * i + 1] = b[i]; }

struct Mp3 : Source { dq::Fich f; drmp3 d; bool ok = false; int64_t debut = 0;
  bool ouvrir(const std::string& p, double duree) { if (!f.ouvrir(p)) return false; int64_t a = tags::id3(f, 0, nullptr, nullptr); if (a) a += tags::id3(f, a, nullptr, nullptr); debut = a; f.aller(0); ok = drmp3_init(&d, lit, pMp3, oMp3, nullptr, &f, nullptr); if (!ok) return false; sr = d.sampleRate; dur = duree; return sr > 0; }
  ~Mp3() override { if (ok) drmp3_uninit(&d); }
  size_t lire(float* b, size_t n) override { if (!ok) return 0; if (d.channels > 2 || !d.channels) return 0; size_t k = (size_t)drmp3_read_pcm_frames_f32(&d, n, b); stereo(b, k, (int)d.channels); return k; }
  // repérage par la taille du fichier : immédiat, même sur un mix de deux heures
  bool aller(double s) override { if (ok) drmp3_uninit(&d); ok = false; if (s <= 0.05 || dur <= 0) { f.aller(0); ok = drmp3_init(&d, lit, pMp3, oMp3, nullptr, &f, nullptr); return ok; } int64_t t = f.taille - debut; f.aller(debut + std::min<int64_t>((int64_t)(s / dur * (double)t), std::max<int64_t>(0, t - 4000))); ok = drmp3_init(&d, lit, nullptr, nullptr, nullptr, &f, nullptr); return ok; } };
struct Flac : Source { dq::Fich f; drflac* d = nullptr; std::vector<float> t;
  bool ouvrir(const std::string& p) { if (!f.ouvrir(p)) return false; d = drflac_open(lit, pFlac, oFlac, &f, nullptr); if (!d || !d->channels || d->channels > 8) return false; sr = d->sampleRate; dur = d->totalPCMFrameCount / sr; return sr > 0; }
  ~Flac() override { if (d) drflac_close(d); }
  size_t lire(float* b, size_t n) override { int c = d->channels; if (c <= 2) { size_t k = (size_t)drflac_read_pcm_frames_f32(d, n, b); stereo(b, k, c); return k; } t.resize(n * (size_t)c); size_t k = (size_t)drflac_read_pcm_frames_f32(d, n, t.data()); for (size_t i = 0; i < k; i++) { b[2 * i] = t[i * (size_t)c]; b[2 * i + 1] = t[i * (size_t)c + 1]; } return k; }
  bool aller(double s) override { return drflac_seek_to_pcm_frame(d, (drflac_uint64)std::max(0., s * sr)); } };
struct Wav : Source { dq::Fich f; drwav d; bool ok = false; std::vector<float> t;
  bool ouvrir(const std::string& p) { if (!f.ouvrir(p)) return false; ok = drwav_init(&d, lit, pWav, oWav, &f, nullptr); if (!ok || !d.channels || d.channels > 32) return false; sr = d.sampleRate; if (sr <= 0) return false; dur = d.totalPCMFrameCount / sr; return true; }
  ~Wav() override { if (ok) drwav_uninit(&d); }
  size_t lire(float* b, size_t n) override { int c = d.channels; if (c <= 2) { size_t k = (size_t)drwav_read_pcm_frames_f32(&d, n, b); stereo(b, k, c); return k; } t.resize(n * (size_t)c); size_t k = (size_t)drwav_read_pcm_frames_f32(&d, n, t.data()); for (size_t i = 0; i < k; i++) { b[2 * i] = t[i * (size_t)c]; b[2 * i + 1] = t[i * (size_t)c + 1]; } return k; }
  bool aller(double s) override { return drwav_seek_to_pcm_frame(&d, (drwav_uint64)std::max(0., std::min(s, dur) * sr)); } };
#ifndef MOLETTE_WEB
struct Ogg : Source { stb_vorbis* d = nullptr;
  bool ouvrir(const std::string& p) { int e = 0; d = stb_vorbis_open_filename(p.c_str(), &e, nullptr); if (!d) return false; stb_vorbis_info i = stb_vorbis_get_info(d); sr = i.sample_rate; dur = stb_vorbis_stream_length_in_seconds(d); return sr > 0; }
  ~Ogg() override { if (d) stb_vorbis_close(d); }
  size_t lire(float* b, size_t n) override { return (size_t)std::max(0, stb_vorbis_get_samples_float_interleaved(d, 2, b, (int)n * 2)); }
  bool aller(double s) override { return s <= 0 ? stb_vorbis_seek_start(d) : stb_vorbis_seek(d, (unsigned)(s * sr)); } };
#endif
inline std::unique_ptr<Source> ouvrir(const std::string& p, double duree) {
  std::string e = dq::extension(p);
  if (e == "mp3") { if (duree <= 0) { tags::T t; tags::lire(p, &t, nullptr); duree = t.dur; } std::unique_ptr<Mp3> s(new Mp3); if (s->ouvrir(p, duree)) return s; }
  else if (e == "flac") { std::unique_ptr<Flac> s(new Flac); if (s->ouvrir(p)) return s; }
#ifndef MOLETTE_WEB
  else if (e == "ogg" || e == "oga") { std::unique_ptr<Ogg> s(new Ogg); if (s->ouvrir(p)) return s; }
#endif
  else { std::unique_ptr<Wav> s(new Wav); if (s->ouvrir(p)) return s; }
  return nullptr;
}
// Passage à 44,1 kHz : sinus cardinal fenêtré, 16 points, 128 phases
struct Flux { std::unique_ptr<Source> s; std::vector<float> e; size_t n = 0; double ph = 0, pas = 1; bool fini = false; std::vector<float> h; static constexpr int P = 128, M = 16;
  bool ouvrir(const std::string& p, double duree) { s = dec::ouvrir(p, duree); if (!s) return false; pas = s->sr / 44100.; e.assign(2 * (4096 + M), 0.f); vider(); if (pas != 1) { h.resize((P + 1) * M); double c = std::min(1., 1 / pas) * .94; for (int i = 0; i <= P; i++) { double som = 0; for (int k = 0; k < M; k++) { double x = k - (M / 2 - 1) - (double)i / P; double w = .42 + .5 * cos(M_PI * x / (M / 2)) + .08 * cos(2 * M_PI * x / (M / 2)); double v = fabs(x) >= M / 2 ? 0 : (x == 0 ? c : sin(M_PI * c * x) / (M_PI * x)) * w; h[(size_t)(i * M + k)] = (float)v; som += v; } for (int k = 0; k < M; k++) h[(size_t)(i * M + k)] /= (float)som; } } return true; }
  void vider() { std::fill(e.begin(), e.end(), 0.f); n = M / 2 - 1; ph = 0; fini = false; }
  bool aller(double t) { bool ok = s->aller(t); vider(); return ok; }
  double dur() const { return s ? s->dur : 0; }
  size_t lire(float* o, size_t m) {
    if (!s) return 0;
    if (pas == 1) return s->lire(o, m);
    size_t k = 0;
    while (k < m) {
      size_t i = (size_t)ph;
      if (i + M > n) { if (fini) break; memmove(e.data(), &e[2 * i], (n - std::min(i, n)) * 2 * sizeof(float)); n -= std::min(i, n); ph -= (double)i; size_t l = s->lire(&e[2 * n], 2048); n += l; if (!l) { fini = true; size_t z = std::min<size_t>(M / 2, e.size() / 2 - n); std::fill(&e[2 * n], &e[2 * n] + 2 * z, 0.f); n += z; } continue; }
      double fr = (ph - (double)i) * P; int q = (int)fr; float a = (float)(fr - q); const float *u = &h[(size_t)(q * M)], *v = u + M, *x = &e[2 * i]; float l = 0, r = 0;
      for (int j = 0; j < M; j++) { float c = u[j] + (v[j] - u[j]) * a; l += c * x[2 * j]; r += c * x[2 * j + 1]; }
      o[2 * k] = l; o[2 * k + 1] = r; k++; ph += pas;
    }
    return k;
  }
};
}
