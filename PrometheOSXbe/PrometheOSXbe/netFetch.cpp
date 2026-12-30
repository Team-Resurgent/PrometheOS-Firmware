#include "netFetch.h"
#include "context.h"
#include "network.h"

namespace {
const DWORD dnsTimeoutMs = 4000;
const DWORD connectTimeoutMs = 8000;
const DWORD idleTimeoutMs = 8000;
const DWORD totalTimeoutMs = 40000;

// 1 ready, 0 timeout or cancel, -1 error
int waitSocket(SOCKET s, bool forWrite, DWORD timeoutMs, volatile bool* cancel) {
    DWORD start = GetTickCount();
    for (;;) {
        fd_set set;
        FD_ZERO(&set);
        FD_SET(s, &set);
        timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = 250 * 1000;
        int r = forWrite ? select(0, NULL, &set, NULL, &tv) : select(0, &set, NULL, NULL, &tv);
        if (r > 0)
            return 1;
        if (r < 0)
            return -1;
        if (cancel && *cancel)
            return 0;
        if (GetTickCount() - start >= timeoutMs)
            return 0;
    }
}
} // namespace

const char* netFetch::sWhyNot = "";

bool netFetch::networkUsable() {
    if ((XNetGetEthernetLinkStatus() & XNET_ETHERNET_LINK_ACTIVE) == 0) {
        sWhyNot = "no ethernet link";
        return false;
    }
    if (!context::getNetworkInitialized()) {
        sWhyNot = "network not started (open the main menu)";
        return false;
    }
    if (!network::isReady()) {
        sWhyNot = "waiting for DHCP";
        return false;
    }
    sWhyNot = "";
    return true;
}

bool netFetch::resolve(const char* host, uint32_t& addr) {
    WSAEVENT ev = WSACreateEvent();
    XNDNS* dns = NULL;
    if (XNetDnsLookup(host, ev, &dns) != 0 || dns == NULL) {
        WSACloseEvent(ev);
        return false;
    }
    WaitForSingleObject(ev, dnsTimeoutMs);
    bool ok = dns->iStatus == 0 && dns->cina > 0;
    if (ok)
        addr = dns->aina[0].s_addr;
    XNetDnsRelease(dns);
    WSACloseEvent(ev);
    return ok;
}

bool netFetch::httpGet(const char* host, const char* path, char* buf, uint32_t cap, uint32_t* body, uint32_t* bodyLen,
    volatile bool* cancel) {
    uint32_t addr = 0;
    if (!resolve(host, addr))
        return false;
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET)
        return false;
    bool ok = false;
    do {
        u_long nonBlocking = 1;
        if (ioctlsocket(s, FIONBIO, &nonBlocking) != 0)
            break;
        sockaddr_in to;
        memset(&to, 0, sizeof(to));
        to.sin_family = AF_INET;
        to.sin_port = htons(80);
        to.sin_addr.s_addr = addr;
        if (connect(s, (sockaddr*)&to, sizeof(to)) != 0 && WSAGetLastError() != WSAEWOULDBLOCK)
            break;
        if (waitSocket(s, true, connectTimeoutMs, cancel) != 1)
            break;

        char req[320];
        int rn = snprintf(req, sizeof(req) - 1,
            "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: PrometheOS\r\nAccept: */*\r\nConnection: close\r\n\r\n", path, host);
        if (rn <= 0)
            break;
        int sent = 0;
        while (sent < rn) {
            int n = send(s, req + sent, rn - sent, 0);
            if (n > 0) {
                sent += n;
                continue;
            }
            if (n < 0 && WSAGetLastError() == WSAEWOULDBLOCK && waitSocket(s, true, idleTimeoutMs, cancel) == 1)
                continue;
            break;
        }
        if (sent != rn)
            break;

        uint32_t len = 0;
        DWORD start = GetTickCount();
        bool closed = false;
        while (len < cap - 1) {
            if (waitSocket(s, false, idleTimeoutMs, cancel) != 1)
                break;
            int n = recv(s, buf + len, (int)(cap - 1 - len), 0);
            if (n > 0) {
                len += (uint32_t)n;
            } else if (n == 0) {
                closed = true;
                break;
            } else if (WSAGetLastError() != WSAEWOULDBLOCK) {
                break;
            }
            if (GetTickCount() - start > totalTimeoutMs)
                break;
        }
        buf[len] = 0;
        if (!closed)
            break; // incomplete
        if (len < 12 || memcmp(buf, "HTTP/1.", 7) != 0 || memcmp(buf + 9, "200", 3) != 0)
            break;
        char* split = strstr(buf, "\r\n\r\n");
        if (!split)
            break;
        *body = (uint32_t)(split + 4 - buf);
        *bodyLen = len - *body;
        ok = true;
    } while (false);
    closesocket(s);
    return ok;
}
