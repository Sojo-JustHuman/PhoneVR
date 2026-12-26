// Avuç Orman: elle itilerek gezilen ebelemece (kuralları orman.h'de). Sıradan bir OpenXR oyunudur, yani gerçek oyunların gittiği yoldan geçer.
// --yukleyici <openxr_loader.dll>: resmî Khronos yükleyicisiyle; --d3d12: Direct3D 12 yolunu sına
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define INITGUID
#include <windows.h>
#include <shellapi.h>
#include <mmsystem.h>
#include <d3d11.h>
#include <d3d12.h>
#include <d3dcompiler.h>
#include <dxgi1_4.h>
#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_D3D11
#define XR_USE_GRAPHICS_API_D3D12
#include "../../ucuncu/openxr/openxr.h"
#include "../../ucuncu/openxr/openxr_platform.h"
#include "../../ucuncu/openxr/openxr_loader_negotiation.h"
#include "orman.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
static PFN_xrGetInstanceProcAddr gpa; static XrInstance orn = XR_NULL_HANDLE;
#define AL(ad) PFN_xr##ad ad; gpa(orn, "xr" #ad, reinterpret_cast<PFN_xrVoidFunction *>(&ad))
static void olmaz(const char *n, long k) { char b[200]; snprintf(b, sizeof b, "%s (%ld)", n, k); printf("HATA %s\n", b); fflush(stdout); { char y[MAX_PATH]; GetTempPathA(MAX_PATH, y); strcat(y, "avuc_deneme.txt"); if (FILE *f = fopen(y, "w")) { fprintf(f, "HATA %s\n", b); fclose(f); } } if (!getenv("CI")) MessageBoxA(nullptr, b, "Avuc deneme", MB_OK); ExitProcess(1); }
#define X(c) do { XrResult r_ = (c); if (XR_FAILED(r_)) olmaz(#c, r_); } while (0)
#define H(c) do { HRESULT r_ = (c); if (FAILED(r_)) olmaz(#c, r_); } while (0)
struct M { float m[16]; };
static M carp(const M &a, const M &b) { M r; for (int c = 0; c < 4; c++) for (int s = 0; s < 4; s++) { r.m[c * 4 + s] = 0; for (int k = 0; k < 4; k++) r.m[c * 4 + s] += a.m[k * 4 + s] * b.m[c * 4 + k]; } return r; }
static M model(const XrPosef &p, float x, float y, float z) { auto q = p.orientation; return {{(1 - 2 * (q.y * q.y + q.z * q.z)) * x, 2 * (q.x * q.y + q.z * q.w) * x, 2 * (q.x * q.z - q.y * q.w) * x, 0, 2 * (q.x * q.y - q.z * q.w) * y, (1 - 2 * (q.x * q.x + q.z * q.z)) * y, 2 * (q.y * q.z + q.x * q.w) * y, 0, 2 * (q.x * q.z + q.y * q.w) * z, 2 * (q.y * q.z - q.x * q.w) * z, (1 - 2 * (q.x * q.x + q.y * q.y)) * z, 0, p.position.x, p.position.y, p.position.z, 1}}; }
static M gorus(const XrPosef &p) { M a = model(p, 1, 1, 1), r{}; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r.m[j * 4 + i] = a.m[i * 4 + j]; for (int i = 0; i < 3; i++) r.m[12 + i] = -(a.m[i * 4] * a.m[12] + a.m[i * 4 + 1] * a.m[13] + a.m[i * 4 + 2] * a.m[14]); r.m[15] = 1; return r; }
static M bakis(XrFovf f) { float l = tanf(f.angleLeft), r = tanf(f.angleRight), u = tanf(f.angleUp), d = tanf(f.angleDown), n = .05f, z = 60; M m{}; m.m[0] = 2 / (r - l); m.m[5] = 2 / (u - d); m.m[8] = (r + l) / (r - l); m.m[9] = (u + d) / (u - d); m.m[10] = -z / (z - n); m.m[11] = -1; m.m[14] = -z * n / (z - n); return m; }
static const char *GOLGE = R"(
cbuffer B : register(b0) { float4x4 M, W; float4 r; };           // r.a: 0 yer, 1 düz yüzlü, 2 pürüzsüz, 3 ışıklı, 4 gök
cbuffer G : register(b1) { float4 goz; float4 golge[40]; };      // golge: x z yarıçap güç
struct C { float4 p : SV_Position; float3 n : N; float3 w : W; };
C v(float3 p : P, float3 n : N) { C c; c.p = mul(M, float4(p, 1)); c.n = mul((float3x3)W, n); c.w = mul(W, float4(p, 1)).xyz; return c; }
float ras(float2 p) { return frac(sin(dot(p, float2(41.3, 289.1))) * 43758.5); }
float gur(float2 p) { float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f); return lerp(lerp(ras(i), ras(i + float2(1, 0)), f.x), lerp(ras(i + float2(0, 1)), ras(i + 1), f.x), f.y); }
float3 gok(float3 d) { float y = saturate(d.y); float3 k = lerp(float3(.62, .74, .66), float3(.13, .36, .62), pow(y, .55)); float g = saturate(dot(d, normalize(float3(.45, .62, .35)))); return k + float3(1, .75, .4) * (pow(g, 300) * 2 + pow(g, 8) * .16); }
float4 f(C c) : SV_Target {
  float3 d = c.w - goz.xyz; float u = length(d); d /= u; if (r.a > 3.5) return float4(gok(d), 1); if (r.a > 2.5) return float4(r.rgb, 1);
  float3 n = r.a > .5 && r.a < 1.5 ? normalize(cross(ddx(c.w), ddy(c.w))) : normalize(c.n); if (r.a > .5 && r.a < 1.5 && dot(n, d) > 0) n = -n; float3 k = r.rgb;
  if (r.a < .5) { float a = gur(c.w.xz * .7), b = gur(c.w.xz * 5), e = gur(c.w.xz * 23); k = lerp(float3(.055, .15, .035), float3(.17, .27, .07), a * .6 + b * .4) * (.75 + .5 * e); k = lerp(k, float3(.20, .15, .085), smoothstep(.62, .75, gur(c.w.xz * .33 + 7)) * .8);
    float s = 1; for (int i = 0; i < 40; i++) { float2 q = c.w.xz - golge[i].xy; s *= 1 - golge[i].w * saturate(1 - dot(q, q) / (golge[i].z * golge[i].z + 1e-5)); } k *= s; }
  float3 g = normalize(float3(.45, .62, .35)); float3 is = float3(1.35, 1.12, .82) * saturate(dot(n, g)) + lerp(float3(.13, .17, .10), float3(.34, .46, .52), n.y * .5 + .5); k *= is;
  return float4(lerp(k, gok(normalize(float3(d.x, .04, d.z))) * .82, 1 - exp(-u * u * .0021)), 1); })";
static XrVector3f xv(V3 a) { return {a.x, a.y, a.z}; }
static V3 v3(XrVector3f a) { return {a.x, a.y, a.z}; }
static Q qq(XrQuaternionf q) { return {q.x, q.y, q.z, q.w}; }
static XrPosef poz(V3 p, Q q = {}) { return {{q.x, q.y, q.z, q.w}, xv(p)}; }
// Kısa sesler: dosya yok, dalga burada üretilir
static void sesCal(int no) {
    static std::vector<uint8_t> w[4]; auto &b = w[no];
    if (b.empty()) {
        const int H = 22050, n = no == 1 ? H / 14 : H / 3; b.resize(44 + size_t(n) * 2); auto y = [&](int o, uint32_t v, int k) { for (int i = 0; i < k; i++) b[size_t(o + i)] = uint8_t(v >> 8 * i); }; memcpy(&b[0], "RIFF", 4); y(4, uint32_t(36 + n * 2), 4); memcpy(&b[8], "WAVEfmt ", 8); y(16, 16, 4); y(20, 1, 2); y(22, 1, 2); y(24, uint32_t(H), 4); y(28, uint32_t(H * 2), 4); y(32, 2, 2); y(34, 16, 2); memcpy(&b[36], "data", 4); y(40, uint32_t(n * 2), 4);
        float f = 0; uint32_t h = 7; for (int i = 0; i < n; i++) { float t = float(i) / float(H), s; if (no == 1) { f += 150 - 700 * t; s = (sinf(f * 6.2832f / float(H)) * .7f + .3f * (float(orman::Dunya::rast(h) % 2001) / 1000 - 1)) * expf(-t * 70); } else { float c = no == 3 ? (t < .1f ? 660.f : 990.f) : (t < .12f ? 392.f : 262.f); f += c; s = sinf(f * 6.2832f / float(H)) * expf(-fmodf(t, .12f) * 5) * expf(-t * 4) * .8f; } y(44 + i * 2, uint32_t(int(s * 15000)), 2); }
    }
    PlaySoundA(reinterpret_cast<LPCSTR>(b.data()), nullptr, SND_MEMORY | SND_ASYNC | (no == 1 ? SND_NOSTOP : 0));
}
static bool kapandi = false;
static LRESULT CALLBACK pencereIs(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_CLOSE) { kapandi = true; return 0; }
    if (m == WM_PAINT) { PAINTSTRUCT p; HDC c = BeginPaint(h, &p); RECT a; GetClientRect(h, &a); FillRect(c, &a, HBRUSH(GetStockObject(WHITE_BRUSH))); InflateRect(&a, -18, -14); SelectObject(c, GetStockObject(DEFAULT_GUI_FONT));
        DrawTextW(c, L"Oyun telefonda. Bu pencereyi kapat\u0131nca oyun biter.\n\nY\u00fcr\u00fcmek: ellerini \u00f6n\u00fcne al, a\u015fa\u011f\u0131 indirip yeri kendine \u00e7ek.\nZ\u0131plamak: iki elinle yere h\u0131zl\u0131ca bast\u0131r.\nT\u0131rmanmak: a\u011faca uzan, parmaklar\u0131n\u0131 birle\u015ftirip a\u015fa\u011f\u0131 \u00e7ek.\nEllerin turuncuysa ebe sensin: birine dokun.\n\nZorlan\u0131rsan bu pencere \u00f6ndeyken: W A S D y\u00fcr\u00fc, oklar d\u00f6n, bo\u015fluk z\u0131pla.", -1, &a, DT_LEFT | DT_WORDBREAK); EndPaint(h, &p); return 0; }
    return DefWindowProcW(h, m, w, l);
}
int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR, int) {
    AttachConsole(ATTACH_PARENT_PROCESS); int n; { HMODULE u = GetModuleHandleW(L"user32.dll"); typedef BOOL(WINAPI * F)(); if (F f = reinterpret_cast<F>(reinterpret_cast<void *>(GetProcAddress(u, "SetProcessDPIAware")))) f(); } LPWSTR *a = CommandLineToArgvW(GetCommandLineW(), &n); std::wstring yuk; bool on2 = false; uint32_t bol = 1; for (int i = 1; i < n; i++) { if (!wcscmp(a[i], L"--d3d12")) on2 = true; if (!wcscmp(a[i], L"--kucuk")) bol = 3; if (!wcscmp(a[i], L"--yukleyici") && i + 1 < n) { yuk = a[++i]; if (yuk.empty()) olmaz("yukleyici yolu bos", 0); } }
    if (!yuk.empty()) { HMODULE m = LoadLibraryW(yuk.c_str()); if (!m) olmaz("yukleyici", long(GetLastError())); gpa = reinterpret_cast<PFN_xrGetInstanceProcAddr>(reinterpret_cast<void *>(GetProcAddress(m, "xrGetInstanceProcAddr"))); }
    else { wchar_t y[MAX_PATH] = L""; GetEnvironmentVariableW(L"XR_RUNTIME_JSON", y, MAX_PATH); std::wstring d = y; d = d.substr(0, d.find_last_of(L'\\') + 1) + L"avuc_xr.dll"; HMODULE m = LoadLibraryW(d.c_str()); if (!m) olmaz("avuc_xr.dll", long(GetLastError())); auto ng = reinterpret_cast<PFN_xrNegotiateLoaderRuntimeInterface>(reinterpret_cast<void *>(GetProcAddress(m, "xrNegotiateLoaderRuntimeInterface"))); XrNegotiateLoaderInfo l{XR_LOADER_INTERFACE_STRUCT_LOADER_INFO, XR_LOADER_INFO_STRUCT_VERSION, sizeof l, 1, 1, XR_MAKE_VERSION(1, 0, 0), XR_MAKE_VERSION(1, 1, 999)}; XrNegotiateRuntimeRequest r{XR_LOADER_INTERFACE_STRUCT_RUNTIME_REQUEST, XR_RUNTIME_INFO_STRUCT_VERSION, sizeof r, 0, 0, nullptr}; X(ng(&l, &r)); gpa = r.getInstanceProcAddr; }
    AL(CreateInstance); const char *uz[] = {on2 ? XR_KHR_D3D12_ENABLE_EXTENSION_NAME : XR_KHR_D3D11_ENABLE_EXTENSION_NAME}; XrInstanceCreateInfo ic{XR_TYPE_INSTANCE_CREATE_INFO}; strcpy(ic.applicationInfo.applicationName, "Avuc Orman"); ic.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 0, 0); ic.enabledExtensionCount = 1; ic.enabledExtensionNames = uz; X(CreateInstance(&ic, &orn));
    AL(GetSystem); AL(CreateSession); AL(CreateReferenceSpace); AL(CreateSwapchain); AL(EnumerateSwapchainImages); AL(EnumerateViewConfigurationViews); AL(PollEvent); AL(BeginSession); AL(EndSession); AL(WaitFrame); AL(BeginFrame); AL(EndFrame); AL(LocateViews); AL(AcquireSwapchainImage); AL(WaitSwapchainImage); AL(ReleaseSwapchainImage); AL(StringToPath); AL(CreateActionSet); AL(CreateAction); AL(SuggestInteractionProfileBindings); AL(AttachSessionActionSets); AL(SyncActions); AL(GetActionStateFloat); AL(CreateActionSpace); AL(LocateSpace); AL(DestroySession); AL(DestroyInstance);
    XrSystemGetInfo sg{XR_TYPE_SYSTEM_GET_INFO, nullptr, XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY}; XrSystemId sis; X(GetSystem(orn, &sg, &sis)); LUID kart;
    if (on2) { AL(GetD3D12GraphicsRequirementsKHR); XrGraphicsRequirementsD3D12KHR g{XR_TYPE_GRAPHICS_REQUIREMENTS_D3D12_KHR}; X(GetD3D12GraphicsRequirementsKHR(orn, sis, &g)); kart = g.adapterLuid; } else { AL(GetD3D11GraphicsRequirementsKHR); XrGraphicsRequirementsD3D11KHR g{XR_TYPE_GRAPHICS_REQUIREMENTS_D3D11_KHR}; X(GetD3D11GraphicsRequirementsKHR(orn, sis, &g)); kart = g.adapterLuid; }
    IDXGIFactory4 *fa; IDXGIAdapter1 *ka; H(CreateDXGIFactory1(IID_IDXGIFactory4, reinterpret_cast<void **>(&fa))); H(fa->EnumAdapterByLuid(kart, IID_IDXGIAdapter1, reinterpret_cast<void **>(&ka)));
    ID3D11Device *d = nullptr; ID3D11DeviceContext *c = nullptr; ID3D12Device *d2 = nullptr; ID3D12CommandQueue *kq = nullptr; ID3D12CommandAllocator *ca = nullptr; ID3D12GraphicsCommandList *cl = nullptr; ID3D12DescriptorHeap *hp = nullptr; ID3D12Fence *ci = nullptr; UINT64 cv = 0; HANDLE ce = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    XrGraphicsBindingD3D11KHR b1{XR_TYPE_GRAPHICS_BINDING_D3D11_KHR}; XrGraphicsBindingD3D12KHR b2{XR_TYPE_GRAPHICS_BINDING_D3D12_KHR}; XrSessionCreateInfo sc{XR_TYPE_SESSION_CREATE_INFO}; sc.systemId = sis;
    if (!on2) { H(D3D11CreateDevice(ka, D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &d, nullptr, &c)); b1.device = d; sc.next = &b1; }
    else { HMODULE m = LoadLibraryW(L"d3d12.dll"); auto cd = reinterpret_cast<PFN_D3D12_CREATE_DEVICE>(reinterpret_cast<void *>(GetProcAddress(m, "D3D12CreateDevice"))); H(cd(ka, D3D_FEATURE_LEVEL_11_0, IID_ID3D12Device, reinterpret_cast<void **>(&d2))); D3D12_COMMAND_QUEUE_DESC q{}; H(d2->CreateCommandQueue(&q, IID_ID3D12CommandQueue, reinterpret_cast<void **>(&kq))); H(d2->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_ID3D12CommandAllocator, reinterpret_cast<void **>(&ca))); H(d2->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, ca, nullptr, IID_ID3D12GraphicsCommandList, reinterpret_cast<void **>(&cl))); cl->Close(); D3D12_DESCRIPTOR_HEAP_DESC h{D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 8, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0}; H(d2->CreateDescriptorHeap(&h, IID_ID3D12DescriptorHeap, reinterpret_cast<void **>(&hp))); H(d2->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_ID3D12Fence, reinterpret_cast<void **>(&ci))); b2.device = d2; b2.queue = kq; sc.next = &b2; }
    XrSession ot; X(CreateSession(orn, &sc, &ot)); XrReferenceSpaceCreateInfo rc{XR_TYPE_REFERENCE_SPACE_CREATE_INFO, nullptr, XR_REFERENCE_SPACE_TYPE_STAGE, {{0, 0, 0, 1}, {0, 0, 0}}}; XrSpace oda; X(CreateReferenceSpace(ot, &rc, &oda));
    uint32_t say; XrViewConfigurationView vv[2] = {{XR_TYPE_VIEW_CONFIGURATION_VIEW}, {XR_TYPE_VIEW_CONFIGURATION_VIEW}}; X(EnumerateViewConfigurationViews(orn, sis, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2, &say, vv)); const uint32_t W = vv[0].recommendedImageRectWidth / bol, Y = vv[0].recommendedImageRectHeight / bol;
    XrSwapchainCreateInfo zc{XR_TYPE_SWAPCHAIN_CREATE_INFO}; zc.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT; zc.format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; zc.sampleCount = 1; zc.width = W * 2; zc.height = Y; zc.faceCount = zc.arraySize = zc.mipCount = 1; XrSwapchain z; X(CreateSwapchain(ot, &zc, &z)); X(EnumerateSwapchainImages(z, 0, &say, nullptr));
    std::vector<ID3D11RenderTargetView *> rt; std::vector<ID3D12Resource *> r12; ID3D11DepthStencilView *dv = nullptr; ID3D11VertexShader *vs = nullptr; ID3D11PixelShader *ps = nullptr; ID3D11Buffer *kb = nullptr, *cb = nullptr, *gb = nullptr; ID3D11InputLayout *il = nullptr; ID3D11RasterizerState *rs = nullptr; int kose = 0, kure = 0, sil = 0, yap = 0;
    if (!on2) {
        std::vector<XrSwapchainImageD3D11KHR> im(say, {XR_TYPE_SWAPCHAIN_IMAGE_D3D11_KHR, nullptr, nullptr}); X(EnumerateSwapchainImages(z, say, &say, reinterpret_cast<XrSwapchainImageBaseHeader *>(im.data()))); for (auto &q : im) { D3D11_RENDER_TARGET_VIEW_DESC v{}; v.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; v.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D; ID3D11RenderTargetView *r; H(d->CreateRenderTargetView(q.texture, &v, &r)); rt.push_back(r); }
        D3D11_TEXTURE2D_DESC t{}; t.Width = W * 2; t.Height = Y; t.MipLevels = t.ArraySize = 1; t.Format = DXGI_FORMAT_D32_FLOAT; t.SampleDesc.Count = 1; t.BindFlags = D3D11_BIND_DEPTH_STENCIL; ID3D11Texture2D *dt; H(d->CreateTexture2D(&t, nullptr, &dt)); H(d->CreateDepthStencilView(dt, nullptr, &dv));
        ID3DBlob *bv, *bp, *hb = nullptr; if (FAILED(D3DCompile(GOLGE, strlen(GOLGE), nullptr, nullptr, nullptr, "v", "vs_4_0", 0, 0, &bv, &hb)) || FAILED(D3DCompile(GOLGE, strlen(GOLGE), nullptr, nullptr, nullptr, "f", "ps_4_0", 0, 0, &bp, &hb))) olmaz(hb ? static_cast<char *>(hb->GetBufferPointer()) : "golgelendirici", 0);
        H(d->CreateVertexShader(bv->GetBufferPointer(), bv->GetBufferSize(), nullptr, &vs)); H(d->CreatePixelShader(bp->GetBufferPointer(), bp->GetBufferSize(), nullptr, &ps)); D3D11_INPUT_ELEMENT_DESC ie[] = {{"P", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0}, {"N", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0}}; H(d->CreateInputLayout(ie, 2, bv->GetBufferPointer(), bv->GetBufferSize(), &il));
        std::vector<float> k; auto ek = [&](float x, float y, float zz, float nx, float ny, float nz) { for (float q : {x, y, zz, nx, ny, nz}) k.push_back(q); };
        for (int e = 0; e < 3; e++) for (int s : {-1, 1}) { float p[4][3]; for (int i = 0; i < 4; i++) { p[i][e] = float(s); p[i][(e + 1) % 3] = i & 1 ? 1.f : -1.f; p[i][(e + 2) % 3] = i & 2 ? 1.f : -1.f; } float q[3] = {}; q[e] = float(s); for (int i : {0, 1, 2, 2, 1, 3}) ek(p[i][0], p[i][1], p[i][2], q[0], q[1], q[2]); } kose = int(k.size() / 6);
        const int A = 20, B = 12; auto nk = [&](int i, int j) { float u = 6.2831853f * float(i) / A, w = 3.1415927f * float(j) / B, x = sinf(w) * cosf(u), y = cosf(w), q = sinf(w) * sinf(u); ek(x, y, q, x, y, q); }; for (int j = 0; j < B; j++) for (int i = 0; i < A; i++) { nk(i, j); nk(i + 1, j); nk(i, j + 1); nk(i, j + 1); nk(i + 1, j); nk(i + 1, j + 1); } kure = int(k.size() / 6) - kose;
        for (int i = 0; i < 14; i++) { float u = 6.2831853f * float(i) / 14, w = 6.2831853f * float(i + 1) / 14, x0 = cosf(u), z0 = sinf(u), x1 = cosf(w), z1 = sinf(w); ek(x0, 0, z0, x0, 0, z0); ek(x1, 0, z1, x1, 0, z1); ek(x0, 1, z0, x0, 0, z0); ek(x0, 1, z0, x0, 0, z0); ek(x1, 0, z1, x1, 0, z1); ek(x1, 1, z1, x1, 0, z1); for (float q : {0.f, 1.f}) { float m = q * 2 - 1; ek(0, q, 0, 0, m, 0); ek(x0, q, z0, 0, m, 0); ek(x1, q, z1, 0, m, 0); } } sil = int(k.size() / 6) - kose - kure;
        { uint32_t h = 77; float bz[7][9][3]; for (int j = 0; j < 7; j++) for (int i = 0; i < 9; i++) { float w = 3.1415927f * float(j) / 6, u = 6.2831853f * (float(i % 8) + (j & 1) * .5f) / 8, q = .84f + .3f * float(orman::Dunya::rast(h) % 1000) / 1000; if (i == 8) { memcpy(bz[j][8], bz[j][0], 12); continue; } if (j % 6 == 0) q = 1; bz[j][i][0] = sinf(w) * cosf(u) * q; bz[j][i][1] = cosf(w) * q; bz[j][i][2] = sinf(w) * sinf(u) * q; }     // yaprak öbeği ve kaya: köşeli, düzensiz küre
          auto nk2 = [&](int i, int j) { float *q = bz[j][i]; ek(q[0], q[1], q[2], q[0], q[1], q[2]); }; for (int j = 0; j < 6; j++) for (int i = 0; i < 8; i++) { nk2(i, j); nk2(i + 1, j); nk2(i, j + 1); nk2(i, j + 1); nk2(i + 1, j); nk2(i + 1, j + 1); } yap = int(k.size() / 6) - kose - kure - sil; }
        D3D11_BUFFER_DESC bd{}; bd.ByteWidth = UINT(k.size() * 4); bd.BindFlags = D3D11_BIND_VERTEX_BUFFER; D3D11_SUBRESOURCE_DATA sd{k.data(), 0, 0}; H(d->CreateBuffer(&bd, &sd, &kb)); bd.ByteWidth = 144; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; H(d->CreateBuffer(&bd, nullptr, &cb)); bd.ByteWidth = 656; H(d->CreateBuffer(&bd, nullptr, &gb)); D3D11_RASTERIZER_DESC rd{}; rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE; H(d->CreateRasterizerState(&rd, &rs));
    } else { std::vector<XrSwapchainImageD3D12KHR> im(say, {XR_TYPE_SWAPCHAIN_IMAGE_D3D12_KHR, nullptr, nullptr}); X(EnumerateSwapchainImages(z, say, &say, reinterpret_cast<XrSwapchainImageBaseHeader *>(im.data()))); for (auto &q : im) r12.push_back(q.texture); }
    XrActionSetCreateInfo ac{XR_TYPE_ACTION_SET_CREATE_INFO}; strcpy(ac.actionSetName, "oyun"); strcpy(ac.localizedActionSetName, "oyun"); XrActionSet as; X(CreateActionSet(orn, &ac, &as)); XrPath el[2]; X(StringToPath(orn, "/user/hand/left", &el[0])); X(StringToPath(orn, "/user/hand/right", &el[1]));
    auto ey = [&](const char *ad, XrActionType t) { XrActionCreateInfo i{XR_TYPE_ACTION_CREATE_INFO}; strcpy(i.actionName, ad); strcpy(i.localizedActionName, ad); i.actionType = t; i.countSubactionPaths = 2; i.subactionPaths = el; XrAction e; X(CreateAction(as, &i, &e)); return e; }; XrAction tut = ey("tutus", XR_ACTION_TYPE_POSE_INPUT), tet = ey("tetik", XR_ACTION_TYPE_FLOAT_INPUT), kav = ey("kavrama", XR_ACTION_TYPE_FLOAT_INPUT), cub = ey("cubuk", XR_ACTION_TYPE_VECTOR2F_INPUT), zip = ey("zipla", XR_ACTION_TYPE_BOOLEAN_INPUT); AL(GetActionStateVector2f); AL(GetActionStateBoolean);
    XrActionSuggestedBinding sb[12]; int sn = 0; for (const char *h : {"left", "right"}) { XrPath p; X(StringToPath(orn, (std::string("/user/hand/") + h + "/input/grip/pose").c_str(), &p)); sb[sn++] = {tut, p}; X(StringToPath(orn, (std::string("/user/hand/") + h + "/input/trigger/value").c_str(), &p)); sb[sn++] = {tet, p}; X(StringToPath(orn, (std::string("/user/hand/") + h + "/input/squeeze/value").c_str(), &p)); sb[sn++] = {kav, p}; X(StringToPath(orn, (std::string("/user/hand/") + h + "/input/thumbstick").c_str(), &p)); sb[sn++] = {cub, p}; }
    { XrPath p; X(StringToPath(orn, "/user/hand/right/input/a/click", &p)); sb[sn++] = {zip, p}; }
    XrPath pr; X(StringToPath(orn, "/interaction_profiles/oculus/touch_controller", &pr)); XrInteractionProfileSuggestedBinding ob{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING, nullptr, pr, uint32_t(sn), sb}; X(SuggestInteractionProfileBindings(orn, &ob)); XrSessionActionSetsAttachInfo ai{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO, nullptr, 1, &as}; X(AttachSessionActionSets(ot, &ai));
    XrSpace eu[2]; for (int i = 0; i < 2; i++) { XrActionSpaceCreateInfo q{XR_TYPE_ACTION_SPACE_CREATE_INFO, nullptr, tut, el[i], {{0, 0, 0, 1}, {0, 0, 0}}}; X(CreateActionSpace(ot, &q, &eu[i])); }
    orman::Oyun oy; bool donuldu = false; XrTime sonT = 0; int eskiEbe = -2;
    WNDCLASSW wc{}; wc.lpfnWndProc = pencereIs; wc.hInstance = hi; wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)); wc.lpszClassName = L"AvucOrman"; RegisterClassW(&wc); int px = GetDeviceCaps(GetDC(nullptr), LOGPIXELSX); HWND pen = CreateWindowW(L"AvucOrman", L"Avu\u00e7 Orman", WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX), CW_USEDEFAULT, CW_USEDEFAULT, 460 * px / 96, 270 * px / 96, nullptr, nullptr, hi, nullptr); ShowWindow(pen, SW_SHOW); SetForegroundWindow(pen);
    bool kos = true, basli = false; int kare = 0; XrTime ilkT = 0; printf("oyun acildi\n"); fflush(stdout);
    while (kos && !kapandi) {
        for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);) { TranslateMessage(&m); DispatchMessageW(&m); }
        XrEventDataBuffer o{XR_TYPE_EVENT_DATA_BUFFER, nullptr, {}}; while (PollEvent(orn, &o) == XR_SUCCESS) { if (o.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) { auto s = reinterpret_cast<XrEventDataSessionStateChanged *>(&o)->state; if (s == XR_SESSION_STATE_READY) { XrSessionBeginInfo i{XR_TYPE_SESSION_BEGIN_INFO, nullptr, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO}; X(BeginSession(ot, &i)); basli = true; } if (s == XR_SESSION_STATE_STOPPING) { X(EndSession(ot)); basli = false; } if (s == XR_SESSION_STATE_EXITING) kos = false; } o = {XR_TYPE_EVENT_DATA_BUFFER, nullptr, {}}; }
        if (!basli) { Sleep(20); continue; }
        XrFrameState fs{XR_TYPE_FRAME_STATE}; X(WaitFrame(ot, nullptr, &fs)); X(BeginFrame(ot, nullptr)); if (!ilkT) ilkT = fs.predictedDisplayTime; float sure = float(double(fs.predictedDisplayTime - ilkT) * 1e-9);
        XrActiveActionSet aa{as, XR_NULL_PATH}; XrActionsSyncInfo si{XR_TYPE_ACTIONS_SYNC_INFO, nullptr, 1, &aa}; SyncActions(ot, &si); XrPosef ep[2]; bool ev[2]; float et[2]; XrVector2f ec[2];
        for (int i = 0; i < 2; i++) { XrSpaceLocation l{XR_TYPE_SPACE_LOCATION}; X(LocateSpace(eu[i], oda, fs.predictedDisplayTime, &l)); ev[i] = (l.locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT) != 0; ep[i] = l.pose; XrActionStateGetInfo g{XR_TYPE_ACTION_STATE_GET_INFO, nullptr, tet, el[i]}; XrActionStateFloat f{XR_TYPE_ACTION_STATE_FLOAT}; X(GetActionStateFloat(ot, &g, &f)); et[i] = f.currentState; g.action = kav; X(GetActionStateFloat(ot, &g, &f)); et[i] = std::max(et[i], f.currentState); g.action = cub; XrActionStateVector2f c2{XR_TYPE_ACTION_STATE_VECTOR2F}; X(GetActionStateVector2f(ot, &g, &c2)); ec[i] = c2.currentState; }
        XrActionStateGetInfo zg{XR_TYPE_ACTION_STATE_GET_INFO, nullptr, zip, XR_NULL_PATH}; XrActionStateBoolean zb{XR_TYPE_ACTION_STATE_BOOLEAN}; X(GetActionStateBoolean(ot, &zg, &zb));
        XrView v[2] = {{XR_TYPE_VIEW}, {XR_TYPE_VIEW}}; XrViewState vd{XR_TYPE_VIEW_STATE}; XrViewLocateInfo li{XR_TYPE_VIEW_LOCATE_INFO, nullptr, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, fs.predictedDisplayTime, oda}; X(LocateViews(ot, &li, &vd, 2, &say, v));
        orman::Girdi gr; gr.bas = (v3(v[0].pose.position) + v3(v[1].pose.position)) * .5f; Q bq = qq(v[0].pose.orientation); gr.ileri = dondur(bq, {0, 0, -1}); for (int i = 0; i < 2; i++) { gr.el[i].var = ev[i]; gr.el[i].tut = et[i] > .6f; gr.el[i].p = v3(ep[i].position); } gr.cx = ec[0].x; gr.cy = ec[0].y; gr.zipla = zb.currentState;
        float dt = sonT ? float(double(fs.predictedDisplayTime - sonT) * 1e-9) : .016f; sonT = fs.predictedDisplayTime; if (std::fabs(ec[1].x) > .7f) { if (!donuldu) oy.don(ec[1].x > 0 ? -.5236f : .5236f, gr.bas); donuldu = true; } else if (std::fabs(ec[1].x) < .4f) donuldu = false;
        oy.adim(gr, dt); if (oy.ses) sesCal(oy.ses);
        if (oy.ebe != eskiEbe) { eskiEbe = oy.ebe; wchar_t b[160]; wsprintfW(b, L"Avu\u00e7 Orman - %s (yakalad\u0131\u011f\u0131n %d, yakaland\u0131\u011f\u0131n %d)", oy.ebe == 3 ? L"EBE SENS\u0130N" : oy.ebe < 0 ? L"al\u0131\u015fma s\u00fcresi" : L"ka\u00e7!", oy.yakaladi, oy.yakalandi); SetWindowTextW(pen, b); }
        uint32_t im; X(AcquireSwapchainImage(z, nullptr, &im)); XrSwapchainImageWaitInfo wi{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO, nullptr, XR_INFINITE_DURATION}; X(WaitSwapchainImage(z, &wi)); const float gok[4] = {.3f, .45f, .5f, 1};
        if (!on2) {
            c->ClearRenderTargetView(rt[im], gok); c->ClearDepthStencilView(dv, D3D11_CLEAR_DEPTH, 1, 0); c->OMSetRenderTargets(1, &rt[im], dv); c->VSSetShader(vs, nullptr, 0); c->PSSetShader(ps, nullptr, 0); c->VSSetConstantBuffers(0, 1, &cb); c->PSSetConstantBuffers(0, 1, &cb); c->IASetInputLayout(il); UINT st = 24, of = 0; c->IASetVertexBuffers(0, 1, &kb, &st, &of); c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); c->RSSetState(rs);
            c->VSSetConstantBuffers(1, 1, &gb); c->PSSetConstantBuffers(1, 1, &gb); const Q oq = donusten({0, oy.yaw, 0}); const V3 bas = oy.basi(gr.bas), ile = birim(oy.cevir(V3{gr.ileri.x, 0, gr.ileri.z}));
            struct { float goz[4], g[40][4]; } gs{}; { int q = 0; auto ek2 = [&](V3 p, float r, float k) { if (q < 40) { gs.g[q][0] = p.x; gs.g[q][1] = p.z; gs.g[q][2] = r; gs.g[q++][3] = k; } }; ek2(bas, .42f, .5f / (1 + bas.y)); for (auto &k : oy.c) ek2(k.p, .4f, .6f / (.8f + k.p.y)); for (auto &e : oy.el) if (e.var) ek2(e.p, .13f, .5f * std::exp(-e.p.y * 3)); for (auto &k : oy.d.s) if (k.tur == 0) ek2(k.a - V3{.9f, 0, .7f}, 2.3f, .45f); else if (k.tur == 2) ek2(k.a - V3{.2f, 0, .15f}, k.r * 1.45f, .5f); }
            for (int g = 0; g < 2; g++) {
                D3D11_VIEWPORT vp{float(W * uint32_t(g)), 0, float(W), float(Y), 0, 1}; c->RSSetViewports(1, &vp); const V3 goz = oy.dunya(v3(v[g].pose.position)); M pv = carp(bakis(v[g].fov), gorus(poz(goz, oq * qq(v[g].pose.orientation)))); gs.goz[0] = goz.x; gs.goz[1] = goz.y; gs.goz[2] = goz.z; c->UpdateSubresource(gb, 0, nullptr, &gs, 0, 0);
                enum { KUTU, KURE, SIL, YAP }; const int bs[4] = {0, kose, kose + kure, kose + kure + sil}, sa[4] = {kose, kure, sil, yap};
                auto ciz = [&](const M &m, V3 r, float tur, int sek) { struct { M a, w; float r[4]; } u{carp(pv, m), m, {r.x, r.y, r.z, tur}}; c->UpdateSubresource(cb, 0, nullptr, &u, 0, 0); c->Draw(UINT(sa[sek]), UINT(bs[sek])); };
                auto kure1 = [&](V3 p, V3 b, V3 r, float tur = 2, Q q = {}, int sek = KURE) { ciz(model(poz(p, q), b.x, b.y, b.z), r, tur, sek); };
                auto kapsul = [&](V3 a, V3 b, float r, V3 k, float tur = 2) { V3 f = b - a; float l = boy(f); if (l > 1e-4f) ciz(model(poz(a, ikiYon({0, 1, 0}, f * (1 / l))), r, l, r), k, tur, SIL); };
                kure1(goz, {40, 40, 40}, {}, 4); ciz(model(poz({0, -.05f, 0}), 22, .05f, 22), {}, 0, KUTU);
                uint32_t h = 5; auto u = [&](float a, float b) { return a + (b - a) * float(orman::Dunya::rast(h) % 1000) / 1000; };
                for (int i = 0; i < 40; i++) { float w = 6.2832f * float(i) / 40; float b = u(1.6f, 3.2f), t = u(.8f, 1.1f); kure1({std::sin(w) * 17.6f, u(0, .9f), std::cos(w) * 17.6f}, {1.8f, b, 1.5f}, V3{.23f, .25f, .24f} * t, 1, donusten({0, w * 3, 0}), YAP); }      // alanı çeviren kayalık
                for (auto &k : oy.d.s) {
                    float t = u(.85f, 1.15f);
                    if (k.tur == 2) { kure1(k.a, V3{1, 1, 1} * (k.r * .99f), V3{.27f, .29f, .28f} * t, 1, donusten({0, t * 9, 0}), YAP); kure1(k.a, V3{1, 1, 1} * (k.r * .93f), V3{.20f, .25f, .17f} * t); continue; }
                    V3 kb = (k.tur == 3 ? V3{.24f, .15f, .08f} : V3{.21f, .13f, .08f}) * t; kapsul(k.a, k.b, k.r, kb); if (k.tur == 3) { kure1(k.a, V3{1, 1, 1} * k.r, kb); kure1(k.b, V3{1, 1, 1} * k.r, kb); }
                    if (k.tur == 1) kure1(k.b, V3{.42f, .30f, .42f} * t, V3{.14f, .33f, .08f} * t, 1, donusten({0, t * 7, 0}), YAP);
                    if (k.tur == 0) for (int i = 0; i < 5; i++) { float w = 1.2566f * float(i) + t * 5; V3 o = i ? V3{std::sin(w) * 1.05f, u(-.6f, .3f), std::cos(w) * 1.05f} : V3{0, .7f, 0}; float b = u(1.05f, 1.45f); kure1(k.b + o, {b, b * .78f, b}, V3{.10f, .28f, .07f} * (t * u(.8f, 1.3f)), 1, donusten({0, w, 0}), YAP); }
                }
                for (auto &k : oy.d.t) { ciz(model(poz(k.m - V3{0, k.k, 0}), k.r, k.k * 2, k.r), {.36f, .23f, .12f}, 2, SIL); ciz(model(poz(k.m + V3{0, k.k * .7f, 0}), k.r * .93f, k.k * .36f, k.r * .93f), {.46f, .31f, .16f}, 2, SIL); }
                for (int i = 0; i < 70; i++) { V3 p{u(-13, 13), 0, u(-13, 13)}; if (boy(p) > 14.5f) continue; float b = u(.05f, .13f); V3 kc[3] = {{.75f, .30f, .32f}, {.80f, .68f, .22f}, {.62f, .60f, .75f}}; if (i % 3) kure1(p, {b * 1.5f, b, b * 1.5f}, V3{.16f, .33f, .09f} * u(.8f, 1.2f), 1, donusten({0, b * 90, 0}), YAP); else { kapsul(p, p + V3{0, b * 1.6f, 0}, .006f, {.12f, .3f, .08f}); kure1(p + V3{0, b * 1.7f, 0}, {.028f, .020f, .028f}, kc[i / 3 % 3]); } }
                const V3 EBE{1.0f, .34f, .06f}, renk[3] = {{.16f, .55f, .56f}, {.47f, .30f, .66f}, {.62f, .60f, .20f}};
                for (int i = 0; i < 3; i++) {                     // orman canlıları: yuvarlak gövde, iri göz, uzun kollar
                    const orman::Canli &k = oy.c[i]; V3 f = k.hedef - k.p; float w = std::atan2(-f.x, -f.z); Q q = donusten({0, w, 0}); float hz = sikistir(k.v.y * .06f, -.1f, .12f); V3 r = oy.ebe == i ? EBE : renk[i], p = k.p; auto y = [&](float a, float b, float d) { return p + dondur(q, {a, b, d}); };
                    kure1(p, {.215f - hz * .4f, .225f + hz, .20f - hz * .4f}, r, 2, q); kure1(y(0, -.05f, -.05f), {.15f, .15f, .165f}, r * .5f + V3{.42f, .40f, .34f}, 2, q);
                    for (float s2 : {-1.f, 1.f}) { kure1(y(s2 * .085f, .09f, -.165f), {.058f, .066f, .04f}, {.95f, .95f, .92f}, 2, q); kure1(y(s2 * .08f, .092f, -.195f), {.027f, .034f, .018f}, {.02f, .02f, .03f}, 2, q); kure1(y(s2 * .13f, .20f, .0f), {.045f, .085f, .035f}, r * .8f, 2, q * donusten({0, 0, -s2 * .5f}));
                        V3 el = y(s2 * .27f, -.17f + std::fmax(hz, 0.f) * 1.5f, -.10f + hz); kapsul(y(s2 * .17f, .02f, -.02f), el, .036f, r * .85f); kure1(el, {.055f, .05f, .06f}, r * .7f); }
                    if (oy.ebe == i) for (int j = 0; j < 6; j++) { float a = sure * 2.5f + 1.0472f * float(j); kure1(p + V3{std::sin(a) * .33f, .1f + .05f * std::sin(a * 2), std::cos(a) * .33f}, V3{1, 1, 1} * .017f, {1, .72f, .2f}, 3); }
                }
                for (int i = 0; i < 2; i++) if (oy.el[i].var) {   // kendi kolların
                    const auto &e = oy.el[i]; V3 r = oy.ebe == 3 ? EBE : V3{.22f, .46f, .72f}; float s2 = i ? 1.f : -1.f; V3 omuz = bas + V3{0, -.20f, 0} + V3{-ile.z, 0, ile.x} * (.17f * s2); kapsul(omuz + (e.p - omuz) * .55f, e.p, .017f, r * .8f); Q q = oq * qq(ep[i].orientation); kure1(e.p, {.036f, .062f, .062f}, r, 2, q);
                    float ka = et[i] > .6f ? .45f : 1; V3 il = dondur(q, {0, 1, 0}); il = il * -1; for (int j = 0; j < 3; j++) { V3 b0 = e.p + dondur(q, {0, 0, -.040f + .040f * float(j)}) + il * .045f; kapsul(b0, b0 + il * (.065f * ka), .018f, r); kure1(b0 + il * (.065f * ka), V3{1, 1, 1} * .0185f, r); }
                    if (e.tut) kure1(e.p + e.n * .06f, V3{1, 1, 1} * .013f, {1, .85f, .4f}, 3);
                }
            }
        } else {
            if (ci->GetCompletedValue() < cv) { ci->SetEventOnCompletion(cv, ce); WaitForSingleObject(ce, 1000); } ca->Reset(); cl->Reset(ca, nullptr); D3D12_CPU_DESCRIPTOR_HANDLE h = hp->GetCPUDescriptorHandleForHeapStart(); D3D12_RENDER_TARGET_VIEW_DESC q{}; q.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; q.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D; d2->CreateRenderTargetView(r12[im], &q, h);
            const float k1[4] = {.8f, .1f, .1f, 1}, k2[4] = {.1f, .2f, .8f, 1}; D3D12_RECT r1{0, 0, LONG(W), LONG(Y)}, r2{LONG(W), 0, LONG(W * 2), LONG(Y)}; cl->ClearRenderTargetView(h, k1, 1, &r1); cl->ClearRenderTargetView(h, k2, 1, &r2); cl->Close(); ID3D12CommandList *l = cl; kq->ExecuteCommandLists(1, &l); kq->Signal(ci, ++cv);
        }
        X(ReleaseSwapchainImage(z, nullptr)); XrCompositionLayerProjectionView pv[2]; for (int g = 0; g < 2; g++) pv[g] = {XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW, nullptr, v[g].pose, v[g].fov, {z, {{int32_t(W) * g, 0}, {int32_t(W), int32_t(Y)}}, 0}};
        XrCompositionLayerProjection kt{XR_TYPE_COMPOSITION_LAYER_PROJECTION, nullptr, 0, oda, 2, pv}; const XrCompositionLayerBaseHeader *kl[] = {reinterpret_cast<XrCompositionLayerBaseHeader *>(&kt)}; XrFrameEndInfo fe{XR_TYPE_FRAME_END_INFO, nullptr, fs.predictedDisplayTime, XR_ENVIRONMENT_BLEND_MODE_OPAQUE, 1, kl}; X(EndFrame(ot, &fe)); if (++kare == 60) { printf("60 kare, %.1f sn, el %d %d\n", sure, ev[0], ev[1]); if (oy.d.uzak(oy.basi(gr.bas)) < .05f) olmaz("oyuncu duvarda", 0); fflush(stdout); }
    }
    DestroySession(ot); DestroyInstance(orn); return 0;
}
