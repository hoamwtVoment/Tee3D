#pragma once
#include "Common.h"

namespace tee {

// Conservative sphere test in camera space. The side plane normals have
// length sqrt(1+scale^2); account for that before dropping edge silhouettes.
struct Visibility {
    V3 eye,forward,right,up;
    float sx,sy,nx,ny;

    template<typename View>
    explicit Visibility(const View &view)
        : eye(view.eye),forward(view.cameraForward),right(view.cameraRight),up(view.cameraUp),
          sx(view.proj.m[0][0]),sy(view.proj.m[1][1]),
          nx(std::sqrt(1+sx*sx)),ny(std::sqrt(1+sy*sy)) {}

    bool Contains(V3 center,float radius) const
    {
        if(reference) return true;
        const V3 offset=center-eye;
        const float depth=Dot(offset,forward);
        return depth>=-radius &&
               std::abs(Dot(offset,right))*sx<=depth+radius*nx &&
               std::abs(Dot(offset,up))*sy<=depth+radius*ny;
    }

    // Enabled only inside the offscreen benchmark for same-process A/B runs.
    inline static bool reference=false;
};

} // namespace tee
