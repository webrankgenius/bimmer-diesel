// SPDX-License-Identifier: MPL-2.0
#include "reader.hpp"
#include <nbt/app/clock.hpp>
#include <unistd.h>

namespace diesel {
using nbt::app::Diag;

Reader::Reader() : state_(), data_(), revision_(1), running_(false), stop_(false) {
    pthread_mutex_init(&mutex_, NULL);
    data_.link = Unavailable;
}

Reader::~Reader() {
    stop();
    pthread_mutex_destroy(&mutex_);
}
void Reader::stop() {
    if (!running_) return;
    pthread_mutex_lock(&mutex_);
    stop_ = true;
    pthread_mutex_unlock(&mutex_);
    diag_.cancel();
    pthread_join(tid_, NULL);
    running_ = false;
}
bool Reader::start(const State &s) {
    if (running_ || stop_ || !diag_.init()) return false;
    state_ = s;
    data_ = Snapshot();
    running_ = pthread_create(&tid_, NULL, thread, this) == 0;
    if (!running_) data_.link = Unavailable;
    return running_;
}
void Reader::update(State &s, Snapshot &out) {
    pthread_mutex_lock(&mutex_);
    s.ddeIndex = state_.ddeIndex;
    s.egsIndex = state_.egsIndex;
    if (!sameSource(state_, s)) {
        state_ = s;
        ++revision_;
        data_ = Snapshot();
        if (!running_) data_.link = Unavailable;
        else if ((s.page != Transmission && (mismatch(s) || profileConflict(s))) ||
                 (s.page == Transmission && !s.prefs.egs)) data_.link = NoValues;
    }
    out = data_;
    pthread_mutex_unlock(&mutex_);
}
void *Reader::thread(void *self) {
    static_cast<Reader *>(self)->run();
    return NULL;
}
// When a unit only accepts single identifiers, interleave speed with
// actual/target pairs. Temperatures and settings never block a whole lap.
static int fallbackPlan(const State &s, Signal *out) {
    static const Signal engine[] = {Rpm,Rail,RailSet,Rpm,Boost,BoostSet,Rpm,Oil,
        Rpm,Rail,RailSet,Rpm,Boost,BoostSet,Rpm,Coolant,Rpm,Egr};
    static const Signal turbo[] = {Boost,BoostSet,TurboSpeed,Atmos,Boost,BoostSet,Rpm,ChargeTemp};
    static const Signal egs[] = {Selector,Gear,ParkLock,Atf,Selector,Input,Turbine,Output,HotMode};
    const Signal *items = s.page == Engine ? engine : s.page == Turbo ? turbo : egs;
    int count = s.page == Engine ? sizeof(engine)/sizeof(*engine) :
        s.page == Turbo ? sizeof(turbo)/sizeof(*turbo) : sizeof(egs)/sizeof(*egs);
    for (int i=0; i<count; ++i) out[i] = items[i];
    return count;
}

void Reader::run() {
    uint64_t due[Count] = {};
    bool mode01[Count] = {};
    unsigned revision = 0;
    Signal order[Count];
    int length = 0, index = 0;
    uint64_t next = 0;
    bool identified[2] = {};
    bool singles[Pages] = {};
    Group group = {};
    bool grouped = false;
    int step = 0;
    Snapshot current = {};
    uint64_t retry[2] = {};
    while (true) {
        pthread_mutex_lock(&mutex_);
        const bool stop = stop_;
        const State s = state_;
        current = data_;
        if (revision != revision_) {
            revision = revision_;
            length = plan(s, order);
            index = step = 0;
            grouped = length && groupQuery(s,group);
            if (grouped && singles[s.page]) {
                grouped = false;
                length = fallbackPlan(s,order);
            } else if (grouped) {
                int slow = 0;
                for (int i=0; i<length; ++i) {
                    bool fast = false;
                    for (int j=0; j<group.count; ++j) fast |= order[i] == group.fields[j];
                    if (!fast) order[slow++] = order[i];
                }
                length = slow;
            }
            for (int i=0; i<Count; ++i) {
                due[i] = 0;
                mode01[i] = false;
            }
        }
        pthread_mutex_unlock(&mutex_);
        if (stop) return;
        const uint64_t now = nbt::app::monotonic_ms();
        const int unit = s.page == Transmission ? 1 : 0;
        if (length && now >= next && !identified[unit] && now >= retry[unit]) {
            // Exactly one benign identification read on the first relevant page.
            // Short/unknown replies never select a scale. A busy link can recover.
            const uint8_t request[] = {0x22, 0xf1, 0x50};
            uint8_t response[48] = {};
            size_t got = 0;
            const Diag::Status status = diag_.request(unit ? 0x18 : 0x12, request, 3,
                response, sizeof(response), &got, 550);
            const uint64_t done = nbt::app::monotonic_ms();
            next = done + 175;
            if (status == Diag::kOk || status == Diag::kRefused) {
                const uint32_t value = status == Diag::kOk ? parseIndex(response, got) : 0;
                pthread_mutex_lock(&mutex_);
                if (revision_ == revision && !stop_) {
                    identified[unit] = true;
                    if (value) {
                        if (unit) state_.egsIndex = value;
                        else state_.ddeIndex = value;
                        ++revision_;
                        data_ = Snapshot();
                        if (!unit && profileConflict(state_)) data_.link = NoValues;
                    }
                }
                pthread_mutex_unlock(&mutex_);
            } else {
                retry[unit] = done + 30000;
                if (status == Diag::kBusy || status == Diag::kNoRoute) next = done + 2500;
            }
            continue;
        }
        if (grouped && now >= next && step++ % 4 != 1) {
            uint8_t bytes[64] = {};
            size_t n = 0;
            const Diag::Status status = diag_.request(group.ecu,group.bytes,1+2*group.count,
                bytes,sizeof(bytes),&n,550);
            const uint64_t done = nbt::app::monotonic_ms();
            next = (now+100 > done+40) ? now+100 : done+40;
            pthread_mutex_lock(&mutex_);
            if (revision_ == revision && !stop_) {
                if (status == Diag::kOk && acceptGroup(s,group,bytes,n,data_,uint32_t(done))) {
                    data_.link = Receiving;
                } else if (status == Diag::kBusy) {
                    data_.link = Busy;
                    next = done + 2500;
                } else if (status == Diag::kNoRoute || status == Diag::kNoChannel) {
                    data_ = Snapshot();
                    data_.link = status == Diag::kNoChannel ? Unavailable : Offline;
                    next = done + 3500;
                } else {
                    singles[s.page] = true;
                    grouped = false;
                    index = 0;
                    length = fallbackPlan(s,order);
                    data_ = Snapshot();
                    if (status == Diag::kRefused) next = done + 2500;
                }
            }
            pthread_mutex_unlock(&mutex_);
            continue;
        }
        Signal id = Count;
        if (now >= next) {
            for (int i = 0; i < length; ++i) {
                const Signal candidate = order[index];
                index = (index + 1) % length;
                if (now >= due[candidate] && needed(current,candidate,uint32_t(now))) { id = candidate; break; }
            }
        }
        Query q;
        if (id == Count || !query(s, id, mode01[id], q)) {
            usleep(length ? 7500 : 30000);
            continue;
        }
        uint8_t bytes[64] = {};
        size_t n = 0;
        const Diag::Status status = diag_.request(q.ecu, q.bytes, q.size, bytes, sizeof(bytes), &n, 550);
        const uint64_t done = nbt::app::monotonic_ms();
        // One outstanding request. Slow dashboards preserve the original pace.
        const bool fast = s.page == Engine || s.page == Turbo || s.page == Transmission;
        next = fast ? ((now+100 > done+40) ? now+100 : done+40) :
            s.page==Economy ? ((now+135 > done+70) ? now+135 : done+70) : done+175;
        pthread_mutex_lock(&mutex_);
        if (revision_ == revision && !stop_) {
            const bool ok = status == Diag::kOk && accept(s, q, bytes, n, data_, uint32_t(done));
            if (ok) {
                data_.link = Receiving;
                if (id == Ash || id == Average || id == Distance || id == Fuel || id == AvgStart || id == Soc)
                    due[id] = done + 2500;
                if (id == RunSeconds) due[id] = done + 2200;
                if (s.page == Economy) {
                    if (id == Distance || id == Fuel || id == LifeDistance || id == LifeFuel || id == OdoKm)
                        due[id] = done + 1700;
                    if (id == Tank || id == LongAverage) due[id] = done + 3400;
                }
            } else {
                data_.clear(id);
                data_.link = NoValues;
                const bool negative = n == 3 && bytes[0]==0x7f && bytes[1]==q.bytes[0];
                Outcome &outcome = data_.outcome[id];
                outcome = Outcome{status == Diag::kOk ? (negative ? Rejected : Invalid) :
                    status == Diag::kBusy ? ChannelBusy :
                    (status == Diag::kRefused || status == Diag::kMalformed) ? AccessDenied : NoResponse,
                    uint8_t(negative ? bytes[2] : 0)};
                if (status == Diag::kOk) {
                    const bool obd = obdFallback(id);
                    if (obd && !mode01[id]) {
                        mode01[id] = true;
                    } else {
                        mode01[id] = false;
                        // Unsupported identifiers must not occupy the bus.
                        due[id] = done + ((n == 3 && bytes[0] == 0x7f &&
                            (bytes[2] == 0x31 || bytes[2] == 0x11)) ? 60000 : 4500);
                    }
                } else if (status == Diag::kBusy) {
                    data_.link = Busy;
                    next = done + 2500;
                } else if (status == Diag::kRefused || status == Diag::kMalformed) {
                    data_.link = Forbidden;
                    due[id] = done + 60000;
                } else if (status == Diag::kNoChannel || status == Diag::kNoRoute) {
                    data_ = Snapshot();
                    data_.link = status == Diag::kNoChannel ? Unavailable : Offline;
                    next = done + 3500;
                } else {
                    if (obdFallback(id) && !mode01[id]) mode01[id] = true;
                    else { due[id] = done + 4000; mode01[id] = false; }
                    data_.link = Offline;
                }
            }
        }
        pthread_mutex_unlock(&mutex_);
    }
}
} // namespace diesel
