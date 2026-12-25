// El motorunu Python'dan denemek için küçük köprü (testler/el_dene.py kullanır).
#include "../cekirdek/el.h"
static ElMotoru *m = nullptr;
extern "C" {
void el_sifirla() { delete m; m = new ElMotoru; }
void el_kare(const uint8_t *y, const uint8_t *u, const uint8_t *v, int en, int boy, int cevir, float odak, int64_t ns) { m->kare({y, u, v, en, boy, en, en / 2, 1, cevir != 0, odak, ns}); }
int el_is(float *g) { int k; return m->isVar(k, g) ? k : -1; }
void el_sonuc(const float *a, const float *b, const float *c, const float *d) { m->sonuc(a, b, c, d); }
int el_al(int i, float *o) {      // 21x(px,py,x,y,z), sonra sag, guven, tutma, tutuyor
    if (i >= int(m->eller().size())) return 0;
    const El &e = m->eller()[size_t(i)];
    for (int k = 0; k < 21; k++) { *o++ = e.px[k][0]; *o++ = e.px[k][1]; *o++ = e.p[k].x; *o++ = e.p[k].y; *o++ = e.p[k].z; }
    *o++ = e.sag; *o++ = e.guven; *o++ = e.tutma; *o++ = e.tutuyor; return 1;
}
}
