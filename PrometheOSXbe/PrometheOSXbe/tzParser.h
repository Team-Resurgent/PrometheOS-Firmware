#pragma once
// Converts an IANA tzdata.zi zone to the EEPROM time zone format, which holds one yearly daylight saving rule
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace tz {

struct Zone {
    bool ok;            // zone found
    bool hasDst;        // observes DST
    bool dstFits;       // the rule fits the EEPROM
    int32_t biasMin;    // UTC = local + bias, positive west
    int32_t stdBiasMin; // always 0
    int32_t dltBiasMin; // -save (e.g. -60)
    char stdName[5];    // EEPROM keeps 4 characters
    char dltName[5];
    uint8_t stdDate[4]; // month, week (5 = last), weekday (0 = Sunday), hour
    uint8_t dltDate[4]; // same, start of daylight time
};

namespace detail {
inline bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r'; }
inline bool isDigit(char c) { return c >= '0' && c <= '9'; }

struct Line {
    const char* p;
    size_t n;
};

// A line of text split in space separated fields.
struct Fields {
    const char* f[12];
    size_t len[12];
    int count;
};
inline void split(Line l, Fields& out) {
    out.count = 0;
    size_t i = 0;
    while (i < l.n && out.count < 12) {
        while (i < l.n && isSpace(l.p[i])) i++;
        if (i >= l.n) break;
        size_t s = i;
        while (i < l.n && !isSpace(l.p[i])) i++;
        out.f[out.count] = l.p + s;
        out.len[out.count] = i - s;
        out.count++;
    }
}
inline bool eq(const char* a, size_t an, const char* b) {
    size_t bn = strlen(b);
    return an == bn && memcmp(a, b, an) == 0;
}
// Next line starting at *pos; false at the end.
inline bool nextLine(const char* d, size_t len, size_t* pos, Line* l) {
    if (*pos >= len) return false;
    size_t s = *pos, e = s;
    while (e < len && d[e] != '\n') e++;
    l->p = d + s;
    l->n = e - s;
    *pos = e < len ? e + 1 : e;
    return true;
}

// "[-]h[:mm[:ss]]" -> seconds. suffix gets the trailing w/s/u/g/z letter (0 if none).
inline bool parseHms(const char* s, size_t n, int32_t* secs, char* suffix) {
    size_t i = 0;
    int sign = 1;
    *suffix = 0;
    if (i < n && s[i] == '-') { sign = -1; i++; }
    if (i >= n || !isDigit(s[i])) return false;
    int32_t v[3] = {0, 0, 0};
    int k = 0;
    while (i < n && k < 3) {
        int32_t x = 0;
        if (i >= n || !isDigit(s[i])) return false;
        while (i < n && isDigit(s[i])) { x = x * 10 + (s[i] - '0'); i++; }
        v[k++] = x;
        if (i < n && s[i] == ':') i++; else break;
    }
    if (i < n) { *suffix = s[i]; i++; }
    if (i != n) return false;
    *secs = sign * (v[0] * 3600 + v[1] * 60 + v[2]);
    return true;
}

// Index of the entry of names[] that the (case-insensitive) text s[0..n) abbreviates or spells out; -1 if none.
inline int matchName(const char* s, size_t n, const char* const* names, int count) {
    for (int m = 0; m < count; m++) {
        size_t l = strlen(names[m]);
        if (n <= l && n > 0) {
            bool ok = true;
            for (size_t i = 0; i < n; i++) {
                char a = s[i], b = names[m][i];
                if (a >= 'A' && a <= 'Z') a += 32;
                if (b >= 'A' && b <= 'Z') b += 32;
                if (a != b) { ok = false; break; }
            }
            if (ok) return m;
        }
    }
    return -1;
}
inline int monthFrom(const char* s, size_t n) {
    static const char* const names[12] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
    return matchName(s, n, names, 12) + 1; // 1-12, 0 if none
}
// 0 = Sunday .. 6 = Saturday; -1 if no match
inline int weekdayFrom(const char* s, size_t n) {
    static const char* const names[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    return matchName(s, n, names, 7);
}

// "lastSu", "Su>=8" -> week 1-5 and weekday. Anything else (a fixed day, "<=") does not fit the EEPROM.
inline bool parseOn(const char* s, size_t n, int month, int* week, int* wday) {
    static const int dim[13] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (n > 4 && memcmp(s, "last", 4) == 0) {
        int d = weekdayFrom(s + 4, n - 4);
        if (d < 0) return false;
        *week = 5; *wday = d;
        return true;
    }
    size_t g = 0;
    while (g + 1 < n && !(s[g] == '>' && s[g + 1] == '=')) g++;
    if (g + 1 >= n) return false;
    int d = weekdayFrom(s, g);
    if (d < 0) return false;
    int day = 0;
    for (size_t i = g + 2; i < n; i++) {
        if (!isDigit(s[i])) return false;
        day = day * 10 + (s[i] - '0');
    }
    if (day == 1 || day == 8 || day == 15 || day == 22) { *week = (day - 1) / 7 + 1; *wday = d; return true; }
    if (month >= 1 && month <= 12 && day == dim[month] - 6) { *week = 5; *wday = d; return true; } // the last seven days = "last"
    return false;
}

inline int32_t floorDiv(int32_t a, int32_t b) { int32_t q = a / b; return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q; }
inline int32_t roundMin(int32_t secs) { return secs >= 0 ? (secs + 30) / 60 : -((-secs + 30) / 60); }

// Short numeric abbreviation ("+0530" -> "+530", "-03" -> "-3") for the 4-character EEPROM name.
inline void shortNumeric(const char* s, size_t n, char* out) {
    size_t o = 0;
    if (n == 0) { out[0] = 0; return; }
    out[o++] = s[0];
    size_t i = 1;
    while (i + 1 < n && s[i] == '0') i++; // leading zero of the hours
    while (i < n && o < 4) out[o++] = s[i++];
    out[o] = 0;
}

// Builds one name from FORMAT ("CE%sT", "GMT/BST", "-03/-02", "+0530", "%z") for standard or daylight time.
inline void makeName(const char* fmt, size_t fn, bool daylight, char letter, char* out, int32_t offsetMin) {
    char tmp[32];
    size_t t = 0;
    const char* slash = (const char*)memchr(fmt, '/', fn);
    const char* s = fmt;
    size_t n = fn;
    if (slash) {
        if (daylight) { s = slash + 1; n = fn - (size_t)(slash + 1 - fmt); }
        else n = (size_t)(slash - fmt);
    }
    for (size_t i = 0; i < n && t < sizeof(tmp) - 4; i++) {
        if (s[i] == '%' && i + 1 < n && s[i + 1] == 's') { if (letter && letter != '-') tmp[t++] = letter; i++; }
        else if (s[i] == '%' && i + 1 < n && s[i + 1] == 'z') {
            int32_t m = offsetMin < 0 ? -offsetMin : offsetMin;
            tmp[t++] = offsetMin < 0 ? '-' : '+';
            if (m / 60 >= 10) tmp[t++] = (char)('0' + m / 600);
            tmp[t++] = (char)('0' + (m / 60) % 10);
            if (m % 60) { tmp[t++] = (char)('0' + (m % 60) / 10); tmp[t++] = (char)('0' + (m % 60) % 10); }
            i++;
        } else tmp[t++] = s[i];
    }
    tmp[t] = 0;
    if (tmp[0] == '+' || tmp[0] == '-') shortNumeric(tmp, t, out);
    else { size_t k = 0; while (k < 4 && tmp[k]) { out[k] = tmp[k]; k++; } out[k] = 0; }
}

struct Rule {
    bool found;
    int month, week, wday;
    int32_t atSecs, saveSecs;
    char atSuffix, letter;
    bool fits;
};

// Reads one R line (fields already split): R NAME FROM TO - IN ON AT SAVE LETTER
inline bool readRule(const Fields& f, Rule* r) {
    if (f.count < 10) return false;
    r->month = monthFrom(f.f[5], f.len[5]);
    r->fits = r->month != 0 && parseOn(f.f[6], f.len[6], r->month, &r->week, &r->wday);
    if (!parseHms(f.f[7], f.len[7], &r->atSecs, &r->atSuffix)) return false;
    char sfx2;
    if (!parseHms(f.f[8], f.len[8], &r->saveSecs, &sfx2)) return false;
    r->letter = f.f[9][0];
    r->found = true;
    return true;
}
} // namespace detail

// Collects the starts of the Z and L lines (zone and link names) into offsets[]; returns how many. Names are the 2nd field of a Z line and the
// 3rd of an L line (see zoneName).
inline int listZones(const char* d, size_t len, uint32_t* offsets, int max) {
    size_t pos = 0;
    detail::Line l;
    int n = 0;
    while (detail::nextLine(d, len, &pos, &l)) {
        if (l.n > 2 && (l.p[0] == 'Z' || l.p[0] == 'L') && l.p[1] == ' ' && n < max) offsets[n++] = (uint32_t)(l.p - d);
    }
    return n;
}
// The zone's name at an offset from listZones, NUL terminated into out.
inline void zoneName(const char* d, size_t len, uint32_t off, char* out, size_t outSize) {
    detail::Line l = {d + off, 0};
    while (off + l.n < len && d[off + l.n] != '\n') l.n++;
    detail::Fields f;
    detail::split(l, f);
    int idx = d[off] == 'Z' ? 1 : 2;
    out[0] = 0;
    if (f.count > idx) {
        size_t n = f.len[idx] < outSize - 1 ? f.len[idx] : outSize - 1;
        memcpy(out, f.f[idx], n);
        out[n] = 0;
    }
}

// Derives the EEPROM values for a zone name (a Z name, or a link to one).
inline Zone resolve(const char* d, size_t len, const char* name) {
    using namespace detail;
    Zone z;
    memset(&z, 0, sizeof(z));
    char target[64];
    strncpy(target, name, sizeof(target) - 1);
    target[sizeof(target) - 1] = 0;

    // follow links (at most a few hops)
    for (int hop = 0; hop < 4; hop++) {
        size_t pos = 0;
        Line l;
        bool linked = false;
        size_t tl = strlen(target);
        while (nextLine(d, len, &pos, &l)) {
            if (l.n > 2 && l.p[0] == 'L' && l.p[1] == ' ') {
                Fields f;
                split(l, f);
                if (f.count >= 3 && f.len[2] == tl && memcmp(f.f[2], target, tl) == 0) {
                    size_t n = f.len[1] < sizeof(target) - 1 ? f.len[1] : sizeof(target) - 1;
                    memcpy(target, f.f[1], n);
                    target[n] = 0;
                    linked = true;
                    break;
                }
            }
        }
        if (!linked) break;
    }

    // the last era line of the zone
    size_t pos = 0;
    Line l;
    bool inZone = false, have = false;
    Fields era;
    size_t tl = strlen(target);
    while (nextLine(d, len, &pos, &l)) {
        if (l.n == 0) continue;
        if (l.p[0] == 'Z' && l.n > 2 && l.p[1] == ' ') {
            Fields f;
            split(l, f);
            inZone = f.count >= 5 && f.len[1] == tl && memcmp(f.f[1], target, tl) == 0;
            if (inZone) { have = true; split(l, era); /* fields 2.. */ }
        } else if (inZone && (isDigit(l.p[0]) || l.p[0] == '-')) {
            Fields f;
            split(l, f);
            // continuation: STDOFF RULES FORMAT [UNTIL...] -> shift so f[2..4] line up with a Z line
            era.count = 0;
            era.f[0] = era.f[1] = "";
            era.len[0] = era.len[1] = 0;
            for (int i = 0; i < f.count && i + 2 < 12; i++) { era.f[i + 2] = f.f[i]; era.len[i + 2] = f.len[i]; }
            era.count = f.count + 2;
        } else if (inZone) {
            break; // next R / L / comment line: the zone ended
        }
    }
    if (!have || era.count < 5) return z;

    int32_t stdSecs;
    char sfx;
    if (!parseHms(era.f[2], era.len[2], &stdSecs, &sfx)) return z;
    const char* rules = era.f[3];
    size_t rn = era.len[3];
    const char* fmt = era.f[4];
    size_t fn = era.len[4];

    z.ok = true;
    z.dstFits = true;
    int32_t stdMin = roundMin(stdSecs);
    z.biasMin = -stdMin;
    makeName(fmt, fn, false, '-', z.stdName, stdMin);
    z.dltName[0] = 0;

    if (rn == 1 && rules[0] == '-') return z; // no DST

    int32_t fixedSave;
    char sfx3;
    if (isDigit(rules[0]) && parseHms(rules, rn, &fixedSave, &sfx3)) {
        // a fixed extra offset all year: just fold it into the bias
        z.biasMin = -(stdMin + roundMin(fixedSave));
        makeName(fmt, fn, fixedSave != 0, '-', z.stdName, stdMin + roundMin(fixedSave));
        return z;
    }

    // named rule set: the two open-ended ("max") rules of the current era
    Rule start = {}, end = {};
    int open = 0;
    pos = 0;
    while (nextLine(d, len, &pos, &l)) {
        if (l.n > 2 && l.p[0] == 'R' && l.p[1] == ' ') {
            Fields f;
            split(l, f);
            if (f.count >= 10 && f.len[1] == rn && memcmp(f.f[1], rules, rn) == 0 && eq(f.f[3], f.len[3], "ma")) {
                Rule r = {};
                if (!readRule(f, &r)) { z.dstFits = false; continue; }
                open++;
                if (r.saveSecs != 0) start = r; else end = r;
            }
        }
    }
    if (open == 0) return z; // the rules ended: standard time only
    z.hasDst = true;
    if (open != 2 || !start.found || !end.found || !start.fits || !end.fits) {
        z.dstFits = false;
        return z;
    }
    int32_t saveMin = roundMin(start.saveSecs);
    z.dltBiasMin = -saveMin;
    makeName(fmt, fn, true, start.letter, z.dltName, stdMin + saveMin);
    makeName(fmt, fn, false, end.letter, z.stdName, stdMin);

    // wall-clock hour of each change as the clock reads just BEFORE it
    int32_t startWall = start.atSecs, endWall = end.atSecs;
    if (start.atSuffix == 'u' || start.atSuffix == 'g' || start.atSuffix == 'z') startWall += stdSecs;
    if (end.atSuffix == 's') endWall += start.saveSecs;
    else if (end.atSuffix == 'u' || end.atSuffix == 'g' || end.atSuffix == 'z') endWall += stdSecs + start.saveSecs;
    // EEPROM hours are 0-23: shift the weekday when a change crosses midnight
    using detail::floorDiv;
    int32_t sh = floorDiv(startWall, 3600), eh = floorDiv(endWall, 3600);
    int32_t sd = floorDiv(sh, 24), ed = floorDiv(eh, 24);
    sh -= sd * 24;
    eh -= ed * 24;
    int sw = (((start.wday + sd) % 7) + 7) % 7, ew = (((end.wday + ed) % 7) + 7) % 7;

    z.dltDate[0] = (uint8_t)start.month; z.dltDate[1] = (uint8_t)start.week; z.dltDate[2] = (uint8_t)sw; z.dltDate[3] = (uint8_t)sh;
    z.stdDate[0] = (uint8_t)end.month;   z.stdDate[1] = (uint8_t)end.week;   z.stdDate[2] = (uint8_t)ew;  z.stdDate[3] = (uint8_t)eh;
    return z;
}

// ---- time arithmetic on a resolved zone (used for the on-screen preview) ----
namespace detail {
inline int64_t daysFromCivil(int64_t y, int m, int d) { // days since 1970-01-01
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const int64_t yoe = y - era * 400;
    const int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
inline void civilFromDays(int64_t z, int* y, int* m, int* d) {
    z += 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const int64_t doe = z - era * 146097;
    const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int64_t mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1);
    *m = (int)(mp < 10 ? mp + 3 : mp - 9);
    *y = (int)(yoe + era * 400 + (*m <= 2));
}
// day of month of the week-th (5 = last) weekday wd (0 = Sunday) of the month
inline int nthWeekday(int y, int m, int week, int wd) {
    const int64_t first = daysFromCivil(y, m, 1);
    const int firstWd = (int)(((first % 7) + 11) % 7); // 1970-01-01 was a Thursday (4)
    int day = 1 + ((wd - firstWd + 7) % 7) + 7 * (week - 1);
    int ny = y, nm = m + 1;
    if (nm == 13) { nm = 1; ny++; }
    const int dim = (int)(daysFromCivil(ny, nm, 1) - first);
    while (day > dim) day -= 7; // week 5 that does not exist: the last one
    return day;
}
} // namespace detail

// "2027-03-14 09:05:00" for a Unix time (already shifted to the wanted offset)
inline void formatUnix(int64_t t, char* out, size_t n) {
    const int64_t days = t >= 0 ? t / 86400 : -((-t + 86399) / 86400);
    const int sod = (int)(t - days * 86400);
    int y, m, d;
    detail::civilFromDays(days, &y, &m, &d);
    snprintf(out, n, "%04d-%02d-%02d %02d:%02d:%02d", y, m, d, sod / 3600, (sod / 60) % 60, sod % 60);
}

// Offset from UTC in minutes (east positive) of a resolved zone at a Unix time
inline int32_t offsetAt(const Zone& z, int64_t unixSec) {
    const int32_t stdOff = -z.biasMin;
    if (!z.hasDst || !z.dstFits)
        return stdOff;
    int y, m, d;
    detail::civilFromDays((unixSec + (int64_t)stdOff * 60) >= 0 ? (unixSec + (int64_t)stdOff * 60) / 86400 : -(((-(unixSec + (int64_t)stdOff * 60)) + 86399) / 86400), &y, &m, &d);
    const int64_t startUtc = detail::daysFromCivil(y, z.dltDate[0], detail::nthWeekday(y, z.dltDate[0], z.dltDate[1], z.dltDate[2])) * 86400 + z.dltDate[3] * 3600 + (int64_t)z.biasMin * 60;
    const int64_t endUtc = detail::daysFromCivil(y, z.stdDate[0], detail::nthWeekday(y, z.stdDate[0], z.stdDate[1], z.stdDate[2])) * 86400 + z.stdDate[3] * 3600 + (int64_t)(z.biasMin + z.dltBiasMin) * 60;
    const bool inDst = startUtc < endUtc ? (unixSec >= startUtc && unixSec < endUtc) : !(unixSec >= endUtc && unixSec < startUtc);
    return inDst ? -(z.biasMin + z.dltBiasMin) : stdOff;
}

} // namespace tz
