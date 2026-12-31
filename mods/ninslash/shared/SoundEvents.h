#pragma once
#include "Common.h"

namespace ninslash {

// The simulation queues cues independently of a sound device. Panning and
// attenuation are applied by the presentation layer, never by gameplay.
enum class Cue {
    Jump, AirJump, Swing, HammerHit, Pop, Spread, Lob, Burst, Beam, Bounce,
    HookLaunch, HookPlayer, HookPlate, HookMiss, Hurt, Frag, Spawn, Pickup,
    Switch, NoAmmo, Land, HitWeak, HitStrong, LongHurt, Armor, Heal,
    PickupLob, PickupSpread, WeaponSpawn,
    ArcFire, RocketFire, BounceFire, SawFire, FlameFire, ClusterFire,
    StarFire, IceFire, SwordFire, ScytheFire, Count
};

struct SoundEvent {
    Cue cue;
    V3 point;
    float gain{1.f};
};

struct SoundMix {
    float volume;
    float pan;
};

inline SoundMix Spatialize(const SoundEvent &sound, V3 listener, V3 right)
{
    const V3 offset=sound.point-listener;
    const float distance=Len(offset);
    const float volume=sound.gain/(1.f+.003f*LenSq(offset));
    const float pan=.85f*Dot(offset,right)/std::max(3.f,distance);
    return {std::clamp(volume,0.f,1.f),std::clamp(pan,-1.f,1.f)};
}

} // namespace ninslash
