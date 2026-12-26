// Evi ekransız çizip dosyaya yazar: telefona gitmeden önce görüntüyü görmek için.
// goruntu <çıktı.ham> <en> <boy> <saat> <yaw> <pitch> [bakma süresi sn] [el dosyası: satır başına sag tutma x0 y0 z0 ...]
#include "../cekirdek/ev.h"
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
struct Masa : Platform {
    std::vector<uint8_t> varlikOku(const char *a) override { std::ifstream f(std::string("varliklar/") + a, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
    std::string ayarOku() override { return ""; }
    void ayarYaz(const std::string &s) override { printf("ayar: %s\n", s.c_str()); }
    void bilgi(const std::string &s) override { printf("%s\n", s.c_str()); }
};
int main(int n, char **a) {
    auto g = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    EGLDisplay d = g(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
    eglInitialize(d, nullptr, nullptr); eglBindAPI(EGL_OPENGL_ES_API);
    EGLint c[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_NONE}, x[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE}, m;
    EGLConfig f; eglChooseConfig(d, c, &f, 1, &m);
    eglMakeCurrent(d, EGL_NO_SURFACE, EGL_NO_SURFACE, eglCreateContext(d, f, nullptr, x));
    int en = atoi(a[2]), boy = atoi(a[3]);
    GLuint t, fb; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, en, boy);
    glGenFramebuffers(1, &fb); glBindFramebuffer(GL_FRAMEBUFFER, fb); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0);
    Masa p; Ev e(p); e.grafikHazir(); e.ekran({en, boy, .1545f, .1545f * boy / en});
    float R = .0174533f, sure = n > 7 ? atof(a[7]) : 0;
    e.yonuSabitle(donusten({0, float(atof(a[5])) * -R, 0}) * donusten({float(atof(a[6])) * R, 0, 0}));
    if (const char *q = getenv("SAYFA")) e.denemeHareket(atoi(q), getenv("ILER") ? float(atof(getenv("ILER"))) : .6f);
    if (const char *q = getenv("PC")) {                 // bilgisayar ekranı: PC=3 [RESIM=1920x1080 ham rgba]
        e.denemePc(atoi(q), 1920, 1080);
        if (const char *w = getenv("RESIM")) { std::ifstream f(w, std::ios::binary); std::vector<char> b((std::istreambuf_iterator<char>(f)), {}); GLuint v; glGenTextures(1, &v); glBindTexture(GL_TEXTURE_2D, v); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1920, 1080, 0, GL_RGBA, GL_UNSIGNED_BYTE, b.data()); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); float m[16] = {1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 1, 0, 0, 1, 0, 1}; e.videoDoku(v, GL_TEXTURE_2D, m); }
    }
    if (const char *q = getenv("OYUN")) {               // OYUN=yatay,dikey: bu yönle çizilmiş oyun karesi. Dünyaya bağlı desen; baş nereye dönerse dönsün yerinde durmalı
        float yw = 0, pt = 0; sscanf(q, "%f,%f", &yw, &pt); Q o = donusten({0, -yw * R, 0}) * donusten({pt * R, 0, 0}); const float fov[2][4] = {{1.4f, 1.1f, 1.2f, 1.2f}, {1.1f, 1.4f, 1.2f, 1.2f}}; std::vector<uint8_t> b(1920 * 1088 * 4);
        for (int y = 0; y < 1088; y++) for (int x = 0; x < 1920; x++) { int g = x >= 960; const float *f = fov[g]; V3 d = birim(dondur(o, {((float(x % 960) + .5f) / 960) * (f[0] + f[1]) - f[0], f[3] - (float(y) + .5f) / 1088 * (f[2] + f[3]), -1})); uint8_t *k = &b[size_t(y * 1920 + x) * 4]; k[0] = uint8_t(128 + 110 * std::sin(d.x * 9)); k[1] = uint8_t(128 + 110 * std::sin(d.y * 9)); k[2] = uint8_t(g ? 200 : 60); k[3] = 255; }
        e.denemePc(3, 1920, 1088); GLuint v; glGenTextures(1, &v); glBindTexture(GL_TEXTURE_2D, v); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1920, 1088, 0, GL_RGBA, GL_UNSIGNED_BYTE, b.data()); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); float m[16] = {1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 1, 0, 0, 1, 0, 1}; e.videoDoku(v, GL_TEXTURE_2D, m); e.denemeOyun(o, fov);
    }
    double z = 5; int s = atoi(a[4]);
    e.ciz(z, s, 24); e.ciz(z, s, 24);
    std::vector<El> el;
    if (n > 8) {
        std::ifstream h(a[8]); El q; float sg;
        while (h >> sg >> q.tutma) { q.sag = sg > .5f; q.tutuyor = q.tutma > .95f; for (V3 &v : q.p) h >> v.x >> v.y >> v.z; el.push_back(q); }
        e.kameraDurumu(Ev::CALISIYOR);
    }
    for (float q = 0; q < sure; q += .03f) {
        std::vector<El> b = el;
        for (El &h : b) if (q < sure - .1f && h.tutuyor) { h.tutuyor = false; h.tutma = .3f; }      // en sonda birleştir
        if (n > 8) e.elleriKoy(b, int64_t(z * 1e9));
        e.ciz(z += .03, s, 24);
    }
    std::vector<uint8_t> o(size_t(en) * boy * 4); glReadPixels(0, 0, en, boy, GL_RGBA, GL_UNSIGNED_BYTE, o.data());
    FILE *h = fopen(a[1], "wb"); fwrite(o.data(), 1, o.size(), h); fclose(h);
    if (GLenum q = glGetError()) printf("GL hatasi %x\n", q);
}
