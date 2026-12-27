// SPDX-License-Identifier: MPL-2.0
#include "draw.hpp"
#include "fuel.hpp"

namespace diesel {
namespace {
const Color Muted=0x9ab3c9, White=0xf2f7fc, Ice=0x82deff, Sky=0x32baff, Teal=0x56e1c0,
            Gold=0xffc169, Rule=0x25394b, Surface=0x0d1a26;
struct FuelScreen {
    Canvas c;
    const State &s;
    const Snapshot &d;
    uint32_t now;
    const Telemetry *history;
    const FuelView &v;
    const FuelUi &ui;

    const char *tr(const char *ro,const char *en) const { return s.prefs.english ? en : ro; }
    bool has(Signal id) const { return d.has(id,now); }
    float val(Signal id) const { return has(id) ? d.data[id].value : 0; }
    const char *format(char *buf,bool ready,float value,int decimals) const {
        if (!ready) return "—";
        number(buf,value,decimals,false,!s.prefs.english);
        return buf;
    }
    void figure(int x,int y,int size,int limit,Color color,bool ok,float n,int decimals) {
        char buf[24];
        c.text(x,y,size,ok ? color : Muted,format(buf,ok,n,decimals),End,true,limit);
    }
    void closeButton() {
        c.line(1194,105,1212,123,2.4f,Ice);
        c.line(1194,123,1212,105,2.4f,Ice);
    }
    void control(int x,int y,int w,int h,const char *label,bool focus=false,Color ink=Ice,int size=24) {
        c.box(x,y,w,h,9,focus ? 0x1265a0 : 0x1b3549);
        if (focus) c.fill(x+10,y+h-4,w-20,3,Sky);
        c.text(x+w/2,y+h/2+size/3,size,focus ? White : ink,label,Center,true,w-23);
    }
    void interval(const Consumption &r,const char *label,int y,Color k) {
        const bool ok=r.valid, avg=r.hasAverage();
        c.text(393,y-1,24,ok ? White : Muted,label,Start,true,248);
        if (r.coarse && ok) c.text(658,y-1,23,Gold,"~",End,true);
        figure(770,y,30,106,White,ok,r.metres*.001f,r.metres>=10000000 ? 0 : 1);
        figure(898,y,30,111,White,ok,r.centilitres*.01f,r.coarse || r.centilitres>=10000 ? 1 : 2);
        figure(1058,y,34,132,k,avg,r.average(),1);
        figure(1230,y,30,142,White,ok && v.cents>0,r.centilitres*.0001f*v.cents,1);
    }
    void table() {
        c.gradient(365,85,889,241,0x142839,Surface);
        const char *heading[]={tr("Interval","Period"),"km",tr("Litri","Litres"),"L/100 km",currencyName(v.currency)};
        const int right[]={393,770,898,1058,1230};
        for (int i=0;i<5;++i)
            c.text(right[i],112,21,i==3 ? Ice : Muted,heading[i],i ? End : Start,true);
        c.fill(365,124,889,1,Rule);
        const char *rows[]={
            v.nearStart ? tr("De la pornire","Since start") : tr("De la prima citire","Since first reading"),
            tr("De la alimentare","Since refuel"),tr("Traseu personal","Custom trip"),
            tr("De la regenerare","Since DPF regen")};
        for (int i=0;i<Periods;++i) {
            const int y=125+i*50;
            const Color accent=i==SinceFill ? Teal : Ice;
            if (i==SinceFill) {
                c.fill(365,y,889,50,0x102e34);
                c.fill(365,y,4,50,Teal);
            } else if (i==SinceStart) c.fill(365,y,4,50,Sky);
            if ((i==SinceFill && !v.marked) || (i==CustomTrip && !v.tripMarked)) {
                c.text(393,y+32,24,White,rows[i],Start,true,248);
                const char *msg=i==SinceFill ? tr("Alege Am alimentat după alimentare","Select Refuelled after filling up") :
                    tr("Alege Traseu nou pentru a începe","Select New trip to start");
                c.text(1230,y+32,22,i==SinceFill ? Teal : Muted,msg,End,false,541);
            } else interval(v.rows[i],rows[i],y+34,accent);
            c.fill(384,y+49,847,1,Rule);
        }
    }

    void flowChart() {
        // Thirty seconds of measured L/h. Never connect separated samples.
        const int x0=45,x1=328,top=207,bottom=254;
        const int n=s.demo ? 101 : history ? history->used : 0;
        const auto point=[&](int i) {
            if (s.demo) {
                const uint32_t stamp=now-uint32_t(100-i)*300;
                return Sample{stamp,demoFlow(s,stamp+483483000u),0};
            }
            return history->points[(history->head+Samples-history->used+i)%Samples];
        };
        float ceiling=2;
        for (int i=0;i<n;++i) {
            const Sample p=point(i);
            if (now-p.time<=30000) while (p.value>ceiling && ceiling<512) ceiling*=2;
        }
        for (int i=0;i<=2;++i) c.fill(x0,top+i*(bottom-top)/2,x1-x0,1,Rule);
        for (int i=0;i<=6;++i) c.fill(x0+(x1-x0)*i/6,bottom-3,1,4,Muted);
        if (s.demo && s.example) return;
        int px=-1,py=0;
        uint32_t previous=0;
        for (int i=0;i<n;++i) {
            const Sample p=point(i);
            if (now-p.time>30000 || p.value<0 || p.value>180) continue;
            const int x=x1-int((now-p.time)*unsigned(x1-x0)/30000);
            const int y=bottom-int((bottom-top)*p.value/ceiling);
            if (px>=0 && x>px && p.time-previous<=2150) {
                for (int dx=px;dx<x;++dx) {
                    const int dy=py+(y-py)*(dx-px)/(x-px);
                    c.gradient(dx,dy,1,bottom+1-dy,0x175d77,0x102434);
                }
                c.line(px,py,x,y,2.7f,Ice);
            }
            px=x;py=y;previous=p.time;
        }
        if (px>=0) c.circle(px,py,3.8f,Teal);
    }
    void live() {
        const Signal rate=d.rate(now),speed=d.speed(now);
        const bool road=d.paired(rate,speed,now,900) && val(speed)>=5;
        const float amount=road ? 100*val(rate)/val(speed) : val(rate);
        const bool ok=has(rate) && amount<=999.9f;
        c.gradient(26,85,323,241,0x142839,Surface);
        c.text(45,115,23,Ice,tr("Instantaneu","Current use"),Start,true);
        char buf[24];
        const char *n=format(buf,ok,amount,road ? 1 : 2);
        c.text(42,171,62,ok ? White : Muted,n,Start,true,172);
        c.text(329,169,25,Ice,road ? "L/100 km" : "L/h",End,true);
        c.text(45,198,19,Muted,tr("Debit · 30 s","Flow · 30 s"),Start,true);
        figure(290,198,21,92,White,has(rate),val(rate),2);
        c.text(329,198,19,Muted,"L/h",End,true);
        flowChart();
        c.text(45,284,21,Muted,tr("În rezervor","Fuel left"));
        figure(306,284,24,110,White,has(Tank),val(Tank),1);
        c.text(329,284,22,Ice,"L",End,true);
        c.text(45,313,21,Muted,tr("Timp motor","Run time"));
        const unsigned secs=unsigned(val(RunSeconds));
        char timer[]={char('0'+secs/36000%10),char('0'+secs/3600%10),':',
                      char('0'+secs/600%6),char('0'+secs/60%10),':',
                      char('0'+secs/10%6),char('0'+secs%10),0};
        c.text(329,313,24,White,has(RunSeconds) ? timer : "—",End,true);
    }
    void buttons() {
        const char *names[]={tr("Am alimentat","Refuelled"),tr("Traseu nou","New trip"),
                            tr("Setează prețul","Set price"),tr("Detalii consum","Fuel details")};
        for (int i=0;i<4;++i) {
            const bool focus=ui.panel==FuelButtons && i==ui.choice;
            int x=26+307*i;
            control(x,338,301,59,(i==2 && v.cents) ? "" : names[i],focus,i==0 ? Teal : Ice,24);
            if (i==2 && v.cents) {
                char temp[24];
                c.text(x+23,376,21,focus?White:Muted,tr("Preț","Price"),Start,true);
                c.text(x+159,376,26,White,format(temp,true,v.cents*.01f,2),End,true,87);
                c.text(x+171,376,22,focus?White:Ice,currencyName(v.currency),Start,true);
                c.text(x+219,376,22,focus?White:Ice,"/L",Start,true);
            }
        }
        if (ui.notice==NoNotice) return;
        const char *message="";
        switch (ui.notice) {
        case UpdatedFill: message=tr("Alimentare marcată. Media nouă apare după ce mergi cel puțin 1 km.",
                                     "Refuel marked. The new average needs at least 1 km.");break;
        case UpdatedTrip: message=tr("Traseu nou început. Alimentarea a rămas neschimbată.",
                                     "New trip started. The refuel marker is unchanged.");break;
        case UpdatedPrice: message=tr("Preț actualizat. Costurile se recalculează la prețul ales.",
                                      "Price saved. Costs use the new price.");break;
        case ClearedFuel: message=tr("Reperele de consum și prețul au fost șterse.",
                                    "Fuel markers and price cleared.");break;
        case NeedStop:
            message=s.demo ? tr("Alege P în simulator și confirmă din nou.","Select Park in the simulator, then confirm again.") :
                tr("Parchează și așteaptă o citire de 0 km/h. Încearcă din nou.",
                   "Park and wait for a 0 km/h reading. Try again.");break;
        case NeedCounters:
            message=tr("Verifică motorul ales și contoarele de distanță și combustibil în Detalii.",
                       "Check the selected engine, distance and fuel counters in Details.");break;
        case SaveFailed: message=tr("Salvarea a eșuat. Datele anterioare rămân valabile.",
                                    "Save failed. Previous data retained.");break;
        case DataDamaged: message=tr("Fișier de consum invalid. Verifică datele în Detalii.",
                                    "Invalid fuel file. Check fuel details.");break;
        default: break;
        }
        const Color col=ui.notice>=NeedStop ? Gold : Teal;
        c.box(79,79,1122,55,11,0x203547);
        c.text(640,115,23,col,message,Center,true,1060);
    }
    void confirm() {
        const bool refuel=ui.choice==0,erase=ui.choice==3;
        c.gradient(26,86,1228,305,0x152a3f,Surface);
        c.fill(26,86,5,305,erase ? Gold : Ice);
        closeButton();
        c.text(124,150,34,White,erase ? tr("Ștergi datele de consum?","Clear fuel data?") :
            refuel ? tr("Ai alimentat acum?","Just refuelled?") :
            tr("Începi un traseu nou?","Start a new trip?"),Start,true,993);
        const char *first=erase ? tr("Ștergi cele două repere, intervalul anterior și prețul din aplicație.",
                                       "Both markers, the previous interval and the price will be cleared.") :
            refuel ? tr("Memorez contoarele de acum pentru media de la alimentare.",
                        "The current counters will mark the start of this fuel interval.") :
                     tr("Traseul personal începe acum. Media de la alimentare se păstrează.",
                        "Your custom trip starts now. The refuel interval stays unchanged.");
        c.text(124,202,26,0xc0d2df,first,Start,false,1040);
        const char *second=s.demo ? tr("Simulare locală. Datele reale rămân neschimbate.",
                                      "Simulation only. Your actual records stay unchanged.") :
            erase ? tr("Setările motorului și datele mașinii rămân neschimbate.",
                       "Engine preferences and vehicle counters stay unchanged.") :
                    tr("Confirmă doar când ești parcat. Se salvează local, în aplicație.",
                       "Confirm only when parked. The app saves the marker locally.");
        c.text(124,241,24,s.demo ? Gold : Muted,second,Start,false,1030);
        control(120,282,483,80,tr("Anulează","Cancel"),!ui.yes);
        control(677,282,483,80,erase ? tr("Șterge datele","Clear data") :
            refuel ? tr("Da, am alimentat","Yes, refuelled") : tr("Începe traseul","Start trip"),ui.yes,erase ? Gold : Teal);
    }
    void price() {
        c.gradient(26,86,1228,305,0x152a3f,Surface);
        c.fill(26,86,5,305,Ice);
        closeButton();
        c.text(112,132,31,White,tr("Prețul motorinei pe litru","Diesel price per litre"),Start,true);
        c.text(112,168,22,Muted,tr("Rotește pentru 0,01. Stânga și dreapta modifică 0,10. Sus și jos schimbă moneda.",
              "Turn for 0.01. Left and right change by 0.10. Up and down switch currency."),Start,false,1045);
        control(112,195,130,86,tr("−0,10","−0.10"));
        control(247,195,128,86,tr("−0,01","−0.01"));
        char price[24];
        c.text(510,257,55,White,format(price,true,ui.draft*.01f,2),Center,true,220);
        control(646,195,132,86,tr("+0,01","+0.01"));
        control(782,195,132,86,tr("+0,10","+0.10"));
        control(933,195,242,86,currencyName(ui.draftCurrency),false,Teal,29);
        control(112,315,283,66,tr("Anulează","Cancel"));
        control(495,315,269,66,tr("Fără costuri","No costs"),false,Muted);
        control(823,315,352,66,tr("Salvează","Save"),true);
    }
    void details() {
        c.gradient(26,86,1228,306,0x132638,Surface);
        c.fill(26,86,5,306,Ice);
        c.text(56,122,28,White,tr("Între ultimele două alimentări","Between the last two refuels"),Start,true,588);
        closeButton();
        const Consumption &prev=v.previous;
        figure(747,122,27,105,Teal,prev.valid,prev.metres*.001f,1);
        c.text(757,121,22,Muted,"km");
        figure(897,122,27,90,Teal,prev.valid,prev.centilitres*.01f,1);
        c.text(907,121,22,Muted,"L");
        figure(1033,122,27,87,Teal,prev.hasAverage(),prev.average(),1);
        c.text(1043,121,22,Muted,"L/100 km");
        c.fill(56,139,1160,1,Rule);
        const char *labels[]={tr("Consum orar","Fuel rate"),tr("Distanță totală","Total distance"),
            tr("Motorină totală","Total fuel"),tr("Medie de la schimb DPF","Since DPF change")};
        const char *values[]={!has(d.rate(now)) ? "—" : d.rate(now)==FlowDde ? "DDE 4456" : "OBD 5E",
            has(LifeDistance) ? "DDE 4BCC" : has(OdoKm) ? "DDE 46B1" : "—",
            has(LifeFuel) ? "DDE 55A0" : "—", "—"};
        for (int i=0;i<4;++i) {
            int x=56+295*i;
            if (i) c.fill(x-16,152,1,57,Rule);
            c.text(x,170,21,Muted,labels[i],Start,false,263);
            if (i==3) {
                figure(x+74,205,28,73,Ice,has(LongAverage),val(LongAverage),1);
                c.text(x+86,204,21,Muted,"L/100 km");
            } else c.text(x,205,26,Ice,values[i],Start,true);
        }
        c.fill(56,218,1160,1,Rule);
        const bool wrong=v.possibleReset;
        const char *why=wrong ? tr("Repere incompatibile. Verifică motorul și contoarele înainte de a începe un interval nou.",
            "Markers do not match. Check the engine and counters before starting a new interval.") :
            tr("Media apare după 1 km. Cu totaluri de 0,5 L (~), așteaptă cel puțin 10 km și 0,5 L.",
               "Average after 1 km. With 0.5 L counters (~), wait for at least 10 km and 0.5 L.");
        c.text(56,249,22,wrong ? Gold : White,why,Start,false,1160);
        c.text(56,280,22,0xc0d2df,tr("Dacă aplicația a pornit târziu, primul interval începe la prima citire validă.",
             "If opened late, the first interval starts with the first valid reading."),Start,false,1160);
        c.text(56,310,22,0xc0d2df,tr("Marchează fiecare alimentare. Costul estimat folosește prețul setat acum.",
              "Mark each refuel. Estimated costs use the currently selected price."),Start,false,1160);
        control(55,326,383,53,tr("Jos  ·  Șterge datele","Down  ·  Clear data"),false,Gold,21);
        c.text(1204,362,22,Ice,tr("BACK  ·  Închide","BACK  ·  Close"),End,true);
    }
};
} // namespace

void renderFuel(Canvas canvas,const State &s,const Snapshot &data,uint32_t now,const Telemetry *history) {
    FuelScreen screen={canvas,s,data,now,history,data.fuel,s.fuel};
    if (s.info) screen.details();
    else if (s.fuel.panel==ConfirmMark) screen.confirm();
    else if (s.fuel.panel==EditPrice) screen.price();
    else { screen.live(); screen.table(); screen.buttons(); }
}
} // namespace diesel
