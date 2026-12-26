#define INITGUID
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#define NTDDI_VERSION 0x0A000006
#include <windows.h>
#include <d3d11.h>
#include <d3d10.h>
#include <d3d11_1.h>
#include <dxgi1_4.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mftransform.h>
#include <strmif.h>
#include <codecapi.h>
#include "xr/ortak.h"
#include "yakala.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

// Başlık sürümüne göre eksik olabilen sabitler (Windows belgelerindeki değerler)
static const GUID K_LOWLAT = {0x9c27891a, 0xed7a, 0x40e1, {0x88, 0xe8, 0xb2, 0x27, 0x27, 0xa0, 0x24, 0xee}};      // AVLowLatencyMode / MF_LOW_LATENCY
static const GUID K_HIZTUR = {0x1c0608e9, 0x370c, 0x4710, {0x8a, 0x58, 0xcb, 0x61, 0x81, 0xc4, 0x24, 0x23}};      // AVEncCommonRateControlMode
static const GUID K_HIZ = {0xf7222374, 0x2144, 0x4815, {0xb5, 0x50, 0xa3, 0x7f, 0x8e, 0x12, 0xee, 0x52}};         // AVEncCommonMeanBitRate
static const GUID K_GOP = {0x95f31b26, 0x95a4, 0x41aa, {0x93, 0x03, 0x24, 0x6a, 0x7f, 0xc6, 0xee, 0xf1}};         // AVEncMPVGOPSize
static const GUID K_BKARE = {0x8d390aac, 0xdc5c, 0x4200, {0xb5, 0x7f, 0x81, 0x4d, 0x04, 0xba, 0xba, 0xb2}};       // AVEncMPVDefaultBPictureCount
static const GUID K_ANAHTAR = {0x398c1b98, 0x8353, 0x475a, {0x9e, 0xf2, 0x8f, 0x26, 0x5d, 0x26, 0x03, 0x45}};     // AVEncVideoForceKeyFrame
static const GUID K_TAMPON = {0x0db96574, 0xb6a4, 0x4c8b, {0x81, 0x06, 0x37, 0x73, 0xde, 0x03, 0x10, 0xcd}};      // AVEncCommonBufferSize
static const CLSID YAZILIM_H264 = {0x6ca50344, 0x051a, 0x4ded, {0x97, 0x79, 0xa4, 0x33, 0x05, 0x16, 0x5e, 0x35}};

template <class T> struct Com {
    T *p = nullptr; Com() = default; Com(const Com &o) : p(o.p) { if (p) p->AddRef(); } ~Com() { sil(); }
    Com &operator=(const Com &o) { if (o.p) o.p->AddRef(); sil(); p = o.p; return *this; }
    void sil() { if (p) { p->Release(); p = nullptr; } }
    T **al() { sil(); return &p; } void **bos() { return reinterpret_cast<void **>(al()); }
    T *operator->() const { return p; } explicit operator bool() const { return p != nullptr; }
};
#define HATA(x, ne) do { HRESULT h_ = (x); if (FAILED(h_)) { yaz(ne, h_); return false; } } while (0)

struct EkranKaynagi::Ic {
    Gunluk g; Com<ID3D11Device> d; Com<ID3D11DeviceContext> c; Com<IDXGIOutputDuplication> dup; DXGI_OUTPUT_DESC od{}; std::string kart, sikTanim;
    Com<ID3D11Texture2D> son; int en = 0, boy = 0, gEn = 0, gBoy = 0; bool yazilim = false, tutuluyor = false; float imX = .5f, imY = .5f; bool imG = false;
    Com<ID3D11VideoDevice> vd; Com<ID3D11VideoContext> vc; Com<ID3D11VideoProcessor> vp; Com<ID3D11VideoProcessorEnumerator> ve; Com<ID3D11VideoProcessorInputView> vi;
    struct Hedef { Com<ID3D11Texture2D> t; Com<ID3D11VideoProcessorOutputView> v; }; Hedef hedef[6]; int hSira = 0;
    Com<ID3D11Texture2D> okuma; std::vector<uint8_t> nv;
    Com<IMFTransform> m; Com<IMFMediaEventGenerator> ol; Com<ICodecAPI> api; Com<IMFDXGIDeviceManager> yon; bool eszamansiz = false; int istek = 0; int sonHiz = 0; bool mf = false; int64_t zaman = 0; std::vector<uint8_t> baslik;

    void yaz(const char *n, HRESULT h) { char b[160]; snprintf(b, sizeof b, "%s: 0x%08lx", n, static_cast<unsigned long>(h)); g(b); }
    void kapat() {
        if (tutuluyor && dup) dup->ReleaseFrame();
        tutuluyor = false;
        if (m) { m->ProcessMessage(MFT_MESSAGE_NOTIFY_END_OF_STREAM, 0); m->ProcessMessage(MFT_MESSAGE_NOTIFY_END_STREAMING, 0); Com<IMFShutdown> s; if (SUCCEEDED(m->QueryInterface(IID_IMFShutdown, s.bos()))) s->Shutdown(); }
        for (auto &x : oyM) x.sil(); for (auto &x : oyT) x.sil(); hazir = 0;
        api.sil(); ol.sil(); m.sil(); yon.sil(); for (Hedef &h : hedef) { h.v.sil(); h.t.sil(); } vi.sil(); vp.sil(); ve.sil(); vc.sil(); vd.sil(); okuma.sil(); son.sil(); dup.sil(); c.sil(); d.sil(); istek = 0; baslik.clear();
    }
    // Ana ekranı hangi ekran kartı çiziyorsa onu kullan
    bool ekranAc() {
        Com<IDXGIFactory1> f; HATA(CreateDXGIFactory1(IID_IDXGIFactory1, f.bos()), "DXGI");
        for (int tur = 0; tur < 2; tur++) for (UINT i = 0;; i++) {
            Com<IDXGIAdapter1> a; if (f->EnumAdapters1(i, a.al()) != S_OK) break;
            for (UINT j = 0;; j++) {
                Com<IDXGIOutput> o; if (a->EnumOutputs(j, o.al()) != S_OK) break;
                DXGI_OUTPUT_DESC q; o->GetDesc(&q); if (!q.AttachedToDesktop || (!tur && (q.DesktopCoordinates.left || q.DesktopCoordinates.top))) continue;   // önce ana ekran
                DXGI_ADAPTER_DESC1 ad; a->GetDesc1(&ad);
                D3D_FEATURE_LEVEL ist[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
                HRESULT h = D3D11CreateDevice(a.p, D3D_DRIVER_TYPE_UNKNOWN, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_VIDEO_SUPPORT, ist, 4, D3D11_SDK_VERSION, d.al(), nullptr, c.al());
                if (FAILED(h)) h = D3D11CreateDevice(a.p, D3D_DRIVER_TYPE_UNKNOWN, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, ist, 4, D3D11_SDK_VERSION, d.al(), nullptr, c.al());
                if (FAILED(h)) { yaz("D3D11", h); continue; }
                Com<ID3D10Multithread> mt; if (SUCCEEDED(d->QueryInterface(IID_ID3D10Multithread, mt.bos()))) mt->SetMultithreadProtected(TRUE);
                Com<IDXGIOutput1> o1; HATA(o->QueryInterface(IID_IDXGIOutput1, o1.bos()), "IDXGIOutput1");
                h = o1->DuplicateOutput(d.p, dup.al()); if (FAILED(h)) { yaz("Ekran yakalama", h); continue; }
                od = q; char n[200]; WideCharToMultiByte(CP_UTF8, 0, ad.Description, -1, n, sizeof n, nullptr, nullptr); kart = n;
                en = q.DesktopCoordinates.right - q.DesktopCoordinates.left; boy = q.DesktopCoordinates.bottom - q.DesktopCoordinates.top;
                double k = std::min(1.0, std::min(1920.0 / en, 1080.0 / boy)); gEn = int(en * k / 2 + .5) * 2; gBoy = int(boy * k / 2 + .5) * 2;
                return true;
            }
        }
        g("yakalanabilir ekran bulunamadi"); return false;
    }
    bool sonHazirla(ID3D11Texture2D *t) {
        D3D11_TEXTURE2D_DESC a; t->GetDesc(&a);
        if (son) { D3D11_TEXTURE2D_DESC b; son->GetDesc(&b); if (a.Width == b.Width && a.Height == b.Height && a.Format == b.Format) return true; }
        a.MipLevels = a.ArraySize = 1; a.SampleDesc = {1, 0}; a.Usage = D3D11_USAGE_DEFAULT; a.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE; a.CPUAccessFlags = 0; a.MiscFlags = 0; vi.sil(); okuma.sil();
        HATA(d->CreateTexture2D(&a, nullptr, son.al()), "kopya dokusu"); return true;
    }
    // Renk çevirme: ekran kartında BGRA -> NV12 (BT.709)
    bool cevirAc() {
        HATA(d->QueryInterface(IID_ID3D11VideoDevice, vd.bos()), "ID3D11VideoDevice"); HATA(c->QueryInterface(IID_ID3D11VideoContext, vc.bos()), "ID3D11VideoContext");
        D3D11_TEXTURE2D_DESC a{}; a.Width = UINT(gEn); a.Height = UINT(gBoy); a.MipLevels = a.ArraySize = 1; a.Format = DXGI_FORMAT_NV12; a.SampleDesc.Count = 1; a.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_VIDEO_ENCODER;
        D3D11_VIDEO_PROCESSOR_CONTENT_DESC q{}; q.InputFrameFormat = D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE; q.InputFrameRate = q.OutputFrameRate = {60, 1}; q.InputWidth = UINT(en); q.InputHeight = UINT(boy); q.OutputWidth = UINT(gEn); q.OutputHeight = UINT(gBoy); q.Usage = D3D11_VIDEO_USAGE_OPTIMAL_SPEED;
        HATA(vd->CreateVideoProcessorEnumerator(&q, ve.al()), "renk cevirici listesi"); HATA(vd->CreateVideoProcessor(ve.p, 0, vp.al()), "renk cevirici");
        for (Hedef &h : hedef) {
            HRESULT r = d->CreateTexture2D(&a, nullptr, h.t.al()); if (FAILED(r)) { a.BindFlags = D3D11_BIND_RENDER_TARGET; HATA(d->CreateTexture2D(&a, nullptr, h.t.al()), "NV12 dokusu"); }
            D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC v{}; v.ViewDimension = D3D11_VPOV_DIMENSION_TEXTURE2D; HATA(vd->CreateVideoProcessorOutputView(h.t.p, ve.p, &v, h.v.al()), "NV12 gorunumu");
        }
        D3D11_VIDEO_PROCESSOR_COLOR_SPACE gir{}, cik{}; gir.RGB_Range = 0; cik.YCbCr_Matrix = 1; cik.Nominal_Range = D3D11_VIDEO_PROCESSOR_NOMINAL_RANGE_16_235;
        vc->VideoProcessorSetStreamColorSpace(vp.p, 0, &gir); vc->VideoProcessorSetOutputColorSpace(vp.p, &cik); vc->VideoProcessorSetStreamFrameFormat(vp.p, 0, D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE); vc->VideoProcessorSetStreamAutoProcessingMode(vp.p, 0, FALSE);
        return true;
    }
    ID3D11Texture2D *cevir() {
        if (!vi) { D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC v{}; v.ViewDimension = D3D11_VPIV_DIMENSION_TEXTURE2D; HRESULT h = vd->CreateVideoProcessorInputView(son.p, ve.p, &v, vi.al()); if (FAILED(h)) { yaz("girdi gorunumu", h); return nullptr; } }
        Hedef &h = hedef[hSira++ % 6]; D3D11_VIDEO_PROCESSOR_STREAM s{}; s.Enable = TRUE; s.pInputSurface = vi.p;
        HRESULT r = vc->VideoProcessorBlt(vp.p, h.v.p, 0, 1, &s); if (FAILED(r)) { yaz("renk cevirme", r); return nullptr; }
        return h.t.p;
    }
    // Yedek: işlemcide BGRA -> NV12
    bool cevirIslemci() {
        D3D11_TEXTURE2D_DESC a; son->GetDesc(&a); if (!okuma) { a.Usage = D3D11_USAGE_STAGING; a.BindFlags = 0; a.CPUAccessFlags = D3D11_CPU_ACCESS_READ; HATA(d->CreateTexture2D(&a, nullptr, okuma.al()), "okuma dokusu"); }
        c->CopyResource(okuma.p, son.p); D3D11_MAPPED_SUBRESOURCE q; HATA(c->Map(okuma.p, 0, D3D11_MAP_READ, 0, &q), "okuma"); if (a.Format != DXGI_FORMAT_B8G8R8A8_UNORM) { c->Unmap(okuma.p, 0); g("beklenmeyen ekran bicimi"); return false; }
        nv.resize(size_t(gEn * gBoy * 3 / 2)); const uint8_t *k = static_cast<const uint8_t *>(q.pData); const int W = int(a.Width), H = int(a.Height);
        std::vector<int> sx(static_cast<size_t>(gEn)); for (int i = 0; i < gEn; i++) sx[size_t(i)] = std::min(W - 1, int((i + .5) * W / gEn)) * 4;
        for (int j = 0; j < gBoy; j++) {
            const uint8_t *s = k + size_t(std::min(H - 1, int((j + .5) * H / gBoy))) * q.RowPitch; uint8_t *y = &nv[size_t(j * gEn)];
            for (int i = 0; i < gEn; i++) { const uint8_t *p = s + sx[size_t(i)]; y[i] = uint8_t((47 * p[2] + 157 * p[1] + 16 * p[0] + 128 + 4096) >> 8); }
            if (j & 1) continue;
            uint8_t *u = &nv[size_t((gBoy + j / 2) * gEn)]; for (int i = 0; i + 1 < gEn; i += 2) { const uint8_t *p = s + sx[size_t(i)]; u[i] = uint8_t((-26 * p[2] - 87 * p[1] + 112 * p[0] + 32896) >> 8); u[i + 1] = uint8_t((112 * p[2] - 102 * p[1] - 10 * p[0] + 32896) >> 8); }
        }
        c->Unmap(okuma.p, 0); return true;
    }
    void ayar(const GUID &k, uint32_t v, bool mantik = false) { if (!api) return; VARIANT x; VariantInit(&x); if (mantik) { x.vt = VT_BOOL; x.boolVal = v ? VARIANT_TRUE : VARIANT_FALSE; } else { x.vt = VT_UI4; x.ulVal = v; } api->SetValue(&k, &x); }
    bool sikistiriciKur(bool donanim) {
        Com<IMFAttributes> at; if (SUCCEEDED(m->GetAttributes(at.al())) && at) {
            UINT32 e = 0; at->GetUINT32(MF_TRANSFORM_ASYNC, &e); eszamansiz = e != 0; if (e) HATA(at->SetUINT32(MF_TRANSFORM_ASYNC_UNLOCK, TRUE), "sikistirici kilidi"); at->SetUINT32(K_LOWLAT, TRUE);
        } else eszamansiz = false;
        if (donanim) { UINT s = 0; HATA(MFCreateDXGIDeviceManager(&s, yon.al()), "aygit yoneticisi"); HATA(yon->ResetDevice(d.p, s), "aygit"); HATA(m->ProcessMessage(MFT_MESSAGE_SET_D3D_MANAGER, reinterpret_cast<ULONG_PTR>(yon.p)), "sikistirici ekran karti"); }
        m->QueryInterface(IID_ICodecAPI, api.bos());
        ayar(K_HIZTUR, 0); ayar(K_HIZ, 12000000); ayar(K_LOWLAT, 1, true); ayar(K_BKARE, 0); ayar(K_GOP, 36000); sonHiz = 12000000;
        Com<IMFMediaType> c1, g1; HATA(MFCreateMediaType(c1.al()), "tur"); HATA(MFCreateMediaType(g1.al()), "tur");
        for (IMFMediaType *t : {c1.p, g1.p}) {
            t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video); t->SetGUID(MF_MT_SUBTYPE, t == c1.p ? MFVideoFormat_H264 : MFVideoFormat_NV12); t->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
            t->SetUINT64(MF_MT_FRAME_SIZE, UINT64(gEn) << 32 | UINT64(gBoy)); t->SetUINT64(MF_MT_FRAME_RATE, UINT64(60) << 32 | 1); t->SetUINT64(MF_MT_PIXEL_ASPECT_RATIO, UINT64(1) << 32 | 1);
            t->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709); t->SetUINT32(MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709); t->SetUINT32(MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709); t->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
        }
        c1->SetUINT32(MF_MT_AVG_BITRATE, 12000000); c1->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High);
        HRESULT h = m->SetOutputType(0, c1.p, 0); if (FAILED(h)) { c1->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_Main); h = m->SetOutputType(0, c1.p, 0); } HATA(h, "cikis turu"); HATA(m->SetInputType(0, g1.p, 0), "giris turu");
        ayar(K_HIZTUR, 0); ayar(K_HIZ, 12000000); ayar(K_LOWLAT, 1, true); ayar(K_BKARE, 0); ayar(K_GOP, 36000);
        if (eszamansiz) HATA(m->QueryInterface(IID_IMFMediaEventGenerator, ol.bos()), "olaylar");
        Com<IMFMediaType> son1; if (SUCCEEDED(m->GetOutputCurrentType(0, son1.al()))) { UINT32 n = 0; if (SUCCEEDED(son1->GetBlobSize(MF_MT_MPEG_SEQUENCE_HEADER, &n)) && n) { baslik.resize(n); son1->GetBlob(MF_MT_MPEG_SEQUENCE_HEADER, baslik.data(), n, nullptr); } }
        HATA(m->ProcessMessage(MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0), "basla"); HATA(m->ProcessMessage(MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0), "basla"); istek = 0; return true;
    }
    bool sikistiriciAc(bool yalnizYazilim) {
        if (!mf) { HATA(MFStartup(MF_VERSION, MFSTARTUP_LITE), "Media Foundation"); mf = true; }
        if (!yalnizYazilim && cevirAc()) {
            MFT_REGISTER_TYPE_INFO gi{MFMediaType_Video, MFVideoFormat_NV12}, ci{MFMediaType_Video, MFVideoFormat_H264}; IMFActivate **l = nullptr; UINT32 n = 0;
            if (SUCCEEDED(MFTEnumEx(MFT_CATEGORY_VIDEO_ENCODER, MFT_ENUM_FLAG_HARDWARE | MFT_ENUM_FLAG_SORTANDFILTER, &gi, &ci, &l, &n))) {
                bool ok = false;
                for (UINT32 i = 0; i < n; i++) {
                    if (!ok) {
                        WCHAR *ad = nullptr; UINT32 u = 0; char b[200] = "?"; if (SUCCEEDED(l[i]->GetAllocatedString(MFT_FRIENDLY_NAME_Attribute, &ad, &u))) { WideCharToMultiByte(CP_UTF8, 0, ad, -1, b, sizeof b, nullptr, nullptr); CoTaskMemFree(ad); }
                        if (SUCCEEDED(l[i]->ActivateObject(IID_IMFTransform, m.bos())) && sikistiriciKur(true)) { ok = true; sikTanim = b; } else { api.sil(); ol.sil(); m.sil(); yon.sil(); g(std::string("calismadi: ") + b); }
                    }
                    l[i]->Release();
                }
                CoTaskMemFree(l); if (ok) { yazilim = false; return true; }
            }
        }
        g("ekran karti sikistiricisi yok, yazilim yedegi kullaniliyor"); yazilim = true; sikTanim = "yazilim";
        HATA(CoCreateInstance(YAZILIM_H264, nullptr, CLSCTX_INPROC_SERVER, IID_IMFTransform, m.bos()), "yazilim sikistirici"); return sikistiriciKur(false);
    }
    bool olaylar() { if (!ol) return true; for (;;) { Com<IMFMediaEvent> e; HRESULT h = ol->GetEvent(MF_EVENT_FLAG_NO_WAIT, e.al()); if (h == MF_E_NO_EVENTS_AVAILABLE) return true; if (FAILED(h)) { yaz("olay", h); return false; } MediaEventType t = MEUnknown; e->GetType(&t); if (t == METransformNeedInput) istek++; else if (t == METransformHaveOutput) hazir++; } }
    int hazir = 0; Com<ID3D11Texture2D> oyT[3]; Com<IDXGIKeyedMutex> oyM[3];
    bool aygit(IDXGIAdapter1 *a) {
        HRESULT h = E_FAIL; for (UINT f : {UINT(D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_VIDEO_SUPPORT), UINT(D3D11_CREATE_DEVICE_BGRA_SUPPORT)}) if (SUCCEEDED(h = D3D11CreateDevice(a, D3D_DRIVER_TYPE_UNKNOWN, nullptr, f, nullptr, 0, D3D11_SDK_VERSION, d.al(), nullptr, c.al()))) break;
        HATA(h, "D3D11"); Com<ID3D10Multithread> mt; if (SUCCEEDED(d->QueryInterface(IID_ID3D10Multithread, mt.bos()))) mt->SetMultithreadProtected(TRUE); return true;
    }
    bool cikar(std::vector<uint8_t> &o, bool &anahtar, bool &var) {
        MFT_OUTPUT_STREAM_INFO si{}; m->GetOutputStreamInfo(0, &si); MFT_OUTPUT_DATA_BUFFER b{}; Com<IMFSample> s; Com<IMFMediaBuffer> mb; var = false;
        if (!(si.dwFlags & (MFT_OUTPUT_STREAM_PROVIDES_SAMPLES | MFT_OUTPUT_STREAM_CAN_PROVIDE_SAMPLES))) { HATA(MFCreateSample(s.al()), "ornek"); HATA(MFCreateMemoryBuffer(std::max<DWORD>(si.cbSize, DWORD(gEn * gBoy)), mb.al()), "tampon"); s->AddBuffer(mb.p); b.pSample = s.p; }
        DWORD du = 0; HRESULT h = m->ProcessOutput(0, 1, &b, &du); if (b.pEvents) b.pEvents->Release();
        if (h == MF_E_TRANSFORM_NEED_MORE_INPUT) return true;
        if (h == MF_E_TRANSFORM_STREAM_CHANGE) { Com<IMFMediaType> t; if (SUCCEEDED(m->GetOutputAvailableType(0, 0, t.al()))) m->SetOutputType(0, t.p, 0); return true; }
        if (FAILED(h)) { yaz("cikis", h); return false; }
        IMFSample *q = b.pSample; UINT32 an = 0; q->GetUINT32(MFSampleExtension_CleanPoint, &an); Com<IMFMediaBuffer> t; if (SUCCEEDED(q->ConvertToContiguousBuffer(t.al()))) {
            BYTE *p = nullptr; DWORD n = 0; if (SUCCEEDED(t->Lock(&p, nullptr, &n))) {
                bool sps = false; for (DWORD i = 0; i + 3 < n && i < 400; i++) if (!p[i] && !p[i + 1] && p[i + 2] == 1 && (p[i + 3] & 31) == 7) sps = true;
                if (an && !sps) o.insert(o.end(), baslik.begin(), baslik.end());
                o.insert(o.end(), p, p + n); t->Unlock(); var = true; anahtar |= an != 0;
            }
        }
        if (q != s.p) q->Release();
        return true;
    }
    bool ver(int64_t t) {
        Com<IMFSample> s; Com<IMFMediaBuffer> b; HATA(MFCreateSample(s.al()), "ornek");
        if (!yazilim) { ID3D11Texture2D *x = cevir(); if (!x) return false; HATA(MFCreateDXGISurfaceBuffer(IID_ID3D11Texture2D, x, 0, FALSE, b.al()), "yuzey"); Com<IMF2DBuffer> b2; DWORD n = 0; if (SUCCEEDED(b->QueryInterface(IID_IMF2DBuffer, b2.bos()))) b2->GetContiguousLength(&n); b->SetCurrentLength(n); }
        else { if (!cevirIslemci()) return false; HATA(MFCreateMemoryBuffer(DWORD(nv.size()), b.al()), "tampon"); BYTE *p; HATA(b->Lock(&p, nullptr, nullptr), "tampon"); memcpy(p, nv.data(), nv.size()); b->Unlock(); b->SetCurrentLength(DWORD(nv.size())); }
        s->AddBuffer(b.p); s->SetSampleTime(t); s->SetSampleDuration(166667); HATA(m->ProcessInput(0, s.p, 0), "giris"); return true;
    }
};
EkranKaynagi::EkranKaynagi(Gunluk g) : ic(new Ic) { ic->g = std::move(g); }
EkranKaynagi::~EkranKaynagi() { ic->kapat(); if (ic->mf) MFShutdown(); }
bool EkranKaynagi::ac(bool y) { ic->kapat(); if (!ic->ekranAc()) { ic->kapat(); return false; } if (!ic->sikistiriciAc(y)) { ic->kapat(); return false; } return true; }
bool EkranKaynagi::oyunAc(LUID l, int en, int boy, long nesil, bool y) {
    Ic &i = *ic; i.kapat(); Com<IDXGIFactory4> f; Com<IDXGIAdapter1> a; Com<ID3D11Device1> d1; HRESULT h = CreateDXGIFactory1(IID_IDXGIFactory4, f.bos()); if (SUCCEEDED(h)) h = f->EnumAdapterByLuid(l, IID_IDXGIAdapter1, a.bos());
    if (FAILED(h) || !i.aygit(a.p) || FAILED(i.d->QueryInterface(IID_ID3D11Device1, d1.bos()))) { i.yaz("oyun ekran karti", h); i.kapat(); return false; }
    DXGI_ADAPTER_DESC1 ad; a->GetDesc1(&ad); char n[200]; WideCharToMultiByte(CP_UTF8, 0, ad.Description, -1, n, sizeof n, nullptr, nullptr); i.kart = n; i.en = i.gEn = en; i.boy = i.gBoy = boy;
    for (int k = 0; k < 3; k++) { wchar_t b[64]; dokuAdi(b, nesil, k); h = d1->OpenSharedResourceByName(b, DXGI_SHARED_RESOURCE_READ, IID_ID3D11Texture2D, i.oyT[k].bos()); if (SUCCEEDED(h)) h = i.oyT[k]->QueryInterface(IID_IDXGIKeyedMutex, i.oyM[k].bos()); if (FAILED(h)) { i.yaz("oyun dokusu", h); i.kapat(); return false; } }
    D3D11_TEXTURE2D_DESC t{}; t.Width = UINT(en); t.Height = UINT(boy); t.MipLevels = t.ArraySize = 1; t.Format = DXGI_FORMAT_B8G8R8A8_UNORM; t.SampleDesc.Count = 1; t.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(h = i.d->CreateTexture2D(&t, nullptr, i.son.al())) || !i.sikistiriciAc(y)) { i.yaz("oyun sikistirici", h); i.kapat(); return false; } return true;
}
bool EkranKaynagi::oyunKare(int k) { Ic &i = *ic; if (k < 0 || k > 2 || !i.oyM[k] || i.oyM[k]->AcquireSync(0, 8) != S_OK) return false; i.c->CopyResource(i.son.p, i.oyT[k].p); i.oyM[k]->ReleaseSync(0); return true; }
EkranKaynagi::Sonuc EkranKaynagi::bekle(int ms) {
    if (!ic->dup) return KOPTU;
    if (ic->tutuluyor) { ic->dup->ReleaseFrame(); ic->tutuluyor = false; }
    DXGI_OUTDUPL_FRAME_INFO b{}; Com<IDXGIResource> r; HRESULT h = ic->dup->AcquireNextFrame(UINT(ms), &b, r.al());
    if (h == DXGI_ERROR_WAIT_TIMEOUT) return AYNI;
    if (FAILED(h)) { ic->yaz("ekran degisti", h); return KOPTU; }
    ic->tutuluyor = true; Sonuc s = AYNI;
    if (b.LastMouseUpdateTime.QuadPart) { ic->imG = b.PointerPosition.Visible; if (b.PointerPosition.Visible) { ic->imX = float(b.PointerPosition.Position.x) / float(ic->en); ic->imY = float(b.PointerPosition.Position.y) / float(ic->boy); } s = IMLEC; }
    if (b.LastPresentTime.QuadPart || !ic->son) { Com<ID3D11Texture2D> t; if (SUCCEEDED(r->QueryInterface(IID_ID3D11Texture2D, t.bos())) && ic->sonHazirla(t.p)) { ic->c->CopyResource(ic->son.p, t.p); s = YENI; } }
    return s;
}
Bolge EkranKaynagi::bolge() const { const RECT &r = ic->od.DesktopCoordinates; return {r.left, r.top, r.right - r.left, r.bottom - r.top}; }
void EkranKaynagi::imlec(float &x, float &y, bool &g) const { x = ic->imX; y = ic->imY; g = ic->imG; }
int EkranKaynagi::en() const { return ic->gEn; }
int EkranKaynagi::boy() const { return ic->gBoy; }
std::string EkranKaynagi::tanim() const { return ic->kart + ", " + ic->sikTanim + ", " + std::to_string(ic->gEn) + "x" + std::to_string(ic->gBoy); }
bool EkranKaynagi::sikistir(bool anahtar, int hiz, uint64_t us, std::vector<uint8_t> &o, bool &cik) {
    o.clear(); cik = false; Ic &i = *ic; if (!i.m || !i.son) return true;
    if (std::abs(hiz - i.sonHiz) > i.sonHiz / 50) { i.ayar(K_HIZ, uint32_t(hiz)); i.sonHiz = hiz; }
    if (anahtar) i.ayar(K_ANAHTAR, 1);
    int64_t t = std::max(int64_t(us) * 10, i.zaman + 1000); i.zaman = t; bool var = false;
    if (!i.eszamansiz) { if (!i.ver(t)) return false; do { if (!i.cikar(o, cik, var)) return false; } while (var); return true; }
    for (int k = 0; !i.istek && k < 60; k++) { if (!i.olaylar()) return false; if (!i.istek) Sleep(1); }
    if (!i.istek) { i.g("sikistirici yanit vermiyor"); return false; }
    i.istek--; if (!i.ver(t)) return false;
    for (int k = 0; k < 40 && !i.hazir; k++) { if (!i.olaylar()) return false; if (!i.hazir) Sleep(1); }
    while (i.hazir) { i.hazir--; if (!i.cikar(o, cik, var)) return false; }
    return true;
}
