#pragma once

#include "GameTypes.h"
#include "Arena.h"
#include "InputFrame.h"
#include "SoundEvents.h"
#include "Tuning.h"

namespace ninslash {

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
    float fragFlash{}, threatTime{};
    V3 threatDirection{};
    void CancelTrigger() { queuedFire=false; charge=0; }
    bool hammerFromLeft{};
    int kills{}, weapon{Hammer};
    // -1 is unlimited; an empty owned slot (0) is not a missing slot.
    static constexpr int Missing=-2;
    bool arsenal{true};
    float chill{};
    static constexpr auto SpawnAmmo=[] {
        std::array<int,AllWeapons> result{};
        result.fill(Missing);
        result[Hammer]=-1;
        result[Gun]=10;
        return result;
    }();
    std::array<int, AllWeapons> ammo=SpawnAmmo;
    module::Pack pack{};
    bool modular{true};
    float charge{},strikePower{1},moduleRegen{};
    bool Owns(int w) const {
        return w>=0 && w<AllWeapons && ammo[w]!=Missing &&
            (w<WeaponCount || (modular && std::find(pack.begin(),pack.end(),w)!=pack.end()));
    }
    void Install(const module::Pack &slots) {
        if(!module::Check(slots)) return;
        pack=slots;
        for(int w:pack) if(w && ammo[w]==Missing) ammo[w]=MaxAmmo(w);
        if(!Owns(weapon)) Select(Hammer);
    }
    void GrantAll() {
        for(int i=0;i<WeaponCount;i++) ammo[i]=MaxAmmo(i);
        for(int w:pack) if(w) ammo[w]=MaxAmmo(w);
    }
    HookLine hook;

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
    void Step(float dt);
    enum class HookHint { None, Far, Terrain, Character };
    HookHint HookTarget() const;
    int aiLevel{};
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
    bool queuedFire{};
    float recharge{}, hazardDelay{};
    void Sound(Cue cue,V3 point,float gain=1.f);

    float CameraRise() const;
    void Reframe(int mode,float distance);
    Contact Trace(V3 origin, V3 dir, float limit, int ignore=-1) const;
    Contact HookTrace(V3 origin,V3 direction,float length) const;
    void ThinkBots(float dt);
    void MovePlayer(float dt,bool predict=false);
    void CheckDevices(float dt,float clock);
    void MoveTargets(float dt);
    void ResolveBodies();
    void UpdateHook(float dt);
    void UpdatePickups(float dt);
    void UpdateTimers(float dt);
    void HitBot(int index, float damage, V3 point, bool environmental=false);
    void TakeDamage(float amount,V3 from={});
    void CastBeam(V3 origin, V3 direction, float remaining, bool allowBounce, float age = 0);
    void UpdateBeams(float dt);
    void Explode(V3 at);
    void HammerImpact();
    void FireModule();
};

} // namespace ninslash
