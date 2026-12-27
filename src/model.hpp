// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace diesel {
const int W = 1280, H = 480;
enum Page { Filter, Injectors, Engine, Turbo, Transmission, Battery, Economy, Settings, Pages };
enum Profile { Common, D83, D75, Profiles };
enum Option { Language, Motor, Ecu, Gearbox, Source, Options };
enum Action { None, Previous, Next, Up, Down, Left, Right, Select, Back, Menu, Tap, Exit };
enum Link { Waiting, Receiving, Unavailable, Busy, Offline, Forbidden, NoValues };
enum Signal {
    Soot, Ash, DeltaP, Exhaust, Distance, Average, Trigger, Regeneration, Fuel, AvgStart,
    Inj1, Inj2, Inj3, Inj4, Inj5, Inj6, Rpm, Rail, RailSet, Oil, Coolant, Boost, BoostSet, Egr,
    TurboSpeed, Atmos, ChargeTemp,
    Atf, Turbine, Output, Gear, Input, Selector, ParkLock, HotMode,
    Volts, Amps, CellTemp, Soc, Supply, BusVolts, BusAmps, BusTemp, EnergyVolts, EnergyAmps, ModuleVolts,
    FlowDde, FlowObd, Velocity, SpeedObd, RunSeconds, Tank, LifeDistance, LifeFuel, OdoKm, LongAverage,
    CdsGear, RelativeBoost, BoostError, Count
};
enum FuelCommand { NoCommand, FillUp, NewTrip, ChangePrice, ClearFuel };
enum FuelPanel { FuelHome, FuelButtons, ConfirmMark, EditPrice };
enum FuelNotice { NoNotice, UpdatedFill, UpdatedTrip, UpdatedPrice, ClearedFuel, NeedStop,
                  NeedCounters, SaveFailed, DataDamaged };
struct FuelUi {
    FuelPanel panel;
    int choice, cents, draft, currency, draftCurrency;
    bool yes;
    FuelCommand pending;
    FuelNotice notice;
    uint32_t notified;
};
enum Period { SinceStart, SinceFill, CustomTrip, SinceRegen, Periods };
struct Consumption {
    uint32_t metres, centilitres;
    bool valid, coarse;
    bool hasAverage() const;
    float average() const;
};
struct FuelView {
    Consumption rows[Periods], previous;
    bool nearStart, marked, tripMarked, possibleReset;
    unsigned cents, currency;
};
enum Regen { Off, On, Active, Passive };
struct Preferences {
    bool english, six;
    Profile profile;
    bool egs;
    uint8_t ranges; // Four independent two-bit choices. 0 = standard preset.
};
struct State {
    Preferences prefs;
    Page page, last;
    int row;
    bool demo, info, sources, example, parked;
    int detected;
    uint32_t ddeIndex, egsIndex; // session-only SGBD identifiers, never persisted
    FuelUi fuel;
};
struct Reading {
    float value;
    uint32_t time;
    bool valid;
};
enum Reply { Pending, Sampled, Rejected, Invalid, NoResponse, AccessDenied, ChannelBusy };
struct Outcome { Reply reply; uint8_t reason; };
// Exact three bytes used for SAE DPF interpretation, session only.
struct DpfInfo {
    uint8_t support, flags, progress;
    bool mode01, valid;
};
struct Snapshot {
    DpfInfo dpf;
    FuelView fuel;
    uint32_t metres; // Keep exact DDE lifetime distance beyond float precision.
    Outcome outcome[Count];
    Reading data[Count];
    Link link;
    void put(Signal s, float val, uint32_t now);
    void clear(Signal s);
    bool has(Signal s, uint32_t now) const;
    bool any(Page p, uint32_t now) const;
    bool paired(Signal a, Signal b, uint32_t now, uint32_t tolerance) const;
    Signal source(Signal field, uint32_t now) const;
    Signal supply(uint32_t now) const;
    Signal rate(uint32_t now) const;
    Signal speed(uint32_t now) const;
    const char *gearText(char *out, uint32_t now) const;
    void derive(uint32_t now);
};
struct Query {
    Signal signal;
    uint8_t ecu;
    uint8_t bytes[3];
    size_t size;
};

const int NavY = 409, SettingsY = 81, RowH = 63;
const uint32_t MaxAgeMs = 6000;
void reset(State &s, bool demo);
bool handle(State &s, Action a, int x = 0, int y = 0);
void showPage(State &s, Page p);
int cylinders(const State &s);
bool mismatch(const State &s);
uint32_t parseIndex(const uint8_t *bytes, size_t length);
Profile recognize(uint32_t index);
Profile activeProfile(const State &s);
bool profileConflict(const State &s);
const char *gearboxName(uint32_t index);
void indexText(char *out, uint32_t index);
const char *profileName(Profile profile);
unsigned encodePrefs(const Preferences &p);
bool decodePrefs(Preferences &p, unsigned code);
bool sameSource(const State &a, const State &b);
bool eligible(const State &s, Signal id);
int plan(const State &s, Signal *out); // out has Count slots
bool query(const State &s, Signal id, bool mode01, Query &q);
bool accept(const State &s, const Query &q, const uint8_t *response, size_t n,
            Snapshot &dst, uint32_t now);
int rangeSlot(Page page);
int preset(const State &s);
bool needed(const Snapshot &data, Signal id, uint32_t now);
bool obdFallback(Signal id);
bool fuelInput(State &s, Action a, int x, int y);
const int GroupMax = 5;
struct Group {
    uint8_t ecu, bytes[1 + 2 * GroupMax];
    Signal fields[GroupMax];
    int count;
};
bool groupQuery(const State &s, Group &g);
bool acceptGroup(const State &s, const Group &g, const uint8_t *response, size_t n,
                 Snapshot &dst, uint32_t now);
void simulate(const State &s, Snapshot &dst, uint32_t now);
float demoFlow(const State &s, uint32_t now);
} // namespace diesel
