// SPDX-License-Identifier: MPL-2.0
#include "draw.hpp"
#include <stdio.h>
using namespace diesel;
static uint32_t pixels[W*H];
int main(int argc, char **) {
    if (argc>1) {
        for (int lang=0;lang<2;++lang) {
            State s;
            reset(s,true);
            s.prefs.six=true;
            s.prefs.english=lang;
            s.prefs.profile=D83;
            for (int i=0;i<9;++i) {
                const Page pages[] = {Transmission,Injectors,Injectors,Turbo,Battery,Battery,Filter,Filter,Filter};
                showPage(s,pages[i]);
                s.parked = i==0;
                s.info = i==1 || i==6;
                s.sources = i==5;
                s.example = i==2 || i==3 || i==6 || i==7;
                Telemetry trace = {};
                Snapshot data = {};
                for (unsigned t=0;t<=10000;t+=40) {
                    simulate(s,data,t);
                    if (i==7) data.clear(Regeneration);
                    if (i==8) {data.put(Regeneration,Active,t);data.put(Exhaust,561.f,t);}
                    if (i==4) {
                        data.put(BusVolts,data.data[Volts].value,t);
                        data.put(BusAmps,data.data[Amps].value,t);
                        data.put(BusTemp,data.data[CellTemp].value,t);
                        data.clear(Volts); data.clear(Amps); data.clear(CellTemp);
                    }
                    trace.update(s,data,t);
                }
                render(pixels,s,data,10000,&trace);
                fwrite(pixels,4,W*H,stdout);
            }
        }
        return ferror(stdout) ? 1 : 0;
    }
    icon(pixels);
    fwrite(pixels, 4, 256*256, stdout);
    for (int lang=0; lang<2; ++lang) for (int six=0; six<2; ++six) {
        State s;
        reset(s,true);
        s.prefs.six=six;
        s.prefs.english=lang;
        s.prefs.profile=D83;
        for (int i=0; i<Pages; ++i) {
            showPage(s,Page(i));
            Snapshot data={};
            Telemetry trace = {};
            if (s.page==Turbo) for (unsigned t=0; t<8500; t+=100) {
                simulate(s,data,t);
                trace.update(s,data,t);
            }
            simulate(s,data,8500);
            trace.update(s,data,8500);
            render(pixels,s,data,8500,&trace);
            fwrite(pixels,4,W*H,stdout);
        }
    }
    return ferror(stdout) ? 1 : 0;
}
