#pragma once
#include "GameTypes.h"
#include <span>

namespace tee {

enum class ArenaId { Baseplate, DM1 };
const char *ArenaName(ArenaId id);

struct Terrain {
    V3 low, high;
};

// A vertical slice of a real ledge. Edge normals point outwards. Both the
// moving island and its empty socket use this exact same convex outline.
struct MapShard {
    static constexpr size_t Limit=20;
    static constexpr float Travel=.90f;
    static constexpr int MaxEdges=8;
    static constexpr float Bound=3.15f;
    V3 home{},source{};
    float depth{},phase{},lift{},previous{};
    uint16_t seed{};
    int edges{};
    std::array<V3,MaxEdges> rim{},normal{};
    void Shape();
    float Offset() const;
    float Edge(V3 p,V3 *out=nullptr) const;
    bool Cast(V3 p,V3 dir,float &distance,V3 &hit,float margin) const;
};

struct ShrineBody {
    ShrinePose pose;
    std::array<Terrain,18> parts;
    size_t count{};
    explicit ShrineBody(const Shrine &shrine);
    std::span<const Terrain> Parts() const { return {parts.data(),count}; }
};

struct Arena {
    ArenaId id{ArenaId::Baseplate};
    std::vector<Terrain> solids;
    std::vector<ShrineBody> shrines;
    std::vector<MapShard> shards;
    V3 spawn{};
    float startYaw{};
    float halfWidth{198},halfDepth{198};

    void Load(ArenaId which,std::vector<Bot> &bots,std::vector<Pickup> &pickups);
    bool HasGeometry() const { return !solids.empty() || !shrines.empty() || !shards.empty(); }
    void AdvanceShards(std::span<const Shrine> casts,float dt);
    const MapShard *Socket(V3 point,float margin=0) const;
    bool OnShrine(V3 point) const;
    float SurfaceBelow(V3 feet) const;
    bool Grounded(V3 feet) const;
    void Constrain(V3 &feet,V3 &velocity) const;
    bool Cast(V3 origin,V3 direction,float &distance,V3 &normal,float margin=0) const;
};

} // namespace tee
