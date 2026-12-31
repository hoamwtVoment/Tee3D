#pragma once
#include "Simulation.h"
#include <bit>
#include <type_traits>

// Room v1 uses little-endian scalars only; never send a native struct,
// compiler padding, host pointers, input text or simulation internals.
namespace ninslash::wire {
static_assert(std::endian::native==std::endian::little && sizeof(int)==4 && sizeof(float)==4);
inline constexpr int MaxShots=256, MaxBeams=64, MaxEffects=512, MaxSounds=256, MaxTracers=80;

struct Writer {
    std::string data;
    template<class T> void Value(T &v) {
        static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>);
        data.append(reinterpret_cast<const char*>(&v),sizeof(T));
    }
};
struct Reader {
    std::string_view data;
    struct Invalid {};
    template<class T> void Value(T &v) {
        if(data.size()<sizeof(T)) throw Invalid{};
        if constexpr(std::is_same_v<T,bool>) {
            if(unsigned(data[0])>1) throw Invalid{};
        }
        std::memcpy(&v,data.data(),sizeof(T));
        data.remove_prefix(sizeof(T));
        if constexpr(std::is_same_v<T,float>) if(!std::isfinite(v)) throw Invalid{};
    }
};

template<class IO> void Transfer(IO &io,Simulation &s)
{
    auto fields=[&](auto &...v) { (io.Value(v),...); };
    auto vec=[&](V3 &p){ fields(p.x,p.y,p.z); };
    auto list=[&](auto &values,int limit,auto encode) {
        int count=int(values.size());
        fields(count);
        if(count<0 || count>limit) throw Reader::Invalid{};
        values.resize(count);
        for(auto &v:values) encode(v);
    };
    fields(s.time,s.spectator,s.yaw,s.pitch,s.grounded,s.doubleJump,s.health,s.armor,
           s.fireCooldown,s.hurtFlash,s.respawn,s.attackAge,s.hitConfirm,s.stride,
           s.hammerFromLeft,s.kills);
    // Opted-in snapshots mark the expanded inventory in the weapon word.
    // The first frame can arrive before the capability command.
    constexpr int extended=0x100,kit=0x200;
    int slot=s.weapon;
    auto limit=[&] { return !s.arsenal ? ArcPistol : s.modular ? AllWeapons : WeaponCount; };
    if constexpr(std::is_same_v<IO,Writer>) {
        if(slot<0 || slot>=limit()) throw Reader::Invalid{};
        if(s.arsenal) slot|=extended;
        if(s.modular && s.arsenal) slot|=kit;
    }
    fields(slot);
    if constexpr(std::is_same_v<IO,Reader>) {
        s.arsenal=(slot&extended)!=0;
        s.modular=(slot&kit)!=0;
        if(s.modular && !s.arsenal) throw Reader::Invalid{};
        s.pack={};
        s.charge=0;
        s.weapon=slot&~(extended|kit);
        if(s.weapon<0 || s.weapon>=limit()) throw Reader::Invalid{};
        s.ammo=Simulation::SpawnAmmo;
        s.chill=0;
    }
    vec(s.player); vec(s.velocity); vec(s.arena.spawn); vec(s.spectatorEye);
    for(int i=0;i<(s.arsenal ? WeaponCount : ArcPistol);i++) fields(s.ammo[i]);
    if(s.arsenal) fields(s.chill);
    if(s.arsenal && s.modular) {
        fields(s.charge);
        for(auto &id:s.pack) fields(id);
        if(!module::Check(s.pack)) throw Reader::Invalid{};
        for(int id:s.pack) if(id) {
            fields(s.ammo[id]);
            if(s.ammo[id]<-1 || s.ammo[id]>MaxAmmo(id)) throw Reader::Invalid{};
        }
        if(module::Valid(s.weapon) && !s.Owns(s.weapon)) throw Reader::Invalid{};
    }
    fields(s.hook.stage,s.hook.anchor); vec(s.hook.point);
    list(s.bots,12,[&](Bot &b){
        vec(b.pos); vec(b.velocity);
        fields(b.yaw,b.color,b.weapon,b.health,b.respawn,b.hitFlash,b.spawnFlash,
               b.alive,b.kicked,b.spectator,b.peerId,b.pitch,b.attackAge,b.stride,
               b.hammerFromLeft,b.hooking,b.emote);
        if(b.weapon<0 || b.weapon>=limit() || b.color<0 || b.color>1) throw Reader::Invalid{};
        vec(b.hookPoint);
        if(s.arsenal) fields(b.chill);
    });
    list(s.pickups,64,[&](Pickup &p){
        fields(p.weapon,p.visible,p.type); vec(p.pos);
        if(p.weapon<0 || p.weapon>=WeaponCount) throw Reader::Invalid{};
    });
    list(s.shots,MaxShots,[&](Projectile &p){
        fields(p.weapon,p.explosive,p.life); vec(p.pos); vec(p.vel);
        if(p.weapon<0 || p.weapon>=limit()) throw Reader::Invalid{};
    });
    list(s.beams,MaxBeams,[&](Beam &b){ vec(b.a); vec(b.b); fields(b.age,b.reflects); });
    list(s.effects,MaxEffects,[&](Effect &e){fields(e.kind,e.age,e.team); vec(e.pos);});
    list(s.sounds,MaxSounds,[&](SoundEvent &e){
        fields(e.cue,e.gain); vec(e.point);
        if(int(e.cue)<0 || e.cue>=Cue::Count) throw Reader::Invalid{};
    });
}

// Only peers that send input sequence numbers opt into this trailer.
template<class IO> void PredictionState(IO &io,Simulation &s,uint32_t &sequence)
{
    io.Value(sequence);
    auto &hook=s.hook;
    io.Value(hook.direction.x); io.Value(hook.direction.y); io.Value(hook.direction.z);
    io.Value(hook.travel); io.Value(hook.cable); io.Value(hook.attachedTime);
}

// Optional social1 trailer after PredictionState. Index by snapshot slot,
// including the four bots, so a departing player never shifts the bits.
template<class IO> void SocialState(IO &io,Simulation &s)
{
    uint16_t spent=0,typing=0;
    if constexpr(std::is_same_v<IO,Writer>) {
        for(size_t i=0;i<s.bots.size();++i) {
            if(!s.bots[i].doubleJump) spent|=uint16_t(1u<<i);
            if(s.bots[i].typing) typing|=uint16_t(1u<<i);
        }
    }
    io.Value(spent);
    io.Value(typing);
    if constexpr(std::is_same_v<IO,Reader>) {
        if((spent|typing)>>s.bots.size()) throw Reader::Invalid{};
        for(size_t i=0;i<s.bots.size();++i) {
            s.bots[i].doubleJump=(spent&(1u<<i))==0;
            s.bots[i].typing=(typing&(1u<<i))!=0;
        }
    }
    // A snapshot is independently usable after packet loss. Only non-default
    // values take space, and every receiver reconstructs the same rule set.
    constexpr auto count=std::size(tuning::Parameters);
    static_assert(count<32);
    uint32_t changes=0;
    if constexpr(std::is_same_v<IO,Writer>) {
        for(size_t i=0;i<count;++i) {
            const auto field=tuning::Parameters[i].field;
            if(s.rules.*field!=tuning::Rules{}.*field) changes|=1u<<i;
        }
    } else s.rules={};
    io.Value(changes);
    if(changes>>count) throw Reader::Invalid{};
    for(size_t i=0;i<count;++i) if(changes&(1u<<i)) {
        const auto &param=tuning::Parameters[i];
        auto &value=s.rules.*param.field;
        io.Value(value);
        if(!param.Valid(value)) throw Reader::Invalid{};
    }
    if constexpr(std::is_same_v<IO,Writer>)
        if(s.tracers.size()>MaxTracers) throw Reader::Invalid{};
    uint16_t lines=uint16_t(s.tracers.size());
    io.Value(lines);
    if(lines>MaxTracers) throw Reader::Invalid{};
    s.tracers.resize(lines);
    for(auto &line:s.tracers) {
        io.Value(line.start.x); io.Value(line.start.y); io.Value(line.start.z);
        io.Value(line.end.x); io.Value(line.end.y); io.Value(line.end.z);
        io.Value(line.age);
    }
}
} // namespace ninslash::wire
