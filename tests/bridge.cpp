// SPDX-License-Identifier: MPL-2.0
// Local peer on the official SDK's diagnostic datagram channel. No car needed.
#include "reader.hpp"
#include <nbt/app/clock.hpp>
#include <nbt/diag_wire.h>
#include <assert.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
using namespace diesel;
static int peer;
static uint8_t bytes[128];
static bool pending(int ms) {
    pollfd p={peer,POLLIN,0};
    return poll(&p,1,ms)==1 && (p.revents & POLLIN);
}
static nbt_diag_request request(int ecu,int did,int count=1) {
    assert(pending(2500));
    const ssize_t len=recv(peer,bytes,sizeof(bytes),0);
    nbt_diag_request q;
    assert(len>0 && !nbt_diag_request_decode(bytes,size_t(len),&q));
    assert(q.timeout_ms==550 && q.ecu==ecu);
    if (did<256) assert(q.size==2 && q.uds[0]==1 && q.uds[1]==did);
    else assert(q.size==size_t(1+2*count) && q.uds[0]==0x22 && q.uds[1]==(did>>8) && q.uds[2]==(did&255));
    return q;
}
static void reply(const nbt_diag_request &q,const uint8_t *payload,size_t size,int status=NBT_DIAG_OK) {
    uint8_t msg[128];
    int n=nbt_diag_reply_encode(q.ecu,q.id,uint8_t(status),NBT_DIAG_VIA_HSFZ,
        payload,size,msg,sizeof(msg));
    assert(n>0 && send(peer,msg,size_t(n),0)==n);
}
static void pos(const nbt_diag_request &q,int raw,int count=2) {
    uint8_t msg[16]={};
    memcpy(msg,q.uds,q.size);
    msg[0]+=0x40;
    for(int i=0;i<count;++i) msg[q.size+i]=uint8_t(unsigned(raw)>>(8*(count-1-i)));
    reply(q,msg,q.size+count);
}
static void waitFor(Reader &reader,State &s,Signal id,Snapshot &out) {
    for(int i=0;i<100;++i) {
        reader.update(s,out);
        if(out.has(id,uint32_t(nbt::app::monotonic_ms())))return;
        usleep(3000);
    }
    assert(false && "missing sensor");
}
int main() {
    setbuf(stdout,NULL);
    int pair[2];
    assert(socketpair(AF_UNIX,SOCK_DGRAM,0,pair)==0);
    peer=pair[1]; assert(peer!=10);
    if(pair[0]!=10){assert(dup2(pair[0],10)==10);close(pair[0]);}
    setenv("NBT_DIAG_FD","10",1);
    State s;
    reset(s,false); s.prefs.six=true; s.prefs.profile=Common;
    showPage(s,Injectors);
    Reader reader;
    Snapshot data={};
    assert(reader.start(s));
    pos(request(0x12,0xf150),0x0f1ff0,3);
    for(int i=0;i<6;++i)pos(request(0x12,0x5591+i),32767+10*(i+1));
    waitFor(reader,s,Inj6,data);
    assert(activeProfile(s)==D83 && s.ddeIndex==0x0f1ff0 && s.prefs.profile==Common);
    for(int i=0;i<6;++i) {
        assert(data.data[Inj1+i].valid);
        float val=data.data[Inj1+i].value;
        assert(val>.1f*(i+1)-.0001f && val<.1f*(i+1)+.0001f);
    }
    // A reply from the old engine configuration cannot enter the new frame.
    nbt_diag_request late=request(0x12,0x427f);
    s.prefs.six=false;
    reader.update(s,data);assert(!data.any(Injectors,uint32_t(nbt::app::monotonic_ms())));
    pos(late,8300);
    for(int i=0;i<4;++i)pos(request(0x12,0x5591+i),32767-10*i);
    waitFor(reader,s,Inj4,data);
    assert(!data.data[Inj5].valid && !data.data[Inj6].valid && !data.data[Rpm].valid);
    pos(request(0x12,0x427f),8356);
    waitFor(reader,s,Rpm,data);
    assert(data.data[Rpm].value>760);
    puts("PASS   six channels, switch to four, late packet discarded");
    s.demo=true; reader.update(s,data);
    assert(!pending(350));
    s.demo=false; s.detected=6; reader.update(s,data);
    assert(!pending(320));
    s.detected=4; showPage(s,Settings); reader.update(s,data);
    assert(!pending(320));
    puts("PASS   demo, cylinder mismatch and settings are silent");
    showPage(s,Filter);reader.update(s,data);
    pos(request(0x12,0x44be),1024);
    pos(request(0x12,0x44bd),1600);
    pos(request(0x12,0x44ed),22150);
    pos(request(0x12,0x44ef),12000);
    pos(request(0x12,0x44bf),284000,4);
    pos(request(0x12,0x44c7),423);
    uint8_t negative[]={0x7f,0x22,0x31};
    reply(request(0x12,0xf48b),negative,sizeof(negative));
    pos(request(0x12,0x44bc),1810);
    pos(request(0x12,0x4b52),35147);
    pos(request(0x12,0xf41f),6);
    pos(request(0x12,0x44be),1024);
    pos(request(0x12,0x44ed),21999);
    pos(request(0x12,0x44ef),12012);
    uint8_t sae[]={0x41,0x8b,0x13,3,204,0,0,0,0};
    reply(request(0x12,0x8b),sae,sizeof(sae));
    waitFor(reader,s,Trigger,data);
    assert(data.data[AvgStart].value>23.79f && data.data[AvgStart].value<23.81f);
    assert(data.data[Regeneration].value==Active && data.data[Trigger].value==80);
    puts("PASS   read-only DPF cycle, UDS negative response and PID 8B fallback");
    showPage(s,Battery);reader.update(s,data);
    reply(request(0x12,0x428d),negative,sizeof(negative));
    reply(request(0x12,0x4286),negative,sizeof(negative));
    reply(request(0x12,0x428c),negative,sizeof(negative));
    pos(request(0x12,0x43c2),208,1);
    pos(request(0x12,0x4201),36983);
    pos(request(0x12,0x5866),14390);
    pos(request(0x12,0x5867),32950);
    pos(request(0x12,0x5868),151,1);
    waitFor(reader,s,BusTemp,data);
    uint32_t t=uint32_t(nbt::app::monotonic_ms());
    assert(data.outcome[Volts].reply==Rejected && data.outcome[Volts].reason==0x31);
    assert(data.outcome[BusVolts].reply==Sampled && data.outcome[BusAmps].reply==Sampled);
    assert(data.source(Volts,t)==BusVolts && data.source(Amps,t)==BusAmps && data.source(CellTemp,t)==BusTemp);
    assert(data.data[BusVolts].value>14.38f && data.data[BusVolts].value<14.40f);
    assert(data.data[BusAmps].value>9.49f && data.data[BusAmps].value<9.51f);
    assert(data.data[BusTemp].value==25 && !data.has(Volts,t));
    pos(request(0x12,0x4201),36988);
    puts("PASS   three missing IBS fields, D83 alternate 14.39 V, +9.5 A and 25 C, redundant reads skipped");

    showPage(s,Engine);reader.update(s,data);
    const uint8_t rpmGroup[]={0x62,0x42,0x7f,0x22,0x30,0x47,0x48,0x1b,0x19,
        0x47,0x15,0x1b,0x15,0x48,0x41,0x1a,0x01,0x42,0xc8,0x2b,0x11};
    reply(request(0x12,0x427f,5),rpmGroup,sizeof(rpmGroup));
    waitFor(reader,s,BoostSet,data);
    uint32_t initial=data.data[Rpm].time;
    assert(initial==data.data[RailSet].time && initial==data.data[Boost].time);
    pos(request(0x12,0x428e),35400);
    for(int k=0;k<3;++k) reply(request(0x12,0x427f,5),rpmGroup,sizeof(rpmGroup));
    pos(request(0x12,0x461b),18100);
    waitFor(reader,s,Coolant,data);
    uint32_t last=data.data[Rpm].time;
    assert(last>initial && last-initial<1500);
    printf("PASS   grouped engine readings with 3 new RPM samples in %u ms on local simulated bridge\n",unsigned(last-initial));

    showPage(s,Turbo);reader.update(s,data);
    reply(request(0x12,0x4841,4),negative,sizeof(negative));
    pos(request(0x12,0x4841),8999);
    pos(request(0x12,0x42c8),15000);
    pos(request(0x12,0x4d67),21000);
    pos(request(0x12,0x4cf0),32100);
    waitFor(reader,s,Atmos,data);
    t=uint32_t(nbt::app::monotonic_ms());
    data.derive(t);
    assert(data.has(RelativeBoost,t) && data.has(BoostError,t));
    puts("PASS   denied turbo group falls back to single identifiers");
    showPage(s,Economy);reader.update(s,data);
    pos(request(0x12,0x4456),120);
    pos(request(0x12,0x4c14),16384);
    pos(request(0x12,0xf41f),141);
    pos(request(0x12,0x44bf),284000,4);
    pos(request(0x12,0x44bc),1810);
    pos(request(0x12,0x4bcc),180327009,4);
    pos(request(0x12,0x55a0),21246,4);
    pos(request(0x12,0x4458),22020);
    pos(request(0x12,0x44d6),126);
    waitFor(reader,s,LongAverage,data);
    t=uint32_t(nbt::app::monotonic_ms());
    assert(data.metres==180327009 && data.data[LifeFuel].value==10623);
    assert(data.rate(t)==FlowDde && data.speed(t)==Velocity && data.data[FlowDde].value==6);
    assert(data.data[Tank].value>41.9f && data.data[Tank].value<42.1f);
    assert(!data.has(OdoKm,t) && !data.has(FlowObd,t) && !data.has(SpeedObd,t));
    puts("PASS   fuel DDE counters, elapsed time, tank, flow and suppressed alternatives");
    // A second lap simulates unsupported BMW channels and standard PIDs
    // exposed only over service 01. No extra permission or diagnostic session.
    showPage(s,Settings);reader.update(s,data);
    showPage(s,Economy);reader.update(s,data);
    const int refused[]={0x4456,0xf45e,0x4c14,0xf40d,0xf41f};
    for (int id : refused) reply(request(0x12,id),negative,sizeof(negative));
    pos(request(0x12,0x44bf),284000,4);
    pos(request(0x12,0x44bc),1810);
    reply(request(0x12,0x4bcc),negative,sizeof(negative));
    pos(request(0x12,0x46b1),175412,4);
    reply(request(0x12,0x55a0),negative,sizeof(negative));
    pos(request(0x12,0x4458),22020);
    pos(request(0x12,0x44d6),126);
    pos(request(0x12,0x5e),15);
    pos(request(0x12,0x0d),0,1);
    pos(request(0x12,0x1f),145);
    waitFor(reader,s,RunSeconds,data);
    t=uint32_t(nbt::app::monotonic_ms());
    assert(data.rate(t)==FlowObd && data.data[FlowObd].value==.75f);
    assert(data.speed(t)==SpeedObd && data.data[SpeedObd].value==0);
    assert(data.data[OdoKm].value==175412 && !data.has(LifeDistance,t));
    assert(data.data[RunSeconds].value==145 && !data.has(LifeFuel,t));
    puts("PASS   real reader retries standard fuel, speed and time PIDs and uses the whole-km odometer");
    showPage(s,Transmission);reader.update(s,data);
    pos(request(0x18,0xf150),0x0f21d0,3);
    const uint8_t park[]={0x62,0x63,0xed,8,0x60,0x0c,1,0x63,0xf0,1,0x60,0x0a,24,0x60,0x09,23};
    reply(request(0x18,0x63ed,5),park,sizeof(park));
    pos(request(0x18,0x6000),123,1);waitFor(reader,s,Atf,data);
    char label[4];
    t=uint32_t(nbt::app::monotonic_ms());
    assert(data.data[Gear].value==1 && !strcmp(data.gearText(label,t),"P"));
    assert(data.data[Atf].value==83 && s.egsIndex==0x0f21d0);
    (void)request(0x18,0x63ed,5);
    uint64_t start=nbt::app::monotonic_ms();
    reader.stop();
    assert(nbt::app::monotonic_ms()-start<500);
    puts("PASS   EGS channel and cancellation during an unanswered request");
    close(peer); close(10); unsetenv("NBT_DIAG_FD");
    Reader offline;
    assert(!offline.start(s));
    offline.update(s,data);
    assert(data.link==Unavailable && !data.data[Atf].valid);
}
