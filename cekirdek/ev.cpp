#include "ev.h"
#include "doku.h"
#include "sahne.h"
#include "yazi_verisi.h"
#include <GLES3/gl3.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace {
const float GOZ_YUKSEKLIGI = 1.5f;
const float BEKLEME = 1.1f;                 // bir düğmeye kaç saniye bakınca seçilir
const float TAHMIN = 0.030f;                // çizilen karenin ekrana çıkma süresi (sn)
const V3 PANEL{0, 1.64f, -2.0f};            // menü panelinin ortası
const float PANEL_EN = 1.72f, PANEL_BOY = 0.98f;

struct Renk4 { uint8_t r, g, b, a; };
constexpr Renk4 rk(uint32_t h, float a = 1) { return {uint8_t(h >> 16), uint8_t(h >> 8), uint8_t(h), uint8_t(a * 255)}; }
const Renk4 ZEMIN = rk(0x1d2a27, .94f), KART = rk(0x2f423c), KART_USTU = rk(0x46655a), YAZI = rk(0xf5efe2),
            SOLUK = rk(0xb3c0b6), VURGU = rk(0xf0b354), KAPALI = rk(0x25332f);

const char *ODA_V = R"(#version 300 es
layout(location=0) in vec3 p; layout(location=1) in vec4 renk; layout(location=2) in vec3 uv; layout(location=3) in vec2 iv;
uniform mat4 M;
out mediump vec3 vr; out highp vec3 vu; out highp vec2 vi;
void main(){ vr=renk.rgb; vu=uv; vi=iv; gl_Position=M*vec4(p,1.0); })";
const char *ODA_F = R"(#version 300 es
precision mediump float; precision mediump sampler2DArray;
in mediump vec3 vr; in highp vec3 vu; in highp vec2 vi; out vec4 c;
uniform sampler2DArray malzeme, manzara; uniform sampler2D isik;
uniform vec3 W, L, A, abajur; uniform vec3 gorunum;      // gorunum: önceki, sonraki, karışım
void main(){
  if(vu.z>6.5){ vec3 a=texture(manzara,vec3(vu.xy,gorunum.x)).rgb, b=texture(manzara,vec3(vu.xy,gorunum.y)).rgb; c=vec4(mix(a,b,gorunum.z),1.0); return; }
  if(vu.z>5.5){ c=vec4(vr*abajur*(0.82+0.18*sin(vu.y*10.0)),1.0); return; }
  vec3 t=texture(malzeme,vu).rgb*vr; t*=t;
  vec3 l=texture(isik,vi).rgb; l*=l;
  vec3 r=t*(l.r*W+l.g*L+l.b*A);
  r=r*(1.0+r*0.12)/(1.0+r*0.62);
  c=vec4(sqrt(r),1.0);
})";
const char *PANEL_V = R"(#version 300 es
layout(location=0) in vec3 p; layout(location=1) in vec4 renk; layout(location=2) in vec2 uv; layout(location=3) in vec4 par;
uniform mat4 M;
out vec4 vr; out highp vec2 vu; flat out highp vec4 vp;
void main(){ vr=renk; vu=uv; vp=par; gl_Position=M*vec4(p,1.0); })";
// par.w türü: 0 yuvarlak köşeli kutu, 1 harf, 2 halka/yay, 3 alev
const char *PANEL_F = R"(#version 300 es
precision highp float;
in vec4 vr; in vec2 vu; flat in vec4 vp; out vec4 c;
uniform sampler2D yazi; uniform float zaman; uniform float kalinlik;
float g(vec2 q){ vec2 i=floor(q),f=fract(q); f=f*f*(3.0-2.0*f); vec4 h=fract(sin(vec4(dot(i,vec2(41.3,289.1)),dot(i+vec2(1,0),vec2(41.3,289.1)),dot(i+vec2(0,1),vec2(41.3,289.1)),dot(i+vec2(1,1),vec2(41.3,289.1))))*4375.5); return mix(mix(h.x,h.y,f.x),mix(h.z,h.w,f.x),f.y); }
void main(){
  float a;
  if(vp.w<0.5){ vec2 q=abs(vu)-vp.xy+vp.z; float d=length(max(q,0.0))+min(max(q.x,q.y),0.0)-vp.z; a=clamp(0.5-d/fwidth(vu.x+vu.y)*1.4,0.0,1.0); }
  else if(vp.w<1.5){ float d=texture(yazi,vu).r-0.5; vec2 k=fwidth(vu)*vec2(textureSize(yazi,0)); float px=vp.x*255.0/127.0/max(length(k)*0.7071,1e-4); a=clamp(d*px+0.5,0.0,1.0); }
  else if(vp.w<2.5){ float r=length(vu), w=max(fwidth(r),1e-5); a=clamp((vp.y-abs(r-vp.x))/w+0.5,0.0,1.0); float k=atan(vu.x,vu.y)/6.2831853; k=k<0.0?k+1.0:k; a*=step(k,vp.z); }
  else { vec2 q=vu; float t=zaman*1.7+vp.x*9.0; float n=g(vec2(q.x*4.0+vp.x*7.0,q.y*3.0-t*1.6))*0.6+g(vec2(q.x*9.0,q.y*6.0-t*2.6))*0.4;
    float en=(1.0-q.y)*0.95; float s=1.0-abs(q.x+(n-0.5)*0.55*q.y)/max(en,0.02); float f=smoothstep(0.0,0.75,s*1.25-q.y*1.15+n*0.75-0.12);
    f*=smoothstep(0.0,0.06,q.y)*smoothstep(1.0,0.75,q.y); vec3 r=mix(vec3(0.95,0.22,0.03),vec3(1.0,0.82,0.38),smoothstep(0.35,0.95,f)); c=vec4(r*f,0.0); return; }
  c=vec4(vr.rgb*vr.a*a,vr.a*a);
})";
const char *EKRAN_V = R"(#version 300 es
layout(location=0) in vec2 p; layout(location=1) in vec2 uv; uniform float yon; out highp vec2 vu;
void main(){ vu=uv; gl_Position=vec4(p*yon,0.0,1.0); })";
const char *EKRAN_F = R"(#version 300 es
precision mediump float; in highp vec2 vu; uniform sampler2D goz; out vec4 c;
void main(){ highp vec2 k=min(vu,1.0-vu); float s=smoothstep(0.0,0.025,min(k.x,k.y)); c=vec4(texture(goz,vu).rgb*s,1.0); })";

GLuint program(Platform &p, const char *v, const char *f) {
    GLuint pr = glCreateProgram();
    for (int i = 0; i < 2; i++) {
        GLuint s = glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
        const char *k = i ? f : v;
        glShaderSource(s, 1, &k, nullptr);
        glCompileShader(s);
        GLint ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) { char g[1024]; glGetShaderInfoLog(s, sizeof g, nullptr, g); p.bilgi(std::string("golgelendirici: ") + g); }
        glAttachShader(pr, s);
        glDeleteShader(s);
    }
    glLinkProgram(pr);
    GLint ok; glGetProgramiv(pr, GL_LINK_STATUS, &ok);
    if (!ok) { char g[1024]; glGetProgramInfoLog(pr, sizeof g, nullptr, g); p.bilgi(std::string("baglama: ") + g); }
    return pr;
}
struct PanelKose { float p[3]; Renk4 r; float uv[2]; float par[4]; };

struct IsikAyari { V3 pencere, lamba, ates; float abajur; const char *ad; };
const IsikAyari ISIKLAR[3] = {{{12.0f, 12.3f, 12.8f}, {.6f, .42f, .24f}, {1.1f, .55f, .22f}, .85f, "Gündüz"},
                              {{4.2f, 2.5f, 1.9f}, {2.3f, 1.62f, .95f}, {2.6f, 1.22f, .5f}, 1.0f, "Akşam"},
                              {{.35f, .5f, .9f}, {2.1f, 1.42f, .78f}, {2.9f, 1.3f, .5f}, 1.0f, "Gece"}};
const V3 KAMERA{-.060f, .022f, -.065f};     // arka kameranın iki gözün ortasına göre yeri (telefon yatay)
const float EL_BIRAKMA = .25f;              // el görünmez olunca bu kadar daha tutulur (sn)

const char *EL_V = R"(#version 300 es
layout(location=0) in vec3 p; layout(location=1) in vec3 n; layout(location=2) in float isi; layout(location=3) in float ic;
uniform mat4 M; uniform vec3 goz; out vec3 vn; out vec3 vg; out float vi; out float vc;
void main(){ vn=n; vc=ic; vg=goz-p; vi=isi; gl_Position=M*vec4(p,1.0); })";
const char *EL_F = R"(#version 300 es
precision mediump float; in vec3 vn; in vec3 vg; in float vi; in float vc; out vec4 c; uniform float gorunur;
void main(){ vec3 n=normalize(vn), g=normalize(vg); float k=1.0-abs(dot(n,g)); k=k*k;
  // avuç içi açık ve sıcak, elin tersi koyu yeşil, tırnaklar beyaz: hangi yüzü gördüğün belli olsun
  vec3 dis=mix(vec3(0.20,0.46,0.42),vec3(0.62,0.86,0.80),clamp(0.25+0.4*n.y+k*0.7,0.0,1.0));
  vec3 icr=mix(vec3(0.86,0.72,0.60),vec3(1.0,0.95,0.88),clamp(0.35+0.4*n.y+k*0.6,0.0,1.0));
  vec3 r=mix(dis,icr,smoothstep(-0.15,0.25,vc)); r=mix(r,vec3(0.94,1.0,0.98),step(1.5,vc)); r=mix(r,vec3(1.0,0.76,0.36),vi);
  float a=(0.50+0.45*k+0.3*vi)*gorunur; a=min(a,1.0); c=vec4(r*a,a); })";

enum Sayfa { ANA, AYAR };
enum Dugme { YOK, BILGISAYAR, ISIK, GOZLUK, ORTALA, GERI, VARSAYILAN, AZ0 = 100, COK0 = 200 };
struct Alan { int id; float x, y, en, boy; bool acik, tekrar; };

uint32_t sonrakiHarf(const char *&s) {                  // UTF-8
    uint8_t c = uint8_t(*s++);
    if (c < 0x80) return c;
    int n = c >= 0xE0 ? 2 : 1;
    uint32_t k = c & (n == 2 ? 0x0F : 0x1F);
    while (n-- && *s) k = k << 6 | (uint8_t(*s++) & 0x3F);
    return k;
}
const Harf &harf(uint32_t k) {
    for (const Harf &h : HARFLER) if (h.kod == k) return h;
    return HARFLER['?' - 32];
}
float yaziEni(const char *s, float b) { float x = 0; while (*s) x += harf(sonrakiHarf(s)).ileri * b; return x; }
}

// Elin evdeki hali: dünya koordinatında, kareler arasında yumuşatılmış
struct EvEli {
    V3 hedef[21], p[21];
    float tutma = 0; bool tutuyor = false, oncekiTutus = false;
    double sonGorulme = -10; float gorunur = 0;
    Suzgec yaw{1.2f, 12}, pitch{1.2f, 12};              // ışının tek süzgeci: üst üste süzgeç işareti geciktirir
    float hy = 0, hp = 0, cy = 0, cp = 0;               // ışının hedef ve çizilen açısı
    struct { double t = -1; float x = 0, y = 0; } iz[16]; int izN = 0;   // işaretin son yerleri
    bool panelde = false; float bx = 0, by = 0, kx = 0, ky = 0; bool kitli = false, oncekiPanel = false;
    float basiliSure = 0;
};
struct ElKose { float p[3], n[3], isi, ic; };
const int KENAR = 10, HALKA = 6;

struct Ev::Ic {
    Platform &pl;
    std::mutex kilit;                                   // sensörler başka iş parçacığından gelir
    KafaTakibi kafa;
    EkranBilgisi ek;
    GozlukProfili g;
    bool sabit = false; Q sabitYon;

    ElMotoru elMotoru;                                  // yalnızca kamera iş parçacığı dokunur
    int64_t elNs = 0;
    KameraDurumu kamera = KAMERA_YOK;
    std::vector<El> gelen; int64_t gelenNs = 0; bool yeniEl = false; Q gelenYon; bool gelenTers = false;
    int elSay = 0; float elSn = 0;
    EvEli eller[2];                                     // 0 sol, 1 sağ
    int etkin = 1; double sonElPanel = -10;
    float govde = 0; bool govdeVar = false;             // gövdenin baktığı yön (başın değil)
    GLuint elP = 0, elVao = 0, elVbo = 0, elIbo = 0; int elIxN = 0;
    std::vector<ElKose> elK;

    GLuint oda = 0, panel = 0, ekranP = 0, odaVao = 0, odaVbo = 0, odaIbo = 0, pVao = 0, pVbo = 0, eVao = 0, eVbo = 0;
    GLuint dMalzeme = 0, dManzara = 0, dIsik = 0, dYazi = 0, gozDoku[2] = {}, gozFbo[2] = {}, cokFbo = 0, cokRenk = 0, cokDer = 0;
    int odaN = 0, gozEn = 0, gozBoy = 0, ornek = 4;
    bool gozYenile = true;
    std::vector<PanelKose> k;
    std::vector<Alan> alan;

    Sayfa sayfa = ANA;
    int bakilan = YOK; float sure = 0; bool kilitli = false; bool dokundu = false;
    int isik = -1, onceki = 0; float gecis = 1;
    double son = 0; float kareSn = 0; int kare = 0; double kareBas = 0; float ortalaMesaj = 0;

    explicit Ic(Platform &p) : pl(p) {
        GozlukProfili y; float s = 1;
        std::string a = p.ayarOku();
        if (sscanf(a.c_str(), "gozluk1 %f %f %f %f", &y.mercekAraligi, &y.ekranUzakligi, &y.dikeyKayma, &s) == 4) {
            y.egrilik = s; g = y; duzelt();
        }
    }
    void duzelt() {
        g.mercekAraligi = sikistir(g.mercekAraligi, .050f, .076f);
        g.ekranUzakligi = sikistir(g.ekranUzakligi, .030f, .060f);
        g.dikeyKayma = sikistir(g.dikeyKayma, -.012f, .012f);
        g.egrilik = sikistir(g.egrilik, 0, 2);
    }
    void sakla() {
        char b[128];
        snprintf(b, sizeof b, "gozluk1 %.4f %.4f %.4f %.2f", g.mercekAraligi, g.ekranUzakligi, g.dikeyKayma, g.egrilik);
        pl.ayarYaz(b);
    }

    // ------------------------------------------------------------ kurulum
    static GLuint doku(GLenum tur, bool mip, GLenum sar) {
        GLuint t; glGenTextures(1, &t); glBindTexture(tur, t);
        glTexParameteri(tur, GL_TEXTURE_MIN_FILTER, mip ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
        glTexParameteri(tur, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(tur, GL_TEXTURE_WRAP_S, sar); glTexParameteri(tur, GL_TEXTURE_WRAP_T, sar);
        return t;
    }
    void kur() {
        for (GLuint *x : {&cokFbo, &cokRenk, &cokDer, &gozDoku[0], &gozDoku[1], &gozFbo[0], &gozFbo[1]}) *x = 0;
        gozYenile = true;
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        oda = program(pl, ODA_V, ODA_F); panel = program(pl, PANEL_V, PANEL_F); ekranP = program(pl, EKRAN_V, EKRAN_F);
        glUseProgram(oda);
        glUniform1i(glGetUniformLocation(oda, "malzeme"), 0); glUniform1i(glGetUniformLocation(oda, "manzara"), 1);
        glUniform1i(glGetUniformLocation(oda, "isik"), 2);

        // Bazı telefonlar köşe filtrelemesini isteğe bağlı sunar: sor, varsa kullan
        bool keskin = false; GLint n = 0; glGetIntegerv(GL_NUM_EXTENSIONS, &n);
        for (int i = 0; i < n; i++) if (!strcmp((const char *)glGetStringi(GL_EXTENSIONS, i), "GL_EXT_texture_filter_anisotropic")) keskin = true;
        {
            auto v = malzemeDokulari();
            dMalzeme = doku(GL_TEXTURE_2D_ARRAY, true, GL_REPEAT);
            glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGB8, DOKU, DOKU, DOKU_KAT, 0, GL_RGB, GL_UNSIGNED_BYTE, v.data());
            glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
            if (keskin) glTexParameterf(GL_TEXTURE_2D_ARRAY, 0x84FE, 4.0f);
            v = manzaraDokulari();
            dManzara = doku(GL_TEXTURE_2D_ARRAY, true, GL_CLAMP_TO_EDGE);
            glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGB8, MANZARA_EN, MANZARA_BOY, 3, 0, GL_RGB, GL_UNSIGNED_BYTE, v.data());
            glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
        }
        auto v = pl.varlikOku("isik.ham");
        if (v.size() != size_t(HARITA * HARITA_BOY * 3)) { pl.bilgi("isik.ham eksik"); v.assign(HARITA * HARITA_BOY * 3, 120); }
        dIsik = doku(GL_TEXTURE_2D, false, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, HARITA, HARITA_BOY, 0, GL_RGB, GL_UNSIGNED_BYTE, v.data());
        v = pl.varlikOku("yazi.ham");
        if (v.size() != size_t(YAZI_EN * YAZI_BOY)) { pl.bilgi("yazi.ham eksik"); v.assign(YAZI_EN * YAZI_BOY, 0); }
        dYazi = doku(GL_TEXTURE_2D, true, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, YAZI_EN, YAZI_BOY, 0, GL_RED, GL_UNSIGNED_BYTE, v.data());
        glGenerateMipmap(GL_TEXTURE_2D);

        v = pl.varlikOku("oda.ham");
        const size_t koseN = v.size() / sizeof(OdaKose) / 4 * 4;
        if (!koseN) pl.bilgi("oda.ham eksik");
        std::vector<uint32_t> ix;
        for (uint32_t b = 0; b < koseN; b += 4) for (uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) ix.push_back(b + i);
        odaN = int(ix.size());
        glGenVertexArrays(1, &odaVao); glBindVertexArray(odaVao);
        glGenBuffers(1, &odaVbo); glBindBuffer(GL_ARRAY_BUFFER, odaVbo);
        glBufferData(GL_ARRAY_BUFFER, koseN * sizeof(OdaKose), v.data(), GL_STATIC_DRAW);
        glGenBuffers(1, &odaIbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, odaIbo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, ix.size() * 4, ix.data(), GL_STATIC_DRAW);
        const int S = sizeof(OdaKose);
        glVertexAttribPointer(0, 3, GL_FLOAT, false, S, (void *)offsetof(OdaKose, p));
        glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, true, S, (void *)offsetof(OdaKose, r));
        glVertexAttribPointer(2, 3, GL_FLOAT, false, S, (void *)offsetof(OdaKose, uv));
        glVertexAttribPointer(3, 2, GL_FLOAT, false, S, (void *)offsetof(OdaKose, iv));
        for (int i = 0; i < 4; i++) glEnableVertexAttribArray(i);

        glGenVertexArrays(1, &pVao); glBindVertexArray(pVao);
        glGenBuffers(1, &pVbo); glBindBuffer(GL_ARRAY_BUFFER, pVbo);
        const int P = sizeof(PanelKose);
        glVertexAttribPointer(0, 3, GL_FLOAT, false, P, (void *)offsetof(PanelKose, p));
        glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, true, P, (void *)offsetof(PanelKose, r));
        glVertexAttribPointer(2, 2, GL_FLOAT, false, P, (void *)offsetof(PanelKose, uv));
        glVertexAttribPointer(3, 4, GL_FLOAT, false, P, (void *)offsetof(PanelKose, par));
        for (int i = 0; i < 4; i++) glEnableVertexAttribArray(i);

        elP = program(pl, EL_V, EL_F);
        glGenVertexArrays(1, &elVao); glBindVertexArray(elVao);
        glGenBuffers(1, &elVbo); glBindBuffer(GL_ARRAY_BUFFER, elVbo);
        glVertexAttribPointer(0, 3, GL_FLOAT, false, sizeof(ElKose), nullptr); glVertexAttribPointer(1, 3, GL_FLOAT, false, sizeof(ElKose), (void *)12);
        glVertexAttribPointer(2, 1, GL_FLOAT, false, sizeof(ElKose), (void *)24);
        glEnableVertexAttribArray(3); glVertexAttribPointer(3, 1, GL_FLOAT, false, sizeof(ElKose), (void *)28);
        for (int i = 0; i < 3; i++) glEnableVertexAttribArray(i);
        std::vector<uint16_t> ei;                       // tek kapsülün üçgenleri, sırayla kaydırılmış
        for (int c = 0; c < 64; c++) for (int h = 0; h + 1 < HALKA; h++) for (int i = 0; i < KENAR; i++) {
            int b = c * KENAR * HALKA, a0 = b + h * KENAR + i, a1 = b + h * KENAR + (i + 1) % KENAR;
            for (int q : {a0, a1, a1 + KENAR, a0, a1 + KENAR, a0 + KENAR}) ei.push_back(uint16_t(q));
        }
        elIxN = (HALKA - 1) * KENAR * 6;
        glGenBuffers(1, &elIbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, elIbo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, ei.size() * 2, ei.data(), GL_STATIC_DRAW);

        glGenVertexArrays(1, &eVao); glBindVertexArray(eVao);
        glGenBuffers(1, &eVbo); glBindBuffer(GL_ARRAY_BUFFER, eVbo);
        glVertexAttribPointer(0, 2, GL_FLOAT, false, 16, nullptr); glVertexAttribPointer(1, 2, GL_FLOAT, false, 16, (void *)8);
        glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
        glBindVertexArray(0);
        char b[200]; snprintf(b, sizeof b, "grafik: %s, %d yuzey", (const char *)glGetString(GL_RENDERER), int(koseN / 4));
        pl.bilgi(b);
    }

    void gozHedefleri() {
        gozYenile = false;
        glDeleteTextures(2, gozDoku); glDeleteFramebuffers(2, gozFbo); glDeleteFramebuffers(1, &cokFbo);
        glDeleteRenderbuffers(1, &cokRenk); glDeleteRenderbuffers(1, &cokDer);
        Gorus r = gozGorusu(g, ek, 0);
        float px = g.ekranUzakligi * ek.en / ek.enM * 0.9f;       // mercek ortasında ekran netliğine yakın
        gozEn = int(sikistir((r.sol + r.sag) * px, 480, 1280)); gozBoy = int(sikistir((r.alt + r.ust) * px, 480, 1280));
        glGenTextures(2, gozDoku); glGenFramebuffers(2, gozFbo);
        for (int i = 0; i < 2; i++) {
            glBindTexture(GL_TEXTURE_2D, gozDoku[i]);
            glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, gozEn, gozBoy);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glBindFramebuffer(GL_FRAMEBUFFER, gozFbo[i]);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gozDoku[i], 0);
        }
        GLint enCok = 4; glGetIntegerv(GL_MAX_SAMPLES, &enCok); ornek = enCok < 4 ? enCok : 4;
        glGenFramebuffers(1, &cokFbo); glBindFramebuffer(GL_FRAMEBUFFER, cokFbo);
        glGenRenderbuffers(1, &cokRenk); glBindRenderbuffer(GL_RENDERBUFFER, cokRenk);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, ornek, GL_RGBA8, gozEn, gozBoy);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, cokRenk);
        glGenRenderbuffers(1, &cokDer); glBindRenderbuffer(GL_RENDERBUFFER, cokDer);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, ornek, GL_DEPTH_COMPONENT24, gozEn, gozBoy);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, cokDer);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) pl.bilgi("goz hedefi kurulamadi");
        std::vector<float> ag, a; const int N = 40;
        for (int goz = 0; goz < 2; goz++) {
            std::vector<float> v; bozulmaAgi(g, ek, goz, N, v);
            auto ekle = [&](int i, int j) { const float *q = &v[(j * (N + 1) + i) * 4]; ag.insert(ag.end(), q, q + 4); };
            for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
                ekle(i, j); ekle(i + 1, j); ekle(i + 1, j + 1); ekle(i, j); ekle(i + 1, j + 1); ekle(i, j + 1);
            }
        }
        glBindBuffer(GL_ARRAY_BUFFER, eVbo); glBufferData(GL_ARRAY_BUFFER, ag.size() * 4, ag.data(), GL_STATIC_DRAW);
    }

    // ------------------------------------------------------------ panel çizim parçaları (metre, panelin ortası 0,0)
    void dort(float x0, float y0, float x1, float y1, float z, Renk4 r, const float uv[4], const float par[4]) {
        const float X[4] = {x0, x1, x1, x0}, Y[4] = {y0, y0, y1, y1}, U[4] = {uv[0], uv[2], uv[2], uv[0]}, V[4] = {uv[1], uv[1], uv[3], uv[3]};
        for (int i : {0, 1, 2, 0, 2, 3}) k.push_back({{X[i], Y[i], z}, r, {U[i], V[i]}, {par[0], par[1], par[2], par[3]}});
    }
    void kutu(float x, float y, float en, float boy, float kose, Renk4 r, float z = 0) {
        float a = en / 2, b = boy / 2, p = .004f, uv[4] = {-a - p, -b - p, a + p, b + p}, par[4] = {a, b, kose, 0};
        dort(x - a - p, y - b - p, x + a + p, y + b + p, z, r, uv, par);
    }
    void halka(float x, float y, float yc, float kal, float oran, Renk4 r, float z = 0) {
        float a = yc + kal + .004f, uv[4] = {-a, -a, a, a}, par[4] = {yc, kal, oran, 2};
        dort(x - a, y - a, x + a, y + a, z, r, uv, par);
    }
    void yazi(const char *s, float x, float y, float b, Renk4 r, int hiza = 0, float z = 0) {   // y: harf gövdesinin ortası
        if (hiza) x -= yaziEni(s, b) * (hiza == 1 ? .5f : 1);
        y -= b * .345f;                                                                        // taban çizgisi
        while (*s) {
            const Harf &h = harf(sonrakiHarf(s));
            if (h.en) {
                float X = x + h.sol * b, Y = y - h.ust * b, e = h.en / YAZI_PX * b, u = h.boy / YAZI_PX * b;
                float uv[4] = {float(h.x) / YAZI_EN, float(h.y + h.boy) / YAZI_BOY, float(h.x + h.en) / YAZI_EN, float(h.y) / YAZI_BOY};
                float par[4] = {YAZI_PAY, 0, 0, 1};
                dort(X, Y - u, X + e, Y, z, r, uv, par);
            }
            x += h.ileri * b;
        }
    }
    void simge(int id, float x, float y, Renk4 r) {
        if (id == BILGISAYAR) {
            kutu(x, y + .012f, .105f, .072f, .009f, r); kutu(x, y + .012f, .087f, .054f, .004f, KAPALI);
            kutu(x, y - .032f, .014f, .02f, .002f, r); kutu(x, y - .044f, .05f, .009f, .004f, r);
        } else if (id == ISIK) {
            kutu(x, y, .046f, .046f, .023f, r);
            for (int i = 0; i < 4; i++) { float s = i < 2 ? (i ? 1.f : -1.f) : 0, t = i < 2 ? 0 : (i == 3 ? 1.f : -1.f);
                kutu(x + s * .044f, y + t * .044f, s != 0.f ? .022f : .009f, s != 0.f ? .009f : .022f, .004f, r); }
            for (int i = 0; i < 4; i++) kutu(x + (i & 1 ? .032f : -.032f), y + (i & 2 ? .032f : -.032f), .011f, .011f, .0055f, r);
        } else if (id == GOZLUK) {
            halka(x - .03f, y, .022f, .0045f, 1, r); halka(x + .03f, y, .022f, .0045f, 1, r); kutu(x, y + .004f, .014f, .008f, .003f, r);
        } else {
            halka(x, y, .034f, .0045f, 1, r); kutu(x, y, .018f, .018f, .009f, r);
        }
    }
    bool ustunde(int id) const { return bakilan == id; }
    void dugme(int id, float x, float y, float en, float boy, bool acik = true, bool tekrar = false) {
        alan.push_back({id, x, y, en, boy, acik, tekrar});
        kutu(x, y, en, boy, .028f, !acik ? KAPALI : ustunde(id) ? KART_USTU : KART);
    }

    void anaSayfa(int saat, int dk) {
        yazi("Avuç", -.79f, .385f, .1f, YAZI);
        char b[32]; snprintf(b, sizeof b, "%02d:%02d", saat, dk);
        yazi(b, .79f, .385f, .1f, SOLUK, 2);
        const char *isikAd = ISIKLAR[isik].ad;
        struct { int id; const char *ad, *alt; bool acik; } K[4] = {
            {BILGISAYAR, "Bilgisayar", "Sırada, henüz hazır değil", false}, {ISIK, "Işık", isikAd, true},
            {GOZLUK, "Gözlük ayarı", "Görüntüyü netleştir", true}, {ORTALA, "Önümü ortala", ortalaMesaj > 0 ? "Ortalandı" : "Menü karşına gelsin", true}};
        for (int i = 0; i < 4; i++) {
            float x = i & 1 ? .4075f : -.4075f, y = i & 2 ? -.175f : .145f;
            dugme(K[i].id, x, y, .775f, .285f, K[i].acik);
            Renk4 r = K[i].acik ? YAZI : rk(0x7f8f87);
            simge(K[i].id, x - .29f, y, K[i].acik ? VURGU : r);
            yazi(K[i].ad, x - .195f, y + .036f, .068f, r);
            yazi(K[i].alt, x - .195f, y - .042f, .044f, K[i].acik ? SOLUK : r);
        }
        const char *ip = eller[0].gorunur > .3f || eller[1].gorunur > .3f ? "Düğmeyi göster, baş ve işaret parmağını birleştir"
                       : kamera == CALISIYOR ? "Ellerini öne uzat ya da düğmeye bakıp bekle"
                       : kamera == IZIN_YOK ? "Eller için kamera izni gerekli. Şimdilik bakıp bekle" : "Seçmek için düğmeye bakıp bekle";
        yazi(ip, 0, -.41f, .046f, SOLUK, 1);
    }
    void ayarSayfasi() {
        yazi("Gözlük ayarı", -.79f, .4f, .078f, YAZI);
        char b[4][32], f[32];
        snprintf(f, sizeof f, kamera == CALISIYOR ? "%d kare/sn, el %d/sn" : "%d kare/sn", int(kareSn + .5f), int(elSn + .5f)); yazi(f, .79f, .4f, .046f, SOLUK, 2);
        snprintf(b[0], 32, "%d mm", int(std::lround(g.mercekAraligi * 1000)));
        snprintf(b[1], 32, "%%%d", int(std::lround(4.2f / g.ekranUzakligi)));
        snprintf(b[2], 32, "%%%d", int(std::lround(g.egrilik * 100)));
        snprintf(b[3], 32, "%d mm", int(std::lround(g.dikeyKayma * 1000)));
        const char *ad[4] = {"Mercek aralığı", "Görüntü boyutu", "Kenar eğriliği", "Dikey yer"};
        const char *ipucu[4] = {"Çift görüyorsan değiştir", "Rahat gelene kadar", "Düz çizgiler eğriyse", "Görüntü yukarıda ya da aşağıdaysa"};
        for (int i = 0; i < 4; i++) {
            float y = .255f - i * .147f;
            kutu(0, y, 1.6f, .132f, .024f, rk(0x26362f));
            yazi(ad[i], -.76f, y + .024f, .054f, YAZI); yazi(ipucu[i], -.76f, y - .034f, .041f, SOLUK);
            dugme(AZ0 + i, .285f, y, .15f, .112f, true, true); kutu(.285f, y, .05f, .011f, .004f, YAZI);
            yazi(b[i], .49f, y, .058f, VURGU, 1);
            dugme(COK0 + i, .705f, y, .15f, .112f, true, true); kutu(.705f, y, .05f, .011f, .004f, YAZI); kutu(.705f, y, .011f, .05f, .004f, YAZI);
        }
        dugme(GERI, -.4075f, -.375f, .775f, .13f); yazi("Geri dön", -.4075f, -.375f, .056f, YAZI, 1);
        dugme(VARSAYILAN, .4075f, -.375f, .775f, .13f); yazi("Baştaki ayarlar", .4075f, -.375f, .056f, YAZI, 1);
    }
    void bas(int id) {
        if (id == ISIK) { onceki = isik; isik = (isik + 1) % 3; gecis = 0; }
        else if (id == GOZLUK) sayfa = AYAR;
        else if (id == GERI) { sayfa = ANA; sakla(); }
        else if (id == ORTALA) { std::lock_guard<std::mutex> l(kilit); kafa.ortala(); ortalaMesaj = 2; govdeVar = false; }
        else if (id == VARSAYILAN) { g = {}; gozYenile = true; sakla(); }
        else if (id >= AZ0) {
            int i = id % 100; float y = id >= COK0 ? 1.f : -1.f;
            if (i == 0) g.mercekAraligi += y * .001f;
            if (i == 1) g.ekranUzakligi -= y * .002f;
            if (i == 2) g.egrilik += y * .1f;
            if (i == 3) g.dikeyKayma += y * .001f;
            duzelt(); gozYenile = true; sakla();
        }
    }

    // ------------------------------------------------------------ eller
    static const int EL_KAPSUL = 31;
    // Işının çıktığı hayali nokta. Omuzdan çıkarsa paneli göstermek için eli kameranın göremeyeceği kadar
    // aşağı indirmek gerekir; gözün biraz altı ve arkası, eli hem rahat hem görünür yerde tutar.
    V3 isinKoku(V3 boyun, int s) const {
        return boyun + dondur(donusten({0, govde, 0}), {s ? .05f : -.05f, .075f - .09f, -.08f + .12f});
    }
    void isinHedefi(EvEli &h, const El &e, V3 yer, double t, V3 boyun) {
        V3 d = birim(yer - isinKoku(boyun, e.sag));
        float dt = h.yaw.dolu ? sikistir(float(t - h.sonGorulme), .008f, .2f) : .033f;
        bool ilk = !h.yaw.dolu;
        h.hy = h.yaw(std::atan2(d.x, -d.z), dt); h.hp = h.pitch(std::asin(sikistir(d.y, -1, 1)), dt);
        if (ilk) { h.cy = h.hy; h.cp = h.hp; for (auto &q : h.iz) q.t = -1; }
    }
    void elleriGuncelle(double t, float dt, V3 boyun, V3 gozler, Q yon) {
        std::vector<El> g; Q y; bool ters = false, yeni = false;
        { std::lock_guard<std::mutex> l(kilit); if (yeniEl) { g = gelen; y = gelenYon; ters = gelenTers; yeni = true; yeniEl = false; } }
        // Gövde yönü: baş 25 dereceye kadar serbest döner, ötesinde gövde de döner. Baş oynadıkça ışın oynamaz
        V3 ileri = dondur(yon, {0, 0, -1});
        float bas = std::atan2(-ileri.x, -ileri.z);
        if (!govdeVar) { govde = bas; govdeVar = true; }
        float fark = std::remainder(bas - govde, 6.2831853f), pay = .44f;
        if (std::fabs(fark) > pay) govde += (fark - (fark > 0 ? pay : -pay)) * (1 - std::exp(-dt / .25f));
        if (yeni) for (const El &e : g) {
            EvEli &h = eller[e.sag];
            V3 kam = ters ? V3{-KAMERA.x, -KAMERA.y, KAMERA.z} : KAMERA;
            for (int i = 0; i < 21; i++) h.hedef[i] = boyun + dondur(y, V3{0, .075f, -.08f} + kam + e.p[i]);
            if (t - h.sonGorulme > EL_BIRAKMA) {        // yeni belirdi: eski yerinden süzülmesin
                for (int i = 0; i < 21; i++) h.p[i] = h.hedef[i];
                h.yaw.dolu = h.pitch.dolu = false; h.oncekiTutus = e.tutuyor;
            }
            isinHedefi(h, e, boyun + dondur(y, V3{0, .075f, -.08f} + kam + (e.isaret.z < 0 ? e.isaret : (e.p[0] + e.p[5] + e.p[9] + e.p[13] + e.p[17]) * .2f)), t, boyun);
            h.sonGorulme = t; h.tutma = e.tutma; h.tutuyor = e.tutuyor;
        }
        for (int s = 0; s < 2; s++) {
            EvEli &h = eller[s];
            bool var = t - h.sonGorulme < EL_BIRAKMA;
            h.gorunur = sikistir(h.gorunur + (var ? dt / .15f : -dt / .2f), 0, 1);
            if (!var) h.tutuyor = false;
            float a = 1 - std::exp(-dt / .022f);        // ~30/sn gelen eli 60/sn çizerken basamakları yumuşat
            for (int i = 0; i < 21; i++) h.p[i] = h.p[i] + (h.hedef[i] - h.p[i]) * a;
            h.panelde = false;
            if (!var) { h.kitli = false; continue; }
            float b = 1 - std::exp(-dt / .018f);        // kamera kareleri arasını doldur
            h.cy += std::remainder(h.hy - h.cy, 6.2831853f) * b; h.cp += (h.hp - h.cp) * b;
            V3 o = isinKoku(boyun, s), d{std::sin(h.cy) * std::cos(h.cp), std::sin(h.cp), -std::cos(h.cy) * std::cos(h.cp)};
            if (d.z > -.2f) continue;
            float m = (PANEL.z - o.z) / d.z, x = o.x + d.x * m, yy = o.y + d.y * m - PANEL.y;
            // Parmaklar birleşirken el hafifçe kayar: işareti kayma başlamadan önceki yerinde tut
            h.iz[h.izN++ % 16] = {t, x, yy};
            // Birleştirmeye başlayınca işareti sabitle, belirgin hareket edince bırak
            if (h.tutma > .45f) { if (!h.kitli) { h.kitli = true; h.kx = h.bx; h.ky = h.by; double en = 0; for (auto &q : h.iz) if (q.t <= t - .10 && q.t > t - .25 && q.t > en) { en = q.t; h.kx = q.x; h.ky = q.y; } if (!h.oncekiPanel) h.kitli = false; } }
            else h.kitli = false;
            if (h.kitli && std::hypot(x - h.kx, yy - h.ky) < .14f) { x = h.kx; yy = h.ky; }
            h.bx = x; h.by = yy;
            h.panelde = std::fabs(x) < PANEL_EN / 2 + .1f && std::fabs(yy) < PANEL_BOY / 2 + .1f;
            h.oncekiPanel = h.panelde;
        }
    }
    V3 avucYonu; bool tirnak = false;
    void kapsul(V3 a, V3 b, float ra, float rb, float ia, float ib) {
        V3 e = birim(b - a), u = birim(capraz(std::fabs(e.y) < .9f ? V3{0, 1, 0} : V3{1, 0, 0}, e)), v = capraz(e, u);
        const float ac[HALKA] = {-1.45f, -.7f, 0, 0, .7f, 1.45f};
        for (int h = 0; h < HALKA; h++) {
            bool son = h >= HALKA / 2; float c = std::cos(ac[h]), s = std::sin(ac[h]), r = son ? rb : ra;
            for (int i = 0; i < KENAR; i++) {
                float t = 6.2831853f * i / KENAR;
                V3 n = (u * std::cos(t) + v * std::sin(t)) * c + e * s, p = (son ? b : a) + n * r;
                elK.push_back({{p.x, p.y, p.z}, {n.x, n.y, n.z}, son ? ib : ia, tirnak ? 2.f : nokta(n, avucYonu)});
            }
        }
    }
    int elAgi() {
        elK.clear(); int n = 0;
        for (const EvEli &h : eller) {
            if (h.gorunur < .02f) continue;
            const V3 *p = h.p; float t = h.tutma, yan = &h == &eller[1] ? 1.f : -1.f;
            const V3 avuc = birim(capraz(p[5] - p[0], p[17] - p[0])) * yan, enine = birim(p[17] - p[5]) * yan;
            avucYonu = avuc;
            float bir = boy(p[9] - p[0]) / .09f;        // kalınlık elin boyuna uysun
            auto kp = [&](int a, int b, float ra, float rb, float ia = 0, float ib = 0) { kapsul(p[a], p[b], ra * bir, rb * bir, ia, ib); };
            kp(1, 2, .0135f, .0115f); kp(2, 3, .0115f, .0098f); kp(3, 4, .0098f, .0088f, 0, t);
            const int kok[4] = {5, 9, 13, 17}; const float kal[4] = {.0098f, .0100f, .0094f, .0082f};
            for (int f = 0; f < 4; f++) {
                int k0 = kok[f]; float r = kal[f], i = f ? 0 : t;
                kp(k0, k0 + 1, r * 1.12f, r); kp(k0 + 1, k0 + 2, r, r * .9f); kp(k0 + 2, k0 + 3, r * .9f, r * .8f, 0, i);
            }
            // avuç: bilekten köklere ve aralarına kapsüller
            V3 bl = p[0] + (p[17] - p[0]) * .06f, bb = p[0] + (p[1] - p[0]) * .35f;
            for (int f = 0; f < 4; f++) kapsul(f < 2 ? bb : bl, p[kok[f]], .0150f * bir, .0115f * bir, 0, 0);
            for (int f = 0; f < 3; f++) kapsul((bl + bb) * .5f, (p[kok[f]] + p[kok[f + 1]]) * .5f, .0150f * bir, .0112f * bir, 0, 0);
            for (int f = 0; f < 3; f++) kp(kok[f], kok[f + 1], .0115f, .0110f);
            kapsul(bb, p[1], .0145f * bir, .0135f * bir, 0, 0);
            tirnak = true;
            for (int f = 0; f < 5; f++) {               // tırnak: parmak ucunun avuca bakmayan yüzünde
                int u = f * 4 + 4; float r = (f ? kal[f - 1] * .8f : .0088f) * bir;
                V3 y = birim(p[u] - p[u - 1]), sirt = f ? capraz(y, enine) * -1.f : avuc * -.6f + birim(p[5] - p[17]);
                sirt = birim(sirt - y * nokta(sirt, y));
                V3 m = p[u] + sirt * (r * .52f);
                kapsul(m - y * (r * .55f), m + y * (r * .25f), r * .62f, r * .62f, 0, 0);
            }
            tirnak = false;
            n += EL_KAPSUL;
        }
        if (n) { glBindBuffer(GL_ARRAY_BUFFER, elVbo); glBufferData(GL_ARRAY_BUFFER, elK.size() * sizeof(ElKose), elK.data(), GL_STREAM_DRAW); }
        return n;
    }

    // ------------------------------------------------------------ kare
    void ciz(double t, int saat, int dk) {
        if (!ek.en) return;
        float dt = son ? float(sikistir(float(t - son), 0, .1f)) : 0; son = t;
        kare++; if (t - kareBas >= 1) {
            kareSn = float(kare / (t - kareBas)); kare = 0;
            std::lock_guard<std::mutex> l(kilit);
            elSn = float(elSay / (t - kareBas)); elSay = 0; kareBas = t;
        }
        if (isik < 0) { isik = saat >= 7 && saat < 17 ? 0 : saat >= 17 && saat < 20 ? 1 : 2; onceki = isik; }
        gecis = std::fmin(1, gecis + dt / 1.2f); ortalaMesaj -= dt;

        Q yon; bool ters, dok;
        { std::lock_guard<std::mutex> l(kilit); yon = sabit ? sabitYon : kafa.yon(TAHMIN); ters = !sabit && kafa.ters(); dok = dokundu; dokundu = false; }

        V3 boyun{0, GOZ_YUKSEKLIGI - .075f, .08f}, gozler = boyun + dondur(yon, {0, .075f, -.08f}), ileri = dondur(yon, {0, 0, -1});
        elleriGuncelle(t, dt, boyun, gozler, yon);
        for (int i : {1 - etkin, etkin}) if (eller[i].panelde && (i == etkin || !eller[etkin].panelde)) etkin = i;
        const bool elle = eller[etkin].panelde;
        if (elle) sonElPanel = t;

        // Panelde gösterilen yer: varsa elden, yoksa bakıştan
        float bx = 0, by = 0; bool panelde = false;
        if (elle) { bx = eller[etkin].bx; by = eller[etkin].by; panelde = true; }
        else if (t - sonElPanel > .6 && ileri.z < -.05f) {
            float m = (PANEL.z - gozler.z) / ileri.z;
            bx = gozler.x + ileri.x * m; by = gozler.y + ileri.y * m - PANEL.y;
            panelde = std::fabs(bx) < PANEL_EN / 2 + .12f && std::fabs(by) < PANEL_BOY / 2 + .12f;
        }
        int yeni = YOK; bool tekrar = false;
        float enYakin = elle ? .05f : .006f;            // elle nişanda düğmenin biraz dışı da sayılır, seçili düğme kolay bırakılmaz
        if (panelde) for (const Alan &a : alan) {
            float ux = std::fmax(0, std::fabs(bx - a.x) - a.en / 2), uy = std::fmax(0, std::fabs(by - a.y) - a.boy / 2);
            float u = std::hypot(ux, uy) - (elle && a.id == bakilan ? .03f : 0);
            if (a.acik && u < enYakin) { enYakin = u; yeni = a.id; tekrar = a.tekrar; }
        }
        if (yeni != bakilan) { bakilan = yeni; sure = 0; kilitli = false; }
        else if (yeni && !kilitli && !elle) sure += dt;
        if (elle) {                                     // birleştirme anında bas; +/- düğmelerinde basılı tutunca tekrarla
            EvEli &e = eller[etkin];
            if (e.tutuyor && !e.oncekiTutus) { e.basiliSure = 0; if (yeni) dok = true; }
            else if (e.tutuyor && yeni && tekrar) { e.basiliSure += dt; if (e.basiliSure > .55f) { e.basiliSure -= .12f; dok = true; } }
            sure = 0;
        }
        for (EvEli &e : eller) e.oncekiTutus = e.tutuyor;
        if (yeni && ((!kilitli && sure >= BEKLEME) || dok)) { bas(yeni); sure = 0; kilitli = !tekrar; if (sayfa == AYAR && yeni == GOZLUK) kilitli = true; }

        k.clear(); alan.clear();
        // alevler panelden önce (arkada kalır)
        for (int i = 0; i < 4; i++) {
            float x = -.21f + i * .14f, z = -2.82f + (i & 1) * .05f, h = .5f - (i == 0 || i == 3) * .12f, uv[4] = {-1, 0, 1, 1}, par[4] = {float(i), 0, 0, 3};
            dort(x - .17f, .1f - PANEL.y, x + .17f, .1f + h - PANEL.y, z - PANEL.z, YAZI, uv, par);
        }
        kutu(0, 0, PANEL_EN, PANEL_BOY, .05f, ZEMIN);
        if (sayfa == ANA) anaSayfa(saat, dk); else ayarSayfasi();
        if (elle) {                                     // elden panele ışın ve işaret
            const EvEli &e = eller[etkin];
            V3 a = (e.p[5] + e.p[9]) * .5f - PANEL, b{bx, by, .012f}, y = birim(b - a);
            a = a + y * .06f;
            V3 en = birim(capraz(y, birim(gozler - PANEL - (a + b) * .5f))) * .0022f;
            Renk4 r0 = rk(0xffffff, 0), r1 = rk(0xffffff, .55f * e.gorunur);
            V3 q[4] = {a - en, a + en, b + en * 1.6f, b - en * 1.6f};
            for (int i : {0, 1, 2, 0, 2, 3}) k.push_back({{q[i].x, q[i].y, q[i].z}, i < 2 ? r0 : r1, {0, 0}, {9, 9, 0, 0}});
            float c = .030f - .014f * e.tutma;
            halka(bx, by, c, .0035f, 1, e.tutuyor ? VURGU : rk(0xffffff, .95f), .013f);
            if (e.tutuyor) kutu(bx, by, .022f, .022f, .011f, VURGU, .013f);
        } else if (panelde) {                           // bakış işareti
            kutu(bx, by, .018f, .018f, .009f, rk(0xffffff, .9f), .012f);
            if (yeni && !kilitli && sure > .12f) { halka(bx, by, .036f, .0055f, 1, rk(0x000000, .35f), .012f); halka(bx, by, .036f, .0055f, sure / BEKLEME, VURGU, .013f); }
        }
        if (gozYenile) gozHedefleri();

        auto kar = [&](V3 IsikAyari::*u) { return ISIKLAR[onceki].*u * (1 - gecis) + ISIKLAR[isik].*u * gecis; };
        V3 W = kar(&IsikAyari::pencere) * (1 / 1.6f), L = kar(&IsikAyari::lamba) * (1 / .30f), A = kar(&IsikAyari::ates) * (1 / .30f);
        float tt = float(std::fmod(t, 600.0));
        A = A * (.92f + .05f * std::sin(tt * 9.1f) + .05f * std::sin(tt * 13.7f + 1) + .03f * std::sin(tt * 23.3f));
        float ab = ISIKLAR[onceki].abajur * (1 - gecis) + ISIKLAR[isik].abajur * gecis;
        const int kapsul = elAgi();
        glBindBuffer(GL_ARRAY_BUFFER, pVbo); glBufferData(GL_ARRAY_BUFFER, k.size() * sizeof(PanelKose), k.data(), GL_STREAM_DRAW);

        for (int goz = 0; goz < 2; goz++) {
            Gorus r = gozGorusu(g, ek, goz);
            V3 yer = gozler + dondur(yon, {(goz ? 1 : -1) * .0315f, 0, 0});
            M4 M = bakisHacmi(r.sol, r.sag, r.alt, r.ust, .08f, 60) * gorus(yon, yer);
            glBindFramebuffer(GL_FRAMEBUFFER, cokFbo); glViewport(0, 0, gozEn, gozBoy);
            glDepthMask(GL_TRUE);                       // temizlemeden önce: yoksa derinlik silinmez
            glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glEnable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE);
            glUseProgram(oda);
            glUniformMatrix4fv(glGetUniformLocation(oda, "M"), 1, false, M.m);
            glUniform3f(glGetUniformLocation(oda, "W"), W.x, W.y, W.z); glUniform3f(glGetUniformLocation(oda, "L"), L.x, L.y, L.z);
            glUniform3f(glGetUniformLocation(oda, "A"), A.x, A.y, A.z); glUniform3f(glGetUniformLocation(oda, "abajur"), ab, ab, ab);
            glUniform3f(glGetUniformLocation(oda, "gorunum"), float(onceki), float(isik), gecis);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D_ARRAY, dMalzeme);
            glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D_ARRAY, dManzara);
            glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, dIsik);
            glBindVertexArray(odaVao); glDrawElements(GL_TRIANGLES, odaN, GL_UNSIGNED_INT, nullptr);

            M4 T; T.m[12] = PANEL.x; T.m[13] = PANEL.y; T.m[14] = PANEL.z; T = M * T;
            glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
            glUseProgram(panel); glUniformMatrix4fv(glGetUniformLocation(panel, "M"), 1, false, T.m);
            glUniform1f(glGetUniformLocation(panel, "zaman"), tt); glUniform1i(glGetUniformLocation(panel, "yazi"), 0);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, dYazi);
            glBindVertexArray(pVao); glDrawArrays(GL_TRIANGLES, 0, int(k.size()));

            if (kapsul) {                               // önce derinlik, sonra renk: iç içe parçalar görünmesin
                glUseProgram(elP); glUniformMatrix4fv(glGetUniformLocation(elP, "M"), 1, false, M.m);
                glUniform3f(glGetUniformLocation(elP, "goz"), yer.x, yer.y, yer.z);
                glBindVertexArray(elVao); glDepthMask(GL_TRUE);
                int ilk = 0;
                for (const EvEli &e : eller) {
                    if (e.gorunur < .02f) continue;
                    glUniform1f(glGetUniformLocation(elP, "gorunur"), e.gorunur);
                    const void *kay = (void *)(size_t(ilk) * size_t(elIxN) * 2);
                    glColorMask(0, 0, 0, 0); glDrawElements(GL_TRIANGLES, EL_KAPSUL * elIxN, GL_UNSIGNED_SHORT, kay);
                    glColorMask(1, 1, 1, 1); glDepthFunc(GL_LEQUAL); glDrawElements(GL_TRIANGLES, EL_KAPSUL * elIxN, GL_UNSIGNED_SHORT, kay);
                    glDepthFunc(GL_LESS); ilk += EL_KAPSUL;
                }
            }
            glBindFramebuffer(GL_READ_FRAMEBUFFER, cokFbo); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, gozFbo[goz]);
            glBlitFramebuffer(0, 0, gozEn, gozBoy, 0, 0, gozEn, gozBoy, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            const GLenum at[] = {GL_COLOR_ATTACHMENT0, GL_DEPTH_ATTACHMENT}; glInvalidateFramebuffer(GL_READ_FRAMEBUFFER, 2, at);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, hedef); glViewport(0, 0, ek.en, ek.boy);
        glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDepthMask(GL_TRUE);
        glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
        glUseProgram(ekranP); glUniform1f(glGetUniformLocation(ekranP, "yon"), ters ? -1.f : 1.f); glUniform1i(glGetUniformLocation(ekranP, "goz"), 0);
        glActiveTexture(GL_TEXTURE0); glBindVertexArray(eVao);
        const int n = 40 * 40 * 6;
        for (int i = 0; i < 2; i++) { glBindTexture(GL_TEXTURE_2D, gozDoku[i]); glDrawArrays(GL_TRIANGLES, i * n, n); }
        glBindVertexArray(0);
    }
    GLuint hedef = 0;
};

Ev::Ev(Platform &p) : ic(new Ic(p)) {}
Ev::~Ev() = default;
void Ev::grafikHazir() { GLint f = 0; glGetIntegerv(GL_FRAMEBUFFER_BINDING, &f); ic->hedef = GLuint(f); ic->kur(); }
void Ev::ekran(const EkranBilgisi &e) { ic->ek = e; ic->gozYenile = true; }
void Ev::jiroskop(V3 w, int64_t t) { std::lock_guard<std::mutex> l(ic->kilit); ic->kafa.jiroskop(w, t); }
void Ev::ivme(V3 a, int64_t t) { std::lock_guard<std::mutex> l(ic->kilit); ic->kafa.ivme(a, t); }
void Ev::kameraDurumu(KameraDurumu d) { std::lock_guard<std::mutex> l(ic->kilit); ic->kamera = d; }
void Ev::elKaresi(KameraKaresi k) {
    { std::lock_guard<std::mutex> l(ic->kilit); k.cevir ^= ic->kafa.ters(); }
    ic->elNs = k.ns;
    ic->elMotoru.kare(k);
}
bool Ev::elIsi(int &m, float *g) { return ic->elMotoru.isVar(m, g); }
void Ev::elSonucu(const float *a, const float *b, const float *c, const float *d) { ic->elMotoru.sonuc(a, b, c, d); }
void Ev::elBitti() { elleriKoy(ic->elMotoru.eller(), ic->elNs); }
void Ev::elleriKoy(const std::vector<El> &e, int64_t ns) {
    std::lock_guard<std::mutex> l(ic->kilit);
    ic->gelen = e; ic->gelenNs = ns; ic->yeniEl = true; ic->elSay++;
    ic->gelenYon = ic->sabit ? ic->sabitYon : ic->kafa.yonZamanda(ns); ic->gelenTers = !ic->sabit && ic->kafa.ters();
}
void Ev::sec() { std::lock_guard<std::mutex> l(ic->kilit); ic->dokundu = true; }
void Ev::ciz(double t, int s, int d) { ic->ciz(t, s, d); }
void Ev::yonuSabitle(Q y) { std::lock_guard<std::mutex> l(ic->kilit); ic->sabit = true; ic->sabitYon = y; }
