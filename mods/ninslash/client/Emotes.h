#pragma once
#include "Input.h"

namespace ninslash {
class Renderer;
struct Simulation;

struct EmoteWheel {
    static constexpr int Count=16;
    bool open{};
    int selection{-1}, active{-1};
    float dx{},dy{},remaining{};

    void Update(InputFrame &in, float dt);
    void Draw(Renderer &r, const Simulation &game) const;
    void Cancel();
};

} // namespace ninslash
