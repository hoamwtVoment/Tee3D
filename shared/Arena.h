#pragma once
#include "GameTypes.h"
#include <filesystem>
#include <string>

namespace tee {

enum class ArenaId { Baseplate, DM1 };
const char *ArenaName(ArenaId id);

struct Terrain {
    V3 low, high;
};

struct Decoration {
    enum Kind { Tree, Fence, Shrub } kind{};
    V3 pos{}, out{};
    float scale{1};
};

struct Arena {
    ArenaId id{ArenaId::Baseplate};
    std::vector<Terrain> solids;
    std::vector<Decoration> garden;
    std::array<V3,7> landings{}; // Room seats 2..8, in file order.
    V3 spawn{};
    float startYaw{};
    float startPitch{};
    float halfWidth{198},halfDepth{198};
    std::string error;

    bool Load(ArenaId which,std::vector<Bot> &bots,std::vector<Pickup> &pickups);
    float SurfaceBelow(V3 feet) const;
    bool Grounded(V3 feet) const;
    void Constrain(V3 &feet,V3 &velocity) const;
    bool Cast(V3 origin,V3 direction,float &distance,V3 &normal,float margin=0) const;
};

struct ArenaEntry {
    ArenaId id{};
    std::string name;
    uint32_t checksum{};
    Arena arena;
    std::vector<Bot> bots;
    std::vector<Pickup> pickups;
};

// Parse the complete set once. Votes, simulation and the network all use
// the same immutable content until the next launch, even if files change.
struct ArenaCatalog {
    explicit ArenaCatalog(const std::filesystem::path &folder);
    std::vector<ArenaEntry> entries;
    std::string error;
    const ArenaEntry *Find(ArenaId id) const;
    const ArenaEntry *Find(std::string_view name) const;
};

const ArenaCatalog &ArenaMaps();

} // namespace tee
