// SPDX-License-Identifier: MPL-2.0
// Portable preview: no diagnostics, storage or network API is linked.
#include "draw.hpp"
#include "fuel.hpp"
using namespace diesel;
extern "C" {
void *memset(void *p, int value, size_t n) {
    for (size_t i=0; i<n; ++i) static_cast<unsigned char *>(p)[i] = uint8_t(value);
    return p;
}
void *memcpy(void *p, const void *src, size_t n) {
    for (size_t i=0; i<n; ++i) static_cast<unsigned char *>(p)[i] = static_cast<const unsigned char *>(src)[i];
    return p;
}
static uint32_t pixels[W*H];
static State app;
static Telemetry trace;
static FuelMonitor fuel;
#define EXPORT(name) __attribute__((export_name(#name)))
EXPORT(init) void init(uint32_t prefs) {
    reset(app,true);
    trace = Telemetry();
    fuel = FuelMonitor();
    if (!decodePrefs(app.prefs,prefs)) app.prefs.six = true;
    showPage(app,Injectors);
}
EXPORT(prefs) uint32_t prefs() { return encodePrefs(app.prefs); }
EXPORT(page) int page() { return int(app.page); }
EXPORT(row) int row() { return app.row; }
EXPORT(demo) int demo() { return int(app.demo); }
EXPORT(navigate) void navigate(int event, int x, int y) {
    if (event < 1 || event > Tap) return;
    if (!handle(app,Action(event),x,y)) showPage(app, Filter);
}
EXPORT(go) void go(int p) {
    if (p>=0 && p<Pages) showPage(app,Page(p));
}
EXPORT(configure) void configure(int option) {
    if (option < 0 || option >= Options) return;
    const Page from=app.page;
    showPage(app,Settings);
    app.row = option;
    handle(app,Select);
    if (from != Settings) showPage(app,from);
}
EXPORT(info) int info() { return int(app.info); }
EXPORT(scenario) void scenario(int example, int parked) {
    app.example = example!=0;
    app.parked = parked!=0;
}
EXPORT(verdict) int verdict() { return int(trace.result.verdict); }
EXPORT(paint) uintptr_t paint(uint32_t now) {
    Snapshot data={};
    if (app.demo) { simulate(app,data,now); fuel.update(app,data,now); }
    else { data.link = Unavailable; app.fuel.pending=NoCommand; app.fuel.cents=0; app.fuel.currency=0; }
    trace.update(app,data,now);
    render(pixels,app,data,now,&trace);
    for (int i=0; i<W*H; ++i) {
        const uint32_t bgra=pixels[i];
        pixels[i]=(bgra & 0xff00ff00u) | ((bgra & 255) << 16) | ((bgra >> 16) & 255);
    }
    return reinterpret_cast<uintptr_t>(pixels);
}
}
