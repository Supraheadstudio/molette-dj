// Bibliothèques libres : dr_libs (David Reid, domaine public / MIT-0) et stb (Sean Barrett, domaine public / MIT)
#define _FILE_OFFSET_BITS 64
#ifdef __clang__
#pragma clang diagnostic ignored "-Weverything"
#endif
#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO
#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#define DR_WAV_IMPLEMENTATION
#define DR_WAV_NO_STDIO
#include "libs/dr_mp3.h"
#include "libs/dr_flac.h"
#include "libs/dr_wav.h"
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_THREAD_LOCALS
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_FAILURE_STRINGS
#include "libs/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "libs/stb_image_write.h"
#ifndef MOLETTE_WEB
#include "libs/stb_vorbis.inc"
#endif
#include "rings/lut_sine.inc"
