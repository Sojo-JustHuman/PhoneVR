// h264_dene <giriş.h264> <çıkış.h264>: başlık düzeltmesini gerçek bir akışa uygular (sonra ffmpeg ile karşılaştırılır)
#include "../baglanti/h264.h"
#include <cstdio>
int main(int, char **a) { FILE *f = fopen(a[1], "rb"), *g = fopen(a[2], "wb"); std::vector<uint8_t> b; int c; while ((c = fgetc(f)) != EOF) b.push_back(uint8_t(c)); auto o = ag::kareDuzelt(b.data(), b.size()); fwrite(o.data(), 1, o.size(), g); fclose(g); fclose(f); }
