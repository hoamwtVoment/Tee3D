#pragma once
#include "Arena.h"

namespace ninslash {
constexpr int MaxRooms=8;
constexpr char LobbyHost[]="rooms1.tee3d.invalid";
struct RoomInfo {
    int number{}, users{};
    ArenaId map{};
    std::string name;
};
std::string CreateRequest(std::string_view name,ArenaId map);
bool ParseRooms(const std::string &packet,std::vector<RoomInfo> &rooms);
} // namespace ninslash
