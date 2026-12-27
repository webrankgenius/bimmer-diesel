// SPDX-License-Identifier: MPL-2.0
#include "model.hpp"

namespace diesel {
static float wave(uint32_t t, unsigned period, unsigned shift = 0) {
    const float phase = float((t + shift) % period) / float(period);
    const float v = phase < .5f ? 4 * phase - 1 : 3 - 4 * phase;
    return v * (1.5f - .5f * v * v);
}

float demoFlow(const State &s,uint32_t t) {
    if (s.parked) return (s.prefs.six ? .87f : .65f) + .05f*wave(t,3900);
    return (s.prefs.six ? 6.28f : 5.34f) + 2.03f*wave(t,11500,640) +
        .87f*wave(t,4900,1120) + .59f*wave(t,2200,115);
}
void simulate(const State &s, Snapshot &out, uint32_t t) {
    out = Snapshot();
    if (!s.demo) return;
    const bool active = !s.example && t % 90000 >= 70000;
    const float load = wave(t, 12900);
    const float pulse = wave(t, 3700);
    out.put(Soot, active ? 21.f - float(t % 90000 - 70000) / 1200 : 17.4f + 1.2f * load, t);
    out.put(Ash, 32.8f, t);
    out.put(Exhaust, active ? 587 + pulse * 17 : 316 + load * 25, t);
    out.put(DeltaP, 15 + pulse * 3, t);
    out.put(Trigger, active || s.example ? 100 : 73 + 5 * load, t);
    out.put(Regeneration, active ? Active : Off, t);
    out.put(Distance, 284, t);
    out.put(Average, 423, t);
    out.put(Fuel, 18.4f, t);
    out.put(AvgStart, 23.8f, t);
    if (s.page==Economy || s.page==Filter) {
        out.put(RunSeconds,2324+float(t/1000),t);
        out.put(FlowDde,demoFlow(s,t),t);
        out.put(Velocity,s.parked ? 0.f : 76+load*8,t);
        out.put(Tank,43.6f,t);
        out.put(LongAverage,s.prefs.six ? 7.65f : 6.25f,t);
        if (s.example && s.page==Economy) {
            out.clear(FlowDde);
            out.clear(Tank);
            out.clear(Fuel);
            out.clear(RunSeconds);
        }
    }
    const float pedal = .5f + .38f*wave(t,6200,960) + .12f*wave(t,2100,1100);
    out.put(Rpm, s.page == Injectors ? 773 + 9*pulse : 850 + 2840*pedal, t);
    const float rail = s.page == Injectors ? 313 + pulse * 4 : 872 + 100 * load;
    out.put(Rail, rail + pulse * 5 - (s.example && s.page == Engine ? 260 : 0), t);
    out.put(RailSet, rail, t);
    const float actual = 1028 + 1600*pedal - (s.example && s.page == Turbo ? 340 : 0);
    out.put(Boost, actual, t);
    out.put(BoostSet, 1045 + 1600*pedal + 73*wave(t,2150,1540), t);
    out.put(TurboSpeed, 38700 + 96200*pedal, t);
    out.put(Atmos, 992, t);
    out.put(ChargeTemp, 35 + 8*pedal, t);
    out.put(Egr, 35 - 8 * pulse, t);
    out.put(Oil, 97 + load, t);
    out.put(Coolant, 91 + pulse, t);
    const float base[] = { .32f, -.58f, .43f, -.17f, -.26f, .26f };
    for (int i = 0; i < cylinders(s); ++i) {
        float change = wave(t, 4200 + 700 * (i / 2), 500 * (i / 2)) * .055f;
        out.put(Signal(Inj1 + i), (s.example && i==1 ? -3.32f : base[i]) + ((i % 2) ? -change : change), t);
    }
    out.put(Atf, (s.example ? 127 : 78) + pulse, t);
    out.put(Selector, s.parked ? 8 : 5, t);
    out.put(ParkLock, s.parked ? 1 : 0, t);
    out.put(HotMode, s.example ? 1 : 0, t);
    out.put(Turbine, s.parked ? 744 : 1728 + 96 * load, t);
    out.put(Input, s.parked ? 768 : 1760 + 96 * load, t);
    out.put(Output, s.parked ? 0 : 1320 + 73 * load, t);
    out.put(Gear, s.parked ? 1 : 5, t);
    out.put(Volts, (s.example ? 11.23f : 14.43f) + pulse * .04f, t);
    out.put(Supply, (s.example ? 11.17f : 14.36f) + pulse * .04f, t);
    out.put(Amps, 7.6f - 2 * pulse, t);
    out.put(CellTemp, 24 + load, t);
    out.put(Soc, s.example ? 25 : 81, t);
    out.derive(t);
}
} // namespace diesel
