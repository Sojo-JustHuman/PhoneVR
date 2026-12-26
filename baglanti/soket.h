// UDP soketi ve saat: Windows ve Android/Linux için aynı arayüz.
#pragma once
#include <chrono>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
typedef SOCKET soket_t; typedef int adres_boy;
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int soket_t; typedef socklen_t adres_boy;
#endif
namespace ag {
inline uint64_t simdiUs() { return uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()); }
struct Adres { uint32_t ip = 0; uint16_t kapi = 0; bool operator==(const Adres &o) const { return ip == o.ip && kapi == o.kapi; } };   // ağ bayt sırasında
inline std::string yazi(Adres a) { char b[40]; const uint8_t *p = reinterpret_cast<const uint8_t *>(&a.ip); snprintf(b, sizeof b, "%d.%d.%d.%d", p[0], p[1], p[2], p[3]); return b; }
class Soket {
  public:
    ~Soket() { kapat(); }
    bool ac(int kapi, bool yalnizKendim = false) {
#ifdef _WIN32
        WSADATA w; WSAStartup(MAKEWORD(2, 2), &w);
        s_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP); if (s_ == INVALID_SOCKET) return false;
        u_long bir = 1; ioctlsocket(s_, FIONBIO, &bir); DWORD d = 0, b = 0; WSAIoctl(s_, _WSAIOW(IOC_VENDOR, 12), &d, sizeof d, nullptr, 0, &b, nullptr, nullptr);   // karşı taraf yoksa hata üretme
#else
        s_ = socket(AF_INET, SOCK_DGRAM, 0); if (s_ < 0) return false;
        fcntl(s_, F_SETFL, fcntl(s_, F_GETFL) | O_NONBLOCK);
#endif
        acik_ = true; int e = 1; setsockopt(s_, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char *>(&e), sizeof e);
        int al = 1 << 20; setsockopt(s_, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char *>(&al), sizeof al);
        sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(uint16_t(kapi)); a.sin_addr.s_addr = yalnizKendim ? htonl(INADDR_LOOPBACK) : INADDR_ANY;
        if (bind(s_, reinterpret_cast<sockaddr *>(&a), sizeof a) != 0) { kapat(); return false; }
        return true;
    }
    void kapat() {
        if (!acik_) return;
#ifdef _WIN32
        closesocket(s_);
#else
        ::close(s_);
#endif
        acik_ = false;
    }
    bool bekle(int ms) {
#ifdef _WIN32
        fd_set r; FD_ZERO(&r); FD_SET(s_, &r); timeval t{0, ms * 1000}; return select(0, &r, nullptr, nullptr, &t) > 0;
#else
        pollfd p{s_, POLLIN, 0}; return poll(&p, 1, ms) > 0;
#endif
    }
    int al(uint8_t *b, size_t n, Adres &k) {
        sockaddr_in a{}; adres_boy l = sizeof a; int r = int(recvfrom(s_, reinterpret_cast<char *>(b), int(n), 0, reinterpret_cast<sockaddr *>(&a), &l));
        if (r > 0) { k.ip = a.sin_addr.s_addr; k.kapi = a.sin_port; }
        return r;
    }
    void yolla(const uint8_t *b, size_t n, Adres k) {
        sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = k.kapi; a.sin_addr.s_addr = k.ip;
        sendto(s_, reinterpret_cast<const char *>(b), int(n), 0, reinterpret_cast<sockaddr *>(&a), sizeof a);
    }
  private:
    soket_t s_{}; bool acik_ = false;
};
// Bağlı olunan her ağın "herkese" adresi (sanal ağ kartları varken tek yayın yanlış karta gidebilir)
inline std::vector<uint32_t> yayinAdresleri() {
    std::vector<uint32_t> o{0xffffffffu};
#ifdef _WIN32
    ULONG n = 0; GetAdaptersInfo(nullptr, &n); std::vector<uint8_t> b(n + 1024); n = ULONG(b.size());
    if (GetAdaptersInfo(reinterpret_cast<IP_ADAPTER_INFO *>(b.data()), &n) == NO_ERROR)
        for (auto *a = reinterpret_cast<IP_ADAPTER_INFO *>(b.data()); a; a = a->Next) for (auto *i = &a->IpAddressList; i; i = i->Next) { uint32_t ip = inet_addr(i->IpAddress.String), m = inet_addr(i->IpMask.String); if (ip && m) o.push_back(ip | ~m); }
#else
    ifaddrs *l = nullptr; if (!getifaddrs(&l)) { for (ifaddrs *i = l; i; i = i->ifa_next) if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && (i->ifa_flags & IFF_BROADCAST) && i->ifa_broadaddr) o.push_back(reinterpret_cast<sockaddr_in *>(i->ifa_broadaddr)->sin_addr.s_addr); freeifaddrs(l); }
#endif
    return o;
}
}
