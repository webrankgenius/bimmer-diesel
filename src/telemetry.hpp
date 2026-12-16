// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "model.hpp"

namespace diesel {
enum Verdict { Missing, Partial, NeedIdle, NeedEngine, Settling, Within, Outside,
               Regenerating, AtTrigger, Protection };
struct Result {
    Verdict verdict;
    int cylinder;
};
float reference(const State &s, bool upper = false);
Result assess(const State &s, const Snapshot &d, uint32_t now);
const int Samples = 112;
const uint32_t ChartMs = 8000;
struct Sample { uint32_t time; float value, target; };
struct Telemetry {
    // All history is page-local and in RAM. The display never forecasts a sample.
    Sample points[Samples];
    int head, used;
    State previous;
    Result result;
    bool started, haveArc, pending, haveTarget;
    float arc, lastTarget;
    uint32_t painted, firstBad, lastBad, targetTime, movingSince;
    int suspect;
    bool moving;
    void update(const State &s, const Snapshot &d, uint32_t now);
};
} // namespace diesel
