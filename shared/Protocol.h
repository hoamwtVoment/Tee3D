#pragma once
#include "Simulation.h"
#include <bit>
#include <type_traits>

// Room v1 uses little-endian scalars only; never send a native struct,
// compiler padding, host pointers, input text or simulation internals.
namespace tee::wire {
static_assert(std::endian::native==std::endian::little && sizeof(int)==4 && sizeof(float)==4);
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
    if constexpr(std::is_same_v<IO,Reader>) {
        s.hasShrine=false;
        s.shrine={};
        s.otherShrines.clear();
        s.arena.shrines.clear();
        s.arena.shards.clear();
    }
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
           s.hammerFromLeft,s.kills,s.weapon);
    if(s.weapon<0 || s.weapon>=WeaponCount) throw Reader::Invalid{};
    vec(s.player); vec(s.velocity); vec(s.arena.spawn); vec(s.spectatorEye);
    for(auto &n:s.ammo) fields(n);
    fields(s.hook.stage,s.hook.anchor); vec(s.hook.point);
    list(s.bots,12,[&](Bot &b){
        vec(b.pos); vec(b.velocity);
        fields(b.yaw,b.color,b.weapon,b.health,b.respawn,b.hitFlash,b.spawnFlash,
               b.alive,b.kicked,b.spectator,b.peerId,b.pitch,b.attackAge,b.stride,
               b.hammerFromLeft,b.hooking,b.emote);
        if(b.weapon<0 || b.weapon>=WeaponCount || b.color<0 || b.color>1) throw Reader::Invalid{};
        vec(b.hookPoint);
    });
    list(s.pickups,64,[&](Pickup &p){
        fields(p.weapon,p.visible,p.type); vec(p.pos);
        if(p.weapon<0 || p.weapon>=WeaponCount) throw Reader::Invalid{};
    });
    list(s.shots,256,[&](Projectile &p){
        fields(p.weapon,p.explosive,p.life); vec(p.pos); vec(p.vel);
        if(p.weapon<0 || p.weapon>=WeaponCount) throw Reader::Invalid{};
    });
    list(s.beams,64,[&](Beam &b){ vec(b.a); vec(b.b); fields(b.age,b.reflects); });
    list(s.effects,512,[&](Effect &e){fields(e.kind,e.age,e.team); vec(e.pos);});
    list(s.sounds,256,[&](SoundEvent &e){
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
    uint16_t lines=uint16_t(s.tracers.size());
    io.Value(lines);
    if(lines>80) throw Reader::Invalid{};
    s.tracers.resize(lines);
    for(auto &line:s.tracers) {
        io.Value(line.start.x); io.Value(line.start.y); io.Value(line.start.z);
        io.Value(line.end.x); io.Value(line.end.y); io.Value(line.end.z);
        io.Value(line.age);
    }
}

// Optional after social1, only for clients advertising shrine1. The owner
// alone sees an unused item. Peers receive only active, fixed world anchors.
template<class IO> void ShrineState(IO &io,Simulation &s,bool terrain=true)
{
    auto cast=[&](Shrine &d) {
        io.Value(d.origin.x); io.Value(d.origin.y); io.Value(d.origin.z);
        io.Value(d.yaw); io.Value(d.age);
        io.Value(d.groundY); io.Value(d.platformY);
        if(!d.Active()) throw Reader::Invalid{};
    };
    io.Value(s.hasShrine);
    bool active=s.shrine.Active();
    io.Value(active);
    if(active) cast(s.shrine);
    uint8_t count=uint8_t(s.otherShrines.size());
    io.Value(count);
    if(count>7) throw Reader::Invalid{};
    s.otherShrines.resize(count);
    for(auto &d:s.otherShrines) {
        cast(d);
        io.Value(d.peerId);
        if(d.peerId<1 || d.peerId>8) throw Reader::Invalid{};
    }
    if constexpr(std::is_same_v<IO,Reader>) s.SyncShrineBodies();
    // Optional tail for shards1 peers. Send the actual cuts, including
    // returning slabs after the last cast has already gone away.
    if constexpr(std::is_same_v<IO,Reader>) {
        s.arena.shards.clear();
        if(io.data.empty()) return;
    } else if(!terrain || s.arena.shards.empty()) return;
    uint8_t pieces=uint8_t(s.arena.shards.size());
    io.Value(pieces);
    if(pieces>MapShard::Limit) throw Reader::Invalid{};
    s.arena.shards.resize(pieces);
    for(auto &piece:s.arena.shards) {
        io.Value(piece.home.x); io.Value(piece.home.y); io.Value(piece.home.z);
        io.Value(piece.depth); io.Value(piece.lift); io.Value(piece.phase); io.Value(piece.seed);
        if(piece.depth<=0 || piece.depth>5 || piece.lift<0 || piece.lift>10 ||
           piece.phase<0 || piece.phase>1) throw Reader::Invalid{};
        if constexpr(std::is_same_v<IO,Reader>) piece.Shape();
    }
}
} // namespace tee::wire
