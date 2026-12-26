#pragma once
#include "Common.h"

namespace tee::motion {

// Signed offsets along the character's right, up, and forward axes.
struct HammerPose {
    // axis points up the handle; across is the outward normal of the
    // circular face leading the swing. They form a rigid frame.
    V3 palm, axis, across;
    float size;

    static constexpr float GripToHead=1.58f;
    static constexpr float HeadLength=1.105f;
    V3 Head() const { return palm+axis*(GripToHead*size); }
    V3 Tail() const { return palm-axis*(.59f*size); }
};

constexpr float StrikeTime = .125f;
constexpr float SwingTime = .320f;
HammerPose SampleHammer(float age, float aim, bool firstPerson);

struct BladePose {
    V3 palm, axis, spine;
    float size;
    // Art-space dimensions only. The dash uses the character's swept path.
    static constexpr float GripToGuard=.28f;
    static constexpr float BladeLength=2.19f;
    static constexpr float GripToTip=GripToGuard+BladeLength;
    static constexpr float EdgeY=-.096f;
    V3 Tip() const { return palm+(axis*GripToTip+spine*EdgeY)*size; }
};
constexpr float BladeTime=.5f;
BladePose SampleBlade(float age,float aim,bool firstPerson);

} // namespace tee::motion
