#pragma once
#include "Simulation.h"
#include <deque>

namespace ninslash {
struct MoveSample {
    uint32_t sequence;
    int buttons;
    float yaw,pitch,distance;
    bool first,shoulder{};
};

// Commands in flight are replayed once per new authoritative state. Between
// snapshots input advances at render rate, not at the server's 50 Hz.
struct Prediction {
    static constexpr size_t MaxSamples=12;
    std::deque<MoveSample> pending;
    void Sent(MoveSample sample);
    void Reset();
    void Reconcile(Simulation &game,uint32_t ack,V3 previous,float previousStride,bool reset);
    void Advance(Simulation &game,float dt);
private:
    // Applied to the displayed pose only, never to the movement integrator.
    V3 offset{};
    void Display(Simulation &game);
};

// A small presentation buffer for peers. It is never used to simulate
// collisions, replay local controls, or determine hit results.
class RemoteMotion {
    struct Sample { float time; std::vector<Bot> actors; };
    std::deque<Sample> frames;
    float cursor{};
    std::vector<Bot> display;
public:
    void Push(const Simulation &game,bool reset);
    std::vector<Bot> &SampleFrame(float dt);
};
} // namespace ninslash
