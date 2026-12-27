// SPDX-License-Identifier: MPL-2.0
#include "draw.hpp"

namespace diesel {
namespace {
const Color Ink = 0x060b11, Rule = 0x25394b, Muted = 0x91a9bd;
const Color White = 0xf2f7fc, Ice = 0x82deff, Blue = 0x32baff, Teal = 0x56e1c0, Gold = 0xffc169;
const char *const titles[][2] = {
    {"Filtru de particule", "Particulate filter"}, {"Corecții injectoare", "Injector corrections"},
    {"Parametri motor", "Engine data"}, {"Turbocompresor", "Turbocharger"}, {"Transmisie", "Transmission"},
    {"Baterie 12 V", "12 V battery"}, {"Consum motorină", "Fuel consumption"}, {"Setări", "Settings"}
};
const char *const tabs[][2] = {
    {"DPF", "DPF"}, {"Injectoare", "Injectors"}, {"Motor", "Engine"}, {"Turbo", "Turbo"},
    {"Cutie", "Gearbox"}, {"Baterie", "Battery"}, {"Consum", "Fuel"}, {"Setări", "Settings"}
};

// A compact line icon set shared by the footer and the launcher artwork.
void symbol(Canvas &c, int kind, int x, int y, Color k) {
    const auto l = [&](int a, int b, int d, int e) { c.line(x+a,y+b,x+d,y+e,2.1f,k); };
    switch (kind) {
    case Filter:
        l(-17,-4,-12,-4); l(-17,4,-12,4); l(12,-4,17,-4); l(12,4,17,4);
        l(-12,-10,-12,10); l(12,-10,12,10); l(-12,-10,12,-10); l(-12,10,12,10);
        for (int i = -6; i <= 6; i+=6) for (int j=-5; j<=5; j+=5) c.circle(x+i,y+j,1.3f,k);
        break;
    case Injectors:
        l(-7,1,6,-12); l(0,8,13,-5); l(6,-12,13,-5); l(-7,1,0,8);
        l(-4,-5,6,5); l(-3,6,-7,10); l(-11,11,-14,12); l(-7,14,-8,16);
        l(10,-9,13,-12); l(1,-13,4,-10);
        break;
    case Engine:
        l(-14,-7,5,-7); l(5,-7,9,-3); l(9,-3,9,10); l(9,10,-7,10);
        l(-7,10,-11,6); l(-11,6,-14,6); l(-14,6,-14,-7);
        l(10,0,15,-3); l(15,-3,15,8); l(15,8,10,5); l(-8,-12,2,-12); l(-3,-12,-3,-7);
        l(-18,-3,-18,3);
        break;
    case Turbo:
        c.circle(x-3,y+1,12,k,2.1f);
        c.circle(x-3,y+1,6,k,2.1f);
        c.circle(x-3,y+1,1.8f,k);
        l(-3,-11,15,-11); l(15,-11,15,-4); l(15,-4,8,-4);
        l(16,-13,16,-2); l(-3,13,6,13); l(6,13,6,9);
        break;
    case Transmission:
        for (int i=-11; i<=11; i+=11) {
            l(i,-8,i,i==11?0:8);
            c.circle(x+i,y-10,3,k,2);
            if (i<11) c.circle(x+i,y+10,3,k,2);
        }
        l(-11,0,11,0); break;
    case Battery:
        l(-15,-8,15,-8); l(-15,10,15,10); l(-15,-8,-15,10); l(15,-8,15,10);
        l(-10,-11,-5,-11); l(5,-11,10,-11); l(-10,1,-4,1); l(4,1,10,1); l(7,-2,7,4);
        break;
    case Economy:
        l(-14,12,5,12); l(-11,11,-11,-12); l(-11,-12,3,-12); l(3,-12,3,11);
        l(-10,-2,2,-2); l(4,0,8,0); l(8,0,8,7); l(8,7,13,7);
        l(13,7,13,-6); l(8,-11,13,-6); l(10,-7,10,-4); l(10,-4,13,-4);
        break;
    case Settings:
        for (int i=-1; i<=1; ++i) {
            const int a = i == 0 ? 6 : -6;
            l(-14,i*10,a-4,i*10); l(a+4,i*10,14,i*10);
            c.circle(x+a,y+10*i,3.8f,k,2.1f);
        }
        break;
    }
}

void brand(Canvas &c, int x, int y, float k) {
    for (int i = 0; i < 3; ++i) {
        const float ox = x + (i*10 - 10)*k;
        c.line(ox - 6*k,y + 12*k,ox + 6*k,y - 12*k,6*k,i == 0 ? 0x147bf0 : i == 1 ? Blue : White);
    }
}

// Unit circle approximation for the small gauge marks. All angles in degrees.
float sine(float a) {
    while (a > 180) a -= 360;
    while (a < -180) a += 360;
    const float z = a * (180 - (a < 0 ? -a : a));
    const float v = z < 0 ? -z : z;
    return 4*z / (40500 - v);
}

struct Dashboard {
    Canvas c;
    const State &s;
    const Snapshot &data;
    uint32_t now;
    const Telemetry *history;
    Result result;

    const char *tr(const char *ro, const char *en) const { return s.prefs.english ? en : ro; }
    bool has(Signal id) const { return data.has(id, now); }
    float val(Signal id) const { return has(id) ? data.data[id].value : 0; }
    const char *read(char *buf, Signal id, int decimals = 0, bool sign = false) const {
        if (id == Gear) return data.gearText(buf,now);
        if (!has(id)) return "—";
        number(buf, val(id), decimals, sign, !s.prefs.english);
        return buf;
    }

    const char *verdict() const {
        if (s.page==Economy && result.verdict!=Missing) {
            if (data.fuel.possibleReset) return tr("Verifică datele","Check counters");
            if (result.verdict==Partial) return tr("Date parțiale","Partial data");
            return tr("Detalii consum","Fuel details");
        }
        switch (result.verdict) {
        case Regenerating: return tr("În regenerare", "Regenerating");
        case NeedIdle: return tr("Ralanti la cald","Warm idle needed");
        case NeedEngine: return tr("Fără comparație","No comparison");
        case Partial: return tr("Date parțiale","Partial data");
        case Settling: return tr("În verificare","Checking");
        case Protection: return tr("Protecție activă","Protection on");
        case Within:
            switch (s.page) {
            case Filter: return tr("Nu regenerează","Not regenerating");
            case Injectors: return tr("Corecții OK","Corrections OK");
            case Engine: return tr("Rampă OK","Rail OK");
            case Turbo: return "Boost OK";
            case Transmission: return tr("Termic OK","Thermal OK");
            case Battery: return tr("Tensiune OK","Voltage OK");
            default: break;
            }
            break;
        case Outside:
            if (s.page == Injectors && result.cylinder>=1 && result.cylinder<=6) {
                static const char *const alerts[][2] = {
                    {"Abatere cil. 1","Cyl. 1 deviation"},{"Abatere cil. 2","Cyl. 2 deviation"},
                    {"Abatere cil. 3","Cyl. 3 deviation"},{"Abatere cil. 4","Cyl. 4 deviation"},
                    {"Abatere cil. 5","Cyl. 5 deviation"},{"Abatere cil. 6","Cyl. 6 deviation"}
                };
                return alerts[result.cylinder-1][s.prefs.english];
            }
            if (s.page == Battery) return tr("Abatere tensiune","Voltage deviation");
            if (s.page == Turbo) return tr("Abatere boost","Boost deviation");
            return tr("Abatere rampă","Rail deviation");
        default: break;
        }
        return tr("Fără date","No data");
    }

    Color statusColor() const {
        if (s.page==Economy) return data.fuel.possibleReset ? Gold : Ice;
        switch (result.verdict) {
        case Within: return Teal;
        case Regenerating: case Settling: return Ice;
        case Outside: return Gold;
        case Protection: return 0xff876f;
        default: return 0xb2c5d6;
        }
    }

    void badge() {
        const Color col = statusColor();
        c.box(646,14,244,42,12,mix(Ink,col,31));
        c.circle(670,35,10,col,1.7f);
        c.circle(670,30,1.4f,col);
        c.line(670,34,670,40,2.1f,col);
        c.text(782,43,23,col,verdict(),Center,true,188);
    }

    const char *rangeLabel() const {
        static const char *const limits[][4][2] = {
            {{"±2,0 mg/cursă","±2.0 mg/stroke"},{"±2,5 mg/cursă","±2.5 mg/stroke"},
             {"±3,0 mg/cursă","±3.0 mg/stroke"},{"±1,5 mg/cursă","±1.5 mg/stroke"}},
            {{"±10%","±10%"},{"±15%","±15%"},{"±20%","±20%"},{"±5%","±5%"}},
            {{"±150 hPa","±150 hPa"},{"±200 hPa","±200 hPa"},{"±250 hPa","±250 hPa"},{"±100 hPa","±100 hPa"}},
            {{"11,8 – 15,5 V","11.8 – 15.5 V"},{"12,0 – 15,5 V","12.0 – 15.5 V"},
             {"12,2 – 15,0 V","12.2 – 15.0 V"},{"11,5 – 16,0 V","11.5 – 16.0 V"}}
        };
        return limits[rangeSlot(s.page)][preset(s)][s.prefs.english];
    }

    const char *regenLabel() const {
        if (!has(Regeneration)) return tr("Necunoscută","Unknown");
        switch (int(val(Regeneration))) {
        case Off: return tr("Inactivă","Off");
        case Active: return tr("Activă","Active");
        case Passive: return tr("Pasivă","Passive");
        case On: return tr("În curs","In progress");
        default: return tr("Necunoscută","Unknown");
        }
    }
    void dpfDetails() {
        c.gradient(26,86,1228,305,0x132638,0x0d1824);
        c.fill(26,86,5,305,Ice);
        c.text(57,128,30,White,tr("Regenerare și prag OBD","Regeneration and OBD trigger"),Start,true);
        c.text(57,168,24,0xc0d2df,tr("100% poate rămâne afișat înainte de pornire. Procentul nu măsoară colmatarea.",
              "The trigger can stay at 100% before a cycle starts. It does not measure blockage."),Start,false,1150);
        c.text(57,204,24,0xc0d2df,tr("Starea vine separat de la DDE. Dacă lipsește, temperatura gazelor nu ține locul ei.",
              "The DDE reports the state separately. Exhaust temperature cannot replace a missing status."),Start,false,1150);
        c.fill(57,222,1158,1,Rule);
        const char *names[]={tr("Stare regenerare","Regen status"),tr("Prag OBD","OBD trigger"),
                             tr("Semnal","Signal"),tr("Octeți A B C","Bytes A B C")};
        char temp[24],pct[26],raw[9]={};
        const bool valid=data.dpf.valid && (has(Trigger) || has(Regeneration)) && !s.demo;
        const char *source=s.demo ? "DEMO" : valid ? (data.dpf.mode01 ? "01 8B" : "22 F48B") : "—";
        const char *percent=read(temp,Trigger,1);
        if (has(Trigger)) {
            int j=0;
            while (j<20 && temp[j]) {pct[j]=temp[j];++j;}
            pct[j++]=' ';pct[j++]='%';pct[j]=0;percent=pct;
        }
        if (valid) {
            const char digits[]="0123456789ABCDEF";
            const uint8_t bytes[]={data.dpf.support,data.dpf.flags,data.dpf.progress};
            for (int i=0;i<3;i++) {
                raw[i*3]=digits[bytes[i]>>4];raw[i*3+1]=digits[bytes[i]&15];
                raw[i*3+2]=i==2 ? 0 : ' ';
            }
        }
        const char *values[]={regenLabel(),percent,source,valid ? raw : "—"};
        for (int i=0;i<4;i++) {
            const int x=58+i*293;
            if (i) c.fill(x-21,237,1,65,Rule);
            c.text(x,254,21,Muted,names[i],Start,false,252);
            c.text(x,297,34,i==0?Ice:White,values[i],Start,true,255);
        }
        c.fill(58,316,1158,1,Rule);
        c.text(58,360,22,Gold,tr("Doar citire. Aplicația nu comandă regenerarea.",
            "Read only. This app cannot start a regeneration."),Start,true,920);
        c.text(1200,360,23,Ice,tr("BACK  ·  Închide","BACK  ·  Close"),End,true);
        c.line(1194,105,1212,123,2.5f,Ice);
        c.line(1194,123,1212,105,2.5f,Ice);
    }
    void explanation() {
        const char *title = "", *why = "", *extra = "";
        switch (s.page) {
        case Filter: dpfDetails();return;
        case Economy: renderFuel(c,s,data,now,history);return;
        case Injectors:
            title = tr("Corecția cea mai mare în valoare absolută","Largest absolute injector correction");
            why = tr("Comparația cere 600–1 000 rpm, lichid de răcire de minimum 70 °C și date de la toți cilindrii.",
                     "Comparison requires 600–1,000 rpm, coolant at or above 70 °C and readings for all cylinders.");
            extra = tr("O abatere a corecției nu confirmă un injector defect.","A correction outside the range does not prove injector failure.");
            break;
        case Engine:
            title = tr("Presiunea în rampă față de ținta DDE","Rail pressure versus the DDE target");
            why = tr("Comparația folosește presiunea măsurată și ținta în bar, citite la maximum 350 ms distanță.",
                     "Actual and requested pressure in bar are compared using readings no more than 350 ms apart.");
            extra = tr("Indicatorul se referă doar la rampă. Urmărește separat temperaturile.",
                       "The indicator covers rail pressure only. Check temperatures separately.");
            break;
        case Turbo:
            title = tr("Presiunea de admisie măsurată față de țintă","Actual intake pressure versus target");
            why = tr("Graficul arată presiuni absolute. Cadranul scade presiunea atmosferică citită din DDE.",
                     "The graph uses absolute pressures. The dial subtracts ambient pressure reported by the DDE.");
            extra = tr("Turația turbo este estimată de DDE. Indicatorul compară presiunile.",
                       "Turbo speed is modelled by the DDE. The indicator compares pressures.");
            break;
        case Transmission:
            title = tr("Protecția termică raportată de EGS","Thermal protection reported by the EGS");
            why = tr("Termic OK înseamnă că EGS raportează protecția inactivă. Nu e o evaluare a întregii cutii.",
                     "Thermal OK means the EGS reports that protection is inactive. It does not assess the entire gearbox.");
            extra = tr("P, R și N au prioritate. Treapta internă se afișează numai în D.",
                       "P, R and N take priority. Internal gear is shown only in D.");
            break;
        case Battery:
            title = tr("Tensiunea rețelei de 12 V","12 V system voltage");
            why = tr("Fiecare câmp folosește prima sursă disponibilă. Alimentarea DDE poate diferi de tensiunea IBS.",
                     "Each field uses its first available source. DDE supply voltage may differ from IBS voltage.");
            extra = tr("Încărcarea inteligentă modifică tensiunea. O liniuță înseamnă lipsă de date.",
                       "Smart charging changes voltage. A dash means no current reading.");
            break;
        default: return;
        }
        c.gradient(26,86,1228,305,0x132638,0x0d1824);
        c.fill(26,86,5,305,statusColor());
        c.text(58,126,31,White,title,Start,true,1110);
        c.text(58,167,25,0xc0d2df,why,Start,false,1150);
        c.text(58,202,25,0xc0d2df,extra,Start,false,1150);
        if (rangeSlot(s.page)>=0) {
            c.text(58,249,24,Ice,tr("Reper orientativ  ·  abatere de cel puțin 2 s",
                                    "App reference  ·  deviation for at least 2 s"),Start,true,589);
            c.text(58,282,22,Muted,tr("Rotește sau atinge săgețile pentru a schimba",
                                     "Turn the knob or tap the arrows to adjust"));
            c.box(670,222,530,76,12,0x1b3549);
            c.text(935,270,31,Ice,rangeLabel(),Center,true);
            for (int d=-1;d<=1;d+=2) {
                const int x=935+d*219;
                c.line(x,250,x+d*10,260,3,Ice);
                c.line(x,270,x+d*10,260,3,Ice);
            }
        } else c.text(58,263,25,Ice,tr("Stare citită direct din calculatorul mașinii",
                                        "State reported directly by the control unit"),Start,true);
        c.fill(58,314,1142,1,Rule);
        c.text(58,359,23,Gold,tr("Doar orientativ. Nu este un diagnostic BMW. Verifică în ISTA.",
                                 "For reference only. This is not a BMW diagnosis. Verify with ISTA."),Start,true,935);
        c.text(1200,359,23,Ice,tr("BACK  ·  Închide","BACK  ·  Close"),End,true);
        c.line(1194,105,1212,123,2.5f,Ice);
        c.line(1194,123,1212,105,2.5f,Ice);
    }
    void header() {
        c.gradient(0, 0, W, 70, 0x172636, 0x0d1824);
        c.fill(0, 70, W, 1, Rule);
        brand(c,47,35,1);
        c.text(79,31,26,White,"DIESEL",Start,true);
        c.text(171,31,26,Muted,"MONITOR",Start,true);
        c.text(79,55,18,Ice,"by CRVGARAGE",Start,true);
        c.fill(325,18,1,35,0x35485a);
        c.text(350,46,31,White,titles[s.page][s.prefs.english],Start,true,283);
        if (s.page != Settings) badge();
        else c.text(884,43,22,Muted,"v0.3.0",End,true);
        const char *motor = s.prefs.six ? tr("B57  ·  6 cil.", "B57  ·  6 cyl.") :
                                          tr("B47  ·  4 cil.", "B47  ·  4 cyl.");
        c.text(1037,44,26,mismatch(s) ? Gold : White,motor,End,true);
        Color k = Teal;
        const char *label = "LIVE";
        if (s.demo) { k = Gold; label = "DEMO"; }
        else if (s.page == Settings) { label = tr("MAȘINĂ", "VEHICLE"); k = Ice; }
        else if ((mismatch(s) || profileConflict(s)) && s.page != Transmission) { label = tr("VERIFICĂ","CHECK"); k = Gold; }
        else if (!data.any(s.page, now)) {
            k = Muted;
            switch (data.link) {
            case Busy: label = tr("OCUPAT", "BUSY"); break;
            case Waiting: label = tr("CITIRE", "READING"); break;
            case Unavailable: label = tr("FĂRĂ DIAG", "NO DIAG"); break;
            case Forbidden: label = tr("REFUZAT", "DENIED"); break;
            case Offline: label = "OFFLINE"; break;
            default: label = tr("FĂRĂ DATE", "NO DATA"); break;
            }
        }
        c.box(1064,14,187,42,12,mix(Ink,k,28));
        c.circle(1087,35,4.4f,k);
        c.text(1163,43,23,k,label,Center,true,132);
    }

    void footer() {
        c.gradient(0,NavY,W,H-NavY,0x0e1b28,0x0a121b);
        c.fill(0,NavY,W,1,Rule);
        for (int i = 0; i < Pages; ++i) {
            int left = W*i/Pages, right = W*(i+1)/Pages;
            bool active = s.page == i;
            if (active) {
                c.gradient(left,NavY+1,right-left,H-NavY-1,0x163951,0x0c2334);
                c.fill(left,NavY,right-left,4,Blue);
            }
            if (i) c.fill(left,NavY+20,1,32,Rule);
            const char *t = tabs[i][s.prefs.english];
            const int cx = (left + right) / 2;
            int width = c.measure(23,t,true);
            symbol(c,i,cx - width/2 - 13,446,active ? Ice : Muted);
            c.text(cx - width/2 + 19,454,23,active ? White : 0xb2c5d6,t,Start,true);
        }
    }

    void gauge(Signal id, float max, const char *title, const char *unit, int decimals,
               const char *subtitle, Color subtitleColor) {
        const int x=195, y=238;
        const float ratio = (history && history->haveArc && (id == Rpm || id == RelativeBoost) ?
            history->arc : val(id)) / max;
        c.circle(x,y,134,0x172738,1.1f);
        c.circle(x,y,108,0x0d1925);
        c.circle(x,y,108,0x203446,1);
        const int ticks = 60;
        for (int i = 0; i <= ticks; ++i) {
            const float p = float(i)/ticks, a = 140 + 260*p;
            const float dx=sine(90+a), dy=sine(a);
            const bool lit = has(id) && ratio > 0 && p <= ratio;
            Color k = lit ? mix(0x157adb,0x62e3ff,int(p*255)) : 0x263b4e;
            c.line(x+dx*115,y+dy*115,x+dx*127,y+dy*127,5.6f,k);
            if (i%5==0) c.line(x+dx*101,y+dy*101,x+dx*106,y+dy*106,1.7f,0x486076);
        }
        char buf[24];
        const char *v=read(buf,id,decimals);
        c.text(x,y-38,22,Muted,title,Center,false,169);
        c.text(x,y+30,78,White,v,Center,true,186);
        c.text(x,y+67,27,Ice,unit,Center,true);
        c.box(46,351,298,41,12,mix(Ink,subtitleColor,21));
        c.text(x,379,24,subtitleColor,subtitle,Center,true,286);
    }

    void cell(int col, int row, Signal id, const char *label, const char *unit, int dp=0,
              bool sign=false) {
        const int x=419+col*278, y=125+row*129;
        char buf[24];
        const char *v=read(buf,id,dp,sign);
        c.text(x,y,25,Muted,label,Start,false,243);
        int size=55;
        const int avail=237 - c.measure(24,unit) - 10;
        while (c.measure(size,v,true) > avail && size>26) --size;
        c.text(x,y+59,size,(id == Gear ? v[0] != "—"[0] : has(id)) ? White : Muted,v,Start,true);
        c.text(x+10+c.measure(size,v,true),y+58,24,Ice,unit);
    }

    void grid() {
        c.gradient(390,91,863,246,0x101f2e,0x0a131e);
        c.fill(390,91,863,1,Rule);
        c.fill(390,336,863,1,Rule);
        c.fill(409,212,822,1,Rule);
        for (int col=1; col<3; ++col) c.fill(390+col*278,108,1,210,Rule);
    }
    void note(const char *left, const char *right, Color k=Ice) {
        c.text(405,380,23,Muted,left,Start,false,465);
        c.text(1240,380,23,k,right,End,true,360);
    }

    void filter() {
        // Soot is a mass. There is deliberately no full-scale arc or
        // fabricated "percent clogged" conversion from the soot reading.
        c.gradient(26,91,340,246,0x132b40,0x0a1826);
        c.fill(26,91,340,1,0x28455d);
        c.fill(26,336,340,1,Rule);
        symbol(c,Filter,66,120,Ice);
        c.text(102,130,27,Ice,tr("Funingine","Soot mass"),Start,true,233);
        char buf[24];
        const char *soot=read(buf,Soot,1);
        int size=89;
        while(size>44 && c.measure(size,soot,true)>245)--size;
        c.text(48,221,size,has(Soot) ? White : Muted,soot,Start,true,245);
        c.text(62+c.measure(size,soot,true),220,33,Ice,"g",Start,true);
        c.fill(48,246,297,1,0x29465e);
        c.text(48,276,22,Muted,tr("Regenerare","Regeneration"));
        const Color stateColor=!has(Regeneration) ? Muted : val(Regeneration)>0 ? Ice : Teal;
        c.circle(56,306,6,stateColor);
        c.text(76,316,32,stateColor,regenLabel(),Start,true,262);
        grid();
        cell(0,0,Exhaust,tr("Gaze înainte de DPF","Exhaust before DPF"),"°C");
        cell(1,0,Ash,tr("Cenușă","Ash mass"),"g",1);
        cell(2,0,DeltaP,tr("Presiune diferențială","Differential pressure"),"hPa",1);
        cell(0,1,Fuel,tr("Consum de la regen.","Fuel since regen"),"L",1);
        cell(1,1,Distance,tr("De la regenerare","Since regeneration"),"km");
        cell(2,1,Average,tr("Interval mediu","Average interval"),"km");
        if (has(AvgStart)) {
            c.text(46,380,23,Muted,tr("Funingine medie la începutul regenerărilor","Average soot at regen start"),Start,false,548);
            c.text(689,380,26,White,read(buf,AvgStart,1),End,true,87);
            c.text(700,380,24,Ice,"g",Start,true);
        } else c.text(46,380,22,Muted,tr("Masa de funingine este raportată de DDE.",
                "Soot mass is reported by the DDE."),Start,false,843);
        c.box(932,350,321,44,12,0x14344b);
        c.text(1092,380,23,Ice,tr("Detalii DPF  ·  Jos","DPF details  ·  Down"),Center,true,291);
    }

    void engine() {
        gauge(Rpm,6000,tr("Turație","Engine speed"),"rpm",0,
            s.demo ? tr("Date simulate","Simulated data") : activeProfile(s) == Common ?
            tr("Date comune DDE","Common DDE data") : profileName(activeProfile(s)),Ice);
        grid();
        cell(0,0,Oil,tr("Ulei motor","Engine oil"),"°C");
        cell(1,0,Coolant,tr("Lichid de răcire","Coolant"),"°C");
        cell(2,0,Egr,tr("Comandă EGR","Commanded EGR"),"%");
        cell(0,1,Boost,tr("Admisie · măsurat","Boost · actual"),"hPa");
        cell(1,1,BoostSet,tr("Admisie · cerut","Boost · target"),"hPa");
        cell(2,1,Rail,tr("Presiune rampă","Rail pressure"),"bar");
        c.text(410,379,23,Muted,tr("Presiuni de admisie absolute","Absolute intake pressure"));
        c.text(1060,379,23,Muted,tr("Țintă rampă","Rail target"),End);
        char buf[24];
        c.text(1190,379,26,White,read(buf,RailSet),End,true);
        c.text(1200,379,23,Ice,"bar");
    }

    void turbo() {
        gauge(RelativeBoost,3,tr("Boost relativ","Relative boost"),"bar",2,
              tr("Față de atmosferă","Above ambient"),Ice);
        c.gradient(390,91,863,246,0x101f2e,0x0a131e);
        c.fill(390,91,863,1,Rule);
        c.fill(390,336,863,1,Rule);
        const Signal channels[] = {Boost,BoostSet,TurboSpeed};
        const Color colors[] = {Ice,Gold,White};
        const char *names[] = {tr("Măsurat","Actual"),tr("Cerut","Target"),tr("Turbo estimat","Est. turbo speed")};
        char buf[24];
        for (int i=0; i<3; ++i) {
            const int x=416+270*i;
            if (i<2) c.line(x,117,x+21,117,3.8f,colors[i]);
            c.text(x+(i<2 ? 31 : 0),124,23,Muted,names[i]);
            const char *v=read(buf,channels[i]);
            c.text(x,166,43,has(channels[i]) ? colors[i] : Muted,v,Start,true,180);
            c.text(x+c.measure(43,v,true)+9,165,22,Muted,i<2?"hPa":"rpm");
        }
        // Both traces use the same time and pressure scale. Never reconnect
        // across an offline interval or scroll by the number of redraws.
        int high=0, low=10000, visible=0;
        if (history) for (int i=0; i<history->used; ++i) {
            const Sample &sample=history->points[i];
            if (now-sample.time > ChartMs) continue;
            const int a=int(sample.value), b=int(sample.target);
            if (high<a) high=a;
            if (high<b) high=b;
            if (low>a) low=a;
            if (low>b) low=b;
            ++visible;
        }
        if (!visible) { low=1000; high=2000; }
        low = low<100 ? 0 : (low-100)/250*250;
        high = (high+349)/250*250;
        if (high < low+500) high=low+500;
        const int x0=493, x1=1226, y0=190, y1=295;
        for (int i=0; i<=4; ++i) {
            const int x=x0+(x1-x0)*i/4;
            c.fill(x,y0,1,y1-y0+1,0x1e3040);
            const int y=y0+(y1-y0)*i/4;
            c.fill(x0,y,x1-x0,1,i%2 ? 0x182b3d : Rule);
            if (i%2==0) {
                number(buf,float(high-(high-low)*i/4));
                c.text(479,y+7,20,Muted,buf,End);
            }
            if (i<4) {
                const char *seconds[]={"-8 s","-6 s","-4 s","-2 s"};
                c.text(x,322,19,Muted,seconds[i],Center);
            }
        }
        c.text(x1,322,19,Muted,tr("acum","now"),End);
        if (!visible) {
            c.text(860,252,23,Muted,tr("Se așteaptă ambele presiuni","Waiting for both pressure readings"),Center);
        } else {
            for (int series=1; series>=0; --series) {
                float lastX=0,lastY=0;
                uint32_t lastTime=0;
                bool first=true;
                for (int i=0; i<history->used; ++i) {
                    const Sample &a=history->points[(history->head+Samples-history->used+i)%Samples];
                    const uint32_t age=now-a.time;
                    if (age>ChartMs) continue;
                    const float x=x1-float(x1-x0)*age/ChartMs;
                    const float y=y1-float(y1-y0)*((series ? a.target : a.value)-low)/(high-low);
                    if (!first && a.time-lastTime<=900)
                        c.line(lastX,lastY,x,y,series ? 2.4f : 3.2f,colors[series]);
                    else c.circle(x,y,2,colors[series]);
                    first=false;
                    lastTime=a.time;
                    lastX=x; lastY=y;
                }
                if (!first && now-lastTime<900) c.circle(lastX,lastY,4,colors[series]);
            }
        }
        const Signal fields[] = {Atmos,ChargeTemp,BoostError};
        const char *labels[] = {tr("Atmosferă","Ambient"),tr("După intercooler","After intercooler"),tr("Abatere","Deviation")};
        for (int i=0; i<3; ++i) {
            const int x=409+i*285;
            c.text(x,379,22,Muted,labels[i]);
            const int start=x+c.measure(22,labels[i])+10;
            const char *v=read(buf,fields[i],0,i==2);
            c.text(start,379,26,i==2 && result.verdict==Outside ? Gold : White,v,Start,true);
            c.text(start+c.measure(26,v,true)+5,379,21,Ice,i==1?"°C":"hPa");
        }
    }

    void batterySources() {
        c.gradient(26,86,1228,305,0x132638,0x0d1824);
        const char *names[] = {tr("Tensiune","Voltage"),tr("Curent","Current"),tr("Temperatură","Temperature")};
        const char *rows[] = {"IBS",tr("Rețea 12 V","12 V system"),tr("Energie","Energy mgmt."),
                              tr("Alimentare DDE","DDE supply"),tr("Alimentare OBD","OBD supply")};
        const Signal fields[][3] = {{Volts,Amps,CellTemp},{BusVolts,BusAmps,BusTemp},
            {EnergyVolts,EnergyAmps,Count},{Supply,Count,Count},{ModuleVolts,Count,Count}};
        const char *ids[][3] = {{"428D","4286","428C"},{"5866","5867","5868"},
            {"43C1","43C0",""},{"4201","",""},{"F442","",""}};
        c.text(48,121,25,White,tr("Surse 12 V","12 V sources"),Start,true);
        for (int j=0;j<3;++j) c.text(336+j*302,121,24,Ice,names[j],Start,true);
        for (int i=0;i<5;++i) {
            const int y=162+i*39;
            c.fill(48,y-28,1175,1,Rule);
            c.text(48,y,23,White,rows[i],Start,true);
            for (int j=0;j<3;++j) {
                const Signal id=fields[i][j];
                if (id==Count) continue;
                const int x=336+j*302;
                const Outcome o=data.outcome[id];
                const char *message="—";
                char reply[]="NRC 00";
                Color col=Muted;
                if (has(id)) { message=s.demo ? "DEMO" : "OK"; col=s.demo ? Ice : Teal; }
                else if (s.demo) message="—";
                else if ((i==1 || i==2) && activeProfile(s)!=D83) message=tr("Doar D83","D83 only");
                else if (o.reply==Rejected) {
                    const char digits[]="0123456789ABCDEF";
                    reply[4]=digits[o.reason>>4];reply[5]=digits[o.reason&15];
                    message=reply; col=Gold;
                } else if (o.reply==Invalid) { message=tr("Date invalide","Invalid data"); col=Gold; }
                else if (o.reply==NoResponse) { message=tr("Fără răspuns","No reply"); col=Gold; }
                else if (o.reply==AccessDenied) { message=tr("Acces refuzat","Denied"); col=Gold; }
                else if (o.reply==ChannelBusy) message=tr("Ocupat","Busy");
                else if (o.reply==Sampled) message=tr("Expirat","Expired");
                else if (needed(data,id,now)) message=tr("În așteptare","Waiting");
                else message=tr("Rezervă","Standby");
                c.text(x,y,22,Muted,ids[i][j]);
                c.text(x+71,y,22,col,message,Start,true,190);
            }
        }
        c.fill(48,330,1175,1,Rule);
        c.text(48,368,22,Muted,tr("NRC = răspuns negativ. 4201 și F442 indică doar tensiunea la DDE.",
                                   "NRC = negative response. 4201 and F442 report DDE supply voltage only."),Start,false,969);
        c.text(1224,368,22,Ice,tr("BACK  ·  Închide","BACK  ·  Close"),End,true);
    }

    void battery() {
        const Signal v=data.source(Volts,now), a=data.source(Amps,now), t=data.source(CellTemp,now);
        const bool supplyOnly=v==Supply || v==ModuleVolts;
        const bool direct=has(Volts) || has(Amps) || has(CellTemp);
        const bool backup=v!=Volts || a!=Amps || t!=CellTemp;
        const char *source = backup ? (direct ? tr("Mixt","Mixed") : "DDE") : direct ? "IBS" : "—";
        gauge(Soc,100,tr("Încărcare","Charge"),"%",0,tr("Baterie  ·  12 V","Battery  ·  12 V"),Ice);
        grid();
        cell(0,0,v,supplyOnly ? tr("Alimentare DDE","DDE supply") : v!=Volts ?
             tr("Tensiune DDE","DDE voltage") : tr("Tensiune IBS","IBS voltage"),"V",2);
        cell(1,0,a,a==Amps ? tr("Curent IBS","IBS current") : tr("Curent DDE","DDE current"),"A",1,true);
        cell(2,0,t,t==CellTemp ? tr("Temperatură IBS","IBS temperature") : tr("Temperatură DDE","DDE temperature"),"°C");
        if (!supplyOnly) cell(0,1,data.supply(now),tr("Alimentare DDE","DDE supply"),"V",2);
        else cell(0,1,Volts,tr("Tensiune IBS","IBS voltage"),"V",2);
        char buf[24];
        c.text(697,254,25,Muted,tr("Putere calculată","Calculated power"));
        const bool ok=!supplyOnly && data.paired(v,a,now,800);
        if (ok) number(buf,val(v)*val(a),0,true);
        c.text(697,313,53,ok ? White : Muted,ok ? buf : "—",Start,true,190);
        c.text(699+c.measure(53,ok ? buf : "—",true),312,24,Ice," W",Start,false,40);
        c.text(975,254,25,Ice,tr("Surse · Jos","Sources · Down"));
        c.line(1209,275,1218,284,2.4f,Ice);
        c.line(1218,284,1209,293,2.4f,Ice);
        c.text(975,310,36,White,s.demo ? "DEMO" : source,Start,true);
        note(supplyOnly ? tr("Tensiune măsurată la DDE, nu la IBS","DDE supply only, not the IBS voltage") :
             tr("Tensiune și curent citite separat","Voltage and current sampled separately"),
             s.demo || activeProfile(s) == D83 ? tr("SOC raportat de DDE","SOC from DDE") :
                  tr("SOC necesită D83BX7C0","SOC requires D83BX7C0"));
    }

    void transmission() {
        gauge(Atf,160,tr("Ulei cutie","Gearbox oil"),"°C",0,s.prefs.egs || s.demo ?
            "ZF  ·  8HP" : tr("Citire oprită","Reading off"),Ice);
        grid();
        cell(0,0,Gear,tr("Selector · treaptă","Selector · gear"),"");
        cell(1,0,Input,tr("Motor la EGS","Engine at EGS"),"rpm");
        cell(2,0,Turbine,tr("Convertizor","Converter turbine"),"rpm");
        cell(0,1,Output,tr("Ieșire cutie","Output shaft"),"rpm");
        c.text(697,254,25,Muted,tr("Motor – convertizor","Engine – converter"));
        char buf[24];
        const bool ok=data.paired(Input,Turbine,now,450);
        if (ok) number(buf,val(Input)-val(Turbine),0,true);
        c.text(697,313,54,ok ? White : Muted,ok ? buf : "—",Start,true);
        c.text(708+c.measure(54,ok ? buf : "—",true),312,24,Ice,"rpm");
        c.text(975,254,25,Muted,tr("Raport calculat","Calculated ratio"));
        const bool ratio = data.paired(Turbine,Output,now,800) && val(Output)>0 && val(Turbine)>0;
        if (ratio) number(buf,val(Turbine)/val(Output),2,false,!s.prefs.english);
        c.text(975,313,54,ratio ? White : Muted,ratio ? buf : "—",Start,true,220);
        note(tr("Valori aproximative · citiri succesive","Approximate values · sequential reads"),
             s.prefs.egs || s.demo ? gearboxName(s.demo ? 0 : s.egsIndex) : tr("Activează EGS în Setări","Enable EGS in Settings"));
    }


    void context(int x, Signal id, const char *unit, const char *title) {
        char buf[24];
        c.text(x,114,22,Muted,title);
        x+=c.measure(22,title)+10;
        const char *v=read(buf,id);
        c.text(x,114,26,White,v,Start,true);
        c.text(x+c.measure(26,v,true)+6,114,21,Ice,unit);
    }

    void injector(int x, int y, Color k) {
        // Machined body, high-pressure inlet, connector, nozzle and spray.
        c.line(x+10,y-21,x+20,y-29,9,0x59748c);
        c.line(x+10,y-23,x+20,y-31,3,0xa7c3d8);
        c.box(x-8,y-39,16,16,3,0x6a8299);
        c.fill(x-6,y-38,4,16,0xacbfd4);
        c.box(x-13,y-28,26,19,3,0x536d83);
        c.fill(x-10,y-26,5,16,0xbeccda);
        c.fill(x-4,y-26,11,16,0x899eb2);
        c.fill(x-12,y-11,24,3,k);
        c.fill(x-9,y-7,18,26,0x536f87);
        c.fill(x-7,y-7,5,26,0xd1dde8);
        c.fill(x-2,y-7,7,26,0x8da3b7);
        c.fill(x-11,y+11,22,4,0x40556a);
        c.fill(x-10,y+11,19,1,0xc0d3de);
        c.fill(x-5,y+19,10,9,0x7d94aa);
        c.fill(x-3,y+19,3,9,White);
        c.fill(x-2,y+28,4,4,k);
        for (int j=-1; j<=1; ++j) c.line(x+j*2,y+35,x+j*7,y+42,1.6f,k);
    }
    void injectors() {
        const int n = cylinders(s);
        c.text(32,114,24,Ice,tr("Corecție I  ·  mg/cursă","I-term  ·  mg/stroke"),Start,true);
        context(425,Rpm,"rpm",tr("Turație","Speed"));
        context(715,Rail,"bar",tr("Rampă","Rail"));
        context(983,Coolant,"°C",tr("Răcire","Coolant"));
        c.gradient(26,136,1228,219,0x132334,0x0b141f);
        c.fill(26,136,1228,1,Rule);
        c.fill(26,354,1228,1,Rule);
        float extent = 1;
        for (int i=0; i<n; ++i) {
            float v=val(Signal(Inj1+i));
            while (v>extent || v< -extent) extent *= 2;
        }
        for (int i=0; i<n; ++i) {
            const Signal id=Signal(Inj1+i);
            const int start=26+1228*i/n, x=26+1228*(2*i+1)/(2*n);
            const float v=val(id);
            const Color tint=!has(id) ? Muted : result.verdict == Outside && result.cylinder==i+1 ? Gold : v < 0 ? 0x80aaff : 0x42d4ec;
            if (i) c.fill(start,150,1,189,Rule);
            injector(x-34,196,tint);
            char index[]={'0',char('1'+i),0};
            c.text(x+13,190,20,Muted,tr("CIL.","CYL."),Start,true);
            c.text(x+10,229,46,White,index,Start,true);
            char buf[24];
            c.text(x,294,53,has(id) ? White : Muted,read(buf,id,2,true),Center,true,175);
            const int half=1228/(n*2)-29;
            c.box(x-half,316,half*2,8,3,0x233d52);
            for (int j=-2; j<=2; ++j)
                c.fill(x+j*half/2,330,1,4,0x466176);
            int length=int(v*half/extent);
            if (length) c.fill(length < 0 ? x+length : x,316,length < 0 ? -length : length,8,tint);
            c.fill(x-1,311,2,18,0xcadef0);
        }
        const bool disabled = !s.demo && activeProfile(s) == Common;
        c.text(33,389,22,disabled ? Gold : Muted, disabled ?
            tr("Alege profilul DDE în Setări pentru corecții","Choose a DDE profile in Settings for corrections") :
            tr("Ordine fizică  ·  componenta integrală","Physical cylinder order  ·  integral component"));
        if (!disabled) {
            char range[24];
            number(range,extent);
            c.text(835,389,22,Muted,tr("Scară  ±","Scale  ±"),End);
            c.text(841,389,22,White,range,Start,true);
        }
        c.text(1245,389,23,Ice,s.demo ? tr("Date simulate","Simulated data") :
            profileName(activeProfile(s)),End,true);
    }

    void settings() {
        const bool eng=s.prefs.english;
        char index[7], gearIndex[7], motorCount[24];
        indexText(index,s.ddeIndex);
        indexText(gearIndex,s.egsIndex);
        number(motorCount,float(s.detected));
        const bool ddeInfo=!s.demo && s.ddeIndex;
        const bool egsInfo=!s.demo && s.egsIndex;
        const char *names[] = {tr("Limbă","Language"),tr("Motor","Engine"),
            tr("Profil DDE","DDE profile"),tr("Cutie automată","Automatic gearbox"),
            tr("Sursă de date","Data source")};
        const char *values[] = {eng ? "English" : "Română",
            s.prefs.six ? tr("B57  ·  6 cilindri","B57  ·  6 cylinders") :
                          tr("B47  ·  4 cilindri","B47  ·  4 cylinders"),
            s.prefs.profile == Common ? tr("Automat","Auto") : profileName(s.prefs.profile),
            s.prefs.egs ? gearboxName(egsInfo ? s.egsIndex : 0) : tr("Oprit","Off"),
            s.demo ? tr("Simulare","Demo") : tr("Mașină","Vehicle")};
        const char *hints[] = {tr("Apasă pentru a schimba","Press to change"),
            mismatch(s) ? tr("Număr diferit în iDrive","Cylinder count differs in iDrive") :
             tr("Ordinea fizică a cilindrilor","Physical cylinder order"),
            s.demo ? tr("Profil pentru citirile reale","Profile for real readings") :
            s.prefs.profile == Common ? tr("Corecții doar cu DDE identificat","Corrections require a known DDE") :
                    tr("Verifică identificatorul în ISTA","Check the identifier in ISTA"),
            tr("Citire EGS  ·  ZF 8HP","EGS readings  ·  ZF 8HP"),
            s.demo ? tr("Simulare doar în această sesiune","Simulation for this session only") :
                     tr("Numai citire","Read only")};
        for (int i=0; i<Options; ++i) {
            const int y=SettingsY+RowH*i;
            const bool sel=s.row==i;
            if (sel) {
                c.gradient(25,y,1230,RowH,0x1a3b54,0x143047);
                c.fill(25,y,5,RowH,Blue);
            }
            c.fill(34,y+RowH-1,1212,1,Rule);
            c.text(52,y+41,28,sel ? White : 0xc7d6e5,names[i],Start,true);
            if (i==Ecu && ddeInfo) {
                c.text(377,y+40,23,Muted,index,Start,true);
                c.text(491,y+40,23,profileConflict(s) ? Gold : Muted,
                    recognize(s.ddeIndex)==Common ? tr("Necunoscut · verifică ISTA","Unknown · check ISTA") :
                    profileName(recognize(s.ddeIndex)),Start,false,301);
            } else if (i==Gearbox && egsInfo) {
                c.text(377,y+40,23,Muted,gearIndex,Start,true);
                c.text(491,y+40,23,Muted,gearboxName(s.egsIndex));
            } else if (i==Motor && s.detected && !s.demo) {
                c.text(377,y+40,23,Muted,tr("Cilindri în iDrive","Cylinders in iDrive"));
                c.text(607,y+40,24,mismatch(s) ? Gold : Ice,motorCount,Start,true);
            } else c.text(377,y+40,23,i==Motor && mismatch(s) ? Gold : Muted,hints[i],Start,false,422);
            c.text(1037,y+42,29,i==Source && s.demo ? Gold : Ice,values[i],Center,true,305);
            for (int d=-1;d<=1;d+=2) {
                const int x=1037+d*177;
                c.line(x,y+24,x+d*7,y+31,2,sel ? Ice : Muted);
                c.line(x,y+38,x+d*7,y+31,2,sel ? Ice : Muted);
            }
        }
    }

    void draw() {
        c.gradient(0,0,W,H,0x0c1723,Ink);
        header();
        if (s.sources) { batterySources(); footer(); return; }
        if (s.info) { explanation(); footer(); return; }
        switch (s.page) {
        case Turbo: turbo(); break;
        case Filter: filter(); break;
        case Injectors: injectors(); break;
        case Engine: engine(); break;
        case Transmission: transmission(); break;
        case Battery: battery(); break;
        case Economy: renderFuel(c,s,data,now,history); break;
        case Settings: settings(); break;
        default: break;
        }
        if ((mismatch(s) || profileConflict(s)) && s.page!=Settings && s.page!=Transmission) {
            c.box(79,180,1122,121,15,0x1a2938);
            c.text(640,231,32,Gold,mismatch(s) ? tr("Motorul ales nu corespunde cu iDrive",
                "Selected engine does not match iDrive") :
                tr("Profilul ales diferă de DDE-ul detectat","Selected DDE profile differs from detected DDE"),Center,true);
            c.text(640,274,25,White,mismatch(s) ? tr("Verifică numărul de cilindri în Setări",
                "Check the cylinder count in Settings") :
                tr("Selectează Automat în Setări","Choose Auto in Settings"),Center);
        }
        footer();
    }
};
} // namespace

void render(uint32_t *pixels, const State &s, const Snapshot &data, uint32_t now, const Telemetry *history) {
    Dashboard screen={{pixels,W,H},s,data,now,history,history ? history->result : assess(s,data,now)};
    screen.draw();
}

#include "../release/icon.inc"
} // namespace diesel
