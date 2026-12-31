#pragma once
#include <string>
#include <string_view>

namespace ninslash::playertext {
constexpr size_t MaxLetters=16;
constexpr size_t MaxBytes=48;
constexpr size_t MaxChat=120;

std::string Encode(std::string_view text);
std::string Decode(std::string_view hex,size_t limit);
// Returns empty for a blank or invalid name. Trims whitespace and truncates
// only between complete UTF-8 characters, never in the middle of a glyph.
std::string Name(std::string_view text);
size_t Letters(std::string_view text);
} // namespace ninslash::playertext
