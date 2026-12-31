#include "Simulation.h"
#include "Motion.h"
#include "Tuning.h"

namespace ninslash {
namespace {

constexpr float TargetDepth = 10;

Bot Target(float x, float z, int team, Weapon weapon, float facingZ)
{
    Bot target{{x, 0, z}, std::atan2(-x, z - facingZ), team, weapon};
    target.spawn = target.pos;
    return target;
}

void Countdown(float& value, float dt)
{
    value = value <= dt + .00001f ? 0.f : value - dt;
}

} // namespace

void Simulation::InitWorld(ArenaId id)
{
    *this = Simulation{};
    if(id!=ArenaId::Baseplate) {
        arena.Load(id,bots,pickups);
        player=arena.spawn;
        yaw=arena.startYaw;
        pitch=-.12f;
        SyncCamera();
        return;
    }
    // Stagger the targets and pickups in depth; none sit in the default
    // camera's path. The middle target is under the reticle at spawn.
    bots = {
        Target(0, -TargetDepth, 0, Rifle, 0),
        Target(-5.15f, -4, 1, Hammer, 4.5f),
        Target(4.6f, -12, 1, Shotgun, -3),
        Target(5.25f, -4.2f, 0, Gun, -.5f)
    };
    pickups = {
        {Shotgun, {-3.35f, 0, .15f}},
        {Grenade, {-2.65f, 0, -4.45f}},
        {Rifle, {3.35f, 0, .15f}},
        {Gun, {-5.1f, 0, -10.1f}, 0, true, PickupType::HealthItem},
        {Gun, {-3.35f, 0, -10.1f}, 0, true, PickupType::ArmorItem}
    };
    for(int w=ArcPistol;w<WeaponCount;w++) {
        const int i=w-ArcPistol;
        pickups.push_back({Weapon(w),{(i%5-2)*3.5f,0,4.f+3.f*(i/5)}});
    }
    pitch = -std::asin(CameraRise() / TargetDepth);
    SyncCamera();
}

void Simulation::SetMessage(std::string text)
{
    message = std::move(text);
    messageTime = 1.8f;
}

void Simulation::Sound(Cue cue,V3 point,float gain)
{
    // Coalesce pellets and closely spaced physics substeps. Retain distinct
    // sources, but never play several copies of the same cue at the same spot.
    for(auto &event:sounds) {
        if(event.cue==cue && LenSq(event.point-point)<1.f) {
            event.gain=std::max(event.gain,gain);
            return;
        }
    }
    sounds.push_back({cue,point,gain});
}

void Simulation::SpawnPlayer()
{
    player=arena.spawn;
    velocity={};
    health = 10;
    CancelTrigger();
    fragFlash=threatTime=hitConfirm=hurtFlash=0;
    hazardDelay = chill = armor = respawn = stride = fireCooldown = recharge = 0;
    attackAge = 100;
    hammerFromLeft = false;
    weapon = Hammer;
    ammo=SpawnAmmo;
    charge=moduleRegen=0;
    Install(pack);
    grounded = doubleJump = true;
    effects.push_back({EffectKind::Spawn, player + BodyOffset});
    Sound(Cue::Spawn,player+BodyOffset,.72f);
}

void Simulation::UpdateTimers(float dt)
{
    time += dt;
    Countdown(chill,dt);
    moduleRegen+=dt;
    if(moduleRegen>=1.f) {
        moduleRegen-=1.f;
        for(int w:pack)
            if(w && ammo[w]>=0 && (weapon!=w || (attackAge>.65f && !charge)))
                ammo[w]=std::min(MaxAmmo(w),ammo[w]+1);
    }
    if(!spectator && SwingWeapon(weapon) && respawn<=0 && attackAge<motion::StrikeTime &&
       attackAge+dt>=motion::StrikeTime)
        HammerImpact();
    attackAge = std::min(100.f, attackAge + dt);
    Countdown(messageTime, dt);
    Countdown(fireCooldown, dt);
    Countdown(hurtFlash, dt);
    Countdown(hitConfirm, dt);
    Countdown(fragFlash,dt);
    Countdown(threatTime,dt);
    for(Effect& effect : effects)
        effect.age += dt;
    std::erase_if(effects, [](const Effect& effect) {
        return effect.age >= (effect.kind==EffectKind::Burst ? tuning::BurstTime : .8f);
    });
    if(ammo[Gun] < 10)
    {
        recharge += dt;
        while(recharge >= .5f && ammo[Gun] < 10)
        {
            recharge -= .5f;
            ++ammo[Gun];
        }
    }
    if(!spectator && respawn > 0)
    {
        Countdown(respawn, dt);
        if(!respawn)
            SpawnPlayer();
    }
}

void Simulation::UpdateBots(float dt)
{
    for(Bot& bot : bots)
    {
        if(bot.peerId) continue; // Live users own their own respawn timers.
        Countdown(bot.chill,dt);
        Countdown(bot.hitFlash, dt);
        Countdown(bot.spawnFlash, dt);
        if(bot.alive || bot.kicked || bot.spectator)
            continue;
        Countdown(bot.respawn, dt);
        if(!bot.respawn)
        {
            bot.alive = true;
            bot.pos = bot.spawn;
            bot.velocity = {};
            bot.hazardDelay=bot.thinkDelay=bot.jumpDelay=0;
            bot.fireDelay=1;
            bot.steering={};
            bot.health = 10;
            bot.spawnFlash = .4f;
            effects.push_back({EffectKind::Spawn, bot.pos + BodyOffset, 0, bot.color});
            Sound(Cue::Spawn,bot.pos+BodyOffset,.75f);
        }
    }
}

void Simulation::UpdatePickups(float dt)
{
    for(Pickup& item : pickups)
    {
        if(!item.visible)
        {
            if(!advanceWorld) continue;
            Countdown(item.timer, dt);
            if(!item.timer) {
                item.visible = true;
                if(item.type==PickupType::WeaponItem)
                    Sound(Cue::WeaponSpawn,item.pos,.55f);
            }
            continue;
        }
        if(spectator || respawn > 0 || LenSq(player - item.pos) > 1.25f * 1.25f)
            continue;
        if(item.type == PickupType::WeaponItem)
        {
            if((!arsenal && item.weapon>=ArcPistol) || ammo[item.weapon]==MaxAmmo(item.weapon))
                continue;
            ammo[item.weapon]=MaxAmmo(item.weapon);
            Select(item.weapon);
            Sound(item.weapon==Grenade ? Cue::PickupLob :
                  item.weapon==Shotgun ? Cue::PickupSpread : Cue::Pickup,item.pos,.8f);
            SetMessage(std::string(WeaponName(item.weapon)) + (Melee(item.weapon) ? "" : " + AMMO"));
        }
        else
        {
            const bool isHealth = item.type == PickupType::HealthItem;
            float& stat = isHealth ? health : armor;
            if(stat >= 10)
                continue;
            const int amount = std::min(5, 10 - int(stat));
            Sound(isHealth ? Cue::Heal : Cue::Armor,item.pos,.82f);
            stat = std::min(10.f, stat + 5);
            SetMessage(std::string(isHealth ? "HEALTH +" : "ARMOR +") + std::to_string(amount));
        }
        effects.push_back({EffectKind::Pickup, item.pos + V3{0, .78f, 0}});
        item.visible = false;
        item.timer = item.type == PickupType::WeaponItem ? 10.f : 12.f;
    }
}

void Simulation::MoveSpectator(float dt)
{
    const auto &keys=inputFrame.keysDown;
    V3 wish=Forward()*float(keys['W']-keys['S'])+Right()*float(keys['D']-keys['A']);
    wish.y+=float(keys[VK_SPACE]-keys[VK_CONTROL]);
    spectatorEye+=Normalize(wish)*(23.f*dt);
    // Free flight has a recovery envelope, not player/map collision.
    // Leave room below the lowest floor as well as beyond the side walls.
    constexpr float margin=35.f;
    const float x=arena.halfWidth+margin,z=arena.halfDepth+margin;
    spectatorEye.x=std::clamp(spectatorEye.x,-x,x);
    spectatorEye.y=std::clamp(spectatorEye.y,-margin,100.f);
    spectatorEye.z=std::clamp(spectatorEye.z,-z,z);
}

void Simulation::Step(float dt)
{
    sounds.clear();
    ReadControls();
    // A held trigger or queued tap was already waiting for the deadline.
    // Never backdate a new press, or subtract idle time from the next shot.
    const bool repeating=inputFrame.mouseDown[0] && !inputFrame.mousePressed[0];
    const int previousWeapon=weapon;
    const float carry=(repeating || queuedFire) && fireCooldown>0 ?
        std::max(0.f,dt-fireCooldown) : 0.f;
    UpdateTimers(dt);
    if(advanceWorld) {
        UpdateBots(dt);
        if(aiLevel) ThinkBots(dt);
    }
    UpdateProjectiles(dt);
    if(!respawn && !spectator)
    {
        if(inputFrame.mousePressed[1] && hook.stage==HookLine::Stage::Returning)
            hook = {};
        if(inputFrame.mouseDown[1] && !hook.Visible())
            SyncCamera();
        MovePlayer(dt);
    }
    else {
        if(spectator) MoveSpectator(dt);
        const int steps=std::max(1,int(std::ceil(dt*200)));
        for(int i=0;i<steps;++i) {
            MoveTargets(dt/steps);
            ResolveBodies();
            CheckDevices(dt/steps,time-dt+(i+1)*(dt/steps));
        }
    }
    UpdatePickups(dt);
    // A moving player's rendered pose and input ray must use the same frame.
    SyncCamera();
    // One tap in the last 80 ms of recovery survives release. Charge
    // weapons must still be held explicitly and fire only on release.
    if(spectator || respawn) { CancelTrigger(); return; }
    if(inputFrame.mousePressed[0] && fireCooldown>0 && fireCooldown<=.08001f &&
       !module::Charged(weapon) && ammo[weapon]!=0) queuedFire=true;
    const bool trigger=inputFrame.mouseDown[0] || inputFrame.mousePressed[0] || queuedFire;
    if(module::Charged(weapon) && !fireCooldown && ammo[weapon]!=0) {
        if(trigger) charge=std::min(module::ChargeTime(weapon),charge+dt);
        else if(charge>0) Fire();
    } else if(!fireCooldown && trigger) {
        queuedFire=false;
        Fire();
        if(previousWeapon==weapon && !module::Charged(weapon) && attackAge==0)
            fireCooldown=std::max(0.f,fireCooldown-carry);
    }
}

} // namespace ninslash
