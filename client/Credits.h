#pragma once

#include "Renderer.h"
#include "Simulation.h"

namespace tee {
namespace art { enum class CreditSkin; }

struct Exhibit {
    const char *name, *role, *work, *detail;
    art::CreditSkin skin;
    V3 position;
};

// A local scene, never a room map or a participant in the match.
struct Credits {
    static const std::array<Exhibit,8> exhibits;
    Simulation scene;
    Mesh landscape;

    explicit Credits(float sensitivity);
    const Exhibit *Nearby() const;
    void Update(const InputFrame &input,float dt);
    void Draw(Renderer &r);
};
} // namespace tee
