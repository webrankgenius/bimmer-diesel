// SPDX-License-Identifier: MPL-2.0
// Test-only, in-memory display for the Mac / Linux process tests. Never linked
// with the head-unit program. Keep the actual SDK Lifecycle, Nav and wire readers.
#pragma once
#include <nbt/app/lifecycle.hpp>
#include <nbt/ui/frame.hpp>
#include <nbt/ui/nav.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
namespace nbt {
namespace ui {
struct WindowConfig {
    const char *title;
    int width, height;
    bool overlay;
    const void *font;
    unsigned ms;
};
class Window {
    Frame frame_;
    Nav nav_;
    controller::Input knob_;
    app::Lifecycle *life_;
    uint64_t time_;
    static void turn(void *ctx,const nbt_controller_wire_state &state,const controller::Event &e) {
        Window *w=static_cast<Window *>(ctx);
        w->nav_.controller(state,e,w->time_);
    }
public:
    bool open(app::Lifecycle &life,const WindowConfig &config) {
        life_=&life;
        frame_=Frame{static_cast<unsigned char *>(calloc(config.width*config.height,4)),
                     size_t(config.width),size_t(config.height),size_t(config.width)*4};
        nav_.reset();
        return frame_.valid();
    }
    void close() { free(frame_.pixels); }
    bool has_window() const { return life_->is_user_mode(); }
    int width() const { return int(frame_.width); }
    int height() const { return int(frame_.height); }
    Frame &frame() { return frame_; }
    Nav &nav() { return nav_; }
    Window &video() { return *this; }
    int window_width() const { return width(); }
    int window_height() const { return height(); }
    void poll(uint64_t ms) {
        time_=ms;
        if(life_->controller_fd()>=0) knob_.poll(life_->controller_fd(),turn,this);
    }
    bool next(uint64_t ms,NavEvent *e) { return nav_.next(ms,e); }
    void wait(unsigned ms) { usleep(ms*1000); }
    void swap() {}
};
struct GlPresenter {
    bool init(int w,int h) { return w==1280 && h==480; }
    void upload(const Frame &f) {
        fprintf(stdout,"FRAME %08x\n",f.digest());
        fflush(stdout);
    }
    void draw(int,int,bool) {}
    void shutdown() {}
};
} // namespace ui
} // namespace nbt
