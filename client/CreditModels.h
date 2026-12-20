#pragma once

#include "Renderer.h"

namespace tee::art {

enum class CreditSkin { Default, Hat, Spider, Kitty, GreyKitty, Coala };

// Exhibition figures only. Front is the horizontal direction towards the visitor.
void DrawCreditModel(Renderer &r, CreditSkin skin, V3 feet, V3 front, float time);

} // namespace tee::art
