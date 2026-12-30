#pragma once
// SNTP (RFC 4330) packets
#include <stdint.h>
#include <string.h>

namespace ntpProto {
const uint32_t packetSize = 48;
const uint64_t ntpToUnixSeconds = 2208988800ULL; // 1900-01-01 -> 1970-01-01

enum ParseResult { ParseOk = 0, ParseShort, ParseMode, ParseUnsynchronized, ParseOriginate, ParseNoTime };

inline void put32(uint8_t* p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}
inline uint32_t get32(const uint8_t* p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

// The server echoes the cookie, which rejects unrelated replies
inline void buildRequest(uint8_t* pkt, uint32_t cookieHi, uint32_t cookieLo) {
    memset(pkt, 0, packetSize);
    pkt[0] = 0x23;
    put32(pkt + 40, cookieHi);
    put32(pkt + 44, cookieLo);
}

// unixMs: server transmit time, ms since 1970
inline ParseResult parseReply(
    const uint8_t* pkt, uint32_t len, uint32_t cookieHi, uint32_t cookieLo, uint64_t* unixMs) {
    if (len < packetSize)
        return ParseShort;
    if ((pkt[0] & 7) != 4) // server mode
        return ParseMode;
    if ((pkt[0] >> 6) == 3 || pkt[1] == 0 || pkt[1] > 15) // unsynchronized, kiss-o'-death or bad stratum
        return ParseUnsynchronized;
    if (get32(pkt + 24) != cookieHi || get32(pkt + 28) != cookieLo)
        return ParseOriginate;
    uint32_t secs = get32(pkt + 40), frac = get32(pkt + 44);
    if (secs == 0)
        return ParseNoTime;
    uint64_t ntpSecs = secs;
    if (!(secs & 0x80000000u)) // era 1 (after 2036)
        ntpSecs += 1ULL << 32;
    if (ntpSecs < ntpToUnixSeconds)
        return ParseNoTime;
    *unixMs = (ntpSecs - ntpToUnixSeconds) * 1000ULL + (((uint64_t)frac * 1000ULL) >> 32);
    return ParseOk;
}

// 2024 to 2100
const uint64_t minAcceptedUnixMs = 1704067200000ULL;
const uint64_t maxAcceptedUnixMs = 4102444800000ULL;
inline bool plausible(uint64_t unixMs) {
    return unixMs >= minAcceptedUnixMs && unixMs < maxAcceptedUnixMs;
}
} // namespace ntpProto
