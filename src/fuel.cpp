// SPDX-License-Identifier: MPL-2.0
#include "fuel.hpp"

namespace diesel {
const char *currencyName(unsigned currency) {
    static const char *names[] = {"RON","EUR","GBP","USD"};
    return currency<4 ? names[currency] : "—";
}

bool Consumption::hasAverage() const {
    // At 0.5 L resolution a short run gives a misleadingly good or bad average.
    return valid && metres >= (coarse ? 10000u : 1000u) &&
           (!coarse || centilitres>=50u) && centilitres <= metres;
}
float Consumption::average() const {
    return hasAverage() ? 1000.f*float(centilitres)/float(metres) : 0;
}
static uint32_t difference(uint32_t a, uint32_t b) { return a>b ? a-b : b-a; }
static uint32_t rounded(float n) { return uint32_t(n+.5f); }

Mark readMark(const Snapshot &d, uint32_t now) {
    Mark m={};
    if (d.has(LifeDistance,now) && d.metres && d.metres<=3000000000u) {
        m.metres=d.metres;
        m.flags|=Metres;
    } else if (d.has(OdoKm,now) && d.data[OdoKm].value>0 && d.data[OdoKm].value<=3000000) {
        m.metres=rounded(d.data[OdoKm].value)*1000u;
        m.flags|=WholeKm;
    }
    const Signal clock=(m.flags&Metres) ? LifeDistance : OdoKm;
    if (m.flags && d.paired(clock, LifeFuel,now,1350) &&
        d.data[LifeFuel].value>0 && d.data[LifeFuel].value<=1500000) {
        m.flags|=HalfLitres;
        m.halfLitres=rounded(d.data[LifeFuel].value*2);
    }
    if (d.paired(Distance,Fuel,now,1200) && d.data[Distance].value>=0 &&
        d.data[Distance].value<=2000000 && d.data[Fuel].value>=0 && d.data[Fuel].value<655.35f) {
        m.flags|=DpfPair;
        m.cycleMetres=rounded(d.data[Distance].value*1000);
        m.cycleCl=rounded(d.data[Fuel].value*100);
    }
    return m;
}

// Prefer the finer cycle counters while they agree with the total distance.
// Never subtract different distance sources or silently cross a DPF reset.
Consumption measureTrip(const Mark &base,const Mark &cur,bool session) {
    const unsigned both=base.flags & cur.flags;
    const bool odo=(both & (Metres|WholeKm))!=0;
    const bool tank=(both & HalfLitres)!=0;
    if ((odo && cur.metres<base.metres) || (tank && cur.halfLitres<base.halfLitres))
        return Consumption();
    const uint32_t travel=odo ? cur.metres-base.metres : 0;
    const uint32_t used=tank ? (cur.halfLitres-base.halfLitres)*50u : 0;
    if ((both&DpfPair) && (odo || session) && cur.cycleMetres>=base.cycleMetres &&
        cur.cycleCl>=base.cycleCl) {
        const uint32_t m=cur.cycleMetres-base.cycleMetres;
        const uint32_t cl=cur.cycleCl-base.cycleCl;
        const unsigned sync=(both&WholeKm) ? 1150u : 180u;
        if ((!odo || difference(m,travel)<=sync) && (!tank || difference(cl,used)<=65u))
            return Consumption{m,cl,true,false};
    }
    if (odo && tank) return Consumption{travel,used,true,true};
    return Consumption();
}

static void setupExample(FuelBook &book, Mark &start, unsigned motor) {
    // Fictional markers in the same units as the DDE, never saved to the car.
    book.cylinders=motor;
    book.cents=745;
    book.fill=Mark{Metres|HalfLitres|DpfPair,120045400,15358,302440,1955};
    book.trip=Mark{Metres|HalfLitres|DpfPair,120322000,15395,206000,1316};
    book.lastFill=Consumption{785600,4895,true,false};
    start=Mark{Metres|HalfLitres|DpfPair,120361300,15400,245300,1589};
}
static Consumption regenTrip(const Mark &m) {
    return m.flags&DpfPair ? Consumption{m.cycleMetres,m.cycleCl,true,false} : Consumption();
}

void FuelMonitor::update(State &s,Snapshot &d,uint32_t now,const char *folder,FuelWriter writer) {
    d.fuel=FuelView();
    if (s.page!=Economy && s.page!=Filter) return;
    if (mismatch(s) || profileConflict(s)) {
        s.fuel.pending=NoCommand;
        return;
    }
    const unsigned currentMotor=unsigned(cylinders(s));
    if (!started || motor!=currentMotor || profile!=activeProfile(s)) {
        start=lastCycle=lastTotals=Mark();
        motor=currentMotor;
        profile=activeProfile(s);
        haveTime=nearStart=seenPair=false;
        started=true;
        if (s.demo) {
            book=FuelBook();
            setupExample(book,start,motor);
            nearStart=true;
            demoParked=0;
            demoLast=now;
        }
    }
    if (s.demo) {
        // Simulated time can jump backwards when a DPF scenario is selected.
        if (now<demoLast) demoParked=0;
        else if (s.parked) demoParked+=now-demoLast;
        demoLast=now;
        const uint32_t moving=now-demoParked;
        const uint32_t metres=moving/50;
        const uint32_t cl=moving/7000+demoParked/(s.prefs.six ? 41000u : 55000u);
        d.put(Distance,284+float(metres)*.001f,now);
        if (d.has(Fuel,now)) d.put(Fuel,18.4f+float(cl)*.01f,now);
        d.put(LifeDistance,120400+float(metres)*.001f,now);
        d.metres=120400000u+metres;
        d.put(LifeFuel,7702.5f+.5f*float(cl/50),now);
        if (d.has(Tank,now)) d.put(Tank,43.6f-float(cl)*.01f,now);
    }
    Mark cur=readMark(d,now);
    // The first half of a new pair can arrive while the second reading
    // still belongs to the previous lap. Keep that previous pair intact
    // only while BOTH of its original readings are still fresh.
    if (!(cur.flags&DpfPair) && seenPair && d.has(Distance,now) && d.has(Fuel,now) &&
        now-lastPair<MaxAgeMs) {
        cur.flags|=DpfPair;
        cur.cycleMetres=lastCycle.cycleMetres;
        cur.cycleCl=lastCycle.cycleCl;
    }
    const Signal clock=(cur.flags&Metres) ? LifeDistance : OdoKm;
    if (cur.flags&HalfLitres) {
        lastTotals=cur;
        lastTotalTime=now-d.data[clock].time>now-d.data[LifeFuel].time ?
            d.data[clock].time : d.data[LifeFuel].time;
    } else if ((cur.flags&lastTotals.flags&(Metres|WholeKm)) && d.has(LifeFuel,now) &&
               now-lastTotalTime<MaxAgeMs) {
        cur.flags|=HalfLitres;
        cur.metres=lastTotals.metres;
        cur.halfLitres=lastTotals.halfLitres;
    }
    bool newStart=false;
    if (d.has(RunSeconds,now)) {
        const Reading &run=d.data[RunSeconds];
        const uint32_t seconds=rounded(run.value);
        if (!haveTime || lastTime!=run.time) {
            // A timer drop starts a new interval. An unchanged value from
            // the same reply cannot trigger a second reset.
            if (haveTime && (seconds<elapsed || (seconds>elapsed &&
                seconds-elapsed > (run.time-lastTime)/1000+5) ||
                (!elapsed && seconds && now-firstTime>7000))) {
                start=Mark();
                seenPair=nearStart=false;
                newStart=true;
            }
            elapsed=seconds;
            lastTime=run.time;
            haveTime=true;
        }
    }
    if ((cur.flags&DpfPair) && seenPair &&
        (cur.cycleMetres<lastCycle.cycleMetres || cur.cycleCl<lastCycle.cycleCl)) {
        // A new regeneration interval invalidates only the fine baseline.
        // Never reconstruct missing fuel from the current tank level.
        start.flags &= ~unsigned(DpfPair);
        if (!start.usable()) {
            start=Mark();
            nearStart=false;
        }
    }
    if (d.paired(Distance,Fuel,now,1200) && (cur.flags&DpfPair)) {
        seenPair=true;
        lastCycle=cur;
        lastPair=now-d.data[Distance].time>now-d.data[Fuel].time ?
            d.data[Distance].time : d.data[Fuel].time;
    }
    if (!start.flags && !newStart && ((cur.flags&DpfPair) || cur.usable())) {
        start=cur;
        firstTime=now;
        nearStart=false;
    }
    if (start.flags && haveTime && now-firstTime<7000 && now-lastTime<5000 &&
        elapsed>0 && elapsed<=10) nearStart=true;
    if (!s.demo && (start.flags&DpfPair) && !(start.flags&HalfLitres) &&
        (cur.flags&HalfLitres) && (cur.flags&DpfPair) && now-firstTime<5500 &&
        cur.cycleMetres==start.cycleMetres && cur.cycleCl==start.cycleCl)
        start=cur;
    if (s.page!=Economy) return;
    FuelUi &ui=s.fuel;
    const bool same=!book.cylinders || motor==book.cylinders;
    const Consumption refill=same ? measureTrip(book.fill,cur) : Consumption();
    if (ui.pending!=NoCommand) {
        FuelBook next=book;
        FuelNotice answer=NoNotice;
        const Signal speed=d.speed(now);
        const bool stationary=d.has(speed,now) && now-d.data[speed].time<=1500 &&
            d.data[speed].value==0;
        if ((ui.pending==FillUp || ui.pending==NewTrip) && !stationary)
            answer=NeedStop;
        else if ((ui.pending==FillUp || ui.pending==NewTrip) &&
                 (!cur.usable() || !same)) answer=NeedCounters;
        else {
            if (ui.pending==FillUp) {
                next.lastFill=(refill.valid && refill.metres>=1000) ? refill : Consumption();
                next.fill=cur;
                next.cylinders=motor;
                answer=UpdatedFill;
            } else if (ui.pending==NewTrip) {
                next.trip=cur;
                next.cylinders=motor;
                answer=UpdatedTrip;
            } else if (ui.pending==ChangePrice) {
                next.cents=unsigned(ui.draft);
                next.currency=unsigned(ui.draftCurrency);
                answer=UpdatedPrice;
            } else if (ui.pending==ClearFuel) {
                next=FuelBook();
                answer=ClearedFuel;
            }
            if (s.demo || (writer && writer(folder,next))) {
                book=next;
                badFile=false;
            } else answer=SaveFailed;
        }
        ui.pending=NoCommand;
        ui.notice=answer;
        ui.notified=now;
    } else if (ui.notice!=NoNotice && now-ui.notified>=4000) ui.notice=NoNotice;
    if (badFile && ui.notice==NoNotice) ui.notice=DataDamaged;
    ui.cents=int(book.cents);
    ui.currency=int(book.currency);
    FuelView &v=d.fuel;
    v.cents=book.cents;
    v.currency=book.currency;
    v.nearStart=nearStart;
    v.rows[SinceStart]=measureTrip(start,cur,true);
    v.rows[SinceRegen]=regenTrip(cur);
    v.marked=book.fill.usable();
    v.tripMarked=book.trip.usable();
    if (!book.cylinders || book.cylinders==motor) {
        v.previous=book.lastFill;
        v.rows[SinceFill]=measureTrip(book.fill,cur);
        v.rows[CustomTrip]=measureTrip(book.trip,cur);
    }
    v.possibleReset=(!same && book.cylinders) || (cur.usable() &&
        ((v.marked && !v.rows[SinceFill].valid) || (v.tripMarked && !v.rows[CustomTrip].valid)));
}
} // namespace diesel
