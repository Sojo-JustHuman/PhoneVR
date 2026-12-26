// Avuç'un OpenXR sistemi. VR oyunu bu DLL'i "VR cihazı" sanar: baş ve ellerin yerini buradan alır, iki gözün
// görüntüsünü buraya verir. Görüntü ortak dokuya çizilir; Avuç Bilgisayar onu sıkıştırıp telefona yollar.
//
// Desteklenen: Direct3D 11 ve 12 oyunları, OpenXR 1.0/1.1 çekirdeği. SteamVR'a gerek yoktur.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define INITGUID
#define WIDL_EXPLICIT_AGGREGATE_RETURNS                 // yapı döndüren D3D12 çağrıları Windows'taki düzenle eşleşsin
#include "ortak.h"
#include <d3d11_4.h>
#include <d3d12.h>
#include <d3dcompiler.h>
#include <dxgi1_6.h>
#include <mmsystem.h>
#include <xinput.h>
#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_D3D11
#define XR_USE_GRAPHICS_API_D3D12
#define XR_NO_PROTOTYPES
#include "../../ucuncu/openxr/openxr.h"
#include "../../ucuncu/openxr/openxr_platform.h"
#include "../../ucuncu/openxr/openxr_loader_negotiation.h"
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <share.h>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace {
template <class T> struct Com {
    T *p = nullptr; Com() = default; Com(const Com &o) : p(o.p) { if (p) p->AddRef(); } ~Com() { sil(); }
    Com &operator=(const Com &o) { if (o.p) o.p->AddRef(); sil(); p = o.p; return *this; }
    void sil() { if (p) { p->Release(); p = nullptr; } } T **al() { sil(); return &p; } void **bos() { return reinterpret_cast<void **>(al()); } T *operator->() const { return p; } explicit operator bool() const { return p != nullptr; }
};
std::recursive_mutex kilit;
#define KILIT std::lock_guard<std::recursive_mutex> kl_(kilit)
void gunluk(const char *b, ...) {
    static FILE *f = nullptr; static bool dene = false;
    if (!dene) { dene = true; wchar_t y[MAX_PATH]; if (GetEnvironmentVariableW(L"LOCALAPPDATA", y, MAX_PATH)) { std::wstring d = std::wstring(y) + L"\\Avuc"; CreateDirectoryW(d.c_str(), nullptr); f = _wfsopen((d + L"\\oyun_gunluk.txt").c_str(), L"w", _SH_DENYNO); } }
    if (!f) return;
    SYSTEMTIME t; GetLocalTime(&t); fprintf(f, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds); va_list a; va_start(a, b); vfprintf(f, b, a); va_end(a); fputc('\n', f); fflush(f);
}
// ------------------------------------------------------------ poz matematiği
XrQuaternionf carp(XrQuaternionf a, XrQuaternionf b) { return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z}; }
XrVector3f don(XrQuaternionf q, XrVector3f v) { XrVector3f t{2 * (q.y * v.z - q.z * v.y), 2 * (q.z * v.x - q.x * v.z), 2 * (q.x * v.y - q.y * v.x)}; return {v.x + q.w * t.x + q.y * t.z - q.z * t.y, v.y + q.w * t.y + q.z * t.x - q.x * t.z, v.z + q.w * t.z + q.x * t.y - q.y * t.x}; }
XrPosef carp(const XrPosef &a, const XrPosef &b) { XrVector3f p = don(a.orientation, b.position); return {carp(a.orientation, b.orientation), {a.position.x + p.x, a.position.y + p.y, a.position.z + p.z}}; }
XrPosef ters(const XrPosef &a) { XrQuaternionf q{-a.orientation.x, -a.orientation.y, -a.orientation.z, a.orientation.w}; XrVector3f p = don(q, a.position); return {q, {-p.x, -p.y, -p.z}}; }
XrPosef poz(const XrPoz &p) { return {{p.q[0], p.q[1], p.q[2], p.q[3]}, {p.p[0], p.p[1], p.p[2]}}; }
const float YER = 1.5f, GOZ_ARA = .063f;                  // LOCAL uzayın yerden yüksekliği (evin göz yüksekliği)

int64_t qpcFrekans() { static int64_t f = [] { LARGE_INTEGER q; QueryPerformanceFrequency(&q); return q.QuadPart; }(); return f; }
XrTime qpcdenZaman(int64_t q) { int64_t f = qpcFrekans(); return q / f * 1000000000 + q % f * 1000000000 / f; }
XrTime simdi() { LARGE_INTEGER q; QueryPerformanceCounter(&q); return qpcdenZaman(q.QuadPart); }

struct Eylem; struct Oturum;
struct Oneri { Eylem *e; std::string yol; };
struct EylemSeti { std::string ad; std::vector<Eylem *> e; bool bagli = false; };
struct Eylem { EylemSeti *set; std::string ad; XrActionType tur; std::vector<XrPath> alt; std::vector<std::string> bag; struct { XrVector2f v{0, 0}; XrTime t = 0; bool degisti = false, aktif = false; } d[3]; };   // d: hepsi, sol, sağ
struct Uzay { int tur = 0; XrPosef ofset; Eylem *e = nullptr; int el = 0; };     // tur: XrReferenceSpaceType, 0 = eylem
struct Zincir { XrSwapchainCreateInfo c; std::vector<Com<ID3D11Texture2D>> t11; std::vector<Com<ID3D12Resource>> t12; Com<ID3D11Texture2D> coz; uint32_t sira = 0, alinan = 0, son = 0; std::deque<uint32_t> bekleyen; bool derinlik = false, sabit = false; };
struct Ornek { std::vector<std::string> uz; std::string uygulama; std::deque<XrEventDataBuffer> olay; std::map<std::string, std::vector<Oneri>> oneri; Oturum *ot = nullptr; };
Ornek *ornek = nullptr;
std::vector<std::string> yollar{""};                     // XrPath = sıra
XrPath yol(const std::string &s) { for (size_t i = 1; i < yollar.size(); i++) if (yollar[i] == s) return i; yollar.push_back(s); return yollar.size() - 1; }
HANDLE ortakH = nullptr, ortakOlay = nullptr; Ortak *ortak = nullptr;
Ortak *ort() { if (!ortak) { ortak = ortakAc(ortakH); ortakOlay = CreateEventW(nullptr, FALSE, FALSE, ORTAK_OLAY); } return ortak; }

const char *GOLGE = R"(
cbuffer B : register(b0) { float4x4 M; float4 uv; float4 ayar; };   // uv: sol üst en boy; ayar: x dilim, y doğrusal->sRGB, z saydamlık türü
Texture2DArray d : register(t0); SamplerState o : register(s0);
struct C { float4 p : SV_Position; float2 u : TEXCOORD0; };
C kose(uint i : SV_VertexID) { C c; float2 q = float2(i & 1, i >> 1); c.p = mul(M, float4(q.x * 2 - 1, 1 - q.y * 2, 0, 1)); c.u = uv.xy + q * uv.zw; return c; }
float4 renk(C c) : SV_Target { float4 r = d.Sample(o, float3(c.u, ayar.x)); if (ayar.y > .5) { float3 a = saturate(r.rgb); r.rgb = a <= .0031308 ? a * 12.92 : 1.055 * pow(max(a, 1e-6), 1 / 2.4) - .055; } if (ayar.z < .5) r.a = 1; else if (ayar.z > 1.5) r.rgb *= r.a; return r; }
)";

DXGI_FORMAT tipsiz(DXGI_FORMAT f) {
    switch (f) {
    case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: return DXGI_FORMAT_R8G8B8A8_TYPELESS;
    case DXGI_FORMAT_B8G8R8A8_UNORM: case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB: return DXGI_FORMAT_B8G8R8A8_TYPELESS;
    case DXGI_FORMAT_R16G16B16A16_FLOAT: return DXGI_FORMAT_R16G16B16A16_TYPELESS; case DXGI_FORMAT_R10G10B10A2_UNORM: return DXGI_FORMAT_R10G10B10A2_TYPELESS;
    case DXGI_FORMAT_D32_FLOAT: return DXGI_FORMAT_R32_TYPELESS; case DXGI_FORMAT_D16_UNORM: return DXGI_FORMAT_R16_TYPELESS;
    case DXGI_FORMAT_D24_UNORM_S8_UINT: return DXGI_FORMAT_R24G8_TYPELESS; case DXGI_FORMAT_D32_FLOAT_S8X24_UINT: return DXGI_FORMAT_R32G8X24_TYPELESS; default: return f;
    }
}
bool srgbMi(DXGI_FORMAT f) { return f == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || f == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB; }

struct Oturum {
    Ornek *or_; Com<ID3D11Device> d; Com<ID3D11DeviceContext> c, er; Com<ID3D12Device> d12; Com<ID3D12CommandQueue> kuy; Com<ID3D12Fence> cit12; Com<ID3D11Fence> cit11; UINT64 citDeger = 0;
    Com<ID3D11VertexShader> vs; Com<ID3D11PixelShader> ps; Com<ID3D11Buffer> sb; Com<ID3D11SamplerState> or2; Com<ID3D11RasterizerState> rs; Com<ID3D11BlendState> bl; Com<ID3D11DepthStencilState> ds; Com<ID3D11Query> bitti[2];
    struct { Com<ID3D11Texture2D> t; Com<ID3D11RenderTargetView> r; Com<IDXGIKeyedMutex> m; HANDLE h = nullptr; } cikis[3]; int enG = 960, boyG = 1088;
    XrSessionState durum = XR_SESSION_STATE_UNKNOWN; bool basladi = false, kareAcik = false, bekledi = false, cikisIstendi = false; int kareSay = 0; XrTime sonraki = 0; uint32_t kareNo = 0;
    std::vector<EylemSeti *> setler; bool bagli = false; std::string profil; XrDurum anlik{}; std::map<XrDuration, int> bos;

    void olay(XrSessionState s) { durum = s; XrEventDataBuffer b{XR_TYPE_EVENT_DATA_BUFFER, nullptr, {}}; auto *e = reinterpret_cast<XrEventDataSessionStateChanged *>(&b); e->type = XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED; e->next = nullptr; e->session = reinterpret_cast<XrSession>(this); e->state = s; e->time = simdi(); or_->olay.push_back(b); }
    bool kur() {
        Com<ID3DBlob> a, h; const char *g[2][2] = {{"kose", "vs_4_0"}, {"renk", "ps_4_0"}};
        for (int i = 0; i < 2; i++) { if (FAILED(D3DCompile(GOLGE, strlen(GOLGE), nullptr, nullptr, nullptr, g[i][0], g[i][1], 0, 0, a.al(), h.al()))) { gunluk("golgelendirici: %s", h ? static_cast<const char *>(h->GetBufferPointer()) : "?"); return false; } if (i ? FAILED(d->CreatePixelShader(a->GetBufferPointer(), a->GetBufferSize(), nullptr, ps.al())) : FAILED(d->CreateVertexShader(a->GetBufferPointer(), a->GetBufferSize(), nullptr, vs.al()))) return false; }
        D3D11_BUFFER_DESC b{}; b.ByteWidth = 96; b.Usage = D3D11_USAGE_DEFAULT; b.BindFlags = D3D11_BIND_CONSTANT_BUFFER; if (FAILED(d->CreateBuffer(&b, nullptr, sb.al()))) return false;
        D3D11_SAMPLER_DESC s{}; s.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; s.MaxLOD = D3D11_FLOAT32_MAX; d->CreateSamplerState(&s, or2.al());
        D3D11_RASTERIZER_DESC r{}; r.FillMode = D3D11_FILL_SOLID; r.CullMode = D3D11_CULL_NONE; r.DepthClipEnable = FALSE; d->CreateRasterizerState(&r, rs.al());
        D3D11_BLEND_DESC l{}; l.RenderTarget[0] = {TRUE, D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD, D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD, D3D11_COLOR_WRITE_ENABLE_ALL}; d->CreateBlendState(&l, bl.al());
        D3D11_DEPTH_STENCIL_DESC z{}; d->CreateDepthStencilState(&z, ds.al()); D3D11_QUERY_DESC qd{D3D11_QUERY_EVENT, 0}; for (auto &q : bitti) d->CreateQuery(&qd, q.al()); if (FAILED(d->CreateDeferredContext(0, er.al()))) { gunluk("ertelenmis cizim yok"); return false; }
        Ortak *o = ort(); if (!o) return false;
        LONG nes = InterlockedIncrement(&o->nesil); D3D11_TEXTURE2D_DESC t{}; t.Width = UINT(enG * 2); t.Height = UINT(boyG); t.MipLevels = t.ArraySize = 1; t.Format = DXGI_FORMAT_B8G8R8A8_UNORM; t.SampleDesc.Count = 1; t.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE; t.MiscFlags = D3D11_RESOURCE_MISC_SHARED_NTHANDLE | D3D11_RESOURCE_MISC_SHARED_KEYEDMUTEX;
        InterlockedExchange(&o->son, -1);
        for (int i = 0; i < 3; i++) { auto &q = cikis[i]; HRESULT x = d->CreateTexture2D(&t, nullptr, q.t.al()); Com<IDXGIResource1> r1; wchar_t ad[64]; dokuAdi(ad, nes, i); if (SUCCEEDED(x)) x = q.t->QueryInterface(IID_IDXGIResource1, r1.bos()); if (SUCCEEDED(x)) x = r1->CreateSharedHandle(nullptr, DXGI_SHARED_RESOURCE_READ | DXGI_SHARED_RESOURCE_WRITE, ad, &q.h); if (SUCCEEDED(x)) x = q.t->QueryInterface(IID_IDXGIKeyedMutex, q.m.bos()); if (SUCCEEDED(x)) x = d->CreateRenderTargetView(q.t.p, nullptr, q.r.al()); if (FAILED(x)) { gunluk("ortak doku: 0x%08lx", x); return false; } }
        Com<IDXGIDevice> dd; Com<IDXGIAdapter> ka; DXGI_ADAPTER_DESC kd{}; if (SUCCEEDED(d->QueryInterface(IID_IDXGIDevice, dd.bos())) && SUCCEEDED(dd->GetAdapter(ka.al()))) ka->GetDesc(&kd);
        o->kart = kd.AdapterLuid; o->en = UINT(enG * 2); o->boy = UINT(boyG); strncpy(o->ad, or_->uygulama.c_str(), 127); InterlockedExchange(&o->cik, 0); InterlockedExchange(&o->pid, LONG(GetCurrentProcessId())); return true;
    }
    ~Oturum() { if (Ortak *o = ort()) { if (o->pid == LONG(GetCurrentProcessId())) { InterlockedExchange(&o->son, -1); InterlockedExchange(&o->pid, 0); } } for (auto &q : cikis) if (q.h) CloseHandle(q.h); }
};
XrPosef uzayPoz(const Uzay *u, const XrDurum &s, bool &var) {         // uzayın dünyadaki (STAGE) pozu
    XrPosef p{{0, 0, 0, 1}, {0, 0, 0}}; var = true;
    if (u->e) { const XrEl &h = s.el[u->el]; var = h.var != 0; bool isa = false; for (const std::string &b : u->e->bag) if (b.find(u->el ? "/right/" : "/left/") != std::string::npos && b.find("/aim") != std::string::npos) isa = true; p = poz(isa ? h.isaret : h.tutus); }
    else if (u->tur == XR_REFERENCE_SPACE_TYPE_VIEW) p = poz(s.bas); else if (u->tur == XR_REFERENCE_SPACE_TYPE_LOCAL) p.position.y = YER;
    return carp(p, u->ofset);
}
// ------------------------------------------------------------ düğmeler: el hareketi, oyun kolu, klavye
struct Girdi { float tetik[2], kavra[2]; XrVector2f cubuk[2]; bool cubukBas[2], a, b, x, y, menu; } gir{};
void girdiOku(const XrDurum &s) {
    Girdi g{}; for (int i = 0; i < 2; i++) { g.tetik[i] = s.el[i].var ? s.el[i].tetik : 0; g.kavra[i] = s.el[i].var ? s.el[i].kavra : 0; }
    static int bekle = 0; XINPUT_STATE x{}; if (bekle > 0) bekle--; else if (XInputGetState(0, &x) == ERROR_SUCCESS) {
        auto e = [](SHORT v, SHORT o) { float f = float(v) / 32767, z = float(o) / 32767; return std::fabs(f) < z ? 0.f : (f > 0 ? f - z : f + z) / (1 - z); }; const auto &p = x.Gamepad;
        g.cubuk[0] = {e(p.sThumbLX, 7849), e(p.sThumbLY, 7849)}; g.cubuk[1] = {e(p.sThumbRX, 8689), e(p.sThumbRY, 8689)}; g.tetik[0] = std::max(g.tetik[0], p.bLeftTrigger / 255.f); g.tetik[1] = std::max(g.tetik[1], p.bRightTrigger / 255.f);
        auto b = [&](WORD m) { return (p.wButtons & m) != 0; }; if (b(XINPUT_GAMEPAD_LEFT_SHOULDER)) g.kavra[0] = 1; if (b(XINPUT_GAMEPAD_RIGHT_SHOULDER)) g.kavra[1] = 1;
        g.a = b(XINPUT_GAMEPAD_A); g.b = b(XINPUT_GAMEPAD_B); g.x = b(XINPUT_GAMEPAD_X); g.y = b(XINPUT_GAMEPAD_Y); g.menu = b(XINPUT_GAMEPAD_START); g.cubukBas[0] = b(XINPUT_GAMEPAD_LEFT_THUMB); g.cubukBas[1] = b(XINPUT_GAMEPAD_RIGHT_THUMB);
    } else bekle = 120;                                   // takılı değilken her karede sormak yavaştır
    DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    if (pid == GetCurrentProcessId()) {                  // oyun penceresi öndeyken klavye: WASD yürü, sol/sağ ok dön
        auto t = [](int k) { return (GetAsyncKeyState(k) & 0x8000) != 0; }; auto ek = [](float &v, float d) { v = std::max(-1.f, std::min(1.f, v + d)); };
        if (t('W')) ek(g.cubuk[0].y, 1); if (t('S')) ek(g.cubuk[0].y, -1); if (t('A')) ek(g.cubuk[0].x, -1); if (t('D')) ek(g.cubuk[0].x, 1); if (t(VK_LEFT)) ek(g.cubuk[1].x, -1); if (t(VK_RIGHT)) ek(g.cubuk[1].x, 1); if (t(VK_UP)) ek(g.cubuk[1].y, 1); if (t(VK_DOWN)) ek(g.cubuk[1].y, -1);
        g.a |= t(VK_SPACE); g.b |= t('E'); g.x |= t('Q'); g.y |= t('R'); g.menu |= t(VK_TAB);
    }
    gir = g;
}
bool kaynak(const std::string &y, XrVector2f &v) {        // bir düğme yolunun şimdiki değeri. false: poz ya da bilinmeyen
    int s = y.find("/right/") != std::string::npos; size_t i = y.find("/input/"); if (i == std::string::npos) return false; std::string k = y.substr(i + 7), bil = k.substr(0, k.find('/')), son = k.find('/') == std::string::npos ? "" : k.substr(k.find('/') + 1);
    auto tek = [&](float f) { v = {f, 0}; return true; };
    if (bil == "trigger" || bil == "select") return tek(son == "touch" ? (gir.tetik[s] > .02f) : son == "click" || bil == "select" ? (gir.tetik[s] > .6f) : gir.tetik[s]);
    if (bil == "squeeze") return tek(son == "click" ? (gir.kavra[s] > .6f) : gir.kavra[s]);
    if (bil == "thumbstick" || bil == "trackpad" || bil == "joystick") { if (son == "x") return tek(gir.cubuk[s].x); if (son == "y") return tek(gir.cubuk[s].y); if (son == "click") return tek(gir.cubukBas[s]); if (son == "touch") return tek(gir.cubuk[s].x != 0 || gir.cubuk[s].y != 0); if (son == "force") return tek(0); v = gir.cubuk[s]; return true; }
    if (bil == "a") return tek(s ? gir.a : gir.x); if (bil == "b") return tek(s ? gir.b : gir.y); if (bil == "x") return tek(gir.x); if (bil == "y") return tek(gir.y); if (bil == "menu") return tek(gir.menu); if (bil == "system" || bil == "thumbrest" || bil == "trigger_curl" || bil == "trigger_slide") return tek(0);
    return false;
}
}
#define F(ad) XRAPI_ATTR XrResult XRAPI_CALL av_##ad
#define ORN(i) if (!ornek || reinterpret_cast<Ornek *>(i) != ornek) return XR_ERROR_HANDLE_INVALID
#define OTU(s) Oturum *t = reinterpret_cast<Oturum *>(s); if (!t || !ornek || ornek->ot != t) return XR_ERROR_HANDLE_INVALID
template <class T, class G> static XrResult liste(uint32_t kap, uint32_t *say, T *o, const std::vector<G> &v, void (*yaz)(T &, const G &)) { if (!say) return XR_ERROR_VALIDATION_FAILURE; *say = uint32_t(v.size()); if (!kap) return XR_SUCCESS; if (kap < v.size()) return XR_ERROR_SIZE_INSUFFICIENT; for (size_t i = 0; i < v.size(); i++) yaz(o[i], v[i]); return XR_SUCCESS; }

static const std::vector<std::string> UZANTI{XR_KHR_D3D11_ENABLE_EXTENSION_NAME, XR_KHR_D3D12_ENABLE_EXTENSION_NAME, XR_KHR_WIN32_CONVERT_PERFORMANCE_COUNTER_TIME_EXTENSION_NAME, XR_KHR_COMPOSITION_LAYER_DEPTH_EXTENSION_NAME};
static F(EnumerateInstanceExtensionProperties)(const char *kat, uint32_t kap, uint32_t *say, XrExtensionProperties *o) { if (kat) return XR_ERROR_API_LAYER_NOT_PRESENT; return liste<XrExtensionProperties, std::string>(kap, say, o, UZANTI, [](XrExtensionProperties &p, const std::string &s) { strncpy(p.extensionName, s.c_str(), XR_MAX_EXTENSION_NAME_SIZE - 1); p.extensionVersion = 1; }); }
static F(EnumerateApiLayerProperties)(uint32_t, uint32_t *say, XrApiLayerProperties *) { *say = 0; return XR_SUCCESS; }
static F(CreateInstance)(const XrInstanceCreateInfo *c, XrInstance *o) {
    KILIT; if (!c || !o) return XR_ERROR_VALIDATION_FAILURE; if (ornek) return XR_ERROR_LIMIT_REACHED;
    if (XR_VERSION_MAJOR(c->applicationInfo.apiVersion) != 1 || XR_VERSION_MINOR(c->applicationInfo.apiVersion) > 1) return XR_ERROR_API_VERSION_UNSUPPORTED;
    Ornek *y = new Ornek; for (uint32_t i = 0; i < c->enabledExtensionCount; i++) { std::string s = c->enabledExtensionNames[i]; if (std::find(UZANTI.begin(), UZANTI.end(), s) == UZANTI.end()) { gunluk("istenen ek yok: %s", s.c_str()); delete y; return XR_ERROR_EXTENSION_NOT_PRESENT; } y->uz.push_back(s); }
    y->uygulama = c->applicationInfo.applicationName; ornek = y; *o = reinterpret_cast<XrInstance>(y); gunluk("oyun: %s (motor %s, OpenXR %d.%d)", c->applicationInfo.applicationName, c->applicationInfo.engineName, int(XR_VERSION_MAJOR(c->applicationInfo.apiVersion)), int(XR_VERSION_MINOR(c->applicationInfo.apiVersion))); return XR_SUCCESS;
}
static F(DestroyInstance)(XrInstance i) { KILIT; ORN(i); delete ornek->ot; delete ornek; ornek = nullptr; return XR_SUCCESS; }
static F(GetInstanceProperties)(XrInstance i, XrInstanceProperties *p) { KILIT; ORN(i); p->runtimeVersion = XR_MAKE_VERSION(0, 11, 0); strcpy(p->runtimeName, "Avuc"); return XR_SUCCESS; }
static F(PollEvent)(XrInstance i, XrEventDataBuffer *b) {
    KILIT; ORN(i); if (ornek->ot && ornek->ot->basladi && ort() && InterlockedExchange(&ort()->cik, 0)) { ornek->ot->cikisIstendi = true; ornek->ot->olay(XR_SESSION_STATE_STOPPING); }
    if (ornek->olay.empty()) return XR_EVENT_UNAVAILABLE; *b = ornek->olay.front(); ornek->olay.pop_front(); return XR_SUCCESS;
}
static F(ResultToString)(XrInstance, XrResult r, char *b) {
    switch (r) {
#define AD(n, v) case n: strncpy(b, #n, XR_MAX_RESULT_STRING_SIZE - 1); b[XR_MAX_RESULT_STRING_SIZE - 1] = 0; return XR_SUCCESS;
    AD(XR_SUCCESS, 0) AD(XR_TIMEOUT_EXPIRED, 0) AD(XR_SESSION_LOSS_PENDING, 0) AD(XR_EVENT_UNAVAILABLE, 0) AD(XR_FRAME_DISCARDED, 0) AD(XR_ERROR_VALIDATION_FAILURE, 0) AD(XR_ERROR_RUNTIME_FAILURE, 0) AD(XR_ERROR_FUNCTION_UNSUPPORTED, 0) AD(XR_ERROR_HANDLE_INVALID, 0) AD(XR_ERROR_PATH_UNSUPPORTED, 0) AD(XR_ERROR_SESSION_NOT_RUNNING, 0) AD(XR_ERROR_CALL_ORDER_INVALID, 0) AD(XR_ERROR_GRAPHICS_DEVICE_INVALID, 0) AD(XR_ERROR_LAYER_INVALID, 0)
    default: snprintf(b, XR_MAX_RESULT_STRING_SIZE, "XR_UNKNOWN_%s_%d", r < 0 ? "FAILURE" : "SUCCESS", int(r)); return XR_SUCCESS;
    }
}
static F(StructureTypeToString)(XrInstance, XrStructureType t, char *b) { snprintf(b, XR_MAX_STRUCTURE_NAME_SIZE, "XR_UNKNOWN_STRUCTURE_TYPE_%d", int(t)); return XR_SUCCESS; }
static F(GetSystem)(XrInstance i, const XrSystemGetInfo *g, XrSystemId *s) { KILIT; ORN(i); if (g->formFactor != XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY) return XR_ERROR_FORM_FACTOR_UNSUPPORTED; *s = 1; return XR_SUCCESS; }
static F(GetSystemProperties)(XrInstance i, XrSystemId, XrSystemProperties *p) { KILIT; ORN(i); p->systemId = 1; p->vendorId = 0xA7; strcpy(p->systemName, "Avuc"); p->graphicsProperties = {4096, 4096, 16}; p->trackingProperties = {XR_TRUE, XR_TRUE}; return XR_SUCCESS; }
static F(EnumerateEnvironmentBlendModes)(XrInstance i, XrSystemId, XrViewConfigurationType, uint32_t kap, uint32_t *say, XrEnvironmentBlendMode *o) { KILIT; ORN(i); return liste<XrEnvironmentBlendMode, XrEnvironmentBlendMode>(kap, say, o, {XR_ENVIRONMENT_BLEND_MODE_OPAQUE}, [](auto &a, const auto &b) { a = b; }); }
static F(EnumerateViewConfigurations)(XrInstance i, XrSystemId, uint32_t kap, uint32_t *say, XrViewConfigurationType *o) { KILIT; ORN(i); return liste<XrViewConfigurationType, XrViewConfigurationType>(kap, say, o, {XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO}, [](auto &a, const auto &b) { a = b; }); }
static F(GetViewConfigurationProperties)(XrInstance i, XrSystemId, XrViewConfigurationType t, XrViewConfigurationProperties *p) { KILIT; ORN(i); if (t != XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO) return XR_ERROR_VIEW_CONFIGURATION_TYPE_UNSUPPORTED; p->viewConfigurationType = t; p->fovMutable = XR_TRUE; return XR_SUCCESS; }
static F(EnumerateViewConfigurationViews)(XrInstance i, XrSystemId, XrViewConfigurationType t, uint32_t kap, uint32_t *say, XrViewConfigurationView *o) { KILIT; ORN(i); if (t != XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO) return XR_ERROR_VIEW_CONFIGURATION_TYPE_UNSUPPORTED; return liste<XrViewConfigurationView, int>(kap, say, o, {0, 1}, [](XrViewConfigurationView &v, const int &) { v.recommendedImageRectWidth = 1216; v.maxImageRectWidth = 4096; v.recommendedImageRectHeight = 1376; v.maxImageRectHeight = 4096; v.recommendedSwapchainSampleCount = 1; v.maxSwapchainSampleCount = 4; }); }

static bool ilkKart(LUID &l) { Com<IDXGIFactory1> f; Com<IDXGIAdapter1> a; DXGI_ADAPTER_DESC1 d; if (FAILED(CreateDXGIFactory1(IID_IDXGIFactory1, f.bos())) || FAILED(f->EnumAdapters1(0, a.al()))) return false; a->GetDesc1(&d); l = d.AdapterLuid; return true; }
static F(GetD3D11GraphicsRequirementsKHR)(XrInstance i, XrSystemId, XrGraphicsRequirementsD3D11KHR *g) { KILIT; ORN(i); if (!ilkKart(g->adapterLuid)) return XR_ERROR_RUNTIME_FAILURE; g->minFeatureLevel = D3D_FEATURE_LEVEL_11_0; return XR_SUCCESS; }
static F(GetD3D12GraphicsRequirementsKHR)(XrInstance i, XrSystemId, XrGraphicsRequirementsD3D12KHR *g) { KILIT; ORN(i); if (!ilkKart(g->adapterLuid)) return XR_ERROR_RUNTIME_FAILURE; g->minFeatureLevel = D3D_FEATURE_LEVEL_11_0; return XR_SUCCESS; }
static F(CreateSession)(XrInstance i, const XrSessionCreateInfo *c, XrSession *o) {
    KILIT; ORN(i); if (ornek->ot) return XR_ERROR_LIMIT_REACHED; Oturum *t = new Oturum; t->or_ = ornek; bool var = false;
    for (auto *b = static_cast<const XrBaseInStructure *>(c->next); b; b = b->next) {
        if (b->type == XR_TYPE_GRAPHICS_BINDING_D3D11_KHR) { auto *g = reinterpret_cast<const XrGraphicsBindingD3D11KHR *>(b); if (!g->device) break; g->device->AddRef(); t->d.p = g->device; t->d->GetImmediateContext(t->c.al()); var = true; gunluk("Direct3D 11"); }
        if (b->type == XR_TYPE_GRAPHICS_BINDING_D3D12_KHR) {
            auto *g = reinterpret_cast<const XrGraphicsBindingD3D12KHR *>(b); if (!g->device || !g->queue) break; g->device->AddRef(); t->d12.p = g->device; g->queue->AddRef(); t->kuy.p = g->queue;
            LUID l = t->d12->GetAdapterLuid(); Com<IDXGIFactory4> fa; Com<IDXGIAdapter1> ka; HRESULT h = CreateDXGIFactory1(IID_IDXGIFactory4, fa.bos()); if (SUCCEEDED(h)) h = fa->EnumAdapterByLuid(l, IID_IDXGIAdapter1, ka.bos());
            if (SUCCEEDED(h)) h = D3D11CreateDevice(ka.p, D3D_DRIVER_TYPE_UNKNOWN, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, t->d.al(), nullptr, t->c.al());
            Com<ID3D11Device5> d5; HANDLE fh = nullptr; if (SUCCEEDED(h)) h = t->d12->CreateFence(0, D3D12_FENCE_FLAG_SHARED, IID_ID3D12Fence, t->cit12.bos()); if (SUCCEEDED(h)) h = t->d12->CreateSharedHandle(t->cit12.p, nullptr, GENERIC_ALL, nullptr, &fh); if (SUCCEEDED(h)) h = t->d->QueryInterface(IID_ID3D11Device5, d5.bos()); if (SUCCEEDED(h)) h = d5->OpenSharedFence(fh, IID_ID3D11Fence, t->cit11.bos()); if (fh) CloseHandle(fh);
            if (FAILED(h)) { gunluk("Direct3D 12 koprusu: 0x%08lx", h); delete t; return XR_ERROR_RUNTIME_FAILURE; } var = true; gunluk("Direct3D 12");
        }
    }
    if (!var) { gunluk("bu oyun desteklenmeyen bir cizim yolu kullaniyor (Vulkan/OpenGL)"); delete t; return XR_ERROR_GRAPHICS_DEVICE_INVALID; }
    if (!t->kur()) { delete t; return XR_ERROR_RUNTIME_FAILURE; }
    timeBeginPeriod(1); ornek->ot = t; t->anlik = ortakOku(ort()); *o = reinterpret_cast<XrSession>(t); t->olay(XR_SESSION_STATE_IDLE); t->olay(XR_SESSION_STATE_READY); return XR_SUCCESS;
}
static F(DestroySession)(XrSession s) { KILIT; OTU(s); ornek->ot = nullptr; delete t; timeEndPeriod(1); gunluk("oturum bitti"); return XR_SUCCESS; }
static F(BeginSession)(XrSession s, const XrSessionBeginInfo *) { KILIT; OTU(s); if (t->basladi) return XR_ERROR_SESSION_RUNNING; if (t->durum != XR_SESSION_STATE_READY) return XR_ERROR_SESSION_NOT_READY; t->basladi = true; t->kareSay = 0; t->cikisIstendi = false; return XR_SUCCESS; }
static F(EndSession)(XrSession s) { KILIT; OTU(s); if (!t->basladi) return XR_ERROR_SESSION_NOT_RUNNING; if (t->durum != XR_SESSION_STATE_STOPPING) return XR_ERROR_SESSION_NOT_STOPPING; t->basladi = false; if (ort()) InterlockedExchange(&ort()->son, -1); t->olay(XR_SESSION_STATE_IDLE); if (t->cikisIstendi) t->olay(XR_SESSION_STATE_EXITING); return XR_SUCCESS; }
static F(RequestExitSession)(XrSession s) { KILIT; OTU(s); if (!t->basladi) return XR_ERROR_SESSION_NOT_RUNNING; t->cikisIstendi = true; t->olay(XR_SESSION_STATE_STOPPING); return XR_SUCCESS; }

static F(EnumerateReferenceSpaces)(XrSession s, uint32_t kap, uint32_t *say, XrReferenceSpaceType *o) { KILIT; OTU(s); return liste<XrReferenceSpaceType, XrReferenceSpaceType>(kap, say, o, {XR_REFERENCE_SPACE_TYPE_VIEW, XR_REFERENCE_SPACE_TYPE_LOCAL, XR_REFERENCE_SPACE_TYPE_STAGE, XR_REFERENCE_SPACE_TYPE_LOCAL_FLOOR}, [](auto &a, const auto &b) { a = b; }); }
static F(CreateReferenceSpace)(XrSession s, const XrReferenceSpaceCreateInfo *c, XrSpace *o) { KILIT; OTU(s); int r = c->referenceSpaceType; if (r != XR_REFERENCE_SPACE_TYPE_VIEW && r != XR_REFERENCE_SPACE_TYPE_LOCAL && r != XR_REFERENCE_SPACE_TYPE_STAGE && r != XR_REFERENCE_SPACE_TYPE_LOCAL_FLOOR) return XR_ERROR_REFERENCE_SPACE_UNSUPPORTED; Uzay *u = new Uzay; u->tur = r; u->ofset = c->poseInReferenceSpace; *o = reinterpret_cast<XrSpace>(u); return XR_SUCCESS; }
static F(GetReferenceSpaceBoundsRect)(XrSession s, XrReferenceSpaceType r, XrExtent2Df *b) { KILIT; OTU(s); if (r == XR_REFERENCE_SPACE_TYPE_STAGE) { *b = {2, 2}; return XR_SUCCESS; } *b = {0, 0}; return XR_SPACE_BOUNDS_UNAVAILABLE; }
static F(CreateActionSpace)(XrSession s, const XrActionSpaceCreateInfo *c, XrSpace *o) { KILIT; OTU(s); Uzay *u = new Uzay; u->e = reinterpret_cast<Eylem *>(c->action); u->ofset = c->poseInActionSpace; XrPath a = c->subactionPath ? c->subactionPath : u->e->alt.empty() ? 0 : u->e->alt[0]; u->el = a && a < yollar.size() && yollar[a].find("right") != std::string::npos; if (!a) for (auto &b : u->e->bag) if (b.find("/right/") != std::string::npos) u->el = 1; *o = reinterpret_cast<XrSpace>(u); return XR_SUCCESS; }
static F(DestroySpace)(XrSpace s) { KILIT; delete reinterpret_cast<Uzay *>(s); return XR_SUCCESS; }
static XrSpaceLocationFlags konumla(const Uzay *u, const Uzay *b, XrPosef &p) { bool v1, v2; const XrDurum &s = ornek->ot->anlik; XrPosef a = uzayPoz(u, s, v1), c = uzayPoz(b, s, v2); p = carp(ters(c), a); return v1 && v2 ? XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT | XR_SPACE_LOCATION_POSITION_TRACKED_BIT : 0; }
static F(LocateSpace)(XrSpace s, XrSpace b, XrTime z, XrSpaceLocation *l) { KILIT; if (!s || !b || !ornek || !ornek->ot) return XR_ERROR_HANDLE_INVALID; if (z <= 0) return XR_ERROR_TIME_INVALID; l->locationFlags = konumla(reinterpret_cast<Uzay *>(s), reinterpret_cast<Uzay *>(b), l->pose); for (auto *n = static_cast<XrBaseOutStructure *>(l->next); n; n = n->next) if (n->type == XR_TYPE_SPACE_VELOCITY) reinterpret_cast<XrSpaceVelocity *>(n)->velocityFlags = 0; return XR_SUCCESS; }
static F(LocateSpaces)(XrSession s, const XrSpacesLocateInfo *i, XrSpaceLocations *l) { KILIT; OTU(s); if (l->locationCount != i->spaceCount) return XR_ERROR_VALIDATION_FAILURE; for (uint32_t k = 0; k < i->spaceCount; k++) l->locations[k].locationFlags = konumla(reinterpret_cast<Uzay *>(i->spaces[k]), reinterpret_cast<Uzay *>(i->baseSpace), l->locations[k].pose); return XR_SUCCESS; }

// ------------------------------------------------------------ doku zincirleri
static F(EnumerateSwapchainFormats)(XrSession s, uint32_t kap, uint32_t *say, int64_t *o) { KILIT; OTU(s); return liste<int64_t, int64_t>(kap, say, o, {DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, DXGI_FORMAT_R16G16B16A16_FLOAT, DXGI_FORMAT_R10G10B10A2_UNORM, DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_FORMAT_D32_FLOAT, DXGI_FORMAT_D24_UNORM_S8_UINT, DXGI_FORMAT_D32_FLOAT_S8X24_UINT, DXGI_FORMAT_D16_UNORM}, [](int64_t &a, const int64_t &b) { a = b; }); }
static F(CreateSwapchain)(XrSession s, const XrSwapchainCreateInfo *c, XrSwapchain *o) {
    KILIT; OTU(s); Zincir *z = new Zincir; z->c = *c; DXGI_FORMAT f = DXGI_FORMAT(c->format); z->derinlik = (c->usageFlags & XR_SWAPCHAIN_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0; z->sabit = (c->createFlags & XR_SWAPCHAIN_CREATE_STATIC_IMAGE_BIT) != 0; int n = z->sabit ? 1 : 3; HRESULT h = S_OK;
    for (int i = 0; i < n && SUCCEEDED(h); i++) {
        Com<ID3D11Texture2D> a;
        if (!t->d12) {
            D3D11_TEXTURE2D_DESC d{}; d.Width = c->width; d.Height = c->height; d.MipLevels = c->mipCount; d.ArraySize = c->arraySize * c->faceCount; d.Format = tipsiz(f); d.SampleDesc.Count = c->sampleCount; d.BindFlags = (z->derinlik ? D3D11_BIND_DEPTH_STENCIL : 0) | (c->usageFlags & XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT ? D3D11_BIND_RENDER_TARGET : 0) | (c->usageFlags & XR_SWAPCHAIN_USAGE_UNORDERED_ACCESS_BIT ? D3D11_BIND_UNORDERED_ACCESS : 0) | D3D11_BIND_SHADER_RESOURCE; if (c->faceCount == 6) d.MiscFlags = D3D11_RESOURCE_MISC_TEXTURECUBE;
            h = t->d->CreateTexture2D(&d, nullptr, a.al()); if (SUCCEEDED(h)) z->t11.push_back(a);
        } else {
            D3D12_HEAP_PROPERTIES hp{}; hp.Type = D3D12_HEAP_TYPE_DEFAULT; D3D12_RESOURCE_DESC d{}; d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; d.Width = c->width; d.Height = c->height; d.DepthOrArraySize = UINT16(c->arraySize * c->faceCount); d.MipLevels = UINT16(c->mipCount); d.Format = tipsiz(f); d.SampleDesc.Count = c->sampleCount;
            bool paylas = !z->derinlik && c->sampleCount == 1; d.Flags = D3D12_RESOURCE_FLAGS((z->derinlik ? D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL : D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET) | (c->usageFlags & XR_SWAPCHAIN_USAGE_UNORDERED_ACCESS_BIT ? D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS : 0) | (paylas ? D3D12_RESOURCE_FLAG_ALLOW_SIMULTANEOUS_ACCESS : 0));
            Com<ID3D12Resource> r; h = t->d12->CreateCommittedResource(&hp, paylas ? D3D12_HEAP_FLAG_SHARED : D3D12_HEAP_FLAG_NONE, &d, z->derinlik ? D3D12_RESOURCE_STATE_DEPTH_WRITE : D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr, IID_ID3D12Resource, r.bos()); if (FAILED(h)) break;
            z->t12.push_back(r); if (paylas) { HANDLE q = nullptr; Com<ID3D11Device1> d1; h = t->d12->CreateSharedHandle(r.p, nullptr, GENERIC_ALL, nullptr, &q); if (SUCCEEDED(h)) h = t->d->QueryInterface(IID_ID3D11Device1, d1.bos()); if (SUCCEEDED(h)) h = d1->OpenSharedResource1(q, IID_ID3D11Texture2D, a.bos()); if (q) CloseHandle(q); } z->t11.push_back(a);
        }
    }
    gunluk("doku %ux%u x%u bicim %d ornek %u: 0x%08lx", c->width, c->height, c->arraySize, int(c->format), c->sampleCount, h); if (FAILED(h)) { delete z; return XR_ERROR_RUNTIME_FAILURE; }
    *o = reinterpret_cast<XrSwapchain>(z); return XR_SUCCESS;
}
static F(DestroySwapchain)(XrSwapchain s) { KILIT; delete reinterpret_cast<Zincir *>(s); return XR_SUCCESS; }
static F(EnumerateSwapchainImages)(XrSwapchain s, uint32_t kap, uint32_t *say, XrSwapchainImageBaseHeader *o) { KILIT; Zincir *z = reinterpret_cast<Zincir *>(s); *say = uint32_t(z->t11.size()); if (!kap) return XR_SUCCESS; if (kap < *say) return XR_ERROR_SIZE_INSUFFICIENT; for (uint32_t i = 0; i < *say; i++) if (z->t12.empty()) reinterpret_cast<XrSwapchainImageD3D11KHR *>(o)[i].texture = z->t11[i].p; else reinterpret_cast<XrSwapchainImageD3D12KHR *>(o)[i].texture = z->t12[i].p; return XR_SUCCESS; }
static F(AcquireSwapchainImage)(XrSwapchain s, const XrSwapchainImageAcquireInfo *, uint32_t *i) { KILIT; Zincir *z = reinterpret_cast<Zincir *>(s); if (z->bekleyen.size() >= z->t11.size() || (z->sabit && z->alinan)) return XR_ERROR_CALL_ORDER_INVALID; *i = z->sira; z->sira = (z->sira + 1) % uint32_t(z->t11.size()); z->bekleyen.push_back(*i); z->alinan++; return XR_SUCCESS; }
static F(WaitSwapchainImage)(XrSwapchain, const XrSwapchainImageWaitInfo *) { return XR_SUCCESS; }
static F(ReleaseSwapchainImage)(XrSwapchain s, const XrSwapchainImageReleaseInfo *) { KILIT; Zincir *z = reinterpret_cast<Zincir *>(s); if (z->bekleyen.empty()) return XR_ERROR_CALL_ORDER_INVALID; z->son = z->bekleyen.front(); z->bekleyen.pop_front(); return XR_SUCCESS; }

// ------------------------------------------------------------ kareler
static F(WaitFrame)(XrSession s, const XrFrameWaitInfo *, XrFrameState *o) {
    XrTime hedef; { KILIT; OTU(s); if (!t->basladi) return XR_ERROR_SESSION_NOT_RUNNING; const XrDuration P = 16666667; XrTime n = simdi(); if (t->sonraki < n - 3 * P) t->sonraki = n; hedef = t->sonraki; t->sonraki = std::max(t->sonraki + P, n + P / 4); }
    for (;;) { XrTime n = simdi(); if (n >= hedef) break; if (hedef - n > 2000000) Sleep(DWORD((hedef - n) / 1000000 - 1)); else YieldProcessor(); }
    KILIT; OTU(s); t->anlik = ortakOku(ort()); if (!t->anlik.bagli && t->anlik.bas.q[3] == 0) { t->anlik.bas = {{0, YER, 0}, {0, 0, 0, 1}}; for (auto &f : t->anlik.fov) for (float &x : f) x = 1; }
    t->bekledi = true; o->predictedDisplayTime = simdi() + 40000000; o->predictedDisplayPeriod = 16666667; o->shouldRender = XR_TRUE;
    if (t->kareSay == 0) t->olay(XR_SESSION_STATE_SYNCHRONIZED); if (t->kareSay == 1) { t->olay(XR_SESSION_STATE_VISIBLE); t->olay(XR_SESSION_STATE_FOCUSED); } t->kareSay++; return XR_SUCCESS;
}
static F(BeginFrame)(XrSession s, const XrFrameBeginInfo *) { KILIT; OTU(s); if (!t->basladi) return XR_ERROR_SESSION_NOT_RUNNING; if (!t->bekledi && !t->kareAcik) return XR_ERROR_CALL_ORDER_INVALID; bool atildi = t->kareAcik; t->kareAcik = true; t->bekledi = false; return atildi ? XR_FRAME_DISCARDED : XR_SUCCESS; }
static F(LocateViews)(XrSession s, const XrViewLocateInfo *l, XrViewState *d, uint32_t kap, uint32_t *say, XrView *v) {
    KILIT; OTU(s); *say = 2; if (!kap) return XR_SUCCESS; if (kap < 2) return XR_ERROR_SIZE_INSUFFICIENT; bool var; XrPosef b = ters(uzayPoz(reinterpret_cast<Uzay *>(l->space), t->anlik, var)), bas = poz(t->anlik.bas);
    d->viewStateFlags = XR_VIEW_STATE_ORIENTATION_VALID_BIT | XR_VIEW_STATE_POSITION_VALID_BIT | XR_VIEW_STATE_ORIENTATION_TRACKED_BIT | XR_VIEW_STATE_POSITION_TRACKED_BIT;
    for (int i = 0; i < 2; i++) { XrPosef g{{0, 0, 0, 1}, {(i ? .5f : -.5f) * GOZ_ARA, 0, 0}}; v[i].pose = carp(b, carp(bas, g)); const float *f = t->anlik.fov[i]; v[i].fov = {-std::atan(f[0]), std::atan(f[1]), std::atan(f[3]), -std::atan(f[2])}; }
    return XR_SUCCESS;
}
static ID3D11Texture2D *okunur(Oturum *t, Zincir *z) {      // çok örneklemeliyse çözülmüş kopyası
    ID3D11Texture2D *k = z->t11[z->son].p; if (!k || z->c.sampleCount == 1) return k;
    if (!z->coz) { D3D11_TEXTURE2D_DESC d; k->GetDesc(&d); d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET; d.MiscFlags = 0; if (FAILED(t->d->CreateTexture2D(&d, nullptr, z->coz.al()))) return nullptr; }
    for (UINT i = 0; i < z->c.arraySize; i++) t->er->ResolveSubresource(z->coz.p, D3D11CalcSubresource(0, i, z->c.mipCount), k, D3D11CalcSubresource(0, i, z->c.mipCount), DXGI_FORMAT(z->c.format)); return z->coz.p;
}
static void ciz(Oturum *t, const XrSwapchainSubImage &a, const float *M, float saydam) {
    Zincir *z = reinterpret_cast<Zincir *>(a.swapchain); if (!z || z->derinlik) return; ID3D11Texture2D *k = okunur(t, z); if (!k) return; DXGI_FORMAT f = DXGI_FORMAT(z->c.format);
    D3D11_SHADER_RESOURCE_VIEW_DESC v{}; v.Format = f; v.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY; v.Texture2DArray = {0, 1, 0, z->c.arraySize}; Com<ID3D11ShaderResourceView> g; if (FAILED(t->d->CreateShaderResourceView(k, &v, g.al()))) return;
    float s[24]; memcpy(s, M, 64); const XrRect2Di &r = a.imageRect; float W = float(z->c.width), H = float(z->c.height); s[16] = float(r.offset.x) / W; s[17] = float(r.offset.y) / H; s[18] = float(r.extent.width) / W; s[19] = float(r.extent.height) / H; s[20] = float(a.imageArrayIndex); s[21] = srgbMi(f) || f == DXGI_FORMAT_R16G16B16A16_FLOAT; s[22] = saydam; s[23] = 0;
    t->er->UpdateSubresource(t->sb.p, 0, nullptr, s, 0, 0); t->er->PSSetShaderResources(0, 1, &g.p); t->er->Draw(4, 0); ID3D11ShaderResourceView *bos = nullptr; t->er->PSSetShaderResources(0, 1, &bos);
}
static F(EndFrame)(XrSession s, const XrFrameEndInfo *e) {
    KILIT; OTU(s); if (!t->basladi) return XR_ERROR_SESSION_NOT_RUNNING; if (!t->kareAcik) return XR_ERROR_CALL_ORDER_INVALID; t->kareAcik = false; Ortak *o = ort(); if (!e->layerCount || !o) return XR_SUCCESS;
    int i = -1; for (int k = 0; k < 3 && i < 0; k++) { int a = int((t->kareNo + 1 + uint32_t(k)) % 3); if (a != o->son && t->cikis[a].m->AcquireSync(0, 0) == S_OK) i = a; } if (i < 0) return XR_SUCCESS;
    if (t->kuy) { t->kuy->Signal(t->cit12.p, ++t->citDeger); Com<ID3D11DeviceContext4> c4; if (SUCCEEDED(t->c->QueryInterface(IID_ID3D11DeviceContext4, c4.bos()))) c4->Wait(t->cit11.p, t->citDeger); }
    auto &er = t->er; const float siyah[4] = {0, 0, 0, 1}; er->ClearRenderTargetView(t->cikis[i].r.p, siyah); er->OMSetRenderTargets(1, &t->cikis[i].r.p, nullptr); er->OMSetDepthStencilState(t->ds.p, 0); er->RSSetState(t->rs.p); er->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP); er->IASetInputLayout(nullptr);
    er->VSSetShader(t->vs.p, nullptr, 0); er->PSSetShader(t->ps.p, nullptr, 0); er->VSSetConstantBuffers(0, 1, &t->sb.p); er->PSSetConstantBuffers(0, 1, &t->sb.p); er->PSSetSamplers(0, 1, &t->or2.p); er->OMSetBlendState(t->bl.p, nullptr, 0xffffffff);
    XrKare b{}; b.no = t->anlik.no; memcpy(b.q, t->anlik.bas.q, 16); memcpy(b.p, t->anlik.bas.p, 12); memcpy(b.fov, t->anlik.fov, sizeof b.fov); const float I[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; bool ilk = true, var; XrPosef gozP[2]; XrPosef bas = poz(t->anlik.bas);
    for (int g = 0; g < 2; g++) gozP[g] = carp(bas, XrPosef{{0, 0, 0, 1}, {(g ? .5f : -.5f) * GOZ_ARA, 0, 0}});
    for (uint32_t k = 0; k < e->layerCount; k++) {
        const XrCompositionLayerBaseHeader *l = e->layers[k]; if (!l) continue; float say = l->layerFlags & XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT ? (l->layerFlags & XR_COMPOSITION_LAYER_UNPREMULTIPLIED_ALPHA_BIT ? 2.f : 1.f) : 0.f;
        XrPosef uz = uzayPoz(reinterpret_cast<Uzay *>(l->space), t->anlik, var);
        if (l->type == XR_TYPE_COMPOSITION_LAYER_PROJECTION) {
            auto *p = reinterpret_cast<const XrCompositionLayerProjection *>(l); if (p->viewCount < 2) continue;
            for (int g = 0; g < 2; g++) {
                const auto &v = p->views[g]; D3D11_VIEWPORT vp{float(g * t->enG), 0, float(t->enG), float(t->boyG), 0, 1}; er->RSSetViewports(1, &vp); ciz(t, v.subImage, I, ilk ? 0 : say);
                if (ilk) { gozP[g] = carp(uz, v.pose); b.fov[g][0] = std::tan(-v.fov.angleLeft); b.fov[g][1] = std::tan(v.fov.angleRight); b.fov[g][2] = std::tan(-v.fov.angleDown); b.fov[g][3] = std::tan(v.fov.angleUp); }
            }
            if (ilk) { const auto &q = gozP[0].orientation; b.q[0] = q.x; b.q[1] = q.y; b.q[2] = q.z; b.q[3] = q.w; b.p[0] = (gozP[0].position.x + gozP[1].position.x) / 2; b.p[1] = (gozP[0].position.y + gozP[1].position.y) / 2; b.p[2] = (gozP[0].position.z + gozP[1].position.z) / 2; } ilk = false;
        } else if (l->type == XR_TYPE_COMPOSITION_LAYER_QUAD) {      // oyun içi menü levhaları
            auto *q = reinterpret_cast<const XrCompositionLayerQuad *>(l);
            for (int g = 0; g < 2; g++) {
                if ((g == 0 && q->eyeVisibility == XR_EYE_VISIBILITY_RIGHT) || (g == 1 && q->eyeVisibility == XR_EYE_VISIBILITY_LEFT)) continue;
                XrPosef m = carp(ters(gozP[g]), carp(uz, q->pose)); XrVector3f X = don(m.orientation, {q->size.width / 2, 0, 0}), Y = don(m.orientation, {0, q->size.height / 2, 0}), T = m.position; const float *f = b.fov[g]; float en = f[0] + f[1], bo = f[2] + f[3];
                auto sat = [&](XrVector3f v, float w, float *c) { (void)w; c[0] = (2 * v.x + (f[1] - f[0]) * v.z) / en; c[1] = (2 * v.y + (f[3] - f[2]) * v.z) / bo; c[2] = 0; c[3] = -v.z; }; float c[4][4] = {}; sat(X, 0, c[0]); sat(Y, 0, c[1]); sat(T, 1, c[3]);
                if (c[3][3] < .02f) continue; D3D11_VIEWPORT vp{float(g * t->enG), 0, float(t->enG), float(t->boyG), 0, 1}; er->RSSetViewports(1, &vp); ciz(t, q->subImage, &c[0][0], say);
            }
        }
    }
    Com<ID3D11CommandList> cl; if (SUCCEEDED(er->FinishCommandList(FALSE, cl.al()))) t->c->ExecuteCommandList(cl.p, TRUE); if (t->bitti[t->kareNo & 1]) t->c->End(t->bitti[t->kareNo & 1].p); t->c->Flush(); t->cikis[i].m->ReleaseSync(0);
    LARGE_INTEGER q; QueryPerformanceCounter(&q); o->kare[i] = b; MemoryBarrier(); o->sonQpc = q.QuadPart; InterlockedExchange(&o->son, i); InterlockedIncrement(&o->kareSay); SetEvent(ortakOlay); t->kareNo++;
    // Ekran kartı yetişemiyorsa kare biriktirme: bir önceki bitmeden yenisine geçme, yoksa her biri gecikmeye eklenir
    if (t->kareNo > 1 && t->bitti[t->kareNo & 1]) { XrTime b0 = simdi(); BOOL ol = FALSE; while (t->c->GetData(t->bitti[t->kareNo & 1].p, &ol, sizeof ol, 0) == S_FALSE && simdi() - b0 < 200000000) Sleep(0); }
    if (t->kareNo == 1) gunluk("ilk kare verildi"); return XR_SUCCESS;
}

// ------------------------------------------------------------ eylemler
static F(StringToPath)(XrInstance i, const char *s, XrPath *p) { KILIT; ORN(i); if (!s || s[0] != '/') return XR_ERROR_PATH_FORMAT_INVALID; *p = yol(s); return XR_SUCCESS; }
static F(PathToString)(XrInstance i, XrPath p, uint32_t kap, uint32_t *say, char *b) { KILIT; ORN(i); if (!p || p >= yollar.size()) return XR_ERROR_PATH_INVALID; *say = uint32_t(yollar[p].size()) + 1; if (!kap) return XR_SUCCESS; if (kap < *say) return XR_ERROR_SIZE_INSUFFICIENT; strcpy(b, yollar[p].c_str()); return XR_SUCCESS; }
static F(CreateActionSet)(XrInstance i, const XrActionSetCreateInfo *c, XrActionSet *o) { KILIT; ORN(i); EylemSeti *s = new EylemSeti; s->ad = c->actionSetName; *o = reinterpret_cast<XrActionSet>(s); return XR_SUCCESS; }
static F(DestroyActionSet)(XrActionSet) { return XR_SUCCESS; }         // oturum bitene kadar göstericiler geçerli kalsın
static F(CreateAction)(XrActionSet s, const XrActionCreateInfo *c, XrAction *o) { KILIT; EylemSeti *q = reinterpret_cast<EylemSeti *>(s); if (q->bagli) return XR_ERROR_ACTIONSETS_ALREADY_ATTACHED; Eylem *e = new Eylem; e->set = q; e->ad = c->actionName; e->tur = c->actionType; e->alt.assign(c->subactionPaths, c->subactionPaths + c->countSubactionPaths); q->e.push_back(e); *o = reinterpret_cast<XrAction>(e); return XR_SUCCESS; }
static F(DestroyAction)(XrAction) { return XR_SUCCESS; }
static F(SuggestInteractionProfileBindings)(XrInstance i, const XrInteractionProfileSuggestedBinding *b) { KILIT; ORN(i); if (ornek->ot && ornek->ot->bagli) return XR_ERROR_ACTIONSETS_ALREADY_ATTACHED; if (!b->interactionProfile || b->interactionProfile >= yollar.size()) return XR_ERROR_PATH_INVALID; auto &v = ornek->oneri[yollar[b->interactionProfile]]; v.clear(); for (uint32_t k = 0; k < b->countSuggestedBindings; k++) if (b->suggestedBindings[k].binding < yollar.size()) v.push_back({reinterpret_cast<Eylem *>(b->suggestedBindings[k].action), yollar[b->suggestedBindings[k].binding]}); return XR_SUCCESS; }
static F(AttachSessionActionSets)(XrSession s, const XrSessionActionSetsAttachInfo *a) {
    KILIT; OTU(s); if (t->bagli) return XR_ERROR_ACTIONSETS_ALREADY_ATTACHED; t->bagli = true; for (uint32_t k = 0; k < a->countActionSets; k++) { auto *q = reinterpret_cast<EylemSeti *>(a->actionSets[k]); q->bagli = true; t->setler.push_back(q); }
    const char *SIRA[] = {"/interaction_profiles/oculus/touch_controller", "/interaction_profiles/facebook/touch_controller_pro", "/interaction_profiles/meta/touch_controller_plus", "/interaction_profiles/valve/index_controller", "/interaction_profiles/microsoft/motion_controller", "/interaction_profiles/htc/vive_controller", "/interaction_profiles/khr/simple_controller"};
    for (const char *p : SIRA) if (ornek->oneri.count(p)) { t->profil = p; break; } if (t->profil.empty() && !ornek->oneri.empty()) t->profil = ornek->oneri.begin()->first;
    for (const Oneri &o : ornek->oneri[t->profil]) o.e->bag.push_back(o.yol); gunluk("kumanda turu: %s", t->profil.c_str());
    XrEventDataBuffer b{XR_TYPE_EVENT_DATA_BUFFER, nullptr, {}}; auto *e = reinterpret_cast<XrEventDataInteractionProfileChanged *>(&b); e->type = XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED; e->session = s; ornek->olay.push_back(b); return XR_SUCCESS;
}
static F(GetCurrentInteractionProfile)(XrSession s, XrPath p, XrInteractionProfileState *o) { KILIT; OTU(s); if (!t->bagli) return XR_ERROR_ACTIONSET_NOT_ATTACHED; bool el = p && p < yollar.size() && yollar[p].find("/user/hand/") == 0; o->interactionProfile = el && !t->profil.empty() ? yol(t->profil) : XR_NULL_PATH; return XR_SUCCESS; }
static F(SyncActions)(XrSession s, const XrActionsSyncInfo *a) {
    KILIT; OTU(s); if (t->durum != XR_SESSION_STATE_FOCUSED) return XR_SESSION_NOT_FOCUSED; girdiOku(t->anlik); XrTime n = simdi();
    for (EylemSeti *q : t->setler) { bool ist = false; for (uint32_t k = 0; k < a->countActiveActionSets; k++) ist |= reinterpret_cast<EylemSeti *>(a->activeActionSets[k].actionSet) == q;
        for (Eylem *e : q->e) for (int h = 0; h < 3; h++) { XrVector2f v{0, 0}; bool akt = false; if (ist) for (const std::string &b : e->bag) { int el = b.find("/right/") != std::string::npos ? 2 : 1; if (h && h != el) continue; XrVector2f u{0, 0}; if (e->tur == XR_ACTION_TYPE_POSE_INPUT) { akt |= t->anlik.el[el - 1].var != 0; continue; } if (kaynak(b, u)) { akt = true; if (std::fabs(u.x) + std::fabs(u.y) > std::fabs(v.x) + std::fabs(v.y)) v = u; } }
            auto &d = e->d[h]; if (e->tur == XR_ACTION_TYPE_BOOLEAN_INPUT) v = {v.x > (d.v.x > .5f ? .4f : .6f) ? 1.f : 0.f, 0}; d.degisti = d.aktif && akt && (v.x != d.v.x || v.y != d.v.y); if (d.degisti) d.t = n; d.v = v; d.aktif = akt; } }
    return XR_SUCCESS;
}
static int altEl(const XrActionStateGetInfo *g) { return !g->subactionPath || g->subactionPath >= yollar.size() ? 0 : yollar[g->subactionPath].find("right") != std::string::npos ? 2 : yollar[g->subactionPath].find("left") != std::string::npos ? 1 : 0; }
#define DUR auto &d = reinterpret_cast<Eylem *>(g->action)->d[altEl(g)]; o->isActive = d.aktif; o->changedSinceLastSync = d.degisti; o->lastChangeTime = d.t
static F(GetActionStateBoolean)(XrSession s, const XrActionStateGetInfo *g, XrActionStateBoolean *o) { KILIT; OTU(s); DUR; o->currentState = d.v.x > .5f; return XR_SUCCESS; }
static F(GetActionStateFloat)(XrSession s, const XrActionStateGetInfo *g, XrActionStateFloat *o) { KILIT; OTU(s); DUR; o->currentState = d.v.x; return XR_SUCCESS; }
static F(GetActionStateVector2f)(XrSession s, const XrActionStateGetInfo *g, XrActionStateVector2f *o) { KILIT; OTU(s); DUR; o->currentState = d.v; return XR_SUCCESS; }
static F(GetActionStatePose)(XrSession s, const XrActionStateGetInfo *g, XrActionStatePose *o) { KILIT; OTU(s); o->isActive = reinterpret_cast<Eylem *>(g->action)->d[altEl(g)].aktif; return XR_SUCCESS; }
static F(EnumerateBoundSourcesForAction)(XrSession s, const XrBoundSourcesForActionEnumerateInfo *g, uint32_t kap, uint32_t *say, XrPath *o) { KILIT; OTU(s); std::vector<XrPath> v; for (auto &b : reinterpret_cast<Eylem *>(g->action)->bag) v.push_back(yol(b)); return liste<XrPath, XrPath>(kap, say, o, v, [](XrPath &a, const XrPath &b) { a = b; }); }
static F(GetInputSourceLocalizedName)(XrSession s, const XrInputSourceLocalizedNameGetInfo *g, uint32_t kap, uint32_t *say, char *b) { KILIT; OTU(s); std::string a = g->sourcePath < yollar.size() ? yollar[g->sourcePath] : ""; a = a.substr(a.find_last_of('/') + 1); *say = uint32_t(a.size()) + 1; if (!kap) return XR_SUCCESS; if (kap < *say) return XR_ERROR_SIZE_INSUFFICIENT; strcpy(b, a.c_str()); return XR_SUCCESS; }
static F(ApplyHapticFeedback)(XrSession s, const XrHapticActionInfo *, const XrHapticBaseHeader *) { KILIT; OTU(s); return XR_SUCCESS; }
static F(StopHapticFeedback)(XrSession s, const XrHapticActionInfo *) { KILIT; OTU(s); return XR_SUCCESS; }
static F(ConvertWin32PerformanceCounterToTimeKHR)(XrInstance, const LARGE_INTEGER *q, XrTime *z) { *z = qpcdenZaman(q->QuadPart); return XR_SUCCESS; }
static F(ConvertTimeToWin32PerformanceCounterKHR)(XrInstance, XrTime z, LARGE_INTEGER *q) { int64_t f = qpcFrekans(); q->QuadPart = z / 1000000000 * f + z % 1000000000 * f / 1000000000; return XR_SUCCESS; }

static F(GetInstanceProcAddr)(XrInstance, const char *ad, PFN_xrVoidFunction *f);
static const std::map<std::string, PFN_xrVoidFunction> &tablo() {
#define T(n) {"xr" #n, reinterpret_cast<PFN_xrVoidFunction>(av_##n)}
    static const std::map<std::string, PFN_xrVoidFunction> t{T(GetInstanceProcAddr), T(EnumerateInstanceExtensionProperties), T(EnumerateApiLayerProperties), T(CreateInstance), T(DestroyInstance), T(GetInstanceProperties), T(PollEvent), T(ResultToString), T(StructureTypeToString), T(GetSystem), T(GetSystemProperties), T(EnumerateEnvironmentBlendModes), T(CreateSession), T(DestroySession), T(EnumerateReferenceSpaces), T(CreateReferenceSpace), T(GetReferenceSpaceBoundsRect), T(CreateActionSpace), T(LocateSpace), T(LocateSpaces), T(DestroySpace), T(EnumerateViewConfigurations), T(GetViewConfigurationProperties), T(EnumerateViewConfigurationViews), T(EnumerateSwapchainFormats), T(CreateSwapchain), T(DestroySwapchain), T(EnumerateSwapchainImages), T(AcquireSwapchainImage), T(WaitSwapchainImage), T(ReleaseSwapchainImage), T(BeginSession), T(EndSession), T(RequestExitSession), T(WaitFrame), T(BeginFrame), T(EndFrame), T(LocateViews), T(StringToPath), T(PathToString), T(CreateActionSet), T(DestroyActionSet), T(CreateAction), T(DestroyAction), T(SuggestInteractionProfileBindings), T(AttachSessionActionSets), T(GetCurrentInteractionProfile), T(GetActionStateBoolean), T(GetActionStateFloat), T(GetActionStateVector2f), T(GetActionStatePose), T(SyncActions), T(EnumerateBoundSourcesForAction), T(GetInputSourceLocalizedName), T(ApplyHapticFeedback), T(StopHapticFeedback), T(GetD3D11GraphicsRequirementsKHR), T(GetD3D12GraphicsRequirementsKHR), T(ConvertWin32PerformanceCounterToTimeKHR), T(ConvertTimeToWin32PerformanceCounterKHR)}; return t;
}
static F(GetInstanceProcAddr)(XrInstance, const char *ad, PFN_xrVoidFunction *f) { auto i = tablo().find(ad); if (i == tablo().end()) { *f = nullptr; return XR_ERROR_FUNCTION_UNSUPPORTED; } *f = i->second; return XR_SUCCESS; }
extern "C" __declspec(dllexport) XRAPI_ATTR XrResult XRAPI_CALL xrNegotiateLoaderRuntimeInterface(const XrNegotiateLoaderInfo *l, XrNegotiateRuntimeRequest *r) {
    if (!l || !r || l->minInterfaceVersion > XR_CURRENT_LOADER_RUNTIME_VERSION || l->maxInterfaceVersion < XR_CURRENT_LOADER_RUNTIME_VERSION) return XR_ERROR_INITIALIZATION_FAILED;
    r->runtimeInterfaceVersion = XR_CURRENT_LOADER_RUNTIME_VERSION; r->runtimeApiVersion = XR_MAKE_VERSION(1, 1, 0); r->getInstanceProcAddr = av_GetInstanceProcAddr; return XR_SUCCESS;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD n, LPVOID) { if (n == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }
