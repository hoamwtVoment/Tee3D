#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace tee::datafile {
// Borrowed views into a DATA v4 file. The container does not know about
// geometry, entities, simulation or renderer types.
struct Item {
    uint32_t type,id;
    std::string_view bytes;
};
uint32_t Word(std::string_view bytes,size_t offset);
std::string Index(std::string_view file,std::vector<Item> &items);
} // namespace tee::datafile
