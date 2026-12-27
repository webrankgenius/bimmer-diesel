// SPDX-License-Identifier: MPL-2.0
#include "model.hpp"

namespace diesel {
static void choose(State &s) {
    FuelUi &f=s.fuel;
    f.yes = false;
    f.notice = NoNotice;
    if (f.choice == 3) {
        f.panel=FuelHome;
        s.info=true;
    } else if (f.choice == 2) {
        f.draft = f.cents ? f.cents : 700;
        f.draftCurrency = f.currency;
        f.panel = EditPrice;
    } else f.panel = ConfirmMark;
}
static void adjustPrice(FuelUi &f, int delta) {
    int value = f.draft + delta;
    f.draft = value < 0 ? 0 : value > 9999 ? 9999 : value;
}
bool fuelInput(State &s, Action a, int x, int y) {
    FuelUi &f = s.fuel;
    const bool tap = a == Tap;
    const bool left = a == Previous || a == Left;
    const bool right = a == Next || a == Right;
    if (tap && y >= NavY) return false;
    if (f.panel == ConfirmMark || f.panel == EditPrice) {
        if (a == Back || a == Menu || (tap && x >= 1152 && y < 159)) {
            f.panel = FuelHome;
            return true;
        }
        if (f.panel == EditPrice) {
            if (a == Select || (tap && y >= 315 && y < 384 && x >= 823 && x < 1175)) {
                f.pending = ChangePrice;
                f.panel = FuelHome;
            } else if (tap && y >= 315 && y < 384 && x >= 111 && x <= 395) {
                f.panel = FuelHome;
            } else if (a == Up || a == Down || (tap && y>=193 && y<284 && x>=933 && x<1175)) {
                f.draftCurrency = (f.draftCurrency+(a == Up ? 3 : 1))%4;
            } else if (left || right) {
                adjustPrice(f, (right ? 1 : -1)*((a == Left || a == Right) ? 10 : 1));
            } else if (tap && y>=193 && y<284) {
                if (x>=112 && x<242) adjustPrice(f,-10);
                if (x>=247 && x<375) adjustPrice(f,-1);
                if (x>=646 && x<778) adjustPrice(f,1);
                if (x>=782 && x<914) adjustPrice(f,10);
            } else if (tap && x>=495 && x<764 && y>=315 && y<384) f.draft=0;
        } else {
            if (left || right || a==Up || a==Down) f.yes = !f.yes;
            if (a == Select || (tap && y >= 282 && y < 366 && x>=120 && x<1160)) {
                if (tap && x>=603 && x<677) return true;
                const bool commit = tap ? x>=677 : f.yes;
                if (commit) f.pending = f.choice==0 ? FillUp : f.choice==1 ? NewTrip : ClearFuel;
                f.panel = FuelHome;
            }
        }
        return true;
    }
    if (tap && y>=334 && y<NavY && x>=26 && x<1254) {
        f.choice = (x-26)/307;
        choose(s);
        return true;
    }
    if (f.panel == FuelButtons) {
        if (left || right) f.choice = (f.choice+(right ? 1 : 3))%4;
        else if (a==Select) choose(s);
        else if (a!=None) f.panel=FuelHome;
        return true;
    }
    if (a == Down) {
        f.panel=FuelButtons;
        f.choice=0;
        return true;
    }
    return false;
}
} // namespace diesel
