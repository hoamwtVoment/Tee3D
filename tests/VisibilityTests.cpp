#include "Visibility.h"
#include <cstdio>
#include <cstdlib>

#define CHECK(c) do { if(!(c)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#c); std::exit(1); } } while(false)

int main()
{
    using namespace tee;
    struct View {
        V3 eye{7,5,2},cameraForward{0,0,-1},cameraRight{1,0,0},cameraUp{0,1,0};
        M4 proj;
    } view;
    for(float angle:{45.f,56.f,105.f}) for(float aspect:{1.f,1.77778f,2.5f}) {
        view.proj=Perspective(angle*PI/180.f,aspect,.055f,650.f);
        const Visibility v(view);
        const auto at=[&](float x,float y,float z) {
            return view.eye+v.forward*z+v.right*x+v.up*y;
        };
        CHECK(!v.Contains(at(0,0,-5),3));
        CHECK(v.Contains(at(0,0,-1),2));
        CHECK(v.Contains(at(0,0,100),1));
        for(float sign:{-1.f,1.f}) {
            const float x=sign*10/v.sx,y=sign*10/v.sy;
            CHECK(v.Contains(at(x,y,10),.1f));
            CHECK(v.Contains(at(x+sign,y,10),1.f));
            CHECK(v.Contains(at(x,y+sign,10),1.f));
            CHECK(!v.Contains(at(x*3,0,10),1.f));
            CHECK(!v.Contains(at(0,y*3,10),1.f));
        }
    }
}
