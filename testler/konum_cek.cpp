// Konum motoru için sahte telefon kaydı üretir: bilinen bir baş hareketi, evin odası kamerayla çekilmiş gibi, gürültülü sensörler.
// konum_cek <çıktı> <senaryo 0..5> [sn] [tohum: 0 değilse telefonun hataları rastgele]   -> kayıt: Baslik, sonra 'I'/'K' parçaları
#include "../cekirdek/ev.h"
#include "../cekirdek/konum.h"
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <random>
struct Masa : Platform {
    std::vector<uint8_t> varlikOku(const char *a) override { std::ifstream f(std::string("varliklar/") + a, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
    std::string ayarOku() override { return ""; }
    void ayarYaz(const std::string &) override {}
    void bilgi(const std::string &) override {}
};
static float yumusak(float x) { x = sikistir(x, 0, 1); return x * x * x * (x * (6 * x - 15) + 10); }
static int S = 0;
// Başın yeri ve yönü (gözler). Hepsi 3,5 sn durarak (hafif sallanarak) başlar
static void yol(double td, V3 &p, Q &q) {
    float t = float(td) - 2, a = yumusak((t - 1.5f) / 1.5f), s = std::max(t - 1.5f, 0.f);
    p = {0, 1.5f, 0}; float yaw = 0, pit = 0, rol = 0;
    p.x += .004f * std::sin(t * 1.1f); p.y += .003f * std::sin(t * 1.7f); yaw += .01f * std::sin(t * .7f);       // hiç durmayan insan
    if (S == 0) { p.x += a * .18f * std::sin(s * 1.6f); p.z += a * .12f * std::sin(s * 1.1f); yaw += a * .25f * std::sin(s * .9f); pit += a * .1f * std::sin(s * 1.3f); rol += a * .1f * std::sin(s * 1.6f); }   // eğilme
    if (S == 1) { float k = yumusak((t - 3) / 1.2f) - yumusak((t - 6) / 1.2f) + yumusak((t - 9) / 1.f) - yumusak((t - 12) / 1.f); p.y -= .55f * k; p.z -= .15f * k; pit += -.2f * k; p.x += a * .05f * std::sin(s); yaw += a * .15f * std::sin(s * .8f); }  // çömelme
    if (S == 2) { float w = s * .5f; p.x += a * .8f * std::sin(w); p.z += a * .6f * (1 - std::cos(w)); p.y += a * .02f * std::sin(s * 11); yaw += a * .5f * std::sin(w * 1.3f); }   // adım atma
    if (S == 3) { yaw += a * 1.3f * std::sin(s * .8f); pit += a * .3f * std::sin(s * .5f); p.x += a * .08f * std::sin(yaw); p.z += .08f * (1 - std::cos(yaw)); }                    // etrafa bakma
    if (S == 4) { yaw += a * .6f * std::sin(s * 3.2f); p.x += a * .12f * std::sin(s * 2.6f); p.z += a * .08f * std::sin(s * 3.4f); pit += a * .15f * std::sin(s * 2.7f); }          // hızlı
    if (S == 5) {   // gerçek kullanım: gözlük elde. 3 sn bekle, başını çevir (uyum), dur, eğil, çömel, yürü, bak
        t = float(td); auto ara = [&](float b, float e) { return yumusak((t - b) / .8f) - yumusak((t - e) / .8f); };
        p = {0, 1.5f, 0}; yaw = pit = rol = 0;
        yaw += .55f * ara(3, 12) * std::sin((t - 3) * 1.5f); p.x += .08f * std::sin(yaw); p.z += .08f * (1 - std::cos(yaw));
        p.x += .28f * (ara(17, 19.5f) - ara(20.5f, 23)); rol -= .15f * (ara(17, 19.5f) - ara(20.5f, 23));
        p.y -= .5f * ara(25, 28); p.z -= .45f * ara(30, 34); yaw += .5f * ara(35, 38) * std::sin((t - 35) * 2);
        // elde tutma: yavaş salınım ve titreme
        p = p + V3{.006f * std::sin(t * 2.1f) + .00016f * std::sin(t * 51), .004f * std::sin(t * 2.9f + 1) + .00020f * std::sin(t * 57 + 2), .007f * std::sin(t * 1.7f + 2) + .00014f * std::sin(t * 46 + 1)};
        yaw += .018f * std::sin(t * 1.9f) + .0011f * std::sin(t * 53); pit += .014f * std::sin(t * 2.4f + 1) + .0013f * std::sin(t * 49); rol += .010f * std::sin(t * 1.3f);
    }
    q = donusten({0, yaw, 0}) * donusten({pit, 0, 0}) * donusten({0, 0, rol});
}
static const float SQ = .70710678f;
static const V3 IMU{0, -.01f, -.075f};                                        // telefonun ortası, göze göre
static void govde(double t, V3 &p, Q &q) { Q g; yol(t, p, g); p = p + dondur(g, IMU); q = birim(g * tersi(Q{0, 0, -SQ, SQ})); }
int main(int n, char **a) {
    S = atoi(a[2]); double sure = n > 3 ? atof(a[3]) : 20;
    auto g = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    EGLDisplay d = g(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
    eglInitialize(d, nullptr, nullptr); eglBindAPI(EGL_OPENGL_ES_API);
    EGLint c[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_NONE}, x[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE}, m;
    EGLConfig f; eglChooseConfig(d, c, &f, 1, &m);
    eglMakeCurrent(d, EGL_NO_SURFACE, EGL_NO_SURFACE, eglCreateContext(d, f, nullptr, x));
    const int W = 640, H = 480;
    GLuint rb[2], fb, t2, fb2; glGenRenderbuffers(2, rb); glGenFramebuffers(1, &fb); glBindFramebuffer(GL_FRAMEBUFFER, fb);
    glBindRenderbuffer(GL_RENDERBUFFER, rb[0]); glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_RGBA8, W, H); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb[0]);
    glBindRenderbuffer(GL_RENDERBUFFER, rb[1]); glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_DEPTH_COMPONENT24, W, H); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb[1]);
    glGenTextures(1, &t2); glBindTexture(GL_TEXTURE_2D, t2); glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, W, H);
    glGenFramebuffers(1, &fb2); glBindFramebuffer(GL_FRAMEBUFFER, fb2); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t2, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, fb);
    Masa p; Ev e(p); e.grafikHazir();
    std::mt19937 r(7 + unsigned(S)); std::normal_distribution<float> N(0, 1); auto n3 = [&](float s) { return V3{N(r) * s, N(r) * s, N(r) * s}; };
    // Gerçek telefonun motorun bilmediği hataları
    V3 bg{.004f, -.006f, .003f}, ba{.08f, -.05f, .10f}, kol{.055f, .020f, -.006f}, ke{.008f, -.006f, .01f}; float F = 492, SKEW = .018f, POZ = .012f; double GECIKME = .004;
    if (int th = n > 4 ? atoi(a[4]) : 0) { r.seed(unsigned(th)); bg = n3(.004f); ba = n3(.09f); kol = V3{.022f, .060f, -.005f} + n3(.015f); ke = n3(.008f); F = 484 * (1 + .012f * N(r)); SKEW = .018f + .004f * N(r); GECIKME = .004 * double(N(r)); }
    const Q kq = birim(kameraYonu(90) * donusten(ke)), dik{1, 0, 0, 0};
    FILE *o = fopen(a[1], "wb"); float ay[2] = {484, SKEW}; fwrite(ay, 4, 2, o);
    double kare = .05; const double h = 1e-3;
    for (double t = 0; t < sure; t += .005) {
        V3 p0, p1, p2; Q q0, q1, q2; govde(t - h, p0, q0); govde(t, p1, q1); govde(t + h, p2, q2);
        // çift duyarlıkta ikinci türev: küçük farklar kaybolmasın
        auto iv = [&](auto s) { double k = .01, A = 0; V3 u, w, z; Q qq; govde(t - k, u, qq); govde(t, w, qq); govde(t + k, z, qq); A = (double(s(u)) - 2 * double(s(w)) + double(s(z))) / (k * k); return float(A); };
        V3 ac{iv([](V3 v) { return v.x; }), iv([](V3 v) { return v.y; }), iv([](V3 v) { return v.z; })};
        Q dq = tersi(q0) * q2; if (dq.w < 0) dq = {-dq.x, -dq.y, -dq.z, -dq.w};
        V3 w = V3{dq.x, dq.y, dq.z} * float(2 / (2 * h)) + bg + n3(.0025f), am = dondur(tersi(q1), ac + V3{0, 9.80665f, 0}) + ba + n3(.03f);
        char k = 'I'; double z = t; fwrite(&k, 1, 1, o); fwrite(&z, 8, 1, o); fwrite(&w, 12, 1, o); fwrite(&am, 12, 1, o);
        while (kare < t - .03) {                       // karenin orta anı = kare + GECIKME
            std::vector<float> top(size_t(W) * H, 0); std::vector<uint8_t> px(size_t(W) * H * 4), y(size_t(W) * H);
            const int ALT = 3, SERIT = 8;
            for (int s = 0; s < ALT; s++) {
                glBindFramebuffer(GL_FRAMEBUFFER, fb); glViewport(0, 0, W, H); glDisable(GL_SCISSOR_TEST); glDepthMask(GL_TRUE); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); glEnable(GL_SCISSOR_TEST);
                for (int j = 0; j < SERIT; j++) {      // satır satır çekim
                    glScissor(0, H - (j + 1) * H / SERIT, W, H / SERIT);
                    double an = kare + GECIKME + ((j + .5) / SERIT - .5) * SKEW + (double(s) / (ALT - 1) - .5) * POZ;
                    V3 pp; Q qq; govde(an, pp, qq);
                    e.denemeOda(birim(qq * kq * dik), pp + dondur(qq, kol), W / 2.f / F, H / 2.f / F);
                }
                glDisable(GL_SCISSOR_TEST);
                glBindFramebuffer(GL_READ_FRAMEBUFFER, fb); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fb2); glBlitFramebuffer(0, 0, W, H, 0, 0, W, H, GL_COLOR_BUFFER_BIT, GL_NEAREST);
                glBindFramebuffer(GL_FRAMEBUFFER, fb2); glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
                for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) { const uint8_t *q = &px[size_t((H - 1 - j) * W + i) * 4]; top[size_t(j * W + i)] += (.3f * q[0] + .59f * q[1] + .11f * q[2]) / ALT; }
            }
            for (size_t i = 0; i < y.size(); i++) y[i] = uint8_t(sikistir(top[i] + N(r) * 3.f + .5f, 0, 255));
            V3 pp; Q qq; govde(kare, pp, qq); V3 goz; Q gq; yol(kare, goz, gq);
            k = 'K'; z = kare; fwrite(&k, 1, 1, o); fwrite(&z, 8, 1, o); fwrite(&pp, 12, 1, o); fwrite(&qq, 16, 1, o); fwrite(y.data(), 1, y.size(), o);
            kare += 1 / 30.;
        }
    }
    fclose(o);
    if (GLenum q = glGetError()) printf("GL hatasi %x\n", q);
}
