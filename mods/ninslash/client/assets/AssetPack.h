#pragma once

#include <array>
#include <filesystem>
#include <span>
#include <string_view>

namespace ninslash::assets {

enum class Atlas { Tee, Game };

struct RectI {
    int x{};
    int y{};
    int width{};
    int height{};
};

struct Sprite {
    std::string_view name;
    Atlas atlas;
    RectI packed;
    RectI source;
    bool tintable;
};

// The packed coordinates refer to tee.png/game.png; source coordinates refer
// to the original skin part or the original 32x16 Teeworlds game atlas.
std::span<const Sprite> Sprites();
const Sprite *FindSprite(std::string_view name);

// projectRoot is the project root, with resources/ directly under it.
std::filesystem::path AtlasPath(const std::filesystem::path &projectRoot, Atlas atlas);

// UV order is u0, v0, u1, v1, with a top-left image origin.
std::array<float, 4> Uv(const Sprite &sprite, int atlasWidth, int atlasHeight);

} // namespace ninslash::assets
