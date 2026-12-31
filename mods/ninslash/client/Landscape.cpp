#include "Art.h"

namespace ninslash::art {
namespace {

// All the scenery is static. Bake its lighting and silhouettes once, not
// hundreds of primitive draws (and constant buffer updates) per frame.
Color Shade(Color c, float k)
{
    return {c.r*k, c.g*k, c.b*k, c.a};
}

V3 Radial(float a)
{
    return {std::cos(a),0,std::sin(a)};
}

constexpr V3 X{1,0,0}, Z{0,0,1};

struct Landscape {
    explicit Landscape(const Arena &map) : arena(map) {}

    const Arena &arena;
    std::vector<Vertex> vertices;
    std::vector<std::pair<V3,float>> treeShadows;
    uint32_t seed{0xc8fa47};

    float Random(float a, float b)
    {
        seed = seed*1664525u + 1013904223u;
        return a + (b-a)*float(seed >> 8)/16777216.f;
    }

    void Triangle(V3 a, V3 b, V3 c, Color col)
    {
        vertices.insert(vertices.end(), {{a,Up,col},{b,Up,col},{c,Up,col}});
    }

    // The first pair of points forms the lower rim; the second pair
    // describes the next cross-section in the same direction.
    void Band(V3 a, V3 b, V3 c, V3 d, Color lower, Color upper)
    {
        vertices.insert(vertices.end(), {
            {a,Up,lower},{b,Up,lower},{c,Up,upper},
            {c,Up,upper},{b,Up,lower},{d,Up,upper}
        });
    }

    // Two hazy rings of fluted, flat-topped peaks around the playable area.
    // Their bases fade to the same blue as the procedural sky's horizon.
    void Mountains(float radius, float height)
    {
        const Color mist=Color::Hex(0xcfeaf9);
        for(int layer=0; layer<2; ++layer) {
            const Color rock=Color::Hex(layer ? 0x91a9c4 : 0xb1cde2);
            const float dist=radius*(layer ? 2.2f : 3.6f);
            for(int peak=0; peak<24; ++peak) {
                const float a=(peak+Random(-.3f,.3f))*PI/12;
                const V3 foot=Radial(a)*dist*Random(.95f,1.1f);
                const float size=dist*Random(.075f,.18f);
                const float h=height+dist*Random(.025f,.24f);
                const V3 summit=foot+Up*h+Radial(3*a)*size*.3f;
                V3 prev=Radial(0);
                for(int i=1; i<=9; ++i) {
                    const V3 edge=i==9 ? Radial(0) : Radial(i*2*PI/9)*Random(.84f,1.2f);
                    auto wall=[&](float t, float r, float y, V3 dir) {
                        return Lerp(foot,summit,t) + dir*(size*r) + Up*(y*size);
                    };
                    const Color facet=Shade(rock,Random(.94f,1.03f)+edge.x*.035f);
                    const V3 l=wall(.6f,.67f,0,prev), r=wall(.6f,.67f,0,edge);
                    const V3 tl=wall(1,.38f,-.17f,prev), tr=wall(1,.38f,-.17f,edge);
                    const V3 sl=wall(1,.22f,0,prev), sr=wall(1,.22f,0,edge);
                    Band(wall(0,1,-1.5f,prev),wall(0,1,-1.5f,edge),l,r,mist,facet);
                    Band(l,r,tl,tr,facet,facet);
                    Band(tl,tr,sl,sr,facet,Mix(facet,mist,.46f));
                    Triangle(sl,sr,summit,Mix(rock,mist,.58f));
                    prev=edge;
                }
            }
        }
    }

    // Rounded foliage with a cel-shaded lower lobe. Keep the highlights
    // on the sunward side even when the player circles the tree.
    void Crown(V3 p, float radius, Color leaf)
    {
        const int n=radius>.65f ? 12 : 7;
        const V3 top=p+Up*(.81f*radius), base=p-Up*(.77f*radius);
        for(int i=0; i<n; ++i) {
            V3 a=Radial(i*2*PI/n)*radius, b=Radial((i+1)*2*PI/n)*radius;
            auto rim=[&](V3 edge) { return p+edge*.97f+Up*(edge.z*.18f-.13f*radius); };
            const V3 bl=p+a*.68f-Up*(radius*.58f), br=p+b*.68f-Up*(radius*.58f);
            const V3 tl=p+a*.71f+Up*(radius*.61f), tr=p+b*.71f+Up*(radius*.61f);
            const Color light=Shade(leaf,.97f+.05f*(a.x-a.z)/radius);
            Triangle(base,bl,br,Shade(leaf,.61f));
            Band(bl,br,rim(a),rim(b),Shade(light,.64f),Shade(light,.79f));
            Band(rim(a),rim(b),tl,tr,light,Shade(light,1.045f));
            Triangle(top,tl,tr,Shade(leaf,1.08f));
        }
    }

    void Timber(V3 a, V3 b, float width, float taper, int sides=7)
    {
        V3 axis=Normalize(b-a);
        V3 right=Normalize(Cross(axis,std::abs(axis.y)>.9f ? V3{0,0,1} : Up));
        V3 front=Cross(right,axis);
        auto rim=[&](float t) { return (right*std::cos(t)+front*std::sin(t))*width; };
        V3 l=rim(PI/4);
        for(int i=1; i<=sides; ++i) {
            V3 r=rim(PI/4+2*PI*i/sides);
            const Color wood=Shade(Color::Hex(0x92552e),1+.16f*(r.x-r.z)/width);
            Band(a+l,a+r,b+l*taper,b+r*taper,Shade(wood,.79f),wood);
            Triangle(b,b+l*taper,b+r*taper,Color::Hex(0xcf9050));
            l=r;
        }
    }

    void Tree(V3 p, float s, V3 out)
    {
        treeShadows.emplace_back(p+V3{-.45f,0,.62f}*s,2.18f*s);
        V3 side=Cross(out,Up);
        V3 fork=p+(Up*1.55f+out*.4f+side*.16f)*s;
        V3 crown=fork+(out*.47f+Up*1.67f)*s;
        Timber(p-Up*.05f,fork,.32f*s,.62f);
        Timber(fork,crown,.2f*s,.45f);
        const Color leaf=Color::Hex(0x91c340);
        for(float direction : {-1.f,1.f}) {
            V3 branch=fork+(side*direction+out*.47f+Up*(.96f+.28f*direction))*s;
            Timber(fork,branch,.16f*s,.46f);
            Crown(branch+Up*(.33f*s),s*(1.04f+.12f*direction),Shade(leaf,1+.08f*direction));
        }
        Crown(crown+Up*(.36f*s),1.35f*s,Color::Hex(0xabcf4c));
        Crown(p+side*(s*.46f),.55f*s,leaf);
        Crown(p-side*(s*.37f),.71f*s,Shade(leaf,.94f));
    }

    void Fence(V3 p, V3 tangent, V3 out)
    {
        for(int i=-3; i<=3; ++i) {
            const V3 post=p+tangent*(i*.46f);
            Timber(post,post+Up*Random(.79f,1.04f),.155f,.95f,4);
        }
        for(float h : {.24f,.66f}) {
            V3 rail=p+out*.125f+Up*h;
            Timber(rail-tangent*1.6f,rail+tangent*1.6f,.083f,1,4);
        }
    }

    void Tuft(V3 p, float s)
    {
        const float angle=Random(0,PI*2);
        for(int i=0; i<4; ++i) {
            V3 dir=Radial(angle+i*1.7f);
            V3 width=Cross(dir,Up)*s*.22f;
            V3 root=p+dir*(s*.14f);
            V3 tip=p+(dir*Random(.3f,.92f)+Up*Random(.52f,1.23f))*s;
            Triangle(root-width,root+width,tip,Color::Hex(i%2 ? 0x7ab42c : 0xb6dc44));
        }
    }

    void Flower(V3 p, Color petal)
    {
        const V3 head=p+Up*.26f;
        Triangle(p-X*.022f,p+X*.022f,head,Color::Hex(0x537c2a));
        Triangle(p-Z*.022f,p+Z*.022f,head,Color::Hex(0x537c2a));
        for(int i=0; i<5; ++i) {
            V3 direction=Radial(i*2*PI/5);
            V3 side=Cross(direction,Up)*.065f;
            V3 tip=head+direction*.157f+Up*.075f;
            Triangle(head,tip-side,tip+side,petal);
            Triangle(head+Up*.075f,head+direction*.05f,head+Radial((i+1)*2*PI/5)*.05f,
                     Color::Hex(0xffbe2d));
        }
    }

    // Contact shade at retaining walls, plus a softer, offset shadow
    // under each floating island. No dynamic shadow map is needed.
    Color Grass(V3 p) const
    {
        float shade=0;
        for(const auto &box : arena.solids) {
            const float rise=box.high.y-p.y;
            if(rise<=.01f) continue;
            const float drop=std::max(0.f,box.low.y-p.y);
            const V3 q=p+V3{.22f,0,-.35f}*drop;
            const float dx=q.x-std::clamp(q.x,box.low.x,box.high.x);
            const float dz=q.z-std::clamp(q.z,box.low.z,box.high.z);
            const float span=1.25f+.14f*drop;
            const float strength=1.f/(1.f+.055f*drop);
            shade=std::max(shade,strength*(1-(dx*dx+dz*dz)/(span*span)));
        }
        for(const auto &[center,radius] : treeShadows)
            shade=std::max(shade,.72f*(1-LenSq(center-p)/(radius*radius)));
        float patch=.48f+.27f*std::sin(.84f*p.x+.33f*p.z)+.25f*std::cos(p.z*1.53f-p.x*.6f);
        const Color sun=Mix(Color::Hex(0x8fc439),Color::Hex(0xaad943),patch);
        return Mix(sun,Color::Hex(0x528d37),shade);
    }

    bool OnDevice(V3 point) const
    {
        return std::any_of(arena.devices.begin(),arena.devices.end(),[&](const Mechanism &d){
            const V3 v=point-d.at;
            return std::abs(v.y)<.4f && std::abs(v.x)<1.85f && std::abs(v.z)<d.halfLength+.6f;
        });
    }

    void Meadow(V3 p, float x, float z)
    {
        int nx=int(std::ceil(x)), nz=int(std::ceil(z));
        auto at=[&](int i, int j) {
            V3 q=p+V3{x*i/nx,0,z*j/nz};
            return Vertex{q,Up,Grass(q)};
        };
        for(int j=0; j<nz; ++j) {
            Vertex a=at(0,j), c=at(0,j+1);
            for(int i=1; i<=nx; ++i) {
                Vertex b=at(i,j), d=at(i,j+1);
                vertices.insert(vertices.end(), {a,c,b,c,d,b});
                a=b;
                c=d;
            }
        }
        for(int i=0; i<int(x*z*.09f); ++i) {
            V3 q=p+V3{x*Random(.05f,.95f),0,z*Random(.05f,.95f)};
            if(OnDevice(q)) continue;
            Tuft(q,Random(.1f,.25f));
            if(Random(0,1)>.86f)
                Flower(q,Color::Hex(i%2 ? 0xfff9e3 : 0xff7451));
        }
    }

    void Earth(V3 p, V3 along, V3 normal, float length, float height, bool grass)
    {
        const float light=.975f+.11f*normal.x-.075f*normal.z;
        const Color clay=Shade(Color::Hex(0xb57940),light);
        const Color rock=Shade(Color::Hex(0x885232),light);
        const Color moss=Shade(Color::Hex(0x608626),light);
        const Color lime=Shade(Color::Hex(0xa6da36),light);
        // A crisp grass lip and a saw-tooth shadow, both part of the
        // side wall itself. No coplanar strip rendered over the soil.
        const int n=grass ? int(std::ceil(length/.31f)) : 1;
        const float h=grass ? std::min(.37f,height*.42f) : 0;
        V3 a=p, l=a+Up*(height-h);
        for(int i=1; i<=n; ++i) {
            V3 b=p+along*(length*i/n);
            V3 r=b+Up*(height-h*((i%2 ? .78f : 1.13f)+Random(-.08f,.08f)));
            // A second terrace can start directly above just part of this
            // wall. Do not grow an artificial green seam across that part.
            const V3 rim=(a+b)*.5f+Up*height-normal*.07f;
            if(grass && std::any_of(arena.solids.begin(),arena.solids.end(),[rim](const Terrain &box) {
                return box.low.y<=rim.y+.01f && box.high.y>rim.y+.01f &&
                       rim.x>=box.low.x && rim.x<=box.high.x && rim.z>=box.low.z && rim.z<=box.high.z;
            })) {
                Band(a,b,a+Up*height,b+Up*height,rock,rock);
                a=b;
                l=r;
                continue;
            }
            Band(a,b,l,r,rock,clay);
            if(grass) {
                const V3 lip=Up*(.23f*h);
                const V3 stem=Up*(.51f*h);
                const V3 ridge=Up*(height-.12f*h);
                Band(l,r,l+lip,r+lip,Shade(rock,.8f),rock);
                Band(l+lip,r+lip,l+stem,r+stem,moss,Shade(lime,.88f));
                Band(l+stem,r+stem,a+ridge,b+ridge,lime,lime);
                Band(a+ridge,b+ridge,a+Up*height,b+Up*height,lime,Color::Hex(0xd5f568));
                if(i%3==1 && length>.65f)
                    Tuft(rim,Random(.12f,.26f));
            }
            a=b;
            l=r;
        }
        // A few embedded stones pick up a sliver of light on their upper
        // faces. They are deliberately much smaller than ledge silhouettes.
        for(int i=0; i<int(length*(height-h)*.55f); ++i) {
            float w=std::min({length*.13f,(height-h)*.17f,Random(.055f,.235f)});
            V3 center=p+along*Random(w,length-w)+Up*Random(w,height-h*1.3f-w);
            V3 left=center-along*w, right=center+along*(w*.84f);
            V3 peak=center+normal*(w*.3f), base=center-Up*(w*.56f);
            V3 ridge=center+Up*(w*.49f)+along*(w*.31f);
            const Color chip=Mix(rock,clay,Random(.08f,.9f));
            Triangle(left,peak,ridge,Shade(chip,1.08f));
            Triangle(ridge,peak,right,Shade(chip,1.16f));
            Triangle(left,base,peak,Shade(chip,.86f));
            Triangle(peak,base,right,Shade(chip,.93f));
        }
    }

    struct Rect {
        float x,y,w,h;
    };

    // Clip a box face to the exterior of the union. In particular, the
    // terraces touch and share planes; overlapping quads there would shimmer
    // and put tufts of grass inside the neighboring step.
    std::vector<Rect> Visible(size_t index, V3 p, V3 u, V3 v, V3 normal) const
    {
        const V3 span=arena.solids[index].high-arena.solids[index].low;
        std::vector<Rect> faces{{0,0,Dot(span,u),Dot(span,v)}};
        for(size_t i=0; i<arena.solids.size() && !faces.empty(); ++i) {
            if(i==index) continue;
            const V3 lo=arena.solids[i].low-p, hi=arena.solids[i].high-p;
            float a=Dot(lo,normal), b=Dot(hi,normal);
            if(a>b) std::swap(a,b);
            if(a>.001f || b<-.001f || (b<=.001f && i>index)) continue;
            std::vector<Rect> next;
            for(Rect f : faces) {
                const float x=std::max(f.x,Dot(lo,u)), y=std::max(f.y,Dot(lo,v));
                const float r=std::min(f.x+f.w,Dot(hi,u)), t=std::min(f.y+f.h,Dot(hi,v));
                if(r-x<=.001f || t-y<=.001f) {
                    next.push_back(f);
                    continue;
                }
                if(x-f.x>.001f) next.push_back({f.x,f.y,x-f.x,f.h});
                if(f.x+f.w-r>.001f) next.push_back({r,f.y,f.x+f.w-r,f.h});
                if(y-f.y>.001f) next.push_back({x,f.y,r-x,y-f.y});
                if(f.y+f.h-t>.001f) next.push_back({x,t,r-x,f.y+f.h-t});
            }
            faces.swap(next);
        }
        return faces;
    }

    void Island(size_t index)
    {
        const auto &block=arena.solids[index];
        const V3 base=block.low, span=block.high-base;
        const V3 top=base+Up*span.y;
        for(Rect f : Visible(index,top,X,Z,Up))
            Meadow(top+X*f.x+Z*f.y,f.w,f.h);
        for(Rect f : Visible(index,base,X,Z,-Up)) {
            V3 p=base+X*f.x+Z*f.y;
            Band(p,p+X*f.w,p+Z*f.h,p+X*f.w+Z*f.h,Color::Hex(0x724327),Color::Hex(0x633d28));
        }
        for(V3 n : {X,-X,Z,-Z}) {
            const V3 start=base+n*std::max(0.f,Dot(span,n));
            const V3 tangent=n.x==0 ? X : Z;
            for(Rect f : Visible(index,start,tangent,Up,n)) {
                V3 p=start+tangent*f.x+Up*f.y;
                Earth(p,tangent,n,f.w,f.h,std::abs(f.y+f.h-span.y)<.001f);
            }
        }
    }

    V3 PlantAt(float x, float z, float ceiling=50.f) const
    {
        return {x,arena.SurfaceBelow({x,ceiling,z}),z};
    }

    void Garden()
    {
        // Keep large crowns on the outer edges, with trunks leaning out
        // over the valley. The middle of the bridge stays open for aiming.
        Tree(PlantAt(-18,-16),1.27f,-Z);
        Tree(PlantAt(23,-12),1.08f,-Z);
        Tree(PlantAt(10,-19),.94f,-Z);
        Tree(PlantAt(34,8),1.14f,X);
        Tree(PlantAt(-34,1),.97f,-X);
        Tree(PlantAt(-34,-18,7),1.36f,-X);
        Tree(PlantAt(-19,20,7),1.23f,Z);
        Tree(PlantAt(27,20,7),1.42f,Z);
        Tree(PlantAt(34,-19,10),1.03f,X);
        Tree(PlantAt(14,20,1),1.17f,Z);
        Tree(PlantAt(-3,-20,1),1.38f,-Z);
        Tree(PlantAt(9,14,13),.89f,Z);

        Fence(PlantAt(-1.9f,-5.55f),X,-Z);
        Fence(PlantAt(5.8f,-5.55f),X,-Z);
        Fence(PlantAt(-23,-16.5f),X,-Z);
        Fence(PlantAt(34.7f,-15,10),Z,X);
        Fence(PlantAt(-11,21.6f,7),X,Z);
        Fence(PlantAt(13,14.6f,13),X,Z);
        for(V3 p : {PlantAt(-7.8f,-4.6f),PlantAt(12.4f,-5.2f),PlantAt(13.7f,6),
                    PlantAt(-18,-3.7f),PlantAt(-8,-19),PlantAt(22,8),PlantAt(-22,15,15),
                    PlantAt(-13,21,7),PlantAt(9,-20,10),PlantAt(7,21,1)}) {
            Crown(p,.88f,Color::Hex(0x7db238));
            Crown(p+X*.77f,.6f,Color::Hex(0x99c946));
            Flower(p+Z*.85f,Color::Hex(0xff7451));
            Flower(p+X*.55f+Z*.8f,Color::Hex(0xfff6ce));
        }
    }

    void Build()
    {
        vertices.reserve(240000);
        if(Generated(arena.id)) {
            seed=uint32_t(arena.id);
            for(const auto &box:arena.solids) {
                const V3 size=box.high-box.low;
                if(box.high.y<=0 || size.x<8 || size.z<8) continue;
                const V3 corner{box.low.x+1,box.high.y,box.low.z+1};
                if(!OnDevice(corner)) {
                    if(Random(0,1)<.46f) Tree(corner,.68f,-Z);
                    else Crown(corner,.56f,Color::Hex(0x87bf39));
                }
                if(!OnDevice(box.high-X-Z)) Flower(box.high-X-Z,Color::Hex(0xff7451));
            }
        } else Garden();
        for(size_t i=0; i<arena.solids.size(); ++i)
            Island(i);
        Mountains(std::hypot(arena.halfWidth,arena.halfDepth),16.f);
    }
};

} // namespace

void DrawTitleIsland(Renderer &r)
{
    if(!r.titleIsland.vertices) {
        Arena map;
        map.solids={{{-3,-2,-3},{3,0,1.5f}},{{-10,-3,-10},{-4,-.5f,-6}}};
        Landscape scene(map);
        scene.Island(0);
        scene.Island(1);
        scene.Mountains(19,-3);
        scene.Tree({2.1f,0,-1.7f},.82f,X);
        scene.Tree({-5,-.5f,-8},1.15f,-X);
        scene.Crown({-1.8f,0,-.7f},.58f,Color::Hex(0x87bf39));
        scene.Flower({1.28f,0,.53f},Color::Hex(0xff7451));
        scene.Flower({1.58f,0,.64f},Color::Hex(0xfff6ce));
        scene.Tuft({-.98f,0,.77f},.24f);
        if(FAILED(r.CreateMesh(r.titleIsland,scene.vertices))) {
            r.error="Could not upload title scene";
            return;
        }
    }
    r.Draw(r.titleIsland,M4::Identity(),{},0,Paint::Flat);
}

void DrawLandscape(Renderer &r, const Simulation &game)
{
    if(game.arena.id==ArenaId::Baseplate) return;
    if(r.landscapeId!=int(game.arena.id)) {
        r.landscape={};
        r.landscapeId=int(game.arena.id);
    }
    if(!r.landscape.vertices) {
        Landscape scene(game.arena);
        scene.Build();
        if(FAILED(r.CreateMesh(r.landscape,scene.vertices))) {
            r.error="Could not upload the landscape";
            return;
        }
    }
    r.Draw(r.landscape,M4::Identity(),{},0,Paint::Flat);
}

} // namespace ninslash::art
