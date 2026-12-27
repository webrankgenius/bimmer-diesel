// SPDX-License-Identifier: MPL-2.0
#include "draw.hpp"
#include "reader.hpp"
#include <assert.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
using namespace diesel;
static void closeTo(float val, float expected, float tol=.001f) {
    assert(val >= expected-tol && val <= expected+tol);
}

static void testSettings() {
    State s;
    reset(s,false);
    assert(!s.demo && !s.prefs.english && !s.prefs.six && s.prefs.profile==Common);
    handle(s,Previous); assert(s.page==Economy);
    handle(s,Next); assert(s.page==Filter);
    handle(s,Next); assert(s.page==Injectors);
    handle(s,Select); assert(s.page==Settings && s.row==Ecu);
    handle(s,Right); assert(s.prefs.profile==D83);
    handle(s,Left); assert(s.prefs.profile==Common);
    handle(s,Left); assert(s.prefs.profile==D75);
    handle(s,Up); handle(s,Select); assert(cylinders(s)==6);
    handle(s,Up); handle(s,Select); assert(s.prefs.english);
    handle(s,Previous); handle(s,Select); assert(s.demo);
    handle(s,Back); assert(s.page==Injectors);
    handle(s,Tap,1200,460); assert(s.page==Settings);
    handle(s,Tap,1000,SettingsY+RowH+9); assert(cylinders(s)==4);
    handle(s,Tap,-2,500); assert(s.page==Settings);
    handle(s,Menu); assert(s.page==Injectors);
    assert(!handle(s,Back));
    assert(!handle(s,Exit));
    handle(s,Tap,W/Pages,NavY); assert(s.page==Injectors);
    handle(s,Menu); s.prefs.profile=Common;
    handle(s,Tap,860,SettingsY+Ecu*RowH+24);assert(s.prefs.profile==D75);
    handle(s,Tap,1214,SettingsY+Ecu*RowH+24);assert(s.prefs.profile==Common);
    handle(s,Back);assert(s.page==Injectors);
    s.detected=6; assert(!mismatch(s));
    s.demo=false; assert(mismatch(s));
    Signal items[Count];
    assert(plan(s,items)==0);
    handle(s,Tap,449,199); assert(s.page==Settings && s.row==Motor);
    handle(s,Select); assert(!mismatch(s));
    handle(s,Back); assert(s.page==Injectors);
    for (unsigned i=0;i<32;++i) {
        const unsigned code=0xbd010000u+i;
        Preferences t={};
        const bool ok=decodePrefs(t,code);
        assert(ok==(((i>>2)&3)!=3));
        if(ok) assert(encodePrefs(t)==code);
    }
    assert(!decodePrefs(s.prefs,0));
    assert(!decodePrefs(s.prefs,0xbd011000u));
    assert(readCylinderCount("{\"info\":{\"numberOfGears\":8,\"numberOfCylinders\":6,\"displacement\":2993}}")==6);
    assert(readCylinderCount("{ \"numberOfCylinders\" :  4 }")==4);
    assert(readCylinderCount("{ \"numberOfCylinders\":12}")==12);
    assert(!readCylinderCount("{\"numberOfCylinders\":\"6\"}"));
    assert(!readCylinderCount("{\"numberOfCylinders\":6.1}"));
    assert(!readCylinderCount("{\"numberOfCylinders\":99}"));
    assert(!readCylinderCount(NULL));
    char temp[]="build/pref-test-XXXXXX";
    assert(mkdtemp(temp));
    Preferences restored={};
    assert(!loadPreferences(temp,restored));
    assert(savePreferences(temp,s.prefs));
    assert(loadPreferences(temp,restored));
    assert(encodePrefs(restored)==encodePrefs(s.prefs));
    char file[128];
    snprintf(file,sizeof(file),"%s/preferences.bin",temp);
    FILE *f=fopen(file,"ab"); assert(f); fputc('x',f); fclose(f);
    assert(!loadPreferences(temp,restored));
    assert(!savePreferences("",s.prefs));
    remove(file); remove(temp);
}

static void testPlan() {
    for(int six=0;six<2;++six) for(int profile=0;profile<Profiles;++profile) {
        State s;
        reset(s,false);
        s.prefs.six=six;
        s.prefs.profile=Profile(profile);
        Signal items[Count];
        for(int p=0;p<Pages;++p) {
            showPage(s,Page(p));
            const int count=plan(s,items);
            assert(count>=0 && count<=Count);
            if(p==Settings)assert(!count);
            int corrections=0;
            for(int j=0;j<count;++j) {
                for(int k=0;k<j;++k) assert(items[j]!=items[k]);
                Query q={};
                assert(query(s,items[j],false,q));
                assert(q.bytes[0]==0x22 && q.size==3);
                assert(q.ecu==(p==Transmission ? 0x18 : 0x12));
                if(items[j]>=Inj1 && items[j]<=Inj6) {
                    assert(q.bytes[1]==0x55 && q.bytes[2]==0x91+corrections);
                    ++corrections;
                }
                const bool fallback=items[j]==Egr || items[j]==Trigger || items[j]==ModuleVolts ||
                    items[j]==FlowObd || items[j]==SpeedObd || items[j]==RunSeconds;
                assert(query(s,items[j],true,q)==fallback);
                if(q.size==2) assert(q.bytes[0]==1 && (q.bytes[1]==0x8b || q.bytes[1]==0x2c ||
                    q.bytes[1]==0x42 || q.bytes[1]==0x5e || q.bytes[1]==0x0d || q.bytes[1]==0x1f));
            }
            if(p==Injectors) assert(corrections==(profile==Common ? 0 : six?6:4));
            if(p==Battery) assert(eligible(s,Soc)==(profile==D83));
            s.demo=true; assert(plan(s,items)==0); s.demo=false;
        }
        showPage(s,Transmission); s.prefs.egs=false; assert(!plan(s,items));
        showPage(s,Injectors); s.detected=six?4:6; assert(!plan(s,items));
    }
}

static void testIdentification() {
    State s; reset(s,false); showPage(s,Injectors);
    uint8_t bytes[]={0x62,0xf1,0x50,0x0f,0x26,0x78};
    assert(!parseIndex(bytes,5) && !parseIndex(NULL,6) && !parseIndex(bytes,7));
    s.ddeIndex=parseIndex(bytes,6);
    assert(activeProfile(s)==D83 && eligible(s,Inj4) && !eligible(s,Inj5));
    s.prefs.profile=D75;
    assert(profileConflict(s) && !eligible(s,Inj1) && !eligible(s,Rpm));
    s.prefs.profile=Common;
    s.ddeIndex=0x0f1f80;
    assert(activeProfile(s)==D75 && eligible(s,Inj1));
    s.ddeIndex=0x0f1f81;
    assert(activeProfile(s)==Common && !eligible(s,Inj1));
    char text[7];indexText(text,s.ddeIndex);assert(!strcmp(text,"0F1F81"));
    assert(!strcmp(gearboxName(0x0f21d0),"GSZFB1") && !strcmp(gearboxName(0x0f25d0),"GSZFBCE"));
    s.prefs.profile=D83;
    assert(!profileConflict(s) && eligible(s,Inj1));
}
static void testDecode() {
    State s;
    reset(s,false);
    Snapshot out={};
    Query q={};
    assert(query(s,Soot,false,q));
    const uint8_t soot[]={0x62,0x44,0xbe,0x04,0x00};
    const uint8_t allff[]={0x62,0x44,0xbe,0xff,0xff};
    const uint8_t bad[]={0x62,0x44,0xbd,0x04,0x00};
    const uint8_t negative[]={0x7f,0x22,0x31};
    assert(accept(s,q,soot,5,out,1234));
    closeTo(out.data[Soot].value,15.6252f);
    assert(out.has(Soot,1234) && !out.has(Soot,1234+MaxAgeMs));
    assert(!accept(s,q,bad,5,out,1234));
    assert(!out.data[Soot].valid);
    assert(!accept(s,q,allff,5,out,1234));
    assert(!accept(s,q,negative,3,out,1234));
    assert(!accept(s,q,soot,4,out,1234));
    assert(!accept(s,q,soot,6,out,1234));
    assert(!accept(s,q,NULL,0,out,1234));
    assert(query(s,Distance,false,q));
    const uint8_t km[]={0x62,0x44,0xbf,0x00,0x01,0x86,0xa0};
    assert(accept(s,q,km,7,out,101)); closeTo(out.data[Distance].value,100);
    assert(query(s,Trigger,false,q));
    uint8_t pid[]={0x62,0xf4,0x8b,0x13,3,204,1,2,3,4};
    assert(accept(s,q,pid,10,out,100)); closeTo(out.data[Trigger].value,80);
    assert(out.data[Regeneration].value==Active);
    pid[4]=1; assert(accept(s,q,pid,10,out,101)); assert(out.data[Regeneration].value==Passive);
    pid[3]=1; assert(accept(s,q,pid,10,out,102)); assert(out.data[Regeneration].value==On);
    assert(!out.has(Trigger,102));
    pid[4]=0; assert(accept(s,q,pid,10,out,103)); assert(out.data[Regeneration].value==Off);
    pid[3]=0; assert(!accept(s,q,pid,10,out,104)); assert(!out.has(Regeneration,104));
    pid[3]=0x10; pid[5]=255; pid[1]=0x41;
    assert(query(s,Trigger,true,q) && accept(s,q,pid+1,9,out,104));
    closeTo(out.data[Trigger].value,100);
    assert(!out.has(Regeneration,104));
    assert(!accept(s,q,pid+1,8,out,105));
    showPage(s,Injectors);
    assert(!query(s,Inj1,false,q));
    s.prefs.profile=D83;
    assert(!query(s,Inj5,false,q));
    s.prefs.six=true;
    for(int i=0;i<6;++i) {
        const Signal id=Signal(Inj1+i);
        uint8_t frame[]={0x62,0x55,uint8_t(0x91+i),0x80,0x18};
        assert(query(s,id,false,q));
        assert(accept(s,q,frame,5,out,12)); closeTo(out.data[id].value,.25f);
        frame[3]=0x7f;frame[4]=0xe6;
        assert(accept(s,q,frame,5,out,13)); closeTo(out.data[id].value,-.25f);
        frame[3]=0x7f;frame[4]=0xff;
        assert(accept(s,q,frame,5,out,14)); closeTo(out.data[id].value,0);
        frame[3]=0x80;frame[4]=0x64;s.prefs.profile=D75;
        assert(accept(s,q,frame,5,out,15)); closeTo(out.data[id].value,.313136f);
        s.prefs.profile=D83;
    }
    const uint8_t sixth[]={0x62,0x55,0x96,0x80,0x18};
    s.prefs.six=false;
    assert(!accept(s,q,sixth,sizeof(sixth),out,16));
    assert(!out.has(Inj6,16));
    showPage(s,Transmission);
    assert(query(s,Gear,false,q));
    uint8_t gear[]={0x62,0x60,0x0c,0xff};
    assert(accept(s,q,gear,4,out,20) && out.data[Gear].value==-1);
    gear[3]=254; assert(!accept(s,q,gear,4,out,20));
    gear[3]=0; assert(!accept(s,q,gear,4,out,20));
    gear[3]=8; assert(accept(s,q,gear,4,out,20)); closeTo(out.data[Gear].value,8);
    assert(query(s,Atf,false,q));
    const uint8_t atf[]={0x62,0x60,0x00,120};
    assert(accept(s,q,atf,4,out,999)); closeTo(out.data[Atf].value,80);
    showPage(s,Battery); assert(query(s,Soc,false,q));
    const uint8_t soc[]={0x62,0x43,0xc2,208};
    assert(accept(s,q,soc,4,out,999)); closeTo(out.data[Soc].value,81);
    out.put(Rail,3,0xfffffff0u); assert(out.has(Rail,7)); assert(!out.has(Rail,6500));
}

static void testGear() {
    Snapshot d={};
    char text[8];
    d.put(Gear,1,1000);
    assert(!strcmp(d.gearText(text,1000),"—"));
    d.put(Selector,8,1000); d.put(ParkLock,1,1000);
    assert(!strcmp(d.gearText(text,1000),"P"));
    d.clear(Selector);
    assert(!strcmp(d.gearText(text,1000),"P"));
    d.put(Selector,5,1000);assert(!strcmp(d.gearText(text,1000),"—"));
    d.put(ParkLock,2,1000);assert(!strcmp(d.gearText(text,1000),"—"));
    d.put(ParkLock,0,1000);
    assert(!strcmp(d.gearText(text,1000),"D1"));
    d.put(Selector,6,1000);assert(!strcmp(d.gearText(text,1000),"N"));
    d.put(Selector,7,1000);assert(!strcmp(d.gearText(text,1000),"R"));
    d.put(Selector,5,1000);d.put(Gear,-1,1000);assert(!strcmp(d.gearText(text,1000),"D"));
    d.put(Gear,8,1000);assert(!strcmp(d.gearText(text,1000),"D8"));
    d.put(Selector,5,1600);assert(!strcmp(d.gearText(text,1600),"D"));
    assert(!strcmp(d.gearText(text,3000),"—"));
    d.put(CdsGear,3,3000);assert(!strcmp(d.gearText(text,3000),"P"));
    d.put(CdsGear,1,3000);assert(!strcmp(d.gearText(text,3000),"N"));
    d.put(CdsGear,2,3000);assert(!strcmp(d.gearText(text,3000),"R"));
    d.put(CdsGear,12,3000);assert(!strcmp(d.gearText(text,3000),"D8"));
    d.put(Selector,8,3000);assert(!strcmp(d.gearText(text,3000),"P"));
    assert(!strcmp(d.gearText(text,4399),"—"));
    State s; reset(s,false); showPage(s,Transmission);
    Query q={};
    uint8_t raw[]={0x62,0x63,0xed,8};
    for(int i=0;i<256;++i) {
        raw[2]=0xed;raw[3]=uint8_t(i);
        assert(query(s,Selector,false,q));
        assert(accept(s,q,raw,4,d,20)==(i>=5 && i<=8));
        raw[2]=0xf0;
        assert(query(s,ParkLock,false,q));
        assert(accept(s,q,raw,4,d,20)==(i<=2));
        raw[2]=0xf3;
        assert(query(s,HotMode,false,q));
        assert(accept(s,q,raw,4,d,20)==(i<=2));
    }
    puts("PASS   P with gear 1, lock conflicts, P/R/N/D, stale values and all 256 selector/lock/protection bytes");
}

static void testCds() {
    CdsSample rpm={}, gear={};
    Snapshot d={};
    rpm.receive("{\"RPMSpeed\":933}",1,true,10);
    rpm.apply(d,true,11); assert(!d.has(Rpm,11));
    rpm.receive("{\"RPMSpeed\":956}",2,true,32);
    rpm.apply(d,true,37); assert(d.has(Rpm,37) && d.data[Rpm].value==956);
    d.put(Rpm,850,40);
    rpm.apply(d,true,46);assert(d.data[Rpm].value==850);
    d.clear(Rpm);
    rpm.receive("{\"RPMSpeed\":956}",2,true,720);rpm.apply(d,true,730);assert(!d.has(Rpm,730));
    rpm.receive("{\"RPMSpeed\":0}",3,true,800);rpm.apply(d,true,800);assert(d.has(Rpm,800));
    rpm.receive("{\"RPMSpeed\":65535}",4,true,900);assert(!rpm.reading.valid);
    gear.receive("{\"gear\":1}",8,false,34);
    gear.receive("{\"gear\":3}",9,false,60); gear.apply(d,false,64);
    char out[5];assert(!strcmp(d.gearText(out,64),"P"));
    gear.receive("{\"gear\":4}",10,false,65);assert(!gear.reading.valid);
    gear.receive("{\"gear\":5.7}",11,false,66);assert(!gear.reading.valid);
    gear.receive("{\"gear\":12}",1,false,70);assert(!gear.reading.valid);
    puts("PASS   CDS sequence, cache, out-of-range values and precedence");
}

static void testAlternateAndGroup() {
    State s;reset(s,false);showPage(s,Battery);
    Snapshot d={};
    Query q={};
    assert(!query(s,BusTemp,false,q));
    s.prefs.profile=D75;
    assert(!query(s,EnergyVolts,false,q));
    s.prefs.profile=D83;
    assert(query(s,EnergyVolts,false,q));
    uint8_t raw[]={0x62,0x43,0xc1,0x35,0x84}; // 13700 mV
    assert(accept(s,q,raw,5,d,21));closeTo(d.data[EnergyVolts].value,13.7f);
    assert(query(s,EnergyAmps,false,q)); raw[2]=0xc0;raw[3]=0x7f;raw[4]=0xff;
    assert(accept(s,q,raw,5,d,22));closeTo(d.data[EnergyAmps].value,0);
    assert(d.source(Volts,22)==EnergyVolts && d.source(Amps,22)==EnergyAmps);
    d.put(Supply,14,30); d.put(BusVolts,14.01f,31);assert(d.source(Volts,31)==BusVolts);
    d.put(Volts,14.07f,32);assert(d.source(Volts,32)==Volts && !needed(d,BusVolts,32));
    d.clear(Volts); d.clear(BusVolts); d.clear(EnergyVolts);
    assert(d.source(Volts,32)==Supply && assess(s,d,32).verdict==Partial);
    assert(d.source(Volts,7032)==Volts && assess(s,d,7032).verdict==Missing);
    assert(query(s,ModuleVolts,true,q));
    const uint8_t module[]={0x41,0x42,0x36,0xb0};
    assert(accept(s,q,module,4,d,7500));closeTo(d.data[ModuleVolts].value,14);
    assert(d.source(Volts,7500)==ModuleVolts && assess(s,d,7500).verdict==Partial);
    handle(s,Down);assert(s.sources);handle(s,Back);assert(!s.sources && s.page==Battery);
    handle(s,Tap,980,274);assert(s.sources);handle(s,Select);assert(!s.sources);
    showPage(s,Turbo);
    Group g={};assert(groupQuery(s,g) && g.count==4 && g.ecu==0x12);
    uint8_t batch[]={0x62,0x48,0x41,0x26,0x66,0x42,0xc8,0x40,0x00,
        0x4d,0x67,0x80,0x00,0x42,0x7f,0x25,0x00,0};
    for (size_t n=0;n<sizeof(batch)-1;++n)assert(!acceptGroup(s,g,batch,n,d,70));
    assert(!acceptGroup(s,g,batch,sizeof(batch),d,70));
    assert(acceptGroup(s,g,batch,sizeof(batch)-1,d,71));
    closeTo(d.data[TurboSpeed].value,125001.9f,.1f);
    assert(!d.has(RelativeBoost,71));
    d.put(Atmos,1000,72);d.derive(72);closeTo(d.data[RelativeBoost].value,.5f);
    assert(d.has(BoostError,72));
    batch[4]=0;batch[10]=0x63;
    assert(!acceptGroup(s,g,batch,sizeof(batch)-1,d,73));
    assert(d.data[Boost].time==71);
    g.count=99;assert(!acceptGroup(s,g,batch,sizeof(batch)-1,d,73));
    d.put(Boost,1800,800);d.derive(800);assert(!d.has(BoostError,800));
    d.derive(3000);assert(!d.has(RelativeBoost,3000));
    puts("PASS   battery source priority, malformed multi-DID replies, atomic commit, skew and relative pressure");
}

static void testStatus() {
    State s; reset(s,true);
    for(int bits=0;bits<256;++bits) {
        s.prefs.ranges=uint8_t(bits);
        Preferences decoded = {};
        assert(decodePrefs(decoded,encodePrefs(s.prefs)) && decoded.ranges==bits);
    }
    reset(s,true);
    for(int page=0;page<Settings;++page) {
        showPage(s,Page(page));
        Snapshot data={};
        Telemetry trace={};
        assert(assess(s,data,0).verdict==Missing);
        handle(s,Up);
        assert(s.info && s.page==Page(page));
        handle(s,Next);
        if (rangeSlot(s.page)>=0) assert(preset(s)==1);
        handle(s,Tap,733,250);
        if (rangeSlot(s.page)>=0) assert(preset(s)==0);
        handle(s,Back);assert(!s.info && s.page==Page(page));
        handle(s,Tap,683,35);assert(s.info);handle(s,Select);assert(!s.info);
        simulate(s,data,5);
        assert(assess(s,data,5).verdict==Within);
        assert(assess(s,data,8000).verdict==Missing);
        s.example=true;
        for(unsigned t=0;t<=2700;t+=30) {
            simulate(s,data,t); trace.update(s,data,t);
            if (t<2000 && rangeSlot(s.page)>=0) assert(trace.result.verdict==Settling);
        }
        assert(trace.result.verdict==(page==Filter ? Within : page==Transmission ? Protection :
                                      page==Economy ? Partial : Outside));
        if(page==Injectors) {
            assert(trace.result.cylinder==2);
            data.clear(Inj1);assert(assess(s,data,2700).verdict==Partial);
            data.put(Coolant,55,2700);assert(assess(s,data,2700).verdict==NeedIdle);
        }
        if(page==Turbo) {
            assert(trace.used>22 && trace.used<=34);
            int before=trace.used; trace.update(s,data,2900);assert(trace.used==before);
            data.clear(BoostSet);trace.update(s,data,3000);assert(trace.result.verdict==Partial);
        }
        s.example=false;
        trace.update(s,data,12000); assert(trace.result.verdict==Missing);
    }
    showPage(s,Battery);s.example=true;
    Snapshot data={};simulate(s,data,10);
    Telemetry trace={};
    for(unsigned t=10;t<=3100;t+=15) {
        trace.update(s,data,t);assert(trace.result.verdict==Settling);
    }
    trace.update(s,data,6500);assert(trace.result.verdict==Missing);
    showPage(s,Engine);simulate(s,data,7000);trace.update(s,data,7000);
    data.put(RailSet,1600,7100);trace.update(s,data,7100);assert(trace.result.verdict==Settling);
    puts("PASS   all 256 range choices, seven status pages, persistence, no alerts on frozen data and warm idle gating");
}

static uint32_t pixels[W*H];
static void testRender() {
    char text[24];
    number(text,.046f,2,true,true);assert(!strcmp(text,"+0,05"));
    number(text,-.001f,2,true);assert(!strcmp(text,"0.00"));
    number(text,-1.34f,1,true);assert(!strcmp(text,"-1.3"));
    number(text,23,0); assert(!strcmp(text,"23"));
    for (int six=0;six<2;++six) for(int en=0;en<2;++en) {
        State s;
        reset(s,true);
        s.prefs.six=six;
        s.prefs.english=en;
        Snapshot data={};
        for(int p=0;p<Pages;++p) {
            showPage(s,Page(p));
            for(int mode=0;mode<5;++mode) {
                const uint32_t now=mode==1?71000:5400;
                s.demo=mode<2;
                s.detected=mode==3 ? (six?4:6) : 0;
                simulate(s,data,now);
                if(s.demo) {
                    assert(data.has(Inj4,now) && data.has(Inj6,now)==bool(six));
                    assert(data.data[Regeneration].value==(mode==1?Active:Off));
                } else assert(!data.any(s.page,now));
                if(mode==4)for(int i=0;i<Count;++i)data.put(Signal(i),9999,now);
                render(pixels,s,data,now);
                assert(pixels[33] && pixels[W*H-1]);
            }
        }
    }
}
static void testRegenerationIndependence() {
    State s; reset(s,false);
    Snapshot out={};
    Query q={};
    for(int mode=0;mode<2;++mode) {
        assert(query(s,Trigger,mode!=0,q));
        uint8_t bytes[10]={};
        for(size_t j=0;j<q.size;++j) bytes[j]=q.bytes[j];
        bytes[0]+=0x40;
        uint8_t *d=bytes+q.size;
        // Exact 100% threshold, unchanged low exhaust temperature, off for
        // four simulated minutes. Neither time nor C must imply activity.
        d[0]=0x13;d[1]=0;d[2]=255;
        for(uint32_t t=10;t<240010;t+=1500) {
            out.put(Soot,8.5f,t);out.put(Exhaust,130,t);
            assert(accept(s,q,bytes,q.size+7,out,t));
            assert(out.has(Trigger,t)&&out.has(Regeneration,t));
            closeTo(out.data[Trigger].value,100);
            assert(out.data[Regeneration].value==Off && assess(s,out,t).verdict==Within);
            assert(out.dpf.valid && out.dpf.mode01==bool(mode) && out.dpf.progress==255);
        }
        // Every possible percentage byte and all four supported flag pairs.
        for(int raw=0;raw<256;++raw) for(int b=0;b<4;++b) {
            d[0]=0x13;d[1]=uint8_t(b);d[2]=uint8_t(raw);
            assert(accept(s,q,bytes,q.size+7,out,250000));
            assert(out.data[Regeneration].value==(b==1?Passive:b==3?Active:Off));
            assert(assess(s,out,250000).verdict==((b&1)?Regenerating:Within));
            assert(!out.has(Regeneration,250000+MaxAgeMs));
        }
        d[0]=0x10;d[1]=0;d[2]=255;
        assert(accept(s,q,bytes,q.size+7,out,260000));
        assert(out.has(Trigger,260000) && !out.has(Regeneration,260000));
        assert(assess(s,out,260000).verdict==Partial);
        d[0]=1;d[1]=1;
        assert(accept(s,q,bytes,q.size+7,out,260010));
        assert(!out.has(Trigger,260010) && out.data[Regeneration].value==On);
        assert(assess(s,out,260010).verdict==Regenerating);
        d[0]=0x13;
        for(int bad=16;bad<256;++bad) {
            d[1]=uint8_t(bad);
            assert(!accept(s,q,bytes,q.size+7,out,260012));
            assert(!out.dpf.valid && !out.has(Regeneration,260012) && !out.has(Trigger,260012));
        }
        d[0]=0x93;d[1]=3;
        assert(!accept(s,q,bytes,q.size+7,out,260013));
        assert(!out.dpf.valid && !out.has(Regeneration,260013));
    }
    assert(handle(s,Tap,1004,370) && s.info);assert(handle(s,Back) && !s.info);
    assert(handle(s,Down) && s.info);assert(handle(s,Back) && !s.info);
    puts("PASS   UDS and OBD, 100% stable while off, 2048 trigger/status pairs, unknown state, corruption and expiry");
}
void testFuel();
int main() {
    testFuel();
    setbuf(stdout,NULL);
    puts("preferences"); testSettings(); puts("plan"); testPlan(); puts("auto / decode"); testIdentification(); testDecode(); testRegenerationIndependence(); testGear(); testCds(); testAlternateAndGroup(); testStatus(); puts("views"); testRender();
    puts("PASS   settings, read allowlists, both DDE scales, negative replies, expiry, 160 rendered states");
}
