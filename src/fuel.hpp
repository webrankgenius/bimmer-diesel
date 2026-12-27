// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "model.hpp"

namespace diesel {
// Exact counter snapshots. No vehicle identifiers, coordinates or sample log.
// The coarse odometer is never subtracted from the metre counter.
enum Counters { Metres = 1, WholeKm = 2, HalfLitres = 4, DpfPair = 8 };
struct Mark {
    uint32_t flags, metres, halfLitres, cycleMetres, cycleCl;
    bool usable() const { return (flags & (Metres|WholeKm)) && (flags & (HalfLitres|DpfPair)); }
};
struct FuelBook {
    Mark fill, trip;
    Consumption lastFill;
    unsigned cents, currency, cylinders;
};
typedef bool (*FuelWriter)(const char *folder, const FuelBook &book);
bool saveFuel(const char *folder, const FuelBook &book);
bool loadFuel(const char *folder, FuelBook &book);
const char *currencyName(unsigned currency);
Consumption measureTrip(const Mark &base, const Mark &current, bool session = false);
Mark readMark(const Snapshot &d, uint32_t now);
struct FuelMonitor {
    FuelBook book;
    Mark start, lastCycle, lastTotals;
    uint32_t elapsed, lastTime, lastPair, lastTotalTime, firstTime;
    uint32_t demoParked, demoLast;
    unsigned motor;
    Profile profile;
    bool haveTime, nearStart, started, seenPair, badFile;
    // In the simulator, changes are in RAM only. On the head unit, confirm
    // storage before replacing a previous marker, even if a write fails.
    void update(State &s, Snapshot &d, uint32_t now, const char *folder = NULL,
                FuelWriter writer = NULL);
};
} // namespace diesel
