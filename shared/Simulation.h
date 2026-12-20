#pragma once

#include "GameTypes.h"
#include "Arena.h"
#include "InputFrame.h"
#include "SoundEvents.h"
#include "Tuning.h"

namespace tee {

// The simulation can be stepped with a supplied input frame without creating
// a window, capturing the cursor or initializing Direct3D.
struct Simulation {
    static constexpr V3 BodyOffset{0, 1.04f, 0};
    static constexpr float BodyRadius = .86f;
    static constexpr float PlateHalfSize = 200;

    InputFrame inputFrame{};
    Arena arena;
    tuning::Rules rules;
    bool spectator{};
    V3 spectatorEye{};
    V3 player{}, velocity{};
    float yaw{}, pitch{}, cameraDistance{6.75f};
    float sensitivity{.0032f};
    V3 aimDir{0, 0, -1}, camEye{}, camTarget{}, aimPoint{};
    float bodyOpacity{1};
    bool firstPerson{}, grounded{true}, doubleJump{true};
    // Shoulder shifts the shared aim line; the reverse shot is local only.
    bool shoulderView{}, frontView{};

    float health{10}, armor{}, fireCooldown{}, hurtFlash{}, respawn{};
    float attackAge{100}, hitConfirm{}, stride{};
    bool hammerFromLeft{};
    int kills{}, weapon{Hammer};
    // -1 is unlimited; an empty owned slot (0) is not a missing slot.
    static constexpr int Missing=-2;
    static constexpr std::array<int,WeaponCount> SpawnAmmo{-1,10,Missing,Missing,Missing};
    std::array<int, WeaponCount> ammo=SpawnAmmo;
    bool Owns(int w) const { return w>=0 && w<WeaponCount && ammo[w]!=Missing; }
    void GrantAll() { ammo={-1,10,10,10,10}; }
    HookLine hook;
    bool hasShrine{};
    Shrine shrine;
    std::vector<Shrine> otherShrines; // Shared geometry only. Never tick a peer's cast here.
    bool GrantShrine();
    void SyncShrineBodies();
    void CarryShards();

    std::vector<Bot> bots;
    std::vector<Pickup> pickups;
    std::vector<Projectile> shots;
    std::vector<Beam> beams;
    std::vector<Tracer> tracers;
    std::vector<Effect> effects;
    std::vector<SoundEvent> sounds;
    float time{}, messageTime{};
    bool scoreboard{};
    std::string message;

    void InitWorld(ArenaId id=ArenaId::Baseplate);
    void SpawnPlayer();
    void ChangeView(bool toFirstPerson, float distance);
    int ViewMode() const { return firstPerson ? 1 : shoulderView ? 2 : frontView ? 3 : 0; }
    void SetViewMode(int mode);
    V3 CameraUp() const;
    void ReadControls();
    void Step(float dt,bool roomStep=false);
    void PredictMovement(float dt);
    void MoveSpectator(float dt);
    void SyncCamera();
    V3 Forward() const;
    V3 Right() const;
    V3 WorldAim() const;
    V3 Muzzle() const;
    void SetMessage(std::string text);
    void Select(int w);
    static const char* WeaponName(Weapon w);
    void Fire();
    void UpdateBots(float dt);
    void UpdateProjectiles(float dt);

private:
    // A room steps one view per player. Integrate the shared world once,
    // but allow every player to interact with its bodies and pickups.
    friend struct Room;
    bool advanceWorld{true};
    uint32_t heldTargets{};

    struct Contact {
        float distance{};
        int bot{-1};
        bool floor{};
        V3 normal{0,1,0};
    };

    int wheelRemainder{};
    float recharge{};
    void Sound(Cue cue,V3 point,float gain=1.f);

    float CameraRise() const;
    void Reframe(int mode,float distance);
    Contact Trace(V3 origin, V3 dir, float limit) const;
    void MovePlayer(float dt);
    void MoveTargets(float dt);
    void ResolveBodies();
    void UpdateHook(float dt);
    void UpdatePickups(float dt);
    void UpdateShrine(float dt);
    void DismantleShots(const Shrine &domain);
    void UpdateTimers(float dt);
    void HitBot(int index, float damage, V3 point);
    void TakeDamage(float amount);
    void CastBeam(V3 origin, V3 direction, float remaining, bool allowBounce, float age = 0);
    void UpdateBeams(float dt);
    void Explode(V3 at);
    void HammerImpact();
};

} // namespace tee
