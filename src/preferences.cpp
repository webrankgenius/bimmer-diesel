// SPDX-License-Identifier: MPL-2.0
#include "reader.hpp"
#include <stdio.h>
#include <string.h>

namespace diesel {
static const char *spaces(const char *p) {
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') ++p;
    return p;
}

static int readNumber(const char *json, const char *key, int maximum) {
    if (!json) return -1;
    const char *p = strstr(json, key);
    if (!p) return -1;
    p = spaces(p + strlen(key));
    if (*p != ':') return -1;
    p = spaces(p + 1);
    if (*p < '0' || *p > '9') return -1;
    int value = 0;
    while (*p >= '0' && *p <= '9') {
        value = value * 10 + (*p++ - '0');
        if (value > maximum) return -1;
    }
    p = spaces(p);
    return (*p == ',' || *p == '}') ? value : -1;
}

int readCylinderCount(const char *json) {
    const int count = readNumber(json,"\"numberOfCylinders\"",16);
    return count < 0 ? 0 : count;
}

void CdsSample::receive(const char *json, uint64_t seq, bool rpm, uint32_t now) {
    // The first file could have been cached before we opened this page.
    if (!seen || seq < sequence) {
        seen = true;
        sequence = seq;
        reading = Reading();
        return;
    }
    if (seq == sequence) return;
    sequence = seq;
    const int value = rpm ? readNumber(json,"\"RPMSpeed\"",6000) : readNumber(json,"\"gear\"",12);
    const bool valid = rpm ? value >= 0 : value >= 1 && value != 4;
    reading = Reading{float(value),now,valid};
}

void CdsSample::apply(Snapshot &d, bool rpm, uint32_t now) const {
    if (!reading.valid || now-reading.time >= (rpm ? 400u : 1200u)) return;
    if (rpm && d.has(Rpm,now) && now-d.data[Rpm].time <= now-reading.time) return;
    d.data[rpm ? Rpm : CdsGear] = reading;
}

static bool path(char *out, size_t size, const char *directory, const char *file) {
    if (!directory || !*directory) return false;
    int n = snprintf(out, size, "%s/%s", directory, file);
    return n > 0 && size_t(n) < size;
}

bool loadPreferences(const char *directory, Preferences &prefs) {
    char name[512];
    if (!path(name, sizeof(name), directory, "preferences.bin")) return false;
    FILE *f = fopen(name, "rb");
    if (!f) return false;
    uint32_t bytes[2] = {};
    bool ok = fread(bytes, 1, sizeof(bytes), f) == sizeof(bytes) && fgetc(f) == EOF;
    fclose(f);
    return ok && bytes[0] == ~bytes[1] && decodePrefs(prefs, bytes[0]);
}

bool savePreferences(const char *directory, const Preferences &prefs) {
    char name[512], tmp[512];
    if (!path(name, sizeof(name), directory, "preferences.bin") ||
        !path(tmp, sizeof(tmp), directory, "preferences.tmp")) return false;
    FILE *f = fopen(tmp, "wb");
    if (!f) return false;
    uint32_t code = encodePrefs(prefs);
    const uint32_t bytes[] = {code, ~code};
    bool ok = fwrite(bytes, 1, sizeof(bytes), f) == sizeof(bytes);
    if (fclose(f) != 0) ok = false;
    return ok && rename(tmp, name) == 0;
}
} // namespace diesel
