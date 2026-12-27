// SPDX-License-Identifier: MPL-2.0
#include "draw.hpp"
#include "reader.hpp"
#include "fuel.hpp"
#include <nbt/app/car_data.hpp>
#include <nbt/app/clock.hpp>
#include <nbt/app/lifecycle.hpp>
#include <nbt/app/log.hpp>
#include <nbt/ui/window.hpp>
#include <stdlib.h>

namespace {
diesel::Action action(nbt::ui::NavKey key) {
    using namespace nbt::ui;
    switch (key) {
    case kNavPrev: case kNavPageUp: return diesel::Previous;
    case kNavNext: case kNavPageDown: return diesel::Next;
    case kNavLeft: return diesel::Left;
    case kNavRight: return diesel::Right;
    case kNavUp: return diesel::Up;
    case kNavDown: return diesel::Down;
    case kNavSelect: return diesel::Select;
    case kNavBack: return diesel::Back;
    case kNavOption: return diesel::Menu;
    case kNavTap: return diesel::Tap;
    case kNavQuit: return diesel::Exit;
    default: return diesel::None;
    }
}
} // namespace

int main(int argc, char **argv) {
    using namespace diesel;
    nbt::app::log_init("bimmer-diesel");
    nbt::app::Lifecycle lifecycle;
    int err = lifecycle.init(argc, argv);
    if (err) return err;
    nbt::app::log_install_crash_handlers();
    nbt::ui::Window window;
    // Own the GL picture. In this mode Window keeps its CPU frame stable on
    // desktop resizes and the presenter scales to the current viewport.
    const nbt::ui::WindowConfig config = {"Bimmer Diesel by CRVGARAGE", W, H, true, NULL, 0};
    if (!window.open(lifecycle, config)) return 1;
    const bool user = window.has_window();
    window.nav().configure_touch(window.height()/5, window.height()/23, window.width()/4, 850);
    nbt::ui::GlPresenter gl;
    if (user && !gl.init(W,H)) return 1;

    // Reuse the SDK frame at panel resolution, otherwise scale once in GL.
    const bool separate = window.width()!=W || window.height()!=H;
    uint32_t *pixels = separate ? static_cast<uint32_t *>(malloc(W*H*4)) :
        reinterpret_cast<uint32_t *>(window.frame().pixels);
    if (!pixels) return 1;
    const nbt::ui::Frame frame = {reinterpret_cast<unsigned char *>(pixels),W,H,4*W};
    State state;
    reset(state, false);
    Snapshot snapshot = {};
    bool choseEngine = user && loadPreferences(lifecycle.data_dir(), state.prefs);
    FuelMonitor vehicleFuel={}, exampleFuel={};
    if (user) vehicleFuel.badFile=!loadFuel(lifecycle.data_dir(),vehicleFuel.book);
    unsigned prefs = encodePrefs(state.prefs);
    render(pixels, state, snapshot, 0);
    nbt::app::log_info("ready, %dx%d, dashboard %08x",window.width(),window.height(),frame.digest());
    if (!lifecycle.send_ready()) {
        if (separate) free(pixels);
        return 1;
    }
    // A health check remains responsive until NBT Manager ends its lease.
    // It never opens diagnostics, writes preferences or needs a GL context.
    Reader reader;
    nbt::app::CarData cds;
    const bool haveCds = user && cds.init();
    uint64_t nextCds = 0, nextDraw = 0, nextSignal = 0;
    CdsSample carSignal = {};
    State lastSource = state;
    Telemetry trace = {};
    bool started = false, first = true;
    const uint64_t origin = nbt::app::monotonic_ms();
    while (!lifecycle.stopping()) {
        const uint64_t now = nbt::app::monotonic_ms();
        bool changed = false;
        lifecycle.tick(now, !user ? "Checking" : state.demo ? "Demo" :
            snapshot.any(state.page,uint32_t(now)) ? "Live" : "Diesel monitor", &changed);
        const bool show = lifecycle.consume_show_requested();
        if (!user) { window.wait(150); continue; }
        window.poll(now);
        bool draw = first || show;
        first = false;
        for (nbt::ui::NavEvent e; window.next(now,&e);) {
            const Action a = action(e.key);
            const int x = a == Tap ? e.x * W / window.width() : 0;
            const int y = a == Tap ? e.y * H / window.height() : 0;
            const bool before = state.prefs.six;
            if (!handle(state, a, x, y)) { lifecycle.request_stop(); break; }
            if (before != state.prefs.six) choseEngine = true;
            draw = true;
        }
        if (lifecycle.stopping()) break;
        if (haveCds && now >= nextCds) {
            char json[256];
            if (cds.read("engine.info", json, sizeof(json), NULL)) {
                const int n = readCylinderCount(json);
                if (n && state.detected != n) {
                    state.detected = n;
                    if (!choseEngine && (n==4 || n==6)) {
                        state.prefs.six = n==6;
                        choseEngine = true;
                    }
                    draw = true;
                }
            }
            nextCds = now + 1500;
        }
        if (!started) {
            if (!reader.start(state)) nbt::app::log_info("No diagnostic bridge available");
            started = true;
        }
        reader.update(state, snapshot);
        if (!sameSource(state,lastSource)) {
            carSignal = CdsSample();
            lastSource = state;
            nextSignal = 0;
        }
        // Snapshot times are captured on the reader thread, possibly after
        // poll(). Take the render timestamp after copying the snapshot.
        const uint64_t sampled = nbt::app::monotonic_ms();
        const bool rpmPage = state.page == Engine || state.page == Turbo || state.page == Injectors;
        const bool rpmAllowed = rpmPage && !mismatch(state) && !profileConflict(state);
        const bool gearAllowed = state.page == Transmission && state.prefs.egs;
        if (haveCds && !state.demo && (rpmAllowed || gearAllowed)) {
            if (sampled >= nextSignal) {
                char json[256];
                uint64_t seq = 0;
                if (cds.read(rpmPage ? "engine.RPMSpeed" : "driving.gear",json,sizeof(json),&seq))
                    carSignal.receive(json,seq,rpmPage,uint32_t(sampled));
                nextSignal = sampled + (rpmPage ? 40 : 100);
            }
            carSignal.apply(snapshot,rpmPage,uint32_t(sampled));
        }
        if (prefs != encodePrefs(state.prefs)) {
            prefs = encodePrefs(state.prefs);
            if (!savePreferences(lifecycle.data_dir(), state.prefs))
                nbt::app::log_info("Preferences could not be saved");
        }
        if (draw || (now >= nextDraw && state.page != Settings)) {
            uint32_t when = uint32_t(sampled);
            if (state.demo) {
                when = uint32_t(sampled - origin);
                simulate(state, snapshot, when);
                exampleFuel.update(state,snapshot,when);
            } else {
                vehicleFuel.update(state,snapshot,when,lifecycle.data_dir(),saveFuel);
            }
            snapshot.derive(when);
            trace.update(state,snapshot,when);
            render(pixels, state, snapshot, when, &trace);
            gl.upload(frame);
            gl.draw(window.video().window_width(),window.video().window_height(),false);
            window.video().swap();
            const bool animated = (state.page == Engine || state.page == Turbo) && !state.info;
            nextDraw = now + (animated ? 33 : state.demo || state.page == Transmission ? 75 : 125);
        }
        window.wait(state.page == Settings ? 55 : state.page == Engine || state.page == Turbo ? 11 : 22);
    }
    reader.stop();
    gl.shutdown();
    if (separate) free(pixels);
    window.close();
    lifecycle.close_fds();
    return 0;
}
