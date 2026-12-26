// Read-only migration path for custom T3MAP 1 maps.
#include "MapLoader.h"
#include "Simulation.h"
#include <iomanip>
#include <sstream>

namespace tee::maps {
namespace {
std::string Parse(ArenaEntry &entry,std::string_view payload)
{
    Arena &a=entry.arena;
    bool haveId=false,haveBounds=false,haveSpawn=false;
    size_t landings=0;
    int lineNumber=2;
    float area=0;
    while(!payload.empty()) {
        ++lineNumber;
        const auto end=payload.find('\n');
        const auto line=payload.substr(0,end);
        payload.remove_prefix(end==payload.npos ? payload.size() : end+1);
        const auto at=[&](std::string what) {
            return "line "+std::to_string(lineNumber)+": "+what;
        };
        if(line.size()>256) return at("record too long");
        std::istringstream row{std::string(line)};
        row.imbue(std::locale::classic());
        std::string kind;
        if(!(row>>kind)) continue;
        if(kind=="id") {
            int id;
            if(haveId || !(row>>id) || id<0 || id>255) return at("invalid or duplicate id");
            a.id=entry.id=ArenaId(id);
            haveId=true;
        } else if(kind=="name") {
            if(!entry.name.empty() || !(row>>entry.name)) return at("invalid or duplicate name");
        } else if(kind=="bounds") {
            if(haveBounds || !(row>>a.halfWidth>>a.halfDepth) ||
               !Between(a.halfWidth,1,198) || !Between(a.halfDepth,1,198))
                return at("invalid or duplicate bounds");
            haveBounds=true;
        } else if(kind=="spawn") {
            if(haveSpawn || !(row>>a.spawn.x>>a.spawn.y>>a.spawn.z>>a.startYaw>>a.startPitch) ||
               !Between(a.startYaw,-PI,PI) || !Between(a.startPitch,-PI/2,PI/2))
                return at("invalid or duplicate spawn");
            haveSpawn=true;
        } else if(kind=="landing") {
            V3 p{0,128,0};
            if(landings>=a.landings.size() || !(row>>p.x>>p.z) || !Position(p))
                return at("invalid landing");
            a.landings[landings++]=p;
        } else if(kind=="solid") {
            V3 lo{},hi{};
            if(a.solids.size()>=64 || !(row>>lo.x>>lo.y>>lo.z>>hi.x>>hi.y>>hi.z) ||
               !Position(lo) || !Position(hi) || lo.x>=hi.x || lo.y>=hi.y || lo.z>=hi.z)
                return at("invalid solid");
            // Limit the meadow subdivision work as well as the input size.
            area+=std::ceil(hi.x-lo.x)*std::ceil(hi.z-lo.z);
            if(area>32768) return at("terrain mesh budget exceeded");
            a.solids.push_back({lo,hi});
        } else if(kind=="bot") {
            Bot b;
            int w;
            if(entry.bots.size()>=4 || !(row>>b.pos.x>>b.pos.y>>b.pos.z>>b.color>>w>>b.yaw) ||
               b.color<0 || b.color>1 || w<0 || w>=Ninja || !Between(b.yaw,-PI,PI))
                return at("invalid bot");
            b.spawn=b.pos;
            b.weapon=Weapon(w);
            entry.bots.push_back(b);
        } else if(kind=="pickup") {
            Pickup p{};
            int w;
            std::string type;
            if(entry.pickups.size()>=64 || !(row>>w>>p.pos.x>>p.pos.y>>p.pos.z>>type) ||
               w<0 || w>=WeaponCount) return at("invalid pickup");
            p.weapon=Weapon(w);
            if(type=="health") p.type=PickupType::HealthItem;
            else if(type=="armor") p.type=PickupType::ArmorItem;
            else if(type!="weapon") return at("unknown pickup type");
            if(p.weapon==Ninja) {
                if(p.type!=PickupType::WeaponItem) return at("invalid Ninja pickup");
                p.visible=false;
                p.timer=Simulation::NinjaState::Respawn;
            }
            entry.pickups.push_back(p);
        } else if(kind=="tree" || kind=="fence" || kind=="shrub") {
            Decoration d;
            d.kind=kind=="tree" ? Decoration::Tree : kind=="fence" ? Decoration::Fence : Decoration::Shrub;
            if(a.garden.size()>=128 || !(row>>d.pos.x>>d.pos.z>>d.pos.y) || !Position(d.pos))
                return at("invalid decoration");
            if(d.kind==Decoration::Tree && (!(row>>d.scale) || !Between(d.scale,.1f,4)))
                return at("invalid tree scale");
            if(d.kind!=Decoration::Shrub) {
                std::string axis;
                row>>axis;
                if(axis=="X") d.out={1,0,0};
                else if(axis=="-X") d.out={-1,0,0};
                else if(axis=="Z") d.out={0,0,1};
                else if(axis=="-Z") d.out={0,0,-1};
                else return at("invalid decoration orientation");
            }
            a.garden.push_back(d);
        } else return at("unknown map record");
        std::string extra;
        if(row>>extra) return at("trailing data");
    }
    if(!haveId || !haveBounds || !haveSpawn || landings!=a.landings.size())
        return "expected id, name, bounds, spawn and seven landings";
    return {};
}

} // namespace

std::string DecodeLegacy(std::string file,ArenaEntry &entry)
{
    // Hash the LF form, so Windows and Linux builds see identical ids.
    size_t used=0;
    for(size_t i=0;i<file.size();++i) {
        if(file[i]=='\r' && i+1<file.size() && file[i+1]=='\n') continue;
        if(file[i]=='\r' || file[i]=='\0') return "invalid map text";
        file[used++]=file[i];
    }
    file.resize(used);
    constexpr std::string_view prefix="T3MAP 1\nchecksum ";
    if(!file.starts_with(prefix) || file.size()<prefix.size()+9 || file[prefix.size()+8]!='\n')
        return "invalid map header (expected T3MAP 1 and checksum)";
    const auto payload=std::string_view(file).substr(prefix.size()+9);
    uint32_t hash=2166136261u;
    for(unsigned char c:payload) hash=(hash^c)*16777619u;
    std::ostringstream expected;
    expected.imbue(std::locale::classic());
    expected<<std::hex<<std::setfill('0')<<std::setw(8)<<hash;
    if(file.compare(prefix.size(),8,expected.str())!=0)
        return "map checksum mismatch (computed "+expected.str()+")";
    entry.checksum=hash;
    return Parse(entry,payload);
}

} // namespace tee::maps
