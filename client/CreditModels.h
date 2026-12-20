#pragma once

#include "Renderer.h"

namespace tee::art {

enum class CreditSkin { Default, Hat, Spider, Kitty, GreyKitty, Coala };

struct CreditMarkings {
    Mesh blaze, spiderEyes;
};

// Exhibition figures only. Front is the horizontal direction towards the visitor.
void DrawCreditModel(Renderer &r, CreditSkin skin, V3 feet, V3 front, float time, CreditMarkings &markings);

} // namespace tee::art
