#pragma once
#include "Arena.h"

namespace tee::maps {
// On failure the destination remains untouched.
std::string LoadFile(const std::filesystem::path &path,ArenaEntry &result);
std::string Decode(std::string file,ArenaEntry &result);
std::string DecodeLegacy(std::string file,ArenaEntry &result);

inline bool Between(float v,float lo,float hi) { return v>=lo && v<=hi; }
inline bool Position(V3 p)
{
    return Between(p.x,-256,256) && Between(p.y,-128,128) && Between(p.z,-256,256);
}
} // namespace tee::maps
