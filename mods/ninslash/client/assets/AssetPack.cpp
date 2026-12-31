#include "AssetPack.h"
#include <algorithm>
#include <iterator>

namespace ninslash::assets {
namespace {
constexpr Sprite kSprites[] = {
    {"tee_body_fill", Atlas::Tee, {134, 2, 128, 128}, {128, 0, 128, 128}, true},
    {"tee_body_outline", Atlas::Tee, {2, 2, 128, 128}, {0, 0, 128, 128}, false},
    {"tee_body_shadow", Atlas::Tee, {266, 2, 128, 128}, {0, 128, 128, 128}, false},
    {"tee_body_upper_outline", Atlas::Tee, {2, 134, 128, 128}, {128, 128, 128, 128}, false},
    {"tee_classic_head_fill", Atlas::Tee, {2, 266, 59, 60}, {19, 19, 59, 60}, false},
    {"tee_classic_head_outline", Atlas::Tee, {406, 134, 63, 64}, {113, 17, 63, 64}, false},
    {"tee_eyes_angry", Atlas::Tee, {133, 266, 64, 32}, {64, 0, 64, 32}, false},
    {"tee_eyes_happy", Atlas::Tee, {269, 266, 64, 32}, {64, 32, 64, 32}, false},
    {"tee_eyes_normal", Atlas::Tee, {65, 266, 64, 32}, {0, 0, 64, 32}, false},
    {"tee_eyes_pain", Atlas::Tee, {201, 266, 64, 32}, {0, 32, 64, 32}, false},
    {"tee_eyes_surprise", Atlas::Tee, {337, 266, 64, 32}, {0, 64, 64, 32}, false},
    {"tee_feet_fill", Atlas::Tee, {270, 134, 64, 64}, {0, 0, 64, 64}, true},
    {"tee_feet_outline", Atlas::Tee, {338, 134, 64, 64}, {64, 0, 64, 64}, false},
    {"tee_hands_fill", Atlas::Tee, {134, 134, 64, 64}, {0, 0, 64, 64}, true},
    {"tee_hands_outline", Atlas::Tee, {202, 134, 64, 64}, {64, 0, 64, 64}, false},
    {"hook_chain", Atlas::Game, {410, 374, 32, 32}, {64, 0, 32, 32}, false},
    {"hook_head", Atlas::Game, {342, 374, 64, 32}, {96, 0, 64, 32}, false},
    {"hud_armor_empty", Atlas::Game, {138, 374, 64, 64}, {736, 64, 64, 64}, false},
    {"hud_armor_full", Atlas::Game, {70, 374, 64, 64}, {672, 64, 64, 64}, false},
    {"hud_health_empty", Atlas::Game, {2, 374, 64, 64}, {736, 0, 64, 64}, false},
    {"hud_health_full", Atlas::Game, {410, 306, 64, 64}, {672, 0, 64, 64}, false},
    {"pickup_armor", Atlas::Game, {274, 374, 64, 64}, {384, 64, 64, 64}, false},
    {"pickup_health", Atlas::Game, {206, 374, 64, 64}, {320, 64, 64, 64}, false},
    {"weapon_grenade_body", Atlas::Game, {262, 102, 224, 64}, {64, 256, 224, 64}, false},
    {"weapon_grenade_cursor", Atlas::Game, {138, 306, 64, 64}, {0, 256, 64, 64}, false},
    {"weapon_grenade_projectile", Atlas::Game, {206, 306, 64, 64}, {320, 256, 64, 64}, false},
    {"weapon_gun_body", Atlas::Game, {2, 170, 128, 64}, {64, 128, 128, 64}, false},
    {"weapon_gun_cursor", Atlas::Game, {370, 238, 64, 64}, {0, 128, 64, 64}, false},
    {"weapon_gun_muzzle_1", Atlas::Game, {134, 170, 96, 64}, {256, 128, 96, 64}, false},
    {"weapon_gun_muzzle_2", Atlas::Game, {234, 170, 96, 64}, {384, 128, 96, 64}, false},
    {"weapon_gun_muzzle_3", Atlas::Game, {334, 170, 96, 64}, {512, 128, 96, 64}, false},
    {"weapon_gun_projectile", Atlas::Game, {438, 238, 64, 64}, {192, 128, 64, 64}, false},
    {"weapon_hammer_body", Atlas::Game, {230, 2, 128, 96}, {64, 32, 128, 96}, false},
    {"weapon_hammer_cursor", Atlas::Game, {302, 238, 64, 64}, {0, 0, 64, 64}, false},
    {"weapon_laser_body", Atlas::Game, {2, 2, 224, 96}, {64, 384, 224, 96}, false},
    {"weapon_laser_cursor", Atlas::Game, {274, 306, 64, 64}, {0, 384, 64, 64}, false},
    {"weapon_laser_projectile", Atlas::Game, {342, 306, 64, 64}, {320, 384, 64, 64}, false},
    {"weapon_shotgun_body", Atlas::Game, {2, 102, 256, 64}, {64, 192, 256, 64}, false},
    {"weapon_shotgun_cursor", Atlas::Game, {2, 306, 64, 64}, {0, 192, 64, 64}, false},
    {"weapon_shotgun_muzzle_1", Atlas::Game, {2, 238, 96, 64}, {384, 192, 96, 64}, false},
    {"weapon_shotgun_muzzle_2", Atlas::Game, {102, 238, 96, 64}, {512, 192, 96, 64}, false},
    {"weapon_shotgun_muzzle_3", Atlas::Game, {202, 238, 96, 64}, {640, 192, 96, 64}, false},
    {"weapon_shotgun_projectile", Atlas::Game, {70, 306, 64, 64}, {320, 192, 64, 64}, false},
};
}

std::span<const Sprite> Sprites() { return kSprites; }

const Sprite *FindSprite(std::string_view name) {
    auto it = std::find_if(std::begin(kSprites), std::end(kSprites),
        [name](const Sprite &s) { return s.name == name; });
    return it == std::end(kSprites) ? nullptr : &*it;
}

std::filesystem::path AtlasPath(const std::filesystem::path &root, Atlas atlas) {
    return root / "resources" / (atlas == Atlas::Tee ? "tee/tee.png" : "game/ninslash.png");
}

std::array<float, 4> Uv(const Sprite &s, int atlasWidth, int atlasHeight) {
    const float w = static_cast<float>(atlasWidth);
    const float h = static_cast<float>(atlasHeight);
    return {s.packed.x / w, s.packed.y / h,
        (s.packed.x + s.packed.width) / w,
        (s.packed.y + s.packed.height) / h};
}

} // namespace ninslash::assets
