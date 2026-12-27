// SPDX-License-Identifier: MPL-2.0
#include "model.hpp"

namespace diesel {
namespace {
// Explicit allowlist. No diagnostic session, clear, write, routine or raw socket.
// OBD values also have a service 01 fallback. See docs/signals.md for provenance.
struct Format {
    uint16_t did;
    uint8_t width;
    float scale, offset, minimum, maximum;
};
const Format formats[] = {
    {0x44be, 2, .01525902f, 0, 0, 1000},    // soot (g)
    {0x44bd, 2, .01525902f, 0, 0, 1000},    // oil ash (g)
    {0x44ed, 2, .04577707f, -1000, -1000, 2000},
    {0x44ef, 2, .03128099f, -50, -50, 1500},
    {0x44bf, 4, .001f, 0, 0, 2000000},      // metres -> km
    {0x44c7, 2, 1, 0, 0, 65534},
    {0xf48b, 7, 1, 0, 0, 0},                 // special case, two signals
    {0, 0, 0, 0, 0, 0},
    {0x44bc, 2, .01f, 0, 0, 655.35f},
    {0x4b52, 2, .01f, -327.67f, .01f, 327.67f}, // historic average start mass, D83 only
    {0x5591, 2, 0, 0, -100, 100},           // FBC I-term in physical order
    {0x5592, 2, 0, 0, -100, 100},
    {0x5593, 2, 0, 0, -100, 100},
    {0x5594, 2, 0, 0, -100, 100},
    {0x5595, 2, 0, 0, -100, 100},
    {0x5596, 2, 0, 0, -100, 100},
    {0x427f, 2, .09155413f, 0, 0, 6000},
    {0x4748, 2, .04577707f, 0, 0, 3000},
    {0x4715, 2, .04577707f, 0, 0, 3000},
    {0x428e, 2, .00541695f, -100, -60, 220},
    {0x461b, 2, .01f, -100, -60, 180},
    {0x4841, 2, .15259022f, 0, 0, 10000},  // hPa, no atmospheric subtraction
    {0x42c8, 2, .09155413f, 0, 0, 6000},
    {0xf42c, 1, 100.0f / 255, 0, 0, 100},   // commanded, not estimated EGR
    {0x4d67, 2, 3.81475547f, 0, 0, 250000}, // ASMod model speed, not a sensor
    {0x4cf0, 2, .03051804f, 0, 200, 1250},
    {0x4843, 2, .01f, -100, -60, 240},
    {0x6000, 1, 1, -40, -40, 200},           // GSZFBCE
    {0x6009, 1, 32, 0, 0, 8128},
    {0x6008, 1, 32, 0, 0, 8128},
    {0x600c, 1, 1, 0, 1, 8},                 // 0xff = R, 0xfe = invalid
    {0x600a, 1, 32, 0, 0, 8128},
    {0x63ed, 1, 1, 0, 5, 8},                 // selector display D, N, R, P
    {0x63f0, 1, 1, 0, 0, 2},                 // open, locked, transitioning
    {0x63f3, 1, 1, 0, 0, 2},                 // thermal protection
    {0x428d, 2, .00025f, 6, 6, 22.4f},
    {0x4286, 2, .08f, -200, -200, 1500},
    {0x428c, 2, .00923705f, -50, -50, 120},
    {0x43c2, 1, 1, -127, 0, 100},            // D83BX7C0 only
    {0x4201, 2, .00038910506f, 0, 5, 25.5f},
    {0x5866, 2, .001f, 0, 5, 22.4f},        // D83, basic vehicle electrical system
    {0x5867, 2, .05f, -1638, -1500, 1500},
    {0x5868, 1, 1, -126, -50, 120},
    {0x43c1, 2, .001f, 0, 5, 22.4f},        // D83, energy management
    {0x43c0, 2, .05f, -1638.35f, -1500, 1500},
    {0xf442, 2, .001f, 0, 5, 25.5f},         // SAE control module voltage
    {0x4456, 2, .05f, 0, 0, 180},             // one-second fuel rate, D83 only
    {0xf45e, 2, .05f, 0, 0, 180},             // SAE fuel rate, L/h
    {0x4c14, 2, .00457771f, 0, 0, 300},       // km/h
    {0xf40d, 1, 1, 0, 0, 254},
    {0xf41f, 2, 1, 0, 0, 65534},              // elapsed time since engine start (s)
    {0x4458, 2, .00190738f, 0, 0, 125},       // tank contents in L
    {0x4bcc, 4, .001f, 0, 0, 3000000},        // keep raw metres as well
    {0x55a0, 4, .5f, 0, 0, 1500000},          // accumulated fuel, 0.5 L resolution
    {0x46b1, 4, 1, 0, 0, 3000000},            // fallback odometer, whole km
    {0x44d6, 2, .05f, 0, .05f, 80},           // average since DPF replacement
    {}, {}, {}                               // iDrive and locally derived fields
};
static_assert(sizeof(formats) / sizeof(*formats) == Count, "format table mismatch");
} // namespace

bool obdFallback(Signal id) {
    return id >= Soot && id < Count && (formats[id].did >> 8) == 0xf4;
}

bool query(const State &s, Signal id, bool mode01, Query &q) {
    if (!eligible(s, id)) return false;
    const uint16_t did = formats[id].did;
    if (!did || (mode01 && (did >> 8) != 0xf4)) return false;
    q.signal = id;
    q.ecu = (id >= Atf && id <= HotMode) ? 0x18 : 0x12;
    q.bytes[0] = mode01 ? 0x01 : 0x22;
    q.bytes[1] = mode01 ? uint8_t(did) : uint8_t(did >> 8);
    q.bytes[2] = mode01 ? 0 : uint8_t(did);
    q.size = mode01 ? 2 : 3;
    return true;
}

bool accept(const State &s, const Query &q, const uint8_t *r, size_t n,
            Snapshot &dst, uint32_t now) {
    const Signal id = q.signal;
    if (id < Soot || id >= Count) return false;
    dst.clear(id);
    Query expected;
    if (!query(s, id, q.size == 2, expected) || q.ecu != expected.ecu ||
        q.size != expected.size || !r || n != q.size + formats[id].width) return false;
    for (size_t i = 0; i < q.size; ++i) {
        if (q.bytes[i] != expected.bytes[i] || r[i] != q.bytes[i] + (i == 0 ? 0x40 : 0))
            return false;
    }
    const uint8_t *d = r + q.size;
    if (id == Trigger) {
        // SAE J1979 PID 8B. An unsupported field stays absent. In particular
        // there is no conversion from soot grams to an invented percentage.
        // Bytes A/B contain reserved bits that must be zero. In particular
        // B=FF cannot be taken as both "running" and "active". C=FF is a
        // legitimate 100% threshold only when supported, never a state.
        if ((d[0]&0x80) || (d[1]&0xf0) || !(d[0]&0x11)) return false;
        dst.dpf = DpfInfo{d[0],d[1],d[2],q.size==2,true};
        if (d[0] & 0x10) dst.put(Trigger, d[2] * (100.0f / 255), now);
        if (d[0] & 1) {
            const Regen state = !(d[1] & 1) ? Off : !(d[0] & 2) ? On :
                (d[1] & 2) ? Active : Passive;
            dst.put(Regeneration, float(state), now);
        }
        return true;
    }
    Format f = formats[id];
    uint32_t raw = 0;
    for (unsigned i = 0; i < f.width; ++i) raw = (raw << 8) | d[i];
    if (id == Gear && raw == 255) {
        dst.put(Gear, -1, now);
        return true;
    }
    if ((f.width == 1 && raw == 255 && id != Egr) ||
        (f.width == 2 && raw == 65535) || (f.width == 4 && raw == 0xffffffffu))
        return false;
    if (id >= Inj1 && id <= Inj6) {
        if (activeProfile(s) == D83) {
            f.scale = .01f;
            f.offset = -327.67f;
        } else if (activeProfile(s) == D75) {
            f.scale = .003052f;
            f.offset = -100;
        } else return false;
    }
    float val = float(raw) * f.scale + f.offset;
    if (!(val >= f.minimum && val <= f.maximum)) return false;
    if (id == LifeDistance) dst.metres = raw;
    dst.put(id, val, now);
    return true;
}

// One UDS read, one consistent set of fast measurements. The ECU may
// decline a list. A partial reply never commits a mixed-time sample.
bool groupQuery(const State &s, Group &g) {
    static const Signal engine[] = {Rpm, Rail, RailSet, Boost, BoostSet};
    static const Signal turbo[] = {Boost, BoostSet, TurboSpeed, Rpm};
    static const Signal egs[] = {Selector, Gear, ParkLock, Input, Turbine};
    const Signal *items = s.page == Engine ? engine : s.page == Turbo ? turbo :
        s.page == Transmission ? egs : NULL;
    if (!items) return false;
    g.count = s.page == Turbo ? 4 : 5;
    g.bytes[0] = 0x22;
    for (int i = 0; i < g.count; ++i) {
        Query q;
        if (!query(s,items[i],false,q) || (i && g.ecu != q.ecu)) return false;
        g.ecu = q.ecu;
        g.fields[i] = items[i];
        g.bytes[1+2*i] = q.bytes[1];
        g.bytes[2+2*i] = q.bytes[2];
    }
    return true;
}

bool acceptGroup(const State &s, const Group &g, const uint8_t *r, size_t n,
                 Snapshot &dst, uint32_t now) {
    Group expected = {};
    if (!r || !n || *r != 0x62 || !groupQuery(s,expected) || g.ecu != expected.ecu ||
        g.count != expected.count) return false;
    for (int i=0; i<=2*g.count; ++i) if (g.bytes[i]!=expected.bytes[i]) return false;
    Snapshot next = dst;
    size_t off = 1;
    for (int i=0; i<g.count; ++i) {
        const Signal id = expected.fields[i];
        if (g.fields[i] != id) return false;
        const size_t field = 2 + formats[id].width;
        if (n-off < field || field>9) return false;
        uint8_t single[10] = {0x62};
        for (size_t j=0; j<field; ++j) single[1+j] = r[off+j];
        Query q;
        if (!query(s,id,false,q) || !accept(s,q,single,field+1,next,now)) return false;
        off += field;
    }
    if (off != n) return false;
    dst = next;
    return true;
}
} // namespace diesel
