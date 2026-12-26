#include "map/MapLoader.h"
#include <cstdio>

#ifdef _WIN32
int wmain(int argc,wchar_t **argv)
#else
int main(int argc,char **argv)
#endif
{
    if(argc!=2) {
        std::fprintf(stderr,"Usage: tee3d-mapcheck path/to/arena.map\n");
        return 2;
    }
    tee::ArenaEntry entry;
    const auto error=tee::maps::LoadFile(argv[1],entry);
    if(!error.empty()) {
        std::fprintf(stderr,"%s\n",error.c_str());
        return 1;
    }
    std::printf("%s #%d checksum=%08x solids=%zu bots=%zu pickups=%zu decorations=%zu\n",
        entry.name.c_str(),int(entry.id),entry.checksum,entry.arena.solids.size(),entry.bots.size(),
        entry.pickups.size(),entry.arena.garden.size());
}
