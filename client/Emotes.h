#pragma once
#include "Input.h"

namespace tee {
class Renderer;
struct Simulation;

struct EmoteWheel {
    static constexpr int Count=16;
    bool open{};
    int selection{-1}, active{-1};
    float dx{},dy{},remaining{};

    // Returns an emote only on the frame the player commits a selection.
    int Update(InputFrame &in, float dt);
    void Draw(Renderer &r, const Simulation &game) const;
    void Cancel();
};

} // namespace tee
