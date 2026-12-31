#pragma once
#include "Simulation.h"

namespace ninslash {
struct Room {
    static constexpr int MaxUsers=8;
    struct Seat {
        bool joined{};
        Simulation game;
        int emote{-1};
        bool typing{};
        float emoteLeft{};
        float spawnFlash{};
    };
    std::array<Seat,MaxUsers+1> seats; // 1..8
    ArenaId map{ArenaId::DM1};
    Room();
    void Load(ArenaId id, bool reset);
    void Join(int id);
    void Leave(int id);
    void Observe(int id,bool value);
    void BotAction(int botIndex,bool kick);
    void Give(int id);
    void Respawn(int id);
    const tuning::Rules &Rules() const { return world.rules; }
    void SetRules(const tuning::Rules &rules);
    void Tick(); // 50 Hz
    Simulation Snapshot(int id) const;

private:
    Simulation world;
    bool Present(int id) const;
    void FillView(int id,Simulation &view) const;
    void ReleaseTarget(int index);
    void CommitView(int id);
};
} // namespace ninslash
