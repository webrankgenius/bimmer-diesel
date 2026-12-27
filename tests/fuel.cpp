// SPDX-License-Identifier: MPL-2.0
#include "fuel.hpp"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace diesel;
namespace {
void almost(float value,float target) {
    const float delta=.001f+target*1.e-7f;
    if (!(value>=target-delta && value<=target+delta)) {
        fprintf(stderr,"got %.7f, expected %.7f\n",value,target);
        assert(false);
    }
}
Snapshot counters(uint32_t t,uint32_t m=0,uint32_t cl=0,uint32_t seconds=4) {
    Snapshot d={};
    d.metres=120000031+m;
    d.put(LifeDistance,float(d.metres)*.001f,t);
    d.put(LifeFuel,7500+float(cl/50)*.5f,t);
    d.put(Distance,124+float(m)*.001f,t);
    d.put(Fuel,7.15f+float(cl)*.01f,t);
    d.put(RunSeconds,float(seconds),t);
    d.put(FlowDde,.7f,t);
    d.put(Velocity,0,t);
    d.put(Tank,51,t);
    return d;
}
static int writes;
static bool store(const char *,const FuelBook &) { ++writes;return true; }
static bool fail(const char *,const FuelBook &) { ++writes;return false; }
void controls() {
    State s; reset(s,false);showPage(s,Economy);
    FuelMonitor monitor={};
    Snapshot d=counters(100);
    monitor.update(s,d,100,NULL,store);
    assert(d.fuel.nearStart && !d.fuel.marked && !d.fuel.tripMarked && !writes);
    handle(s,Tap,160,368); assert(s.fuel.panel==ConfirmMark && !s.fuel.yes);
    handle(s,Select);
    monitor.update(s,d,101,NULL,store);assert(!writes);
    handle(s,Down);handle(s,Select);handle(s,Right);handle(s,Select);
    assert(s.fuel.pending==FillUp);
    d.put(Velocity,5,100);monitor.update(s,d,102,NULL,store);
    assert(!writes && !monitor.book.fill.flags && s.fuel.notice==NeedStop);
    d.put(Velocity,0,100);
    handle(s,Tap,160,368);handle(s,Tap,976,331);
    monitor.update(s,d,1700,NULL,store);
    assert(!writes && s.fuel.notice==NeedStop);
    d.put(Velocity,0,1700);
    handle(s,Tap,160,368);handle(s,Tap,976,331);
    monitor.update(s,d,1701,NULL,store);
    assert(writes==1 && d.fuel.marked && d.fuel.rows[SinceFill].valid);
    assert(!d.fuel.rows[SinceFill].hasAverage());
    d=counters(121000,2000,12,125);
    monitor.update(s,d,121000,NULL,store);
    const Consumption refill=d.fuel.rows[SinceFill];
    assert(d.fuel.nearStart && refill.metres==2000 && refill.centilitres==12);
    almost(refill.average(),6.f);
    handle(s,Down);handle(s,Next);handle(s,Select);handle(s,Next);handle(s,Select);
    assert(s.fuel.pending==NewTrip);
    monitor.update(s,d,121010,NULL,store);
    assert(writes==2 && d.fuel.tripMarked && d.fuel.rows[CustomTrip].metres==0);
    assert(d.fuel.rows[SinceFill].metres==2000);
    handle(s,Tap,770,350);assert(s.fuel.panel==EditPrice);
    for (int i=0;i<4;i++)handle(s,Right);
    for (int i=0;i<5;i++)handle(s,Next);
    handle(s,Down);handle(s,Select);
    monitor.update(s,d,121020,NULL,store);
    assert(writes==3 && d.fuel.cents==745 && d.fuel.currency==1);
    assert(!strcmp(currencyName(d.fuel.currency),"EUR"));
    handle(s,Tap,770,350);handle(s,Tap,166,210);handle(s,Back);
    monitor.update(s,d,121022,NULL,store);
    assert(writes==3 && d.fuel.cents==745);
    handle(s,Tap,770,350);handle(s,Tap,166,210);handle(s,Tap,1054,340);
    monitor.update(s,d,121030,NULL,fail);
    assert(writes==4 && s.fuel.notice==SaveFailed && d.fuel.cents==745);
    handle(s,Tap,165,350);handle(s,Tap,970,324);
    monitor.update(s,d,121040,NULL,store);
    assert(writes==5 && d.fuel.previous.valid && d.fuel.previous.metres==2000);
    assert(d.fuel.previous.centilitres==12 && d.fuel.rows[SinceFill].metres==0);
    handle(s,Tap,1004,350);assert(s.info);
    handle(s,Down);assert(!s.info && s.fuel.panel==ConfirmMark && !s.fuel.yes);
    handle(s,Select);monitor.update(s,d,121050,NULL,store);
    assert(writes==5 && d.fuel.marked);
    handle(s,Up);handle(s,Down);handle(s,Next);handle(s,Select);
    monitor.update(s,d,121051,NULL,store);
    assert(writes==6 && !d.fuel.marked && !d.fuel.tripMarked && !d.fuel.cents && !d.fuel.previous.valid);
    handle(s,Tap,165,350);handle(s,Tap,970,324);
    d.clear(LifeDistance);
    monitor.update(s,d,121052,NULL,store);
    assert(writes==6 && s.fuel.notice==NeedCounters);
    s.demo=true; s.parked=true;
    FuelMonitor demo={};
    simulate(s,d,3500); demo.update(s,d,3500,NULL,store);
    handle(s,Tap,165,350); handle(s,Tap,970,324);
    demo.update(s,d,3501,NULL,store);
    simulate(s,d,70500);demo.update(s,d,70500,NULL,store);
    assert(writes==6 && !monitor.book.fill.flags);
    assert(d.fuel.rows[SinceFill].metres==0 && d.fuel.rows[SinceFill].centilitres>0);
    puts("PASS   trip, refuel, history, stationary check, confirmation, price, atomic save failure and isolated demo");
}
void maths() {
    State s;reset(s,false);showPage(s,Economy);
    Snapshot d=counters(500);
    Mark m=readMark(d,500);
    assert(m.flags==(DpfPair|HalfLitres|Metres) && m.metres==120000031);
    assert(m.cycleCl==715 && m.cycleMetres==124000 && m.halfLitres==15000);
    for (uint32_t i=0;i<=2000;++i) {
        const uint32_t metres=i*107;
        const uint32_t cl=(i*107)*67/10000;
        Snapshot cur=counters(1100,metres,cl);
        Consumption c=measureTrip(m,readMark(cur,1100));
        assert(c.valid && !c.coarse && c.metres==metres && c.centilitres==cl);
        assert(c.hasAverage()==(metres>=1000));
        if (c.hasAverage()) almost(c.average(),float(cl)*1000/metres);
    }
    // A genuine DPF cycle transition, even when the new counters are bigger.
    d=counters(2000,850000,5850);
    d.put(Distance,198.7f,2000);d.put(Fuel,13.4f,2000);
    Consumption c=measureTrip(m,readMark(d,2000));
    assert(c.coarse && c.valid && c.metres==850000 && c.centilitres==5850);
    almost(c.average(),6.882353f);
    d.clear(LifeFuel);assert(!measureTrip(m,readMark(d,2000)).valid);
    d=counters(2100,6700,62);
    d.clear(Fuel);c=measureTrip(m,readMark(d,2100));
    assert(c.coarse && c.valid && !c.hasAverage());
    d=counters(2500,10000,59);
    d.clear(Fuel);c=measureTrip(m,readMark(d,2500));
    assert(c.coarse && c.hasAverage() && c.centilitres==50);
    d.clear(LifeDistance);d.put(OdoKm,120010,2500);
    assert(!measureTrip(m,readMark(d,2500)).valid);
    d=counters(3000,15100,99);
    d.metres=1000;assert(!measureTrip(m,readMark(d,3000)).valid);
    d=counters(3100,22500,100);d.put(LifeFuel,100,3100);
    assert(!measureTrip(m,readMark(d,3100)).valid);
    assert(!readMark(d,9100).flags);
    d=counters(10000);d.put(Fuel,10,12000);d.put(LifeFuel,6000,12000);
    assert(!(readMark(d,12000).flags&(DpfPair|HalfLitres)));
    puts("PASS   2001 consumption deltas, coarse counters after DPF rollover, source mismatch, stale pairs and odometer rollback");
}
void periods() {
    State s; reset(s,false);FuelMonitor m={};
    Snapshot d=counters(100,0,0,2);
    d.clear(LifeDistance);d.clear(LifeFuel);
    m.update(s,d,100);
    showPage(s,Economy);
    d=counters(420100,10100,67,422);
    m.update(s,d,420100);
    assert(d.fuel.nearStart && d.fuel.rows[SinceStart].centilitres==67);
    assert(d.fuel.rows[SinceStart].metres==10100);
    // The timer restarts. Ignore the first mixed packet on the boundary.
    d=counters(421100,10120,69,1);
    m.update(s,d,421100);
    assert(!d.fuel.rows[SinceStart].valid);
    d=counters(422100,10120,69,2);
    m.update(s,d,422100);
    assert(d.fuel.nearStart && d.fuel.rows[SinceStart].metres==0);
    FuelMonitor late={};
    d=counters(900,15810,100,549);
    late.update(s,d,900);
    assert(!d.fuel.nearStart && d.fuel.rows[SinceStart].valid);
    d=counters(2000,15840,102,550);
    late.update(s,d,2000);
    assert(d.fuel.rows[SinceStart].metres==30 && !d.fuel.rows[SinceStart].hasAverage());
    d.put(Fuel,9,3550);
    late.update(s,d,3550);
    assert(d.fuel.rows[SinceStart].centilitres==2);
    late.update(s,d,11000);
    assert(!d.fuel.rows[SinceStart].valid && !d.fuel.rows[SinceRegen].valid);
    d=counters(0xfffffff0u,0,0,3);
    FuelMonitor wrap={};wrap.update(s,d,0xfffffff0u);wrap.update(s,d,30);
    assert(d.fuel.nearStart && d.fuel.rows[SinceStart].valid);
    s.prefs.six=true;wrap.book.cylinders=4;wrap.book.fill=readMark(d,30);
    wrap.update(s,d,55);assert(!d.fuel.rows[SinceFill].valid && d.fuel.possibleReset);
    puts("PASS   start versus late opening, engine restart, non-simultaneous replies, expiry, wraparound and motor change");
}
void fileChecks() {
    char dir[]="/tmp/bimmer-diesel-fuel-XXXXXX";
    assert(mkdtemp(dir));
    FuelBook b={};
    assert(loadFuel(dir,b) && !b.fill.flags);
    b.fill=readMark(counters(300),300);
    b.trip=readMark(counters(400,20000,130),400);
    b.cents=749;b.currency=1;b.cylinders=4;
    b.lastFill=Consumption{500000,3075,true,false};
    assert(saveFuel(dir,b));
    FuelBook saved={};
    assert(loadFuel(dir,saved) && saved.cents==749 && saved.currency==1 &&
        saved.lastFill.centilitres==3075 && saved.trip.metres==120020031 && saved.cylinders==4);
    FuelMonitor reloaded={};reloaded.book=saved;
    State s;reset(s,false);showPage(s,Economy);
    Snapshot d=counters(600,150000,1020,28);reloaded.update(s,d,600);
    assert(d.fuel.rows[SinceFill].metres==150000 && d.fuel.rows[CustomTrip].metres==130000);
    almost(d.fuel.rows[SinceFill].average(),6.8f);
    b.cents=99999;assert(!saveFuel(dir,b));assert(loadFuel(dir,saved) && saved.cents==749);
    char path[512];snprintf(path,sizeof(path),"%s/fuel.bin",dir);
    FILE *f=fopen(path,"r+b");assert(f);
    unsigned char data[144];assert(fread(data,1,sizeof(data),f)==sizeof(data) && fgetc(f)==EOF);
    for (size_t i=0;i<sizeof(data);i++) {
        rewind(f);data[i]^=1;assert(fwrite(data,1,sizeof(data),f)==sizeof(data));fflush(f);
        assert(!loadFuel(dir,saved) && saved.cents==749);
        data[i]^=1;
    }
    fclose(f);
    assert(!loadFuel(NULL,b) && !saveFuel("",saved));
    unlink(path);rmdir(dir);
    puts("PASS   reload after 150 km offline, independent fill and trip, malformed files and 144 single-byte corruption cases");
}
void decode() {
    State s;reset(s,false);s.prefs.profile=D83;showPage(s,Economy);
    struct Sample {Signal id;uint16_t did;int bytes;uint32_t raw;float expected;};
    const Sample checks[]={{FlowDde,0x4456,2,109,5.45f},{FlowObd,0xf45e,2,13,.65f},
        {SpeedObd,0xf40d,1,80,80},{Velocity,0x4c14,2,16384,75.0012f},
        {RunSeconds,0xf41f,2,3810,3810},{Tank,0x4458,2,23000,43.86974f},
        {LifeDistance,0x4bcc,4,125000000,125000},{LifeFuel,0x55a0,4,18800,9400},
        {OdoKm,0x46b1,4,125000,125000},{LongAverage,0x44d6,2,147,7.35f}};
    Snapshot d={};
    for (const Sample &spec : checks) {
        for(int mode=0;mode<=(spec.did>=0xf400);++mode) {
            Query q={};assert(query(s,spec.id,mode!=0,q));
            assert(q.ecu==0x12 && q.bytes[0]==(mode?1:0x22));
            assert(q.bytes[q.size-1]==uint8_t(spec.did));
            uint8_t bytes[10]={};
            memcpy(bytes,q.bytes,q.size);bytes[0]+=0x40;
            for (int i=0;i<spec.bytes;i++) bytes[q.size+i]=uint8_t(spec.raw>>(8*(spec.bytes-1-i)));
            const size_t n=q.size+spec.bytes;
            assert(accept(s,q,bytes,n,d,100));
            almost(d.data[spec.id].value,spec.expected);
            assert(!accept(s,q,bytes,n-1,d,100) && !d.has(spec.id,100));
            bytes[1]^=1;
            assert(!accept(s,q,bytes,n,d,100));bytes[1]^=1;
            memset(bytes+q.size,255,spec.bytes);
            assert(!accept(s,q,bytes,n,d,100));
        }
    }
    s.prefs.profile=D75;
    Query q={};assert(!query(s,FlowDde,false,q) && query(s,FlowObd,true,q));
    s.demo=true;assert(!query(s,FlowObd,true,q));
    puts("PASS   fuel DDE/OBD formulas, widths, allowlist, sentinel values and D75 fallback");
}
} // namespace
void testFuel() { decode();maths();periods();fileChecks();controls(); }
