#pragma once
#include <cstdint>
#include <compare>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tee::directory {

// Discovery is separate from game snapshots. The registry never supplies
// credentials or certificate pins. All integers here are in host order.
struct Endpoint {
    uint32_t ip{};
    uint16_t port{};
    auto operator<=>(const Endpoint &) const = default;
    std::string Text() const;
    bool Valid() const;
    bool Public() const;
};

struct Entry {
    Endpoint address;
    std::string name,mode,map;
    int players{},capacity{};
};

constexpr int MaxRooms=128;
constexpr int PageSize=8;
constexpr int PacketLimit=1200;
constexpr int TokenSize=16;
constexpr int DefaultPort=21453;
inline constexpr char DefaultMaster[]="43.248.3.158:21453";
constexpr std::string_view Heartbeat="T3H1";
constexpr std::string_view Challenge="T3C1";
constexpr std::string_view Register="T3R1";
constexpr std::string_view Ping="T3P1";
constexpr std::string_view Pong="T3A1";

std::string Describe(const Entry &entry);
std::optional<Entry> ParseDescription(std::string_view line);
std::string Query(std::string_view nonce,int page);
std::string Reply(std::string_view query,const std::vector<Entry> &rooms);
struct Page {
    std::vector<Entry> rooms;
    bool more{};
};
std::optional<Page> ParsePage(std::string_view query,std::string_view packet);

} // namespace tee::directory
