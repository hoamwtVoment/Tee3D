#pragma once
#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi.h>
#endif
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>
#include <memory>
#include <utility>
#ifdef _MSC_VER
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")
#endif
namespace ninslash {
constexpr float PI = 3.1415926535f;
struct V3 {
    float x{}, y{}, z{};
    V3 operator+(V3 b) const { return {x+b.x, y+b.y, z+b.z}; }
    V3 operator-(V3 b) const { return {x-b.x, y-b.y, z-b.z}; }
    V3 operator-() const { return {-x,-y,-z}; }
    V3 operator*(float s) const { return {x*s, y*s, z*s}; }
    V3 operator/(float s) const { return {x/s, y/s, z/s}; }
    V3& operator+=(V3 b) { x+=b.x; y+=b.y; z+=b.z; return *this; }
};
inline float Dot(V3 a, V3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline float LenSq(V3 a) { return Dot(a,a); }
inline float Len(V3 a) { return std::sqrt(LenSq(a)); }
inline V3 Normalize(V3 a) { float l=Len(a); return l>0.0001f ? a/l : V3{}; }
inline V3 Cross(V3 a, V3 b) { return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x}; }
inline V3 Lerp(V3 a,V3 b,float t) { return a*(1-t)+b*t; }

struct M4 {
    float m[4][4]{};
    static M4 Identity() { M4 a{}; for(int i=0;i<4;i++) a.m[i][i]=1; return a; }
};
inline M4 Mul(const M4& a,const M4& b) {
    M4 o{};
    for(int r=0;r<4;r++) for(int c=0;c<4;c++) for(int k=0;k<4;k++) o.m[r][c]+=a.m[r][k]*b.m[k][c];
    return o;
}
inline M4 Scale(float x,float y,float z) { M4 a=M4::Identity(); a.m[0][0]=x; a.m[1][1]=y; a.m[2][2]=z; return a; }
inline M4 Translate(V3 p) { M4 a=M4::Identity(); a.m[3][0]=p.x; a.m[3][1]=p.y; a.m[3][2]=p.z; return a; }
inline M4 RotateY(float r) { M4 a=M4::Identity(); float c=std::cos(r),s=std::sin(r); a.m[0][0]=c; a.m[0][2]=s; a.m[2][0]=-s; a.m[2][2]=c; return a; }
inline M4 Perspective(float fov,float aspect,float zn,float zf) {
    M4 a{}; float y=1.0f/std::tan(fov*0.5f); a.m[0][0]=y/aspect; a.m[1][1]=y;
    a.m[2][2]=zf/(zf-zn); a.m[2][3]=1; a.m[3][2]=-zn*zf/(zf-zn); return a;
}
inline M4 LookAt(V3 eye,V3 target,V3 up) {
    // The world looks down -Z at yaw zero; +X must appear on the right.
    // Keep positive camera depth for the D3D projection without mirroring X.
    V3 z=Normalize(target-eye), x=Normalize(Cross(z,up)), y=Cross(x,z); M4 a=M4::Identity();
    a.m[0][0]=x.x; a.m[0][1]=y.x; a.m[0][2]=z.x;
    a.m[1][0]=x.y; a.m[1][1]=y.y; a.m[1][2]=z.y;
    a.m[2][0]=x.z; a.m[2][1]=y.z; a.m[2][2]=z.z;
    a.m[3][0]=-Dot(x,eye); a.m[3][1]=-Dot(y,eye); a.m[3][2]=-Dot(z,eye); return a;
}
// Row-vector convention. The first three rows are the local axes in world
// space (including scale). Use a right-handed basis for outlined solids.
inline M4 Basis(V3 x,V3 y,V3 z,V3 position={}) {
    return {{{x.x,x.y,x.z,0},{y.x,y.y,y.z,0},{z.x,z.y,z.z,0},
             {position.x,position.y,position.z,1}}};
}
inline M4 Pose(V3 position,V3 size) { return Mul(Scale(size.x,size.y,size.z),Translate(position)); }
inline M4 AlignZ(V3 dir) {
    dir=Normalize(dir); V3 helper=std::abs(dir.y)>.96f?V3{1,0,0}:V3{0,1,0};
    V3 right=Normalize(Cross(helper,dir)), up=Normalize(Cross(dir,right)); M4 a=M4::Identity();
    a.m[0][0]=right.x; a.m[0][1]=right.y; a.m[0][2]=right.z;
    a.m[1][0]=up.x; a.m[1][1]=up.y; a.m[1][2]=up.z;
    a.m[2][0]=dir.x; a.m[2][1]=dir.y; a.m[2][2]=dir.z; return a;
}

}
