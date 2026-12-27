// SPDX-License-Identifier: MPL-2.0
#include "model.hpp"

namespace diesel {
void reset(State &s, bool demo) {
    s = State();
    s.prefs.egs = true;
    s.demo = demo;
}

const char *profileName(Profile profile) {
    switch (profile) {
    case D83: return "D83BX7C0";
    case D75: return "D75BX7A0";
    default: return "DDE";
    }
}

// UDS F150 identifies the diagnostic definition, not the injector count.
// Only exact, public SGBD index matches. No guessing from model year or trim.
uint32_t parseIndex(const uint8_t *r, size_t n) {
    if (!r || n != 6 || r[0] != 0x62 || r[1] != 0xf1 || r[2] != 0x50) return 0;
    uint32_t v = (uint32_t(r[3]) << 16) | (uint32_t(r[4]) << 8) | r[5];
    return v == 0xffffffu ? 0 : v;
}
Profile recognize(uint32_t v) {
    switch (v) {
    case 0x0f1fe8: case 0x0f1ff0: case 0x0f1ff4: case 0x0f1ff8:
    case 0x0f2670: case 0x0f2674: case 0x0f2678: case 0x0f267c: return D83;
    case 0x0f1f70: case 0x0f1f80: return D75;
    default: return Common;
    }
}
Profile activeProfile(const State &s) {
    if (s.prefs.profile != Common || s.demo) return s.prefs.profile;
    return recognize(s.ddeIndex);
}
bool profileConflict(const State &s) {
    const Profile detected = recognize(s.ddeIndex);
    return !s.demo && detected != Common && s.prefs.profile != Common && s.prefs.profile != detected;
}
const char *gearboxName(uint32_t v) {
    if (v == 0x0f21d0) return "GSZFB1";
    if (v == 0x0f25d0) return "GSZFBCE";
    return "ZF 8HP";
}
void indexText(char *out, uint32_t index) {
    const char hex[] = "0123456789ABCDEF";
    for (int i=0; i<6; ++i) out[i] = hex[(index >> (20-i*4)) & 15u];
    out[6] = 0;
}

unsigned encodePrefs(const Preferences &p) {
    // The source is intentionally session-only. A new car session starts live.
    return (p.ranges ? 0xbd020000u : 0xbd010000u) | (unsigned(p.ranges) << 5) |
        unsigned(p.english) | (unsigned(p.six) << 1) |
        (unsigned(p.profile) << 2) | (unsigned(p.egs) << 4);
}

bool decodePrefs(Preferences &p, unsigned code) {
    if (((code & ~31u) != 0xbd010000u && (code & ~8191u) != 0xbd020000u) ||
        ((code >> 2) & 3u) >= Profiles) return false;
    p.ranges = uint8_t((code >> 5) & 255u);
    p.english = (code & 1u) != 0;
    p.six = (code & 2u) != 0;
    p.profile = Profile((code >> 2) & 3u);
    p.egs = (code & 16u) != 0;
    return true;
}

int cylinders(const State &s) { return s.prefs.six ? 6 : 4; }
bool mismatch(const State &s) {
    return !s.demo && s.detected > 0 && s.detected != cylinders(s);
}
bool sameSource(const State &a, const State &b) {
    return a.demo == b.demo && a.prefs.six == b.prefs.six &&
        a.prefs.profile == b.prefs.profile && a.prefs.egs == b.prefs.egs &&
        a.detected == b.detected && a.page == b.page;
}
void showPage(State &s, Page p) {
    if (p < Filter || p >= Pages) return;
    if (s.page != Settings) s.last = s.page;
    s.info = s.sources = false;
    s.fuel.panel = FuelHome;
    s.fuel.pending = NoCommand;
    s.fuel.notice = NoNotice;
    s.page = p;
    s.row = 0;
}

static void change(State &s, int direction) {
    switch (s.row) {
    case Language: s.prefs.english = !s.prefs.english; break;
    case Motor: s.prefs.six = !s.prefs.six; break;
    case Ecu:
        s.prefs.profile = Profile((int(s.prefs.profile) + Profiles + direction) % Profiles);
        break;
    case Gearbox: s.prefs.egs = !s.prefs.egs; break;
    case Source: s.demo = !s.demo; break;
    }
}

int rangeSlot(Page page) {
    switch (page) {
    case Injectors: return 0;
    case Engine: return 1;
    case Turbo: return 2;
    case Battery: return 3;
    default: return -1;
    }
}
int preset(const State &s) {
    const int slot = rangeSlot(s.page);
    return slot < 0 ? 0 : (s.prefs.ranges >> (slot * 2)) & 3;
}
static void adjust(State &s, int step) {
    const int slot = rangeSlot(s.page);
    if (slot < 0) return;
    const int shift = slot * 2;
    const int choice = (preset(s) + 4 + step) % 4;
    s.prefs.ranges = uint8_t((s.prefs.ranges & ~(3 << shift)) | (choice << shift));
}

bool handle(State &s, Action a, int x, int y) {
    if (a == Exit) return false;
    if (a == Tap && (x < 0 || y < 0 || x >= W || y >= H)) return true;
    if (s.sources) {
        if (a == Tap && y >= NavY) showPage(s, Page(((x + 1) * Pages - 1) / W));
        else if (a != None) s.sources = false;
        return true;
    }
    if (s.info) {
        if (s.page==Economy && (a==Down || (a==Tap && x>=55 && x<438 && y>=319 && y<389))) {
            s.info=false;
            s.fuel.panel=ConfirmMark;
            s.fuel.choice=3;
            s.fuel.yes=false;
            return true;
        }
        if (a == Tap && y >= NavY) showPage(s, Page(((x + 1) * Pages - 1) / W));
        else if (a == Tap && y >= 218 && y < 304 && x >= 670 && x < 1200 && rangeSlot(s.page) >= 0)
            adjust(s, x < 935 ? -1 : 1);
        else if (a == Previous || a == Left) adjust(s, -1);
        else if (a == Next || a == Right) adjust(s, 1);
        else if (a != None) s.info = false;
        return true;
    }
    if (s.page == Economy && fuelInput(s,a,x,y)) return true;
    if (s.page != Settings && (a == Up || (a == Tap && y < 71 && x >= 637 && x < 906))) {
        s.info = true;
        return true;
    }
    if (s.page == Filter && (a == Down || (a == Tap && y>=340 && y<NavY && x>=905))) {
        s.info = true;
        return true;
    }
    if (s.page == Battery && (a == Down ||
        (a == Tap && x >= 948 && x < 1254 && y >= 212 && y < NavY))) {
        s.sources = true;
        return true;
    }
    if (a == Back || a == Menu) {
        if (s.page == Settings) showPage(s, s.last);
        else if (a == Back) return false;
        else showPage(s, Settings);
        return true;
    }
    if (a == Tap) {
        if (y >= NavY) showPage(s, Page(((x + 1) * Pages - 1) / W));
        else if (s.page == Settings && y >= SettingsY && y < SettingsY + RowH * Options) {
            s.row = (y - SettingsY) / RowH;
            change(s, x >= 800 && x < 1037 ? -1 : 1);
        } else if (s.page == Injectors && !s.demo && (mismatch(s) || profileConflict(s) || activeProfile(s) == Common)) {
            showPage(s, Settings);
            s.row = mismatch(s) ? Motor : Ecu;
        } else if (s.page == Transmission && !s.demo && !s.prefs.egs) {
            showPage(s, Settings);
            s.row = Gearbox;
        }
        return true;
    }
    int step = (a == Previous || a == Left || a == Up) ? -1 : 1;
    if (s.page == Settings) {
        if (a == Previous || a == Next || a == Up || a == Down)
            s.row = (s.row + Options + step) % Options;
        if (a == Left || a == Right || a == Select) change(s, step);
    } else if (a == Select) {
        const Page from = s.page;
        showPage(s, Settings);
        if (from == Injectors && !s.demo && (mismatch(s) || profileConflict(s) || activeProfile(s) == Common))
            s.row = mismatch(s) ? Motor : Ecu;
        if (from == Transmission && !s.demo && !s.prefs.egs) s.row = Gearbox;
    } else if (a != None) {
        // Rotation cycles the dashboards. Press the knob for settings.
        showPage(s, Page((int(s.page) + Settings + step) % Settings));
    }
    return true;
}

void Snapshot::put(Signal id, float val, uint32_t now) {
    data[id] = Reading{val, now, true};
    outcome[id] = Outcome{Sampled,0};
}
void Snapshot::clear(Signal id) {
    data[id] = Reading();
    if (id == LifeDistance) metres = 0;
    if (id == Trigger) {
        data[Regeneration] = Reading();
        outcome[Regeneration] = Outcome();
        dpf = DpfInfo();
    }
}
bool Snapshot::has(Signal id, uint32_t now) const {
    if (id < Soot || id >= Count || !data[id].valid) return false;
    const uint32_t ttl = (id == Selector || id == ParkLock || id == Gear || id == CdsGear) ? 1350 :
        (id == FlowDde || id == FlowObd || id == Velocity || id == SpeedObd) ? 2200 :
        (id == Rpm || id == Rail || id == RailSet || id == Boost || id == BoostSet ||
         id == RelativeBoost || id == BoostError || id == TurboSpeed) ? 2000 : MaxAgeMs;
    return (now - data[id].time) < ttl;
}
static bool onPage(Page p, Signal id) {
    switch (p) {
    case Filter: return id <= AvgStart;
    case Injectors: return (id >= Inj1 && id <= Rail) || id == Coolant;
    case Engine: return id >= Rpm && id <= Egr;
    case Turbo: return (id >= TurboSpeed && id <= ChargeTemp) || id == Boost || id == BoostSet || id == Rpm;
    case Transmission: return (id >= Atf && id <= HotMode) || id == CdsGear;
    case Battery: return id >= Volts && id <= ModuleVolts;
    case Economy: return (id >= FlowDde && id <= LongAverage) || id == Distance || id == Fuel;
    default: return false;
    }
}
bool Snapshot::any(Page p, uint32_t now) const {
    for (int i = 0; i < Count; ++i)
        if (onPage(p, Signal(i)) && has(Signal(i), now)) return true;
    return false;
}

bool eligible(const State &s, Signal id) {
    // At launch the DPF display already reads the two regeneration counters.
    // Add elapsed engine time to distinguish an actual start from a late launch.
    const bool startup = s.page == Filter && id == RunSeconds;
    if (s.demo || s.page == Settings || id < Soot || id >= Count || (!onPage(s.page, id) && !startup))
        return false;
    if (id == Regeneration || id >= CdsGear) return false; // shares the same packet as Trigger
    if (s.page == Transmission) return s.prefs.egs;
    if (mismatch(s) || profileConflict(s)) return false;
    if (id >= Inj1 && id <= Inj6)
        return activeProfile(s) != Common && int(id) - Inj1 < cylinders(s);
    if (id == Soc || id == AvgStart || id == FlowDde || (id >= BusVolts && id <= EnergyAmps))
        return activeProfile(s) == D83;
    return true;
}
int plan(const State &s, Signal *out) {
    int length = 0;
    if (s.page == Economy) {
        // Pair adjacent reads. The worker backs off on unsupported channels.
        static const Signal order[] = {FlowDde,FlowObd,Velocity,SpeedObd,RunSeconds,
            Distance,Fuel,LifeDistance,OdoKm,LifeFuel,Tank,LongAverage};
        for (Signal id : order) if (eligible(s,id)) out[length++] = id;
        return length;
    }
    for (int i = 0; i < Count; ++i)
        if (eligible(s, Signal(i))) out[length++] = Signal(i);
    return length;
}

bool Snapshot::paired(Signal a, Signal b, uint32_t now, uint32_t tolerance) const {
    if (!has(a,now) || !has(b,now)) return false;
    const uint32_t x = now - data[a].time, y = now - data[b].time;
    return (x > y ? x-y : y-x) <= tolerance;
}

void Snapshot::derive(uint32_t now) {
    clear(RelativeBoost);
    clear(BoostError);
    if (has(Boost,now) && has(Atmos,now))
        put(RelativeBoost, (data[Boost].value-data[Atmos].value)*.001f, data[Boost].time);
    if (paired(Boost,BoostSet,now,350))
        put(BoostError, data[Boost].value-data[BoostSet].value, data[Boost].time);
}

Signal Snapshot::supply(uint32_t now) const {
    return !has(Supply,now) && has(ModuleVolts,now) ? ModuleVolts : Supply;
}
Signal Snapshot::rate(uint32_t now) const { return has(FlowDde,now) ? FlowDde : FlowObd; }
Signal Snapshot::speed(uint32_t now) const { return has(Velocity,now) ? Velocity : SpeedObd; }

// Supply is a separate measurement. Do not silently call it IBS voltage.
Signal Snapshot::source(Signal id, uint32_t now) const {
    if (has(id,now)) return id;
    if (id == Volts) {
        if (has(BusVolts,now)) return BusVolts;
        if (has(EnergyVolts,now)) return EnergyVolts;
        if (has(supply(now),now)) return supply(now);
    }
    if (id == Amps) {
        if (has(BusAmps,now)) return BusAmps;
        if (has(EnergyAmps,now)) return EnergyAmps;
    }
    if (id == CellTemp && has(BusTemp,now)) return BusTemp;
    return id;
}

bool needed(const Snapshot &d, Signal id, uint32_t now) {
    switch (id) {
    case ModuleVolts: return !d.has(Supply,now);
    case BusVolts: return !d.has(Volts,now);
    case BusAmps: return !d.has(Amps,now);
    case BusTemp: return !d.has(CellTemp,now);
    case EnergyVolts: return !d.has(Volts,now) && !d.has(BusVolts,now);
    case EnergyAmps: return !d.has(Amps,now) && !d.has(BusAmps,now);
    case FlowObd: return !d.has(FlowDde,now);
    case SpeedObd: return !d.has(Velocity,now);
    case OdoKm: return !d.has(LifeDistance,now) || !d.metres;
    default: return true;
    }
}

// 600C is the engaged internal gear, which can still be 1 in Park.
// 63ED and iDrive's driving.gear use DIFFERENT enumerations.
const char *Snapshot::gearText(char *out, uint32_t now) const {
    int pos = has(Selector,now) ? int(data[Selector].value) : 0;
    int gear = 0;
    if (pos == 5 && paired(Selector,Gear,now,400)) gear = int(data[Gear].value);
    if (!pos && has(CdsGear,now)) {
        const int cds = int(data[CdsGear].value);
        pos = cds == 1 ? 6 : cds == 2 ? 7 : cds == 3 ? 8 : cds >= 5 && cds <= 12 ? 5 : 0;
        if (pos == 5) gear = cds - 4;
    }
    if (has(ParkLock,now)) {
        const int lock = int(data[ParkLock].value);
        if (lock == 2 || (lock == 1 && pos && pos != 8) || (lock == 0 && pos == 8)) return "—";
        if (lock == 1) return "P";
    }
    if (pos == 8) return "P";
    if (pos == 7) return "R";
    if (pos == 6) return "N";
    if (pos != 5) return "—";
    if (gear < 1 || gear > 8) return "D";
    out[0] = 'D';
    out[1] = char('0' + gear);
    out[2] = 0;
    return out;
}
} // namespace diesel
