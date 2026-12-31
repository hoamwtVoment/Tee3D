#include "Simulation.h"
#include "Motion.h"
#include "Tuning.h"

namespace ninslash {
namespace {
void ApplyDamage(float &health,float &armor,float damage)
{
    // Multi-point hits take one health before the armor absorbs the rest.
    const float absorbed=std::min(armor,damage>1 ? damage-1 : damage);
    armor-=absorbed;
    health=std::max(0.f,health-(damage-absorbed));
}
}

const char* Simulation::WeaponName(Weapon w)
{
    constexpr const char* names[] = {"HAMMER","GUN","SHOTGUN","GRENADE","LASER",
        "ARC PISTOL","BAZOOKA","BOUNCER","CHAINSAW","FLAMER","CLUSTER","SHURIKEN",
        "HARPOON","CRYO","SAW LAUNCHER","ENERGY SWORD","SCYTHE","SPIKED BAT","BOOMERANG","CLAW"};
    static_assert(std::size(names)==WeaponCount);
    return module::Valid(w) ? "MODULAR" : w >= 0 && w < WeaponCount ? names[w] : "";
}

void Simulation::Select(int w)
{
    if(!Owns(w) || w == weapon || (!arsenal && w>=ArcPistol))
        return;
    CancelTrigger();
    weapon = w;
    Sound(Cue::Switch,player+BodyOffset,.55f);
    attackAge = 100;
}

void Simulation::HitBot(int index, float damage, V3 point, bool environmental)
{
    Bot& bot = bots[index];
    if(!bot.alive)
        return;
    const bool newHit=bot.hitFlash<.095f;
    bot.hitFlash=.15f;
    if(!environmental) {
        hitConfirm=.15f;
        Sound(damage>=3 ? Cue::HitStrong : Cue::HitWeak,player+BodyOffset,.42f);
    }
    ApplyDamage(bot.health,bot.armor,damage);
    if(bot.health > 0)
    {
        effects.push_back({EffectKind::Hit, point, 0, bot.color});
        if(newHit) Sound(damage>=3 ? Cue::LongHurt : Cue::Hurt,bot.pos+BodyOffset,.7f);
        return;
    }

    bot.alive = false;
    Sound(Cue::Frag,bot.pos+BodyOffset,.85f);
    bot.respawn = 3;
    if(hook.anchor == index)
        hook.Release();
    effects.push_back({EffectKind::Frag, bot.pos + BodyOffset, 0, bot.color});
    if(!environmental) {
        ++kills;
        fragFlash=.26f;
        SetMessage("FRAG");
    }
}

void Simulation::TakeDamage(float amount,V3 from)
{
    if(respawn > 0)
        return;
    ApplyDamage(health,armor,amount);
    hurtFlash = .18f;
    threatDirection=Normalize({from.x,0,from.z});
    threatTime=LenSq(threatDirection)>.5f ? .62f : 0.f;
    Sound(health<=0 ? Cue::Frag : amount>=3 ? Cue::LongHurt : Cue::Hurt,player+BodyOffset,.72f);
    if(health <= 0)
    {
        respawn = 2.2f;
        hook = {};
        effects.push_back({EffectKind::Frag, player + BodyOffset});
        SetMessage("RESPAWNING");
    }
}

void Simulation::HammerImpact()
{
    // The impact is evaluated before the normal end-of-tick camera sync.
    // Use this tick's full 3D aim, not a yaw-only arc that excluded both
    // vertical poles even with the target directly under the reticle.
    SyncCamera();
    const V3 ahead=WorldAim();
    const bool modularBlade=weapon>=FirstBlade;
    const int blade=modularBlade ? module::Tip(weapon) : -1;
    const bool spin=module::Spin(weapon);
    const float reach=modularBlade ? module::Stats(weapon).range : weapon==Scythe ? 4.2f : weapon==Sword ? 3.8f : weapon==Claw ? 2.55f : 3.1f;
    const float damage=modularBlade ? module::Stats(weapon).damage*strikePower : weapon==Sword ? 5.f : weapon==Scythe ? 4.f : weapon==Claw ? 2.f : 3.f;
    for(int i=0;i<int(bots.size());++i) {
        Bot &bot=bots[i];
        const V3 delta=bot.pos-player;
        if(!bot.alive || LenSq(delta)>reach*reach || (!spin && Dot(delta,ahead)<(weapon==Scythe ? -.4f : .35f)))
            continue;
        const V3 push=Normalize(delta);
        float distance=Len(delta);
        V3 normal{};
        if(arena.Cast(player+BodyOffset,push,distance,normal)) continue;
        Sound(Cue::HammerHit,bot.pos+BodyOffset,.85f);
        HitBot(i,damage,bot.pos+BodyOffset-push*BodyRadius);
        if(bot.alive) {
            if(blade==2) bot.chill=.32f;
            if(blade==3) {
                bot.velocity=-push*15+V3{0,4,0};
                continue;
            }
            if(spin) {
                bot.velocity+=Cross({0,1,0},push)*2.f;
                continue;
            }
            const float force=blade==1 ? 8.f : blade==4 ? 1.5f : weapon==SpikedBat ? 12.f : weapon==Claw ? 1.f : 5.4f;
            bot.velocity+=push*(force*tuning::SpeedUnit);
            bot.velocity.y=std::max((weapon==Claw ? 1.f : 8.f)*tuning::SpeedUnit,bot.velocity.y);
        }
    }
}

void Simulation::Fire()
{
    if(spectator || respawn > 0 || fireCooldown > 0 || !Owns(weapon))
        return;
    if(ammo[weapon] == 0)
    {
        if(weapon != Gun)
        {
            SetMessage("OUT OF AMMO");
            Sound(Cue::NoAmmo,player+BodyOffset,.54f);
            fireCooldown = .2f;
        }
        return;
    }
    if(ammo[weapon] > 0)
        --ammo[weapon];
    attackAge = 0;
    if(module::Valid(weapon)) {
        FireModule();
        return;
    }
    constexpr Cue fireSounds[]={Cue::Swing,Cue::Pop,Cue::Spread,Cue::Lob,Cue::Beam,
        Cue::ArcFire,Cue::RocketFire,Cue::BounceFire,Cue::SawFire,Cue::FlameFire,
        Cue::ClusterFire,Cue::StarFire,Cue::Pop,Cue::IceFire,Cue::Spread,Cue::SwordFire,
        Cue::ScytheFire,Cue::Swing,Cue::StarFire,Cue::SwordFire};
    static_assert(std::size(fireSounds)==WeaponCount);
    Sound(fireSounds[weapon],player+BodyOffset,weapon==Chainsaw || weapon==Flamer ? .38f : .79f);

    if(SwingWeapon(weapon))
    {
        hammerFromLeft = !hammerFromLeft;
        fireCooldown = weapon==Claw ? .25f : weapon==Scythe ? .62f :
                       weapon==Sword ? .48f : weapon==SpikedBat ? .45f : motion::SwingTime+.04f;
        return;
    }

    // The hand and the camera do not share an origin. Converge on the world
    // point under the cursor, not a parallel path offset to the right.
    const V3 origin = Muzzle();
    const V3 dir = Normalize(aimPoint - origin);
    switch(weapon)
    {
    case ArcPistol:
    case Chainsaw:
    {
        const bool arc=weapon==ArcPistol;
        fireCooldown=arc ? .32f : .13f;
        const V3 from=arc ? origin : player+BodyOffset;
        const V3 ray=arc ? dir : WorldAim();
        const Contact hit=Trace(from,ray,arc ? 24.f : 2.35f);
        const V3 end=from+ray*hit.distance;
        if(arc) beams.push_back({from,end,0,false});
        if(hit.bot<0) break;
        HitBot(hit.bot,arc ? 2.f : 1.45f,end);
        if(!arc) break;
        // Chain to one nearby target, with a separate occlusion check.
        int next=-1;
        float range=5.f;
        for(int i=0;i<int(bots.size());++i) {
            if(i==hit.bot || !bots[i].alive) continue;
            const auto delta=bots[i].pos+BodyOffset-end;
            float d=Len(delta);
            V3 normal{};
            if(d<range && !arena.Cast(end,Normalize(delta),d,normal)) { next=i; range=d; }
        }
        if(next>=0) {
            const V3 to=bots[next].pos+BodyOffset;
            beams.push_back({end,to,0,false});
            HitBot(next,1.5f,to);
        }
        break;
    }
    case Bazooka: case Bouncer: case Flamer: case Cluster: case Shuriken:
    case Harpoon: case Cryo: case SawLauncher: case Boomerang:
    {
        struct Shot { float delay,speed,life; };
        auto launch=[&](Shot shot) {
            fireCooldown=shot.delay;
            shots.push_back({origin,dir*shot.speed,0,shot.life,0,Weapon(weapon),weapon==Bazooka || weapon==Cluster});
        };
        switch(weapon) {
        case Bazooka: launch({.64f,49,2}); break;
        case Bouncer: launch({.24f,52,1.35f}); break;
        case Flamer: launch({.095f,26,.28f}); break;
        case Cluster: launch({.92f,38,.8f}); break;
        case Shuriken: launch({.23f,64,1.1f}); break;
        case Harpoon: launch({.9f,56,1.25f}); break;
        case Cryo: launch({.09f,38,.28f}); break;
        case SawLauncher: launch({.7f,45,1.6f}); break;
        case Boomerang: launch({.65f,34,1.35f}); break;
        }
        break;
    }
    case Gun:
        fireCooldown = rules.gunFireDelay*.001f;
        recharge = 0;
        shots.push_back({origin, dir*(rules.gunSpeed*tuning::UnitsPerPixel), 0, 1.7f, 0, Gun});
        break;
    case Shotgun:
        fireCooldown = .55f;
        for(int i = -2; i <= 2; ++i)
        {
            const V3 path = Normalize(dir + Right() * (i * .075f) + V3{0, i % 2 * .035f, 0});
            if(rules.shotgunHitscan) {
                // Resolve once now; the short visual streak has no collision.
                const auto hit=Trace(origin,path,28.f);
                const V3 end=origin+path*hit.distance;
                tracers.push_back({origin,end});
                if(hit.bot>=0) HitBot(hit.bot,1.2f,end);
            } else {
                shots.push_back({origin,path*(rules.shotgunSpeed*tuning::UnitsPerPixel),0,1.f,0,Shotgun});
            }
        }
        break;
    case Grenade:
    {
        fireCooldown = .72f;
        // Preserve the short-range reticle despite a low, off-centre hand.
        // Beyond that calibration distance the shot falls in a visible arc.
        const float speed=rules.grenadeSpeed*tuning::UnitsPerPixel;
        const float rise=.5f*rules.LobGravity()*std::min(5.f,Len(aimPoint-origin))/speed;
        shots.push_back({origin,dir*speed+V3{0,rise,0},0,2.f,0,Grenade,true});
        break;
    }
    case Rifle:
        fireCooldown = .68f;
        CastBeam(origin,dir,rules.laserReach*tuning::UnitsPerPixel,true);
        break;
    default:
        break;
    }
}

void Simulation::FireModule()
{
    const auto stats=module::Stats(weapon);
    const int frame=module::Frame(weapon),tip=module::Tip(weapon);
    strikePower=module::Charged(weapon) ? .5f+1.05f*std::clamp(charge/module::ChargeTime(weapon),0.f,1.f) : 1.f;
    charge=0;
    fireCooldown=stats.delay;
    if(weapon>=FirstBlade) {
        hammerFromLeft=!hammerFromLeft;
        const bool spin=module::Spin(weapon);
        Sound(spin ? Cue::SawFire : Cue::SwordFire,player+BodyOffset,spin ? .25f : .7f);
        if(spin) HammerImpact();
        return;
    }
    const V3 origin=Muzzle(),dir=Normalize(aimPoint-origin);
    Sound(frame==1 ? Cue::RocketFire : frame==2 ? Cue::ArcFire : frame==4 ? Cue::Beam :
          frame==5 ? Cue::BounceFire : tip==1 ? Cue::Spread : Cue::Pop,origin,.66f);
    for(int i=0;i<stats.pellets;i++) {
        const int spread=i-stats.pellets/2;
        const V3 ray=Normalize(dir+Right()*(spread*.071f)+V3{0,(spread%2)*.034f,0});
        if(stats.speed>0) {
            Projectile p{origin,ray*stats.speed,0,stats.range/stats.speed,0,Weapon(weapon)};
            p.power=strikePower;
            shots.push_back(p);
            continue;
        }
        // Beam frames resolve instantly. The rail passes through one target.
        const auto hit=Trace(origin,ray,stats.range);
        V3 end=origin+ray*hit.distance;
        if(hit.bot>=0) {
            HitBot(hit.bot,stats.damage*strikePower,end);
            if(frame==2) bots[hit.bot].chill=.28f;
            if(tip==6) {
                const auto next=Trace(end,ray,stats.range-hit.distance,hit.bot);
                end+=ray*next.distance;
                if(next.bot>=0) HitBot(next.bot,stats.damage*.8f,end);
            }
        }
        beams.push_back({origin,end,0,false});
    }
}

void Simulation::UpdateProjectiles(float dt)
{
    UpdateBeams(dt);
    std::erase_if(tracers,[dt](Tracer &t) { t.age+=dt; return t.age>=Tracer::Lifetime; });
    std::vector<Projectile> fragments;
    for(Projectile& p : shots)
    {
        // Break parabolic sweeps into short chords even on long frames.
        float left=dt;
        while(left>0 && p.life<p.fuse)
        {
            const float step = std::min({left,p.fuse-p.life,.01f});
            left -= step;
            if(p.weapon==Boomerang && (p.returning || p.life>=.45f)) {
                p.returning=true;
                const V3 back=player+BodyOffset-p.pos;
                if(LenSq(back)<.64f) {
                    if(Owns(Boomerang)) ammo[Boomerang]=std::min(MaxAmmo(Boomerang),ammo[Boomerang]+1);
                    p.life=p.fuse;
                    break;
                }
                p.vel=Normalize(back)*38;
            }
            const V3 gravity{0, p.weapon==Grenade ? -rules.LobGravity() : 0.f, 0};
            const V3 movement = (p.vel + gravity * (.5f * step)) * step;
            p.vel += gravity * step;
            p.life += step;
            const float travel = Len(movement);
            if(travel > .00001f)
            {
                const V3 dir = movement / travel;
                // Negative owners are offline opponent shots. Sweep against
                // the player up to the first wall, never through a platform.
                if(p.owner<0) {
                    float distance=travel;
                    V3 normal{};
                    const bool wall=arena.Cast(p.pos,dir,distance,normal);
                    const V3 target=player+BodyOffset-p.pos;
                    const V3 nearest=dir*std::clamp(Dot(target,dir),0.f,distance);
                    if(!spectator && !respawn && LenSq(target-nearest)<=BodyRadius*BodyRadius) {
                        TakeDamage(1,-dir);
                        p.life=p.fuse;
                    } else if(wall) p.life=p.fuse;
                    p.pos+=dir*distance;
                    continue;
                }
                const Contact hit = Trace(p.pos,dir,travel,p.pierced);
                p.pos += dir * hit.distance;
                if(hit.bot >= 0 || hit.floor)
                {
                    if(module::Valid(p.weapon)) {
                        const int frame=module::Frame(p.weapon),tip=module::Tip(p.weapon);
                        const float damage=module::Stats(p.weapon).damage*p.power;
                        if(hit.floor && frame==5 && p.bounces<3) {
                            p.bounces++;
                            p.vel=p.vel-hit.normal*(2*Dot(p.vel,hit.normal));
                            p.pos+=hit.normal*.015f;
                            Sound(Cue::Bounce,p.pos,.56f);
                            continue;
                        }
                        if(frame==1) {
                            effects.push_back({EffectKind::Burst,p.pos});
                            Sound(Cue::Burst,p.pos,.6f);
                            for(int i=0;i<int(bots.size());i++) {
                                if(!bots[i].alive) continue;
                                const V3 delta=bots[i].pos+BodyOffset-p.pos;
                                float distance=Len(delta);
                                V3 normal{};
                                if(distance>3.65f || arena.Cast(p.pos,Normalize(delta),distance,normal)) continue;
                                HitBot(i,damage*std::clamp((3.65f-distance)/2.6f,0.f,1.f),p.pos);
                                bots[i].velocity+=Normalize(delta)*4;
                            }
                        } else if(hit.bot>=0) {
                            HitBot(hit.bot,damage,p.pos);
                            if(frame==2) bots[hit.bot].chill=.4f;
                            if(frame==3) bots[hit.bot].velocity+=dir*7;
                        }
                        if(tip==6 && hit.bot>=0 && p.pierced<0) {
                            p.pierced=hit.bot;
                            p.power*=.8f;
                            continue;
                        }
                        p.life=p.fuse;
                        continue;
                    }
                    if(hit.floor && (p.weapon==Bouncer || p.weapon==SawLauncher) &&
                       p.bounces<(p.weapon==Bouncer ? 3 : 1)) {
                        ++p.bounces;
                        p.vel=p.vel-hit.normal*(2*Dot(p.vel,hit.normal));
                        p.pos+=hit.normal*.015f;
                        Sound(Cue::Bounce,p.pos,.6f);
                        continue;
                    }
                    if(hit.bot>=0 && !p.explosive) {
                        auto &target=bots[hit.bot];
                        float damage=1;
                        switch(p.weapon) {
                        case Shotgun: damage=1.2f; break;
                        case Bouncer: damage=2+p.bounces*.5f; break;
                        case Shuriken: damage=2; break;
                        case SawLauncher: damage=4; break;
                        case Boomerang: damage=3; break;
                        case Harpoon:
                            target.velocity=Normalize(player-target.pos)*26+V3{0,6,0};
                            damage=2;
                            break;
                        case Cryo:
                            target.chill=.65f;
                            target.velocity=target.velocity*.45f;
                            damage=.65f;
                            break;
                        case Flamer: damage=1.3f; break;
                        }
                        HitBot(hit.bot,damage,p.pos);
                    }
                    if(p.weapon==Boomerang && !p.returning) {
                        p.returning=true;
                        p.pos=p.pos-dir*.05f;
                        continue;
                    }
                    p.life=p.fuse;
                }
            }
        }
        if(p.life>=p.fuse && p.explosive) {
            Explode(p.pos);
            if(p.weapon==Cluster) {
                for(int i=0;i<5;i++) {
                    const float a=2*PI*i/5;
                    const V3 ray{std::cos(a),.18f,std::sin(a)};
                    fragments.push_back({p.pos,ray*27,0,.25f,0,Shuriken});
                }
            }
        }
    }
    shots.insert(shots.end(),fragments.begin(),fragments.end());
    std::erase_if(shots, [](const Projectile& p) { return p.life >= p.fuse; });
}

} // namespace ninslash
