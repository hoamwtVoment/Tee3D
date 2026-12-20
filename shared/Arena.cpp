#include "Arena.h"
#include "Simulation.h"

#include <charconv>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace tee {
namespace {

namespace fs=std::filesystem;

fs::path MapDirectory()
{
#ifdef _WIN32
    std::wstring buffer(32768,L'\0');
    const DWORD n=GetModuleFileNameW(nullptr,buffer.data(),DWORD(buffer.size()));
    if(!n || n>=buffer.size()) return {};
    buffer.resize(n);
    const fs::path exe(buffer);
#else
    std::error_code ec;
    const auto exe=fs::read_symlink("/proc/self/exe",ec);
    if(ec) return {};
#endif
    return exe.parent_path()/"resources"/"maps";
}

bool SameName(std::string_view a,std::string_view b)
{
    auto lower=[](char c){ return c>='A' && c<='Z' ? c+('a'-'A') : int(c); };
    return std::equal(a.begin(),a.end(),b.begin(),b.end(),
                      [&](char x,char y){return lower(x)==lower(y);});
}

bool ValidName(std::string_view name)
{
    // Same alphabet and limit as the directory advertisement; decimal
    // strings are reserved for id lookups in commands and server.cfg.
    constexpr std::string_view letters="abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
    return name.size()<=12 && name.find_first_of(letters)!=name.npos &&
           name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.")==name.npos;
}

bool Between(float value,float low,float high)
{
    return value>=low && value<=high;
}

bool Position(V3 p)
{
    return Between(p.x,-256,256) && Between(p.y,-128,128) && Between(p.z,-256,256);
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
    return Validate(entry);
}

std::string ReadMap(const fs::path &path,ArenaEntry &entry)
{
    std::ifstream input(path,std::ios::binary);
    if(!input) return "could not open map";
    std::string file(65537,'\0');
    input.read(file.data(),std::streamsize(file.size()));
    if(input.bad()) return "map read failed";
    if(!input.eof()) return "map exceeds 64 KiB";
    file.resize(size_t(input.gcount()));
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

std::string ReadFolder(const fs::path &folder,std::vector<ArenaEntry> &entries)
{
    std::error_code ec;
    std::vector<fs::path> files;
    fs::directory_iterator it(folder,ec);
    for(;!ec && it!=fs::directory_iterator{};it.increment(ec)) {
        if(it->path().extension()!=".map") continue;
        if(files.size()>=256) return "too many maps";
        if(!fs::is_regular_file(it->symlink_status(ec)) || ec) return "expected regular .map files";
        files.push_back(it->path());
    }
    if(ec) return "could not read resources/maps next to the executable";
    std::sort(files.begin(),files.end());
    for(const auto &file:files) {
        ArenaEntry item;
        const auto filename=file.filename().u8string();
        const auto label=std::string(filename.begin(),filename.end())+": ";
        if(auto reason=ReadMap(file,item);!reason.empty()) return label+reason;
        for(const auto &prev:entries) {
            if(prev.id==item.id) return label+"duplicate map id";
            if(SameName(prev.name,item.name)) return label+"duplicate map name";
        }
        entries.push_back(std::move(item));
    }
    std::sort(entries.begin(),entries.end(),[](const auto &a,const auto &b){return a.id<b.id;});
    if(entries.empty() || entries[0].id!=ArenaId::Baseplate) return "missing map Baseplate (id 0)";
    if(entries.size()<2 || entries[1].id!=ArenaId::DM1) return "missing map DM1 (id 1)";
    return {};
}

} // namespace

ArenaCatalog::ArenaCatalog(const std::filesystem::path &folder)
{
    error=ReadFolder(folder,entries);
    if(!error.empty()) entries.clear();
}

const ArenaEntry *ArenaCatalog::Find(ArenaId id) const
{
    const auto it=std::lower_bound(entries.begin(),entries.end(),id,
        [](const ArenaEntry &entry,ArenaId target){return entry.id<target;});
    return it!=entries.end() && it->id==id ? &*it : nullptr;
}

const ArenaEntry *ArenaCatalog::Find(std::string_view name) const
{
    if(name.empty()) return nullptr;
    unsigned id;
    const auto end=name.data()+name.size();
    const auto result=std::from_chars(name.data(),end,id);
    if(result.ec==std::errc{} && result.ptr==end)
        return id<=255 ? Find(ArenaId(id)) : nullptr;
    for(const auto &item:entries)
        if(SameName(item.name,name)) return &item;
    return nullptr;
}

const ArenaCatalog &ArenaMaps()
{
    static const ArenaCatalog catalog(MapDirectory());
    return catalog;
}

const char *ArenaName(ArenaId id)
{
    const auto *entry=ArenaMaps().Find(id);
    return entry ? entry->name.c_str() : "Unknown";
}

bool Arena::Load(ArenaId which,std::vector<Bot> &bots,std::vector<Pickup> &pickups)
{
    const auto &catalog=ArenaMaps();
    const auto *entry=catalog.Find(which);
    if(!entry) {
        error=catalog.error.empty() ? "map id not installed: "+std::to_string(int(which)) : catalog.error;
        return false;
    }
    *this=entry->arena;
    bots=entry->bots;
    pickups=entry->pickups;
    return true;
}

} // namespace tee
