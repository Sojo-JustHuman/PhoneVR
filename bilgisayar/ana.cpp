// Avuç Bilgisayar: ekranı evdeki telefona yollar, telefondan gelen eli fareye çevirir.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include "../baglanti/soket.h"
#include "../baglanti/protokol.h"
#include "../baglanti/h264.h"
#include "xr/ortak.h"
#include "yakala.h"
#include <windows.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <commdlg.h>
#include <atomic>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <thread>
using namespace ag;

static std::wstring genis(const std::string &s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0); std::wstring w(size_t(n), 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &w[0], n); return w; }
static std::string dar(const std::wstring &w) { int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr); std::string s(size_t(n), 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), &s[0], n, nullptr, nullptr); return s; }
static std::mutex gKilit; static std::wstring gYol;
static void gunluk(const std::string &s) {
    std::lock_guard<std::mutex> l(gKilit); SYSTEMTIME t; GetLocalTime(&t); char b[40]; snprintf(b, sizeof b, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    if (FILE *f = _wfopen(gYol.c_str(), L"ab")) { fprintf(f, "%s%s\r\n", b, s.c_str()); fclose(f); }
    printf("%s%s\n", b, s.c_str()); fflush(stdout);
}
struct Ayarlar {
    Kimlik k; std::set<std::string> izinli; std::wstring yol;
    void oku() {
        wchar_t b[MAX_PATH]; GetEnvironmentVariableW(L"APPDATA", b, MAX_PATH); std::wstring d = std::wstring(b) + L"\\Avuc"; CreateDirectoryW(d.c_str(), nullptr); yol = d + L"\\ayar.txt";
        FILE *f = _wfopen(yol.c_str(), L"rb"); std::string s; if (f) { char c[512]; size_t n; while ((n = fread(c, 1, sizeof c, f)) > 0) s.append(c, n); fclose(f); }
        std::istringstream i(s); std::string a, v; bool var = false; while (i >> a >> v) { if (a == "kimlik") { Kimlik y = kimlikUret(); uint8_t g[32]; if (onaltiliktan(v, g, 32)) { memcpy(y.gizli, g, 32); k = y; var = true; } } else if (a == "acik" && var) onaltiliktan(v, k.acik, 32); else if (a == "izinli") izinli.insert(v); }
        if (!var) { k = kimlikUret(); yaz(); }
    }
    void yaz() { if (FILE *f = _wfopen(yol.c_str(), L"wb")) { fprintf(f, "kimlik %s\nacik %s\n", onaltilik(k.gizli, 32).c_str(), onaltilik(k.acik, 32).c_str()); for (auto &s : izinli) fprintf(f, "izinli %s\n", s.c_str()); fclose(f); } }
};

// ------------------------------------------------------------ fare
struct Fare {
    uint8_t dugme = 0; int16_t teker = 0; bool ilk = true; uint16_t x = 0, y = 0;
    static void at(DWORD b, LONG x = 0, LONG y = 0, DWORD v = 0) { INPUT i{}; i.type = INPUT_MOUSE; i.mi.dwFlags = b; i.mi.dx = x; i.mi.dy = y; i.mi.mouseData = v; SendInput(1, &i, sizeof i); }
    void uygula(const Girdi &g, const Bolge &b) {
        if (ilk) { teker = g.teker; x = g.x; y = g.y; ilk = false; if (!g.dugme) return; }
        if (g.var && (g.x != x || g.y != y) && b.en) {
            x = g.x; y = g.y; double sx = GetSystemMetrics(SM_XVIRTUALSCREEN), sy = GetSystemMetrics(SM_YVIRTUALSCREEN), se = GetSystemMetrics(SM_CXVIRTUALSCREEN), sb = GetSystemMetrics(SM_CYVIRTUALSCREEN);
            double px = double(b.sol) + double(x) / 65535 * double(b.en - 1), py = double(b.ust) + double(y) / 65535 * double(b.boy - 1);
            at(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK, LONG((px - sx + .5) * 65536 / se), LONG((py - sy + .5) * 65536 / sb));
        }
        uint8_t f = uint8_t(g.dugme ^ dugme); if (f & 1) at(g.dugme & 1 ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP); if (f & 2) at(g.dugme & 2 ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP); dugme = g.dugme;
        if (int16_t t = int16_t(g.teker - teker)) { at(MOUSEEVENTF_WHEEL, 0, 0, DWORD(int(t))); teker = g.teker; }
    }
    void birak() { if (dugme & 1) at(MOUSEEVENTF_LEFTUP); if (dugme & 2) at(MOUSEEVENTF_RIGHTUP); dugme = 0; ilk = true; }
};

// ------------------------------------------------------------ VR sistemi: içimizdeki DLL'i yerine koy, oyunu onunla aç
static std::wstring yerelKlasor() { wchar_t b[MAX_PATH]; GetEnvironmentVariableW(L"LOCALAPPDATA", b, MAX_PATH); std::wstring d = std::wstring(b) + L"\\Avuc"; CreateDirectoryW(d.c_str(), nullptr); return d; }
static bool kaynakYaz(int no, const std::wstring &yol) {
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(no), MAKEINTRESOURCEW(10)); if (!r) return false; const void *p = LockResource(LoadResource(nullptr, r)); DWORD n = SizeofResource(nullptr, r);
    FILE *f = _wfopen(yol.c_str(), L"wb"); if (!f) return GetFileAttributesW(yol.c_str()) != INVALID_FILE_ATTRIBUTES;      // oyun açıkken kilitlidir: eldeki kalır
    bool ol = fwrite(p, 1, n, f) == n; fclose(f); return ol;
}
static std::wstring xrHazirla() {
    std::wstring d = yerelKlasor(), j = d + L"\\avuc_xr.json"; if (!kaynakYaz(101, d + L"\\avuc_xr.dll")) return L"";
    if (FILE *f = _wfopen(j.c_str(), L"wb")) { fputs("{\n  \"file_format_version\": \"1.0.0\",\n  \"runtime\": { \"name\": \"Avuc\", \"library_path\": \".\\\\avuc_xr.dll\" }\n}\n", f); fclose(f); } return j;
}
static bool oyunBaslat(const std::wstring &komut, const std::wstring &klasor, PROCESS_INFORMATION &pi) {
    std::wstring j = xrHazirla(); if (j.empty()) { gunluk("VR sistemi yazilamadi"); return false; }
    SetEnvironmentVariableW(L"XR_RUNTIME_JSON", j.c_str()); STARTUPINFOW si{}; si.cb = sizeof si; std::wstring k = komut; k.push_back(0);
    BOOL ol = CreateProcessW(nullptr, &k[0], nullptr, nullptr, FALSE, 0, nullptr, klasor.empty() ? nullptr : klasor.c_str(), &si, &pi); if (!ol) gunluk("oyun acilamadi: " + std::to_string(GetLastError())); return ol != 0;
}
static const wchar_t XR_ANAHTAR[] = L"SOFTWARE\\Khronos\\OpenXR\\1";
static std::wstring xrVarsayilan() { wchar_t b[1024]; DWORD n = sizeof b; return RegGetValueW(HKEY_LOCAL_MACHINE, XR_ANAHTAR, L"ActiveRuntime", RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, nullptr, b, &n) == ERROR_SUCCESS ? b : L""; }
static bool xrBizimMi() { return xrVarsayilan().find(L"avuc_xr.json") != std::wstring::npos; }
// Yönetici olarak çalışır: bütün OpenXR oyunları Avuç'u kullansın / eskisine dönülsün
static int xrKaydet(const std::wstring &yeni) {
    HKEY a, e; if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, XR_ANAHTAR, 0, nullptr, 0, KEY_ALL_ACCESS | KEY_WOW64_64KEY, nullptr, &a, nullptr) || RegCreateKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Avuc", 0, nullptr, 0, KEY_ALL_ACCESS | KEY_WOW64_64KEY, nullptr, &e, nullptr)) return 1;
    wchar_t b[1024]; DWORD n = sizeof b; auto koy = [&](const std::wstring &v) { return RegSetValueExW(a, L"ActiveRuntime", 0, REG_SZ, reinterpret_cast<const BYTE *>(v.c_str()), DWORD((v.size() + 1) * 2)); }; LONG s;
    if (!yeni.empty()) { std::wstring o = xrVarsayilan(); if (!o.empty() && !xrBizimMi()) RegSetValueExW(e, L"EskiXR", 0, REG_SZ, reinterpret_cast<const BYTE *>(o.c_str()), DWORD((o.size() + 1) * 2)); s = koy(yeni); }
    else s = RegGetValueW(e, nullptr, L"EskiXR", RRF_RT_REG_SZ, nullptr, b, &n) == ERROR_SUCCESS ? koy(b) : RegDeleteValueW(a, L"ActiveRuntime");
    RegCloseKey(a); RegCloseKey(e); return s != 0;
}

struct Sunucu {
    Ayarlar &ay; Soket s; Adres tel; std::mutex k; Verici v; std::atomic<bool> dur{false}; std::thread t1, t2; HWND pencere = nullptr; bool sina = false; int soruldu = 0;
    std::string ekranYazi, durumYazi; int kareSay = 0; float kareSn = 0, sikMs = 0; HANDLE oH = nullptr, oOlay = nullptr; Ortak *o = nullptr; std::atomic<bool> oyunda{false}; uint32_t sonPoz = 0; std::string oyunAd; Bolge bolge; std::string bagli;
    explicit Sunucu(Ayarlar &a) : ay(a), v(a.k, [this](const uint8_t *p, size_t n) { if (tel.ip) s.yolla(p, n, tel); }) {}
    bool oyunVar() const { if (!o || !o->pid || o->son < 0) return false; LARGE_INTEGER q, f; QueryPerformanceCounter(&q); QueryPerformanceFrequency(&f); return q.QuadPart - o->sonQpc < f.QuadPart * 3 / 2; }
    void pozYaz() {                                       // telefondaki baş ve eller -> oyun
        const Poz &p = v.poz(); if (!o || p.no == sonPoz) return; sonPoz = p.no; XrDurum d{}; d.no = p.no; d.bagli = p.no != 0; if (!p.no) { d.bas.p[1] = 1.5f; d.bas.q[3] = 1; for (auto &f : d.fov) for (float &x : f) x = 1; ortakYaz(o, d); return; }
        auto k = [](XrPoz &h, const float *f) { memcpy(h.p, f, 12); memcpy(h.q, f + 3, 16); }; k(d.bas, p.bas); memcpy(d.fov, p.fov, sizeof d.fov); for (int i = 0; i < 2; i++) { d.el[i].var = p.el[i].var; k(d.el[i].tutus, p.el[i].tutus); k(d.el[i].isaret, p.el[i].isaret); d.el[i].tetik = p.el[i].tetik; d.el[i].kavra = p.el[i].kavra; } ortakYaz(o, d);
    }
    bool basla(bool yerel) {
        o = ortakAc(oH); oOlay = CreateEventW(nullptr, FALSE, FALSE, ORTAK_OLAY); sonPoz = 1; pozYaz();
        if (!s.ac(KAPI, yerel) && !s.ac(0, yerel)) { gunluk("ag acilamadi"); return false; }
        t1 = std::thread([this, yerel] { ag_(yerel); }); t2 = std::thread([this] { goruntu(); }); return true;
    }
    void bitir() { dur = true; if (t1.joinable()) t1.join(); if (t2.joinable()) t2.join(); }
    void ag_(bool yerel) {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL); timeBeginPeriod(1);
        wchar_t b[256]; DWORD bn = 256; GetComputerNameW(b, &bn); Bayt duy = duyuru(ay.k, dar(std::wstring(b, bn))); uint64_t sonDuy = 0; uint8_t buf[2048]; Fare fare; Verici::Durum es = Verici::BOS; std::vector<uint32_t> yay; int say = 0;
        while (!dur) {
            s.bekle(1); uint64_t us = simdiUs(); Adres kim; int n; std::lock_guard<std::mutex> l(k);
            for (int i = 0; i < 64 && (n = s.al(buf, sizeof buf, kim)) > 0; i++) {
                if (aramaMi(buf, size_t(n))) { if (v.durum() == Verici::BOS) s.yolla(duy.data(), duy.size(), kim); continue; }
                if (selamMi(buf, size_t(n))) { if (v.durum() == Verici::BOS || v.durum() == Verici::TANISMA || kim == tel) tel = kim; else continue; }
                else if (!(kim == tel)) continue;
                v.paket(buf, size_t(n), us);
            }
            v.tik(us); Verici::Durum d = v.durum();
            if (d == Verici::BOS && us - sonDuy > 1000000) { sonDuy = us; if (say++ % 10 == 0) yay = yerel ? std::vector<uint32_t>{} : yayinAdresleri(); for (uint32_t a : yay) s.yolla(duy.data(), duy.size(), {a, htons(uint16_t(KAPI))}); }
            if (d != es) {
                if (d == Verici::ONAY) { if (sina || ay.izinli.count(v.telefonAnahtari())) v.izin(true); else if (pencere) PostMessageW(pencere, WM_APP + 1, 0, 0); d = v.durum(); }
                if (d == Verici::BAGLI) { bagli = v.telefonAdi(); gunluk("baglandi: " + bagli + " " + yazi(tel)); }
                if (es == Verici::BAGLI && d != Verici::BAGLI) { gunluk("baglanti bitti"); fare.birak(); }
                es = d;
            }
            if (d == Verici::BAGLI && !oyunda) fare.uygula(v.girdi(), bolge); else if (d == Verici::BAGLI) fare.birak();
            pozYaz();
        }
        std::lock_guard<std::mutex> l(k); fare.birak(); v.kapat(); timeEndPeriod(1);
    }
    void goruntu() {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
        std::unique_ptr<EkranKaynagi> e; bool yeni = false; uint64_t son = 0, olc = simdiUs(); int tekrar = 0, bozuk = 0; Bayt c; bool yazilim = false; uint64_t sonGun = 0; LONG nesil = 0, sonOyun = 0;
        while (!dur) {
            bool b; { std::lock_guard<std::mutex> l(k); b = v.durum() == Verici::BAGLI; if (!b) ekranYazi.clear(); }
            if (!b) { e.reset(); bozuk = 0; oyunda = false; Sleep(30); continue; }
            bool oy = oyunVar(); if (oy != oyunda || (oy && e && o->nesil != nesil)) { e.reset(); oyunda = oy; bozuk = 0; gunluk(oy ? std::string("VR oyunu: ") + o->ad : std::string("masaustune donuldu")); }
            if (oy) {
                if (!e) {
                    nesil = o->nesil; e.reset(new EkranKaynagi(gunluk)); if (!e->oyunAc(o->kart, int(o->en), int(o->boy), nesil, yazilim)) { e.reset(); if (++bozuk == 6) yazilim = true; Sleep(200); continue; }
                    gunluk("oyun goruntusu: " + e->tanim()); std::lock_guard<std::mutex> l(k); v.boyut(int(o->en), int(o->boy)); v.oyun(true); ekranYazi = e->tanim(); oyunAd = o->ad; anahtarZorla = true;
                }
                WaitForSingleObject(oOlay, 25); LONG say = o->kareSay; int i = o->son; uint64_t us = simdiUs(); bool an, gon = false; int hiz;
                { std::lock_guard<std::mutex> l(k); an = v.anahtarIste() || anahtarZorla; anahtarZorla = an; if (say != sonOyun && i >= 0 && v.kareIste(us)) { gon = true; anahtarZorla = false; } hiz = v.hiz(); if (us - olc > 1000000) { kareSn = float(kareSay) * 1e6f / float(us - olc); kareSay = 0; olc = us; if (us - sonGun > 10000000) { sonGun = us; char q[200]; snprintf(q, sizeof q, "oyun: %.0f kare/sn, %.1f Mbit, ag %.0f ms, sira %.0f ms, sikistirma %.1f ms, bastan ekrana %d ms", kareSn, v.hiz() * 1e-6, v.gecikmeMs(), v.kuyrukMs(), sikMs, int(v.poz().yasMs)); gunluk(q); } } }
                if (!gon) continue;
                XrKare b2 = o->kare[i]; if (!e->oyunKare(i)) { anahtarZorla = anahtarZorla || an; continue; } sonOyun = say; bool cik = false; if (!e->sikistir(an, hiz, us, c, cik)) { gunluk("sikistirici yeniden aciliyor"); e.reset(); if (++bozuk >= 4) yazilim = true; continue; }
                uint64_t bit = simdiUs(); sikMs += (float(bit - us) / 1000 - sikMs) * .1f; if (c.empty()) continue; if (cik) c = kareDuzelt(c.data(), c.size());
                KareOn on; on.pozNo = b2.no; memcpy(on.q, b2.q, 16); memcpy(on.fov, b2.fov, sizeof on.fov); std::lock_guard<std::mutex> l(k); v.kare(c.data(), c.size(), cik, us, bit, &on); kareSay++; continue;
            }
            if (!e) {
                e.reset(new EkranKaynagi(gunluk)); if (!e->ac(yazilim)) { e.reset(); if (++bozuk == 6) yazilim = true; Sleep(300); continue; }
                gunluk("goruntu: " + e->tanim()); std::lock_guard<std::mutex> l(k); v.oyun(false); v.boyut(e->en(), e->boy()); bolge = e->bolge(); ekranYazi = e->tanim(); v.anahtarIste(); yeni = false; tekrar = 0; son = 0;
                anahtarZorla = true;
            }
            EkranKaynagi::Sonuc r = e->bekle(yeni ? 2 : 8);
            if (r == EkranKaynagi::KOPTU) { e.reset(); Sleep(120); continue; }
            if (r == EkranKaynagi::YENI) { yeni = true; tekrar = 0; }
            Imlec im; float x, y; e->imlec(x, y, im.gorunur); im.x = uint16_t(std::min(std::max(x, 0.f), 1.f) * 65535); im.y = uint16_t(std::min(std::max(y, 0.f), 1.f) * 65535);
            uint64_t us = simdiUs(); bool gonder = false, anahtar = false; int hiz = 0;
            {
                std::lock_guard<std::mutex> l(k); v.imlec(im);
                bool an = v.anahtarIste() || anahtarZorla; anahtarZorla = an;
                // Ekran durunca birkaç kare daha yolla: kalite otursun. Sonra sus
                bool ist = yeni || an || (tekrar < 8 && us - son > 60000);
                if (ist && us - son > 14500 && v.kareIste(us)) { gonder = true; anahtar = an; anahtarZorla = false; hiz = v.hiz(); }
                if (us - olc > 1000000) { kareSn = float(kareSay) * 1e6f / float(us - olc); kareSay = 0; olc = us; if (us - sonGun > 10000000) { sonGun = us; char q[240]; snprintf(q, sizeof q, "%.0f kare/sn, %.1f Mbit, ag %.0f ms, sira %.0f ms, kayip %%%.1f, sikistirma %.1f ms, telefon %u MHz %u Mbit", kareSn, v.hiz() * 1e-6, v.gecikmeMs(), v.kuyrukMs(), v.kayip() * 100, sikMs, v.agBilgi() >> 16, v.agBilgi() & 0xffff); gunluk(q); } }
            }
            if (!gonder) continue;
            tekrar = yeni ? 0 : tekrar + 1; yeni = false; son = us; bool cik = false;
            if (!e->sikistir(anahtar, hiz, us, c, cik)) { gunluk("sikistirici yeniden aciliyor"); e.reset(); if (++bozuk >= 4) yazilim = true; continue; }
            uint64_t bit = simdiUs(); sikMs += (float(bit - us) / 1000 - sikMs) * .1f; if (c.empty()) continue;
            if (cik) c = kareDuzelt(c.data(), c.size());
            std::lock_guard<std::mutex> l(k); v.kare(c.data(), c.size(), cik, us, bit); kareSay++;
        }
        e.reset(); CoUninitialize();
    }
    bool anahtarZorla = false;
};

// ------------------------------------------------------------ pencere
static Sunucu *sv; static HFONT f1, f2;
static LRESULT CALLBACK pencereIs(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_APP + 1) {
        std::wstring ad, kod; { std::lock_guard<std::mutex> q(sv->k); if (sv->v.durum() != Verici::ONAY) return 0; ad = genis(sv->v.telefonAdi()); kod = genis(sv->v.kod()); }
        std::wstring s = L"\"" + ad + L"\" bilgisayar\u0131n\u0131n ekran\u0131n\u0131 g\u00f6rmek ve fareni kullanmak istiyor.\n\nTelefonda \u015fu kod yaz\u0131yor mu?\n\n" + kod + L"\n\nAyn\u0131 kodsa ve ba\u011flanan sensen Evet de. Bir daha sorulmaz.";
        int c = MessageBoxW(h, s.c_str(), L"Avu\u00e7", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2 | MB_TOPMOST | MB_SETFOREGROUND);
        std::lock_guard<std::mutex> q(sv->k); if (sv->v.durum() == Verici::ONAY && genis(sv->v.kod()) == kod) { if (c == IDYES) { sv->ay.izinli.insert(sv->v.telefonAnahtari()); sv->ay.yaz(); } sv->v.izin(c == IDYES); } return 0;
    }
    if (m == WM_TIMER) { InvalidateRect(h, nullptr, FALSE); return 0; }
    if (m == WM_COMMAND && (LOWORD(w) == 2 || LOWORD(w) == 3)) {
        PROCESS_INFORMATION pi{}; if (LOWORD(w) == 2) { std::wstring d = yerelKlasor(); if (kaynakYaz(102, d + L"\\Avuc-Deneme-Oyunu.exe")) oyunBaslat(L"\"" + d + L"\\Avuc-Deneme-Oyunu.exe\"", d, pi); }
        else { wchar_t f[MAX_PATH] = L""; OPENFILENAMEW a{}; a.lStructSize = sizeof a; a.hwndOwner = h; a.lpstrFilter = L"Oyun (*.exe)\0*.exe\0"; a.lpstrFile = f; a.nMaxFile = MAX_PATH; a.lpstrTitle = L"VR oyununu se\u00e7"; a.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR; if (!GetOpenFileNameW(&a)) return 0; std::wstring y = f; oyunBaslat(L"\"" + y + L"\"", y.substr(0, y.find_last_of(L'\\')), pi); }
        if (pi.hProcess) { CloseHandle(pi.hProcess); CloseHandle(pi.hThread); } return 0;
    }
    if (m == WM_COMMAND && LOWORD(w) == 4) {
        bool biz = xrBizimMi(); std::wstring j = biz ? L"" : xrHazirla(); wchar_t y[MAX_PATH]; GetModuleFileNameW(nullptr, y, MAX_PATH); std::wstring p = biz ? L"--xr-geri" : L"--xr-kaydet \"" + j + L"\""; SHELLEXECUTEINFOW s{}; s.cbSize = sizeof s; s.fMask = SEE_MASK_NOCLOSEPROCESS; s.hwnd = h; s.lpVerb = L"runas"; s.lpFile = y; s.lpParameters = p.c_str();
        if (ShellExecuteExW(&s) && s.hProcess) { WaitForSingleObject(s.hProcess, 20000); CloseHandle(s.hProcess); } SendDlgItemMessageW(h, 4, BM_SETCHECK, xrBizimMi() ? BST_CHECKED : BST_UNCHECKED, 0); return 0;
    }
    if (m == WM_CTLCOLORSTATIC) { SetBkMode(HDC(w), TRANSPARENT); SetTextColor(HDC(w), RGB(245, 239, 226)); static HBRUSH z = CreateSolidBrush(RGB(29, 42, 39)); return LRESULT(z); }
    if (m == WM_COMMAND && LOWORD(w) == 1) { if (MessageBoxW(h, L"\u0130zin verdi\u011fin telefonlar silinsin mi? Yeniden ba\u011flan\u0131nca tekrar sorulur.", L"Avu\u00e7", MB_YESNO) == IDYES) { std::lock_guard<std::mutex> q(sv->k); sv->ay.izinli.clear(); sv->ay.yaz(); sv->v.kapat(); } return 0; }
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_CTLCOLORBTN) return LRESULT(GetStockObject(NULL_BRUSH));
    if (m == WM_PAINT) {
        PAINTSTRUCT p; HDC d0 = BeginPaint(h, &p); RECT r; GetClientRect(h, &r); HDC d = CreateCompatibleDC(d0); HBITMAP b = CreateCompatibleBitmap(d0, r.right, r.bottom); SelectObject(d, b);
        HBRUSH z = CreateSolidBrush(RGB(29, 42, 39)); FillRect(d, &r, z); DeleteObject(z); SetBkMode(d, TRANSPARENT); int px = GetDeviceCaps(d0, LOGPIXELSX);
        std::wstring a, c; COLORREF renk = RGB(245, 239, 226);
        { std::lock_guard<std::mutex> q(sv->k); auto du = sv->v.durum();
          if (du == Verici::BAGLI) { a = sv->oyunda ? L"Oyunda: " + genis(sv->oyunAd) : L"Ba\u011fl\u0131: " + genis(sv->bagli); renk = RGB(242, 180, 92); wchar_t t[200]; swprintf(t, 200, L"%.0f kare/sn   %.1f Mbit   a\u011f %.0f ms", double(sv->kareSn), sv->v.hiz() * 1e-6, double(sv->v.gecikmeMs())); c = std::wstring(t) + L"\n" + genis(sv->ekranYazi); }
          else { a = L"Telefon bekleniyor"; c = L"Telefonda Avu\u00e7'u a\u00e7 ve Bilgisayar'\u0131 se\u00e7.\n\u0130kisi de ayn\u0131 kablosuz a\u011fda olmal\u0131. Bu pencereyi kapatma."; } }
        auto yz = [&](const std::wstring &s, HFONT f, COLORREF rr, int y) { SelectObject(d, f); SetTextColor(d, rr); RECT q{24 * px / 96, y * px / 96, r.right - 24 * px / 96, r.bottom}; DrawTextW(d, s.c_str(), int(s.size()), &q, DT_WORDBREAK | DT_NOPREFIX); };
        yz(a, f1, renk, 22); yz(c, f2, RGB(176, 190, 182), 66); BitBlt(d0, 0, 0, r.right, r.bottom, d, 0, 0, SRCCOPY); DeleteObject(b); DeleteDC(d); EndPaint(h, &p); return 0;
    }
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, m, w, l);
}

// Kendi kendini sınama: aynı bilgisayarda sahte telefon. Yalnızca 127.0.0.1 dinlenir, ağdan bağlanılamaz
static int sinama(int sn, const std::string &dosya) {
    Ayarlar a; a.k = kimlikUret(); Sunucu s(a); s.sina = true; if (!s.basla(true)) return 2;
    Soket t; if (!t.ac(0, true)) return 2; Adres hedef{htonl(INADDR_LOOPBACK), htons(uint16_t(KAPI))}; Alici al(kimlikUret(), "Sinama", [&](const uint8_t *p, size_t n) { t.yolla(p, n, hedef); });
    FILE *f = fopen(dosya.c_str(), "wb"); int kare = 0, anahtar = 0; size_t bayt = 0; al.kareGeldi = [&](Alici::Kare &&k) { kare++; anahtar += k.anahtar; bayt += k.v.size(); if (f) fwrite(k.v.data(), 1, k.v.size(), f); };
    std::atomic<bool> canli{true}; std::thread cizer([&] {        // ekranda hareket olsun
        HWND p = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP | WS_VISIBLE, 40, 40, 640, 360, nullptr, nullptr, nullptr, nullptr);
        for (int i = 0; canli; i++) { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); HDC d = GetDC(p); for (int j = 0; j < 16; j++) { RECT r{j * 40, 0, j * 40 + 40, 360}; HBRUSH z = CreateSolidBrush(RGB((i * 5 + j * 16) & 255, (i * 3) & 255, (j * 16) & 255)); FillRect(d, &r, z); DeleteObject(z); } ReleaseDC(p, d); GdiFlush(); Sleep(12); }
        DestroyWindow(p);
    });
    uint64_t b = simdiUs(); al.baglan(a.k.acik, b); uint8_t buf[2048]; int fare = 0; POINT son{-1, -1};
    while (simdiUs() - b < uint64_t(sn) * 1000000) {
        t.bekle(1); Adres k; int n; uint64_t us = simdiUs(); while ((n = t.al(buf, sizeof buf, k)) > 0) al.paket(buf, size_t(n), us); al.tik(us);
        double z = double(us - b) * 1e-6; Girdi g; g.var = true; g.x = uint16_t(32768 + 20000 * sin(z * 2)); g.y = uint16_t(32768 + 20000 * cos(z * 2)); al.girdi(g);
        POINT p; if (GetCursorPos(&p) && (p.x != son.x || p.y != son.y)) { fare++; son = p; }
    }
    canli = false; cizer.join(); al.kapat(); Sleep(50); s.bitir(); if (f) fclose(f);
    printf("SONUC kare %d anahtar %d bayt %d fare %d boyut %dx%d\n", kare, anahtar, int(bayt), fare, al.en(), al.boy()); return kare > sn ? 0 : 3;
}

// VR sınaması: gerçek bir OpenXR uygulaması açılır, sahte telefon başını çevirir; gelen her kare hangi baş yönüyle çizildiğini doğru söylemeli
static int sinamaXr(int sn, const std::string &dosya, const std::wstring &komut) {
    Ayarlar a; a.k = kimlikUret(); Sunucu s(a); s.sina = true; if (!s.basla(true)) return 2; Soket t; if (!t.ac(0, true)) return 2; Adres hedef{htonl(INADDR_LOOPBACK), htons(uint16_t(KAPI))}; Alici al(kimlikUret(), "Sinama", [&](const uint8_t *p, size_t n) { t.yolla(p, n, hedef); });
    FILE *f = fopen(dosya.c_str(), "wb"); int vr = 0, masa = 0, yanlis = 0; double yas = 0; std::map<uint32_t, std::pair<Poz, uint64_t>> pz; uint64_t us = simdiUs(), b = us, sonP = 0; uint32_t no = 0;
    al.kareGeldi = [&](Alici::Kare &&k) { if (!k.vr) { masa++; return; } auto i = pz.find(k.on.pozNo); if (i == pz.end()) { if (k.on.pozNo) yanlis++; return; } float d = 0; for (int j = 0; j < 4; j++) d += k.on.q[j] * i->second.first.bas[3 + j]; if (std::fabs(d) < .99999f || std::fabs(k.on.fov[0][0] - 1.1f) > .01f) yanlis++; vr++; yas += double(us - i->second.second) / 1000; if (f) fwrite(k.v.data(), 1, k.v.size(), f); };
    al.baglan(a.k.acik, b); uint8_t buf[2048]; PROCESS_INFORMATION pi{}; bool acildi = false;
    while ((us = simdiUs()) - b < uint64_t(sn) * 1000000) {
        t.bekle(1); Adres k; int n; while ((n = t.al(buf, sizeof buf, k)) > 0) al.paket(buf, size_t(n), us); al.tik(us);
        if (!acildi && us - b > 1500000) { acildi = true; if (!oyunBaslat(komut, L"", pi)) return 4; }
        if (us - sonP > 14000) { sonP = us; Poz p; p.no = ++no; double z = double(us - b) * 1e-6; float y = float(.5 * sin(z * 1.5)); p.bas[0] = float(.1 * sin(z)); p.bas[1] = 1.5f; p.bas[4] = sinf(y / 2); p.bas[6] = cosf(y / 2); for (auto &g : p.fov) for (float &x : g) x = 1.1f; for (int h = 0; h < 2; h++) { auto &e = p.el[h]; e.var = true; e.tutus[0] = e.isaret[0] = h ? .2f : -.2f; e.tutus[1] = e.isaret[1] = 1.3f; e.tutus[2] = e.isaret[2] = -.5f; e.tutus[6] = e.isaret[6] = 1; e.tetik = sin(z * 3) > 0; } pz[no] = {p, us}; if (pz.size() > 600) pz.erase(pz.begin()); al.pozYolla(p); }
    }
    if (pi.hProcess) { TerminateProcess(pi.hProcess, 0); CloseHandle(pi.hProcess); } al.kapat(); Sleep(50); s.bitir(); if (f) fclose(f);
    printf("SONUC vr kare %d, masaustu %d, yanlis poz %d, poz->kare gecikmesi ort %.0f ms\n", vr, masa, yanlis, vr ? yas / vr : 0); return vr > sn * 3 && !yanlis ? 0 : 3;
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR, int) {
    if (HMODULE u = GetModuleHandleW(L"user32.dll")) { typedef BOOL(WINAPI * F)(HANDLE); if (F f = reinterpret_cast<F>(reinterpret_cast<void *>(GetProcAddress(u, "SetProcessDpiAwarenessContext")))) f(HANDLE(-4)); else SetProcessDPIAware(); }
    wchar_t y[MAX_PATH]; GetModuleFileNameW(nullptr, y, MAX_PATH); gYol = y; gYol = gYol.substr(0, gYol.find_last_of(L'\\') + 1) + L"avuc_gunluk.txt"; if (FILE *f = _wfopen(gYol.c_str(), L"wb")) fclose(f);
    int n; LPWSTR *a = CommandLineToArgvW(GetCommandLineW(), &n);
    if (n >= 4 && std::wstring(a[1]) == L"--sina") { AttachConsole(ATTACH_PARENT_PROCESS); return sinama(_wtoi(a[2]), dar(a[3])); }
    if (n >= 3 && std::wstring(a[1]) == L"--xr-kaydet") return xrKaydet(a[2]);
    if (n >= 2 && std::wstring(a[1]) == L"--xr-geri") return xrKaydet(L"");
    if (n >= 5 && std::wstring(a[1]) == L"--sina-xr") { AttachConsole(ATTACH_PARENT_PROCESS); return sinamaXr(_wtoi(a[2]), dar(a[3]), a[4]); }
    CreateMutexW(nullptr, TRUE, L"AvucBilgisayar"); if (GetLastError() == ERROR_ALREADY_EXISTS) { MessageBoxW(nullptr, L"Avu\u00e7 zaten a\u00e7\u0131k.", L"Avu\u00e7", MB_OK); return 0; }
    gunluk("Avuc Bilgisayar 0.11"); Ayarlar ay; ay.oku(); Sunucu s(ay); sv = &s; HDC d = GetDC(nullptr); int px = GetDeviceCaps(d, LOGPIXELSX); ReleaseDC(nullptr, d);
    f1 = CreateFontW(-24 * px / 96, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI"); f2 = CreateFontW(-15 * px / 96, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    WNDCLASSW wc{}; wc.lpfnWndProc = pencereIs; wc.hInstance = hi; wc.lpszClassName = L"Avuc"; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION); RegisterClassW(&wc);
    HWND h = CreateWindowW(L"Avuc", L"Avu\u00e7 Bilgisayar", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, CW_USEDEFAULT, CW_USEDEFAULT, 500 * px / 96, 330 * px / 96, nullptr, nullptr, hi, nullptr);
    auto dg = [&](const wchar_t *y, int no, int x, int yy, int en, DWORD st) { HWND b = CreateWindowW(L"BUTTON", y, WS_CHILD | WS_VISIBLE | st, x * px / 96, yy * px / 96, en * px / 96, 30 * px / 96, h, HMENU(INT_PTR(no)), hi, nullptr); if (st) { if (HMODULE u = LoadLibraryW(L"uxtheme.dll")) { typedef HRESULT(WINAPI * F)(HWND, LPCWSTR, LPCWSTR); if (F f = reinterpret_cast<F>(reinterpret_cast<void *>(GetProcAddress(u, "SetWindowTheme")))) f(b, L"", L""); } } SendMessageW(b, WM_SETFONT, WPARAM(f2), TRUE); };
    dg(L"VR denemesi", 2, 24, 160, 140, 0); dg(L"VR oyunu a\u00e7...", 3, 176, 160, 150, 0); dg(L"B\u00fct\u00fcn OpenXR oyunlar\u0131 Avu\u00e7'u kullans\u0131n", 4, 24, 200, 420, BS_CHECKBOX); dg(L"\u0130zinli telefonlar\u0131 unut", 1, 24, 240, 190, 0);
    SendDlgItemMessageW(h, 4, BM_SETCHECK, xrBizimMi() ? BST_CHECKED : BST_UNCHECKED, 0);
    s.pencere = h; if (!s.basla(false)) { MessageBoxW(h, L"A\u011f a\u00e7\u0131lamad\u0131.", L"Avu\u00e7", MB_OK); return 1; }
    ShowWindow(h, SW_SHOW); SetTimer(h, 1, 500, nullptr); MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
    s.bitir(); return 0;
}
