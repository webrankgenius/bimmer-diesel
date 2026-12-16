// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "model.hpp"
#include <nbt/app/diag.hpp>
#include <pthread.h>

namespace diesel {
// One owner of the manager channel. UI never blocks on a control unit.
class Reader {
public:
    Reader();
    ~Reader();
    bool start(const State &s);
    void stop();
    void update(State &s, Snapshot &data);
private:
    Reader(const Reader &);
    Reader &operator=(const Reader &);
    static void *thread(void *self);
    void run();
    nbt::app::Diag diag_;
    pthread_mutex_t mutex_;
    pthread_t tid_;
    State state_;
    Snapshot data_;
    unsigned revision_;
    bool running_, stop_;
};

struct CdsSample {
    uint64_t sequence;
    Reading reading;
    bool seen;
    void receive(const char *json, uint64_t seq, bool rpm, uint32_t now);
    void apply(Snapshot &d, bool rpm, uint32_t now) const;
};
int readCylinderCount(const char *json);
bool loadPreferences(const char *directory, Preferences &prefs);
bool savePreferences(const char *directory, const Preferences &prefs);
} // namespace diesel
