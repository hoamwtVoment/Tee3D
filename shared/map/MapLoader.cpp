#include "MapLoader.h"
#include "DataFile.h"
#include "Simulation.h"
#include <bit>
#include <fstream>

namespace tee::maps {
namespace {
bool ValidName(std::string_view name)
{
    // Same alphabet and limit as the directory advertisement; decimal
    // strings are reserved for id lookups in commands and server.cfg.
    constexpr std::string_view letters="abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
    return name.size()<=12 && name.find_first_of(letters)!=name.npos &&
           name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.")==name.npos;
}

bool Clear(const Arena &arena,V3 feet,float radius,float height)
{
    if(!Position(feet) || feet.y<0 || std::abs(feet.x)>arena.halfWidth ||
       std::abs(feet.z)>arena.halfDepth) return false;
    bool supported=arena.solids.empty() && feet.y==0;
    for(const auto &box:arena.solids) {
        const auto lo=box.low,hi=box.high;
        if(feet.y==hi.y && feet.x>lo.x && feet.x<hi.x && feet.z>lo.z && feet.z<hi.z)
            supported=true;
        if(feet.y<hi.y && feet.y+height>lo.y && feet.x+radius>lo.x &&
           feet.x-radius<hi.x && feet.z+radius>lo.z && feet.z-radius<hi.z)
            return false;
    }
    return supported;
}

std::string Validate(ArenaEntry &entry)
{
    Arena &a=entry.arena;
    if(!ValidName(entry.name)) return "invalid map name";
    if((a.id==ArenaId::Baseplate)!=(entry.name=="Baseplate") ||
       (a.id==ArenaId::DM1)!=(entry.name=="DM1")) return "reserved id or map name";
    if(a.id==ArenaId::Baseplate) {
        if(!a.solids.empty() || !a.garden.empty()) return "Baseplate requires flat terrain";
    } else if(a.solids.empty()) return "missing terrain";
    const auto playable=[&](V3 p){
        return Clear(a,p,Simulation::BodyRadius,Simulation::BodyOffset.y+Simulation::BodyRadius);
    };
    if(!playable(a.spawn)) return "spawn is obstructed or unsupported";
    for(size_t i=0;i<a.landings.size();++i) {
        auto &p=a.landings[i];
        p.y=a.SurfaceBelow(p);
        if(!playable(p)) return "invalid landing "+std::to_string(i+2);
        const auto overlaps=[&](V3 q){return Len(p-q)<2*Simulation::BodyRadius;};
        if(overlaps(a.spawn) || std::any_of(a.landings.begin(),a.landings.begin()+i,overlaps))
            return "overlapping landings";
    }
    for(const auto &b:entry.bots)
        if(!playable(b.pos)) return "bot is obstructed or unsupported";
    for(const auto &p:entry.pickups)
        if(!Clear(a,p.pos,.4f,1.5f)) return "pickup is obstructed or unsupported";
    for(auto &d:a.garden) d.pos.y=a.SurfaceBelow(d.pos);
    return {};
}

using datafile::Item;
using datafile::Word;

float Real(std::string_view b,size_t at) { return std::bit_cast<float>(Word(b,at)); }
V3 Point(std::string_view b) { return {Real(b,0),Real(b,4),Real(b,8)}; }

std::string_view Label(std::string_view field)
{
    const auto name=field.substr(0,field.find('\0'));
    for(char c:field.substr(name.size())) if(c) return {};
    return name;
}

struct Layout {
    ArenaEntry &entry;
    size_t seats{};
    float area{};
    bool spawn{};
};
using Record=std::string_view;
struct Layer {
    std::string_view tag;
    size_t stride;
    bool (*add)(Layout &,Record);
};

bool Spawn(Layout &l,Record r)
{
    auto &a=l.entry.arena;
    if(l.spawn) return false;
    l.spawn=true;
    a.spawn=Point(r);
    a.startYaw=Real(r,12);
    a.startPitch=Real(r,16);
    return Between(a.startYaw,-PI,PI) && Between(a.startPitch,-PI/2,PI/2);
}

bool Landing(Layout &l,Record r)
{
    auto &seats=l.entry.arena.landings;
    if(l.seats>=seats.size()) return false;
    V3 point{Real(r,0),128,Real(r,4)};
    seats[l.seats++]=point;
    return Position(point);
}

bool Box(Layout &l,Record r)
{
    auto &solids=l.entry.arena.solids;
    const V3 lo=Point(r),hi=Point(r.substr(12));
    if(solids.size()>=64 || !Position(lo) || !Position(hi) ||
       lo.x>=hi.x || lo.y>=hi.y || lo.z>=hi.z) return false;
    l.area+=std::ceil(hi.x-lo.x)*std::ceil(hi.z-lo.z);
    if(l.area>32768) return false;
    solids.push_back({lo,hi});
    return true;
}

bool Target(Layout &l,Record r)
{
    Bot b;
    const auto color=Word(r,12),weapon=Word(r,16);
    b.yaw=Real(r,20);
    if(l.entry.bots.size()>=4 || color>1 || weapon>=Ninja || !Between(b.yaw,-PI,PI)) return false;
    b.pos=b.spawn=Point(r);
    b.color=int(color);
    b.weapon=Weapon(weapon);
    l.entry.bots.push_back(b);
    return true;
}

bool ItemSpawn(Layout &l,Record r)
{
    const auto weapon=Word(r,12),kind=Word(r,16);
    if(l.entry.pickups.size()>=64 || weapon>=WeaponCount || kind>2 || (weapon==Ninja && kind))
        return false;
    Pickup p{Weapon(weapon),Point(r)};
    p.type=PickupType(kind);
    if(p.weapon==Ninja) {
        p.visible=false;
        p.timer=Simulation::NinjaState::Respawn;
    }
    l.entry.pickups.push_back(p);
    return true;
}

bool Decor(Layout &l,Record r)
{
    constexpr V3 axes[]={{},{1,0,0},{-1,0,0},{0,0,1},{0,0,-1}};
    auto &garden=l.entry.arena.garden;
    const auto kind=Word(r,12),axis=Word(r,16);
    const float scale=Real(r,20);
    if(garden.size()>=128 || kind>2 || axis>4 || (kind==2)!=(axis==0) ||
       !Position(Point(r)) || !Between(scale,.1f,4)) return false;
    garden.push_back({Decoration::Kind(kind),Point(r),axes[axis],scale});
    return true;
}

// Independent record decoders; multiple layers of a kind share one budget.
constexpr Layer Layers[]={
    {"SPAW",20,Spawn},{"LAND",8,Landing},{"BOX3",24,Box},
    {"BOTS",24,Target},{"PICK",20,ItemSpawn},{"DECO",24,Decor},
};

std::string ReadLayer(Layout &layout,const Item &item,const std::vector<uint32_t> &groups)
{
    const auto bytes=item.bytes;
    if(bytes.size()<20) return "short header";
    if(!std::binary_search(groups.begin(),groups.end(),Word(bytes,0))) return "missing group";
    const auto kind=bytes.substr(4,4);
    const auto version=Word(bytes,8),flags=Word(bytes,12),count=Word(bytes,16);
    if(flags>1) return "unknown flags";
    for(const auto &layer:Layers) {
        if(kind!=layer.tag) continue;
        if(version!=1) return "unsupported "+std::string(kind)+" version";
        if((bytes.size()-20)%layer.stride || count!=(bytes.size()-20)/layer.stride)
            return "invalid "+std::string(kind)+" length";
        for(size_t i=0;i<count;++i)
            if(!layer.add(layout,bytes.substr(20+i*layer.stride,layer.stride)))
                return "invalid "+std::string(kind)+" record "+std::to_string(i);
        return {};
    }
    return flags==1 ? "" : "unknown required layer";
}

std::string Binary(std::string_view file,ArenaEntry &entry)
{
    std::vector<Item> items;
    if(auto error=datafile::Index(file,items);!error.empty()) return error;
    const auto &info=items.front();
    const auto b=info.bytes;
    if(info.type!=0x3300 || info.id || b.size()!=36 || !b.starts_with("T3DM") || Word(b,4)!=1)
        return "expected Tee3D map info v1";
    // FNV-1a over the full file, treating the checksum field as four zero bytes.
    const auto field=size_t(b.data()-file.data())+8;
    uint32_t hash=2166136261u;
    for(size_t i=0;i<file.size();++i) {
        const auto byte=(i>=field && i<field+4) ? 0u : uint32_t(uint8_t(file[i]));
        hash=(hash^byte)*16777619u;
    }
    if(hash!=Word(b,8)) return "map checksum mismatch";
    entry.checksum=hash;
    auto &a=entry.arena;
    if(Word(b,12)>255) return "invalid map id";
    entry.id=a.id=ArenaId(Word(b,12));
    a.halfWidth=Real(b,16);
    a.halfDepth=Real(b,20);
    if(!Between(a.halfWidth,1,198) || !Between(a.halfDepth,1,198)) return "invalid bounds";
    entry.name=Label(b.substr(24));
    Layout layout{entry};
    std::vector<uint32_t> groups;
    for(size_t i=1;i<items.size();++i) {
        const auto &item=items[i];
        if(item.type==0x3301) {
            if(item.bytes.size()!=20 || Word(item.bytes,0)!=1 || Label(item.bytes.substr(4)).empty())
                return "invalid group";
            groups.push_back(item.id);
        } else if(item.type==0x3302) {
            if(auto error=ReadLayer(layout,item,groups);!error.empty())
                return "layer "+std::to_string(item.id)+": "+error;
        } else return "unexpected Tee3D item type";
    }
    if(!layout.spawn || layout.seats!=a.landings.size()) return "expected spawn and seven landings";
    return {};
}
} // namespace

std::string Decode(std::string file,ArenaEntry &result)
{
    ArenaEntry entry;
    if(file.size()>65536) return "map exceeds 64 KiB";
    auto error=file.starts_with("DATA") ? Binary(file,entry) : DecodeLegacy(std::move(file),entry);
    if(!error.empty()) return error;
    if(auto invalid=Validate(entry);!invalid.empty()) return invalid;
    result=std::move(entry);
    return {};
}

std::string LoadFile(const std::filesystem::path &path,ArenaEntry &entry)
{
    std::ifstream input(path,std::ios::binary);
    if(!input) return "could not open map";
    std::string file(65537,'\0');
    input.read(file.data(),std::streamsize(file.size()));
    if(input.bad()) return "map read failed";
    if(!input.eof()) return "map exceeds 64 KiB";
    file.resize(size_t(input.gcount()));
    return Decode(std::move(file),entry);
}

} // namespace tee::maps
