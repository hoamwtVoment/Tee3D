#include "Renderer.h"

namespace tee {
namespace {

// Original vector stickers, drawn once into an RGBA atlas at startup.
// No dependence on installed emoji fonts or the system language.
constexpr int Cell=192, Side=4*Cell;
constexpr uint32_t Ink=0x1c172b, White=0xffffff, Lemon=0xffd34a;
struct Point { float x,y; };

struct Canvas {
    std::vector<uint8_t> pixels=std::vector<uint8_t>(Side*Side*4);
    int tile{};

    void Oval(float x,float y,float rx,float ry,uint32_t c)
    {
        constexpr float scale=Cell/100.f;
        const int left=std::max(0,int((x-rx)*scale)),right=std::min(Cell,int((x+rx)*scale)+1);
        const int top=std::max(0,int((y-ry)*scale)),bottom=std::min(Cell,int((y+ry)*scale)+1);
        for(int j=top;j<bottom;++j) {
            const float v=((j+.5f)/scale-y)/ry;
            for(int i=left;i<right;++i) {
                const float u=((i+.5f)/scale-x)/rx;
                if(u*u+v*v>1) continue;
                const int p=4*((tile/4*Cell+j)*Side+tile%4*Cell+i);
                pixels[p]=uint8_t(c>>16);
                pixels[p+1]=uint8_t(c>>8);
                pixels[p+2]=uint8_t(c);
                pixels[p+3]=255;
            }
        }
    }
    void Dot(float x,float y,float size,uint32_t c) { Oval(x,y,size,size,c); }
    void Path(std::initializer_list<Point> path,float width,uint32_t c)
    {
        Point a=*path.begin();
        for(auto b:path) {
            const int steps=std::max(1,int(std::hypot(a.x-b.x,a.y-b.y)*1.7f));
            for(int n=0;n<=steps;++n) {
                const float t=float(n)/steps;
                Dot(a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,width,c);
            }
            a=b;
        }
    }
    void Stroke(std::initializer_list<Point> path,float width,uint32_t c)
    {
        Path(path,width+4,Ink);
        Path(path,width,c);
    }
    void Face(uint32_t color=Lemon,uint32_t shade=0xe79933)
    {
        Dot(50,51,42,Ink);
        Dot(50,51,37,shade);
        Oval(50,46,36,32,color);
        Oval(36,25,9,4,0xffefb1);
    }
    void Eye(float x,float y) { Oval(x,y,5.6f,10.4f,Ink); }
    void Smile() { Path({{37,63},{43,68},{51,70},{59,68},{65,62}},3.1f,Ink); }
    void Heart()
    {
        for(int border:{1,0}) {
            const uint32_t c=border?Ink:0xff4966;
            const float k=border?4.5f:0;
            for(float u=0;u<=1;u+=.0125f)
                for(float sign:{-1.f,1.f})
                    Dot(50+sign*17*(1-u),38+43*u,20-16*u+k,c);
        }
        Path({{20,38},{23,31},{29,27}},3.6f,0xffafae);
        Path({{67,64},{50,81}},2.2f,0xd42150);
    }
    void Star()
    {
        for(int pass:{1,0}) {
            const auto c=pass?Ink:Lemon;
            const float margin=pass?4.5f:0.f;
            Dot(50,52,25+margin,c);
            for(int i=0;i<5;++i)
                for(float u=0;u<=1;u+=.02f)
                    Dot(50+std::sin(i*2*PI/5)*u*37,52-std::cos(i*2*PI/5)*u*37,
                        18-14*u+margin,c);
        }
        Eye(41,51); Eye(59,51);
    }
    void Paint(int i)
    {
        tile=i;
        switch(i) {
        case 0: Heart(); break;
        case 1:
            Face();
            for(float x:{34.f,66.f})
                Path({{x-9,46},{x,37},{x+9,46}},3.4f,Ink);
            Oval(50,64,21,13,Ink); Oval(50,70,12,5,0xff6a80);
            break;
        case 2:
            Stroke({{28,21},{37,57}},8,0xff6244);
            Stroke({{69,16},{62,54}},8,0xffcc37);
            Dot(40,79,11,Ink); Dot(40,79,6.6f,0xff6244);
            Dot(58,76,11,Ink); Dot(58,76,6.6f,0xffcc37);
            break;
        case 3:
            Face(0xff6445,0xd63c48); Eye(35,51); Eye(65,51);
            Path({{22,35},{44,45}},4,Ink); Path({{56,45},{78,35}},4,Ink);
            Path({{40,72},{50,66},{60,72}},3.5f,Ink);
            break;
        case 4:
            Face(0x91e7ff,0x48a3f6);
            for(float x:{34.f,66.f}) {
                Dot(x,43,16,Ink); Dot(x,43,12,White); Dot(x,43,5.5f,Ink);
            }
            Oval(50,70,7,9,Ink); break;
        case 5:
            Stroke({{30,71},{30,29},{78,18},{78,60}},5.6f,0x75daff);
            Stroke({{30,32},{78,21}},7,0x75daff);
            for(float x:{22.f,70.f}) {
                const float y=x==22?74.f:63.f;
                Oval(x,y,16,13,Ink); Oval(x,y,11,8,0x51caf7);
            }
            break;
        case 6:
            for(float x:{31.f,69.f}) {
                Oval(x,50,24,33,Ink); Oval(x,50,20,29,White);
                Oval(x-7,53,10,17,Ink); Dot(x-9,45,4,White);
            }
            break;
        case 7:
            Stroke({{28,34},{33,23},{46,18},{61,19},{71,27},{72,40},{64,49},{50,56},{49,60}},7,0x9e8bff);
            Dot(49,82,11,Ink); Dot(49,82,6.5f,0x9e8bff); break;
        case 8:
            Stroke({{14,52},{42,52},{14,82},{42,82}},4.5f,0x82caff);
            Stroke({{49,17},{84,17},{49,55},{84,55}},5.2f,0xc2acff); break;
        case 9:
            Face(0xffaa89,0xf0716a); Eye(39,48); Eye(63,48);
            Oval(27,61,9,5,0xf26369); Oval(74,61,9,5,0xf26369);
            Path({{40,70},{61,70}},3.3f,Ink); break;
        case 10:
            for(int border:{1,0}) {
                const uint32_t c=border?Ink:0xebeeff;
                const float k=border?4.5f:0;
                Dot(50,44,32+k,c);
                for(float x:{29.f,50.f,71.f})
                    Path({{x,42},{x,74}},11+k,c);
                Path({{35,62},{65,62}},14+k,c);
            }
            Eye(39,42); Eye(61,42); Oval(50,62,6,8,Ink); break;
        case 11:
            Face(); Eye(35,47); Path({{57,49},{64,43},{72,44}},3.4f,Ink);
            Smile(); break;
        case 12: Star(); break;
        case 13:
            for(int border:{1,0}) {
                for(float u=0;u<=1;u+=.01f)
                    Dot(50,16+44*u,5+24*u+(border?4.f:0.f),border?Ink:0x48cbff);
            }
            Path({{34,61},{35,54},{40,46}},4,White);
            break;
        case 14:
            Face(0xd6a3fc,0x9a62dc);
            for(float x:{35.f,65.f}) {
                Path({{x-7,39},{x+7,53}},3,Ink); Path({{x-7,53},{x+7,39}},3,Ink);
            }
            Path({{34,68},{43,63},{55,70},{65,65}},3,Ink); break;
        case 15:
            Face(0x88d7ff,0x4d95dc);
            for(float x:{34.f,66.f}) {
                Path({{x,47},{x,72}},6,0x4887ff); Eye(x,44);
            }
            Path({{40,73},{45,68},{55,68},{60,73}},3,Ink); break;
        }
    }
};
} // namespace

HRESULT Renderer::CreateEmoteAtlas()
{
    Canvas canvas;
    for(int i=0;i<16;++i) canvas.Paint(i);
#ifdef _WIN32
    return UploadTexture(Side,Side,DXGI_FORMAT_R8G8B8A8_UNORM,canvas.pixels.data(),Side*4,emoteAtlas);
#else
    return UploadTexture(Side,Side,false,canvas.pixels.data(),emoteAtlas);
#endif
}

} // namespace tee
