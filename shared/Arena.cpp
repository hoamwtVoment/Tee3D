#include "Arena.h"
#include "map/MapLoader.h"

#include <charconv>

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
        if(auto reason=maps::LoadFile(file,item);!reason.empty()) return label+reason;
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
