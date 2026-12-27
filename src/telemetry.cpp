// SPDX-License-Identifier: MPL-2.0
#include "telemetry.hpp"

namespace diesel {
namespace {
float magnitude(float x) { return x < 0 ? -x : x; }
bool fresh(const Snapshot &d, Signal id, uint32_t now, uint32_t ttl) {
    return d.has(id,now) && now-d.data[id].time < ttl;
}
} // namespace

// User-selectable comparison aids, not BMW fault thresholds.
float reference(const State &s, bool upper) {
    const int choice = preset(s);
    static const float limits[][4] = {
        {2, 2.5f, 3, 1.5f}, {10, 15, 20, 5}, {150, 200, 250, 100},
        {11.8f, 12, 12.2f, 11.5f}, {15.5f, 15.5f, 15, 16}
    };
    const int slot = rangeSlot(s.page);
    return slot < 0 ? 0 : limits[slot + (upper && s.page == Battery ? 1 : 0)][choice];
}

Result assess(const State &s, const Snapshot &d, uint32_t now) {
    const Result incomplete = {d.any(s.page,now) ? Partial : Missing,0};
    const auto value = [&](Signal id) { return d.data[id].value; };
    if (s.page != Transmission && (mismatch(s) || profileConflict(s))) return Result{Missing,0};
    switch (s.page) {
    case Economy:
        if (d.paired(d.rate(now),d.speed(now),now,900) && d.has(Tank,now) &&
            d.paired(Distance,Fuel,now,1200)) return Result{Within,0};
        return incomplete;
    case Filter:
        // No percentage or temperature can stand in for the independent
        // status bit. "Within" on this page is labelled as inactive only.
        if (!d.has(Regeneration,now)) return incomplete;
        if (value(Regeneration)==Off) return Result{Within,0};
        if (value(Regeneration)==On || value(Regeneration)==Active || value(Regeneration)==Passive)
            return Result{Regenerating,0};
        return incomplete;
    case Injectors: {
        if (!fresh(d,Rpm,now,2000) || !fresh(d,Coolant,now,4000)) return incomplete;
        if (value(Rpm)<600 || value(Rpm)>1000 || value(Coolant)<70) return Result{NeedIdle,0};
        float largest = 0;
        int worst = 0;
        for (int i=0; i<cylinders(s); ++i) {
            const Signal id = Signal(Inj1+i);
            if (!fresh(d,id,now,3500)) return incomplete;
            if (magnitude(value(id)) > largest) {
                largest = magnitude(value(id));
                worst = i+1;
            }
        }
        if (largest > reference(s)+.0001f) return Result{Outside,worst};
        return Result{Within,0};
    }
    case Engine:
    case Turbo: {
        const Signal actual = s.page == Engine ? Rail : Boost;
        const Signal target = s.page == Engine ? RailSet : BoostSet;
        if (!d.has(Rpm,now) || !d.paired(actual,target,now,350) ||
            !fresh(d,actual,now,1300) || !fresh(d,target,now,1300)) return incomplete;
        if (value(Rpm)<500 || value(target)<=0) return Result{NeedEngine,0};
        const float delta = magnitude(value(actual) - value(target));
        const float threshold = reference(s) * (s.page == Engine ? value(target)*.01f : 1);
        return Result{delta <= threshold ? Within : Outside,0};
    }
    case Transmission:
        if (!d.has(HotMode,now)) return incomplete;
        if (value(HotMode)>0) return Result{Protection,0};
        if (!d.has(Atf,now)) return incomplete;
        return Result{Within,0};
    case Battery: {
        const Signal id = d.source(Volts,now);
        if (!fresh(d,id,now,3500)) return incomplete;
        if (value(id) < reference(s) || value(id) > reference(s,true))
            return Result{Outside,0};
        if (id == Supply || id == ModuleVolts || !d.has(d.source(Amps,now),now) || !d.has(d.source(CellTemp,now),now))
            return incomplete;
        return Result{Within,0};
    }
    default: return Result{Missing,0};
    }
}

void Telemetry::update(const State &s, const Snapshot &d, uint32_t now) {
    if (!started || !sameSource(s,previous) || s.ddeIndex!=previous.ddeIndex ||
        s.egsIndex!=previous.egsIndex || s.example!=previous.example || now-painted>ChartMs) {
        *this = Telemetry();
        started = true;
    }
    if (s.prefs.ranges!=previous.prefs.ranges) pending = false;
    previous = s;
    result = assess(s,d,now);
    Signal metric = s.page == Engine ? Rpm : s.page == Turbo ? RelativeBoost : Count;
    if (metric != Count && d.has(metric,now)) {
        const float raw = d.data[metric].value;
        const uint32_t elapsed = now-painted;
        // Only the arc eases. Digits always use the latest accepted value.
        if (!haveArc || elapsed>170) arc = raw;
        else arc += (raw-arc)*float(elapsed)/(42+elapsed);
        haveArc = true;
    } else haveArc = false;
    painted = now;
    if (s.page==Economy && d.has(d.rate(now),now)) {
        const Reading &r=d.data[d.rate(now)];
        const Sample &last=points[(head+Samples-1)%Samples];
        if (!used || r.time-last.time>=300) {
            points[head]=Sample{r.time,r.value,0};
            head=(head+1)%Samples;
            if (used<Samples) ++used;
        }
    }
    if (s.page == Turbo && d.paired(Boost,BoostSet,now,350)) {
        const uint32_t stamp = d.data[Boost].time;
        const Sample &last = points[(head+Samples-1)%Samples];
        if (!used || stamp-last.time >= 80) {
            points[head] = Sample{stamp,d.data[Boost].value,d.data[BoostSet].value};
            head = (head+1)%Samples;
            if (used < Samples) ++used;
        }
    }

    // Reject step changes and require repeated, distinct measurements for
    // deviations. Reading a frozen snapshot many times cannot produce an alert.
    Signal key = Count;
    if (s.page == Turbo || s.page == Engine) {
        const Signal target = s.page == Turbo ? BoostSet : RailSet;
        key = s.page == Turbo ? Boost : Rail;
        if (d.has(target,now)) {
            const Reading &r = d.data[target];
            if (haveTarget && targetTime!=r.time &&
                magnitude(r.value-lastTarget) > (s.page == Turbo ? 100.f : lastTarget*.12f)) {
                moving = true;
                movingSince = now;
            }
            lastTarget = r.value;
            targetTime = r.time;
            haveTarget = true;
        } else haveTarget = false;
        if (moving && now-movingSince>=600) moving = false;
        if (moving && (result.verdict==Outside || result.verdict==Within)) result.verdict = Settling;
    } else if (s.page == Battery) key = d.source(Volts,now);
    else if (s.page == Injectors && result.cylinder) key = Signal(Inj1+result.cylinder-1);
    if (result.verdict != Outside || key == Count) { pending = false; return; }
    const uint32_t sample = d.data[key].time;
    if (!pending || suspect != int(key) || sample-lastBad > 3500) {
        firstBad = sample;
        suspect = int(key);
        pending = true;
    }
    lastBad = sample;
    if (lastBad-firstBad < 2000) result.verdict = Settling;
}
} // namespace diesel
