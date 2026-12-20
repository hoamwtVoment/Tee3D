#include "CreditModels.h"
#include "Art.h"

namespace tee::art {
namespace {

constexpr Color Ink=Color::Hex(0x0c0910);

// The neutral Spider Girl sprite has two broad, tapered shapes per side.
// Wrap their outlines around the head so the far pair stays flush in profile.
void MakeSpiderEyes(Renderer &r,Mesh &mesh)
{
    struct Row { float down,halfWidth; };
    constexpr Row profile[]={{0,.67f},{.035f,.89f},{.11f,1},{.46f,.98f},
                             {.71f,.87f},{.87f,.69f},{.96f,.42f},{1,.12f}};
    std::vector<Vertex> v;
    for(float side:{-1.f,1.f}) {
        for(bool outer:{false,true}) {
            auto point=[&](Row row,float u) {
                const float mid=side*(outer ? .625f-.046f*row.down : .205f-.012f*row.down);
                const float angle=mid+u*row.halfWidth*(outer ? .183f : .179f);
                const float y=.224f-row.down*(outer ? .263f : .395f);
                const float radius=std::sqrt(.642f*.642f-y*y);
                const V3 p={radius*std::sin(angle),y,radius*std::cos(angle)};
                return Vertex{p,Normalize(p),{}};
            };
            for(size_t j=1;j<std::size(profile);++j) {
                for(int i=-3;i<3;++i) {
                    const float left=i/3.f,right=(i+1)/3.f;
                    const auto a=point(profile[j],left),b=point(profile[j],right);
                    const auto c=point(profile[j-1],right),d=point(profile[j-1],left);
                    v.insert(v.end(),{a,b,c,a,c,d});
                }
            }
        }
    }
    if(FAILED(r.CreateMesh(mesh,v))) r.error="Could not upload spider eyes";
}

// Paint the white blaze directly along the spherical surface. The upper edge
// rises between the eyes; both sides sweep back into the tufts at the cheeks.
void MakeBlaze(Renderer &r,Mesh &mesh)
{
    constexpr int slices=64,rows=16;
    std::vector<Vertex> v;
    v.reserve(slices*rows*6);
    auto point=[](int i,int j) {
        const float a=(float(i)/slices-.5f)*3.58f;
        const float t=std::abs(a);
        const float peak=.52f*std::exp(-6.f*t*t);
        const float cheek=.14f*std::exp(-18.f*(t-1.14f)*(t-1.14f));
        const float y=std::lerp(-PI*.5f,-.4f+peak+cheek,float(j)/rows);
        const V3 n={std::sin(a)*std::cos(y),std::sin(y),std::cos(a)*std::cos(y)};
        return Vertex{n*.806f,n,{}};
    };
    for(int i=0;i<slices;++i) {
        for(int j=0;j<rows;++j) {
            const auto a=point(i,j),b=point(i+1,j),c=point(i+1,j+1),d=point(i,j+1);
            v.insert(v.end(),{a,b,c,a,c,d});
        }
    }
    if(FAILED(r.CreateMesh(mesh,v))) r.error="Could not upload gallery markings";
}

// Right is screen-right for someone looking directly at the figure. Keeping
// the details in this frame lets the entire silhouette turn with the gaze.
struct Figure {
    Renderer &r;
    V3 feet, center, right, front;
    float blink;

    V3 At(float x,float y,float z) const
    {
        return center+right*x+Up*y+front*z;
    }

    void Ellipse(V3 at,V3 size,Color color,float outline=0,float angle=0) const
    {
        const V3 x=right*std::cos(angle)+Up*std::sin(angle);
        r.Draw(r.puff,Basis(x*size.x,Cross(front,x)*size.y,front*size.z,at),color,outline);
    }

    // Fit paint to each point on the spherical head rather than drawing a
    // single flat face. Width and height are diameters along its tangent plane.
    void Spot(V3 direction,float radius,float width,float height,Color color) const
    {
        const V3 n=Normalize(direction);
        const V3 x=Normalize(Cross(Up,n));
        r.Draw(r.puff,Basis(x*width,Cross(n,x)*height,n*.065f,center+n*radius),color,0,Paint::Flat);
    }

    void Ears(Color outer,Color inner,Color tuft,bool tall=false) const
    {
        for(float s : {-1.f,1.f}) {
            const V3 tip=At(s*.62f,tall ? .94f : .847f,tall ? .04f : .11f);
            const V3 axis=Normalize(Up+right*(s*.42f));
            const V3 across=Cross(axis,front);
            // Local +Z is the point of a spike. A flattened cross-section
            // makes the inner ear visible from the side without a second rim.
            auto ear=[&](float width,float depth,float length,V3 point,Color color,float ink) {
                r.Draw(r.spike,Basis(across*width,-front*depth,axis*length,point-axis*(length*.5f)),color,ink);
            };
            ear(.71f,.44f,.69f,tip,outer,tall ? .041f : .029f);
            ear(.43f,.21f,.49f,tip-axis*.12f+front*.09f,inner,0);
            ear(.19f,.12f,.28f,tip-axis*.25f+front*.145f,tuft,0);
        }
    }

    void Paws(Color footColor,Color hands) const
    {
        for(float s : {-1.f,1.f}) {
            const V3 toe=Normalize(front+right*(.18f*s));
            const V3 at=feet+right*(.378f*s)+Up*.222f+front*.12f;
            r.Draw(r.sphere,Basis(Cross(Up,toe)*.699f,Up*.356f,toe*.914f,at),footColor,.044f);
            Ellipse(At(.773f*s,-.197f,.17f),{.368f,.337f,.394f},hands,.039f);
        }
    }

    void Default() const
    {
        Oval(r,center,{1.6f,1.6f,1.6f},Sand.body,.06f);
        Paws(Sand.feet,Sand.hands);
        for(float s : {-1.f,1.f})
            Spot(front+Up*.13f+right*(s*.226f),.798f,.244f,.48f*blink,Ink);
    }

    void Slippers(bool hat) const
    {
        for(float s:{-1.f,1.f}) {
            const V3 toe=Normalize(front+right*(.23f*s));
            const V3 across=Cross(Up,toe);
            const V3 at=feet+right*(.395f*s)+Up*.219f+front*.32f;
            const auto sole=Color::Hex(hat ? 0x0f1962 : 0xeaf4f2);
            r.Draw(r.sphere,Basis(across*.84f,Up*.358f,toe*.99f,at),sole,.04f,Paint::Flat);
            if(!hat) continue;
            const V3 pad=at+toe*.349f+Up*.029f;
            r.Draw(r.puff,Basis(across*.59f,Up*.244f,toe*.316f,pad),Color::Hex(0x4668a5),0,Paint::Flat);
            for(float dx:{-.138f,0.f,.138f}) {
                const V3 dot=pad+across*dx+Up*(dx==0 ? .04f : .002f)+toe*(dx==0 ? .145f : .128f);
                Oval(r,dot,{.081f,.096f,.06f},Color::Hex(0x66d5de),0,Paint::Flat);
            }
        }
    }

    void Kitty(CreditSkin skin) const
    {
        const bool grey=skin==CreditSkin::GreyKitty;
        // bau wears the original bluekitty palette. kg's custom body and
        // feet use a dark neutral tint, including the paw and cheek markings.
        const auto body=Color::Hex(grey ? 0x505052 : 0xafdce1);
        const auto shade=Color::Hex(grey ? 0x38383b : 0x68bee9);
        const auto light=Color::Hex(grey ? 0x69696b : 0xeaf4f2);
        const auto eyes=Color::Hex(grey ? 0x202022 : 0x004e70);
        Oval(r,center,{1.6f,1.6f,1.6f},body,grey ? .054f : .037f,grey ? Paint::Toon : Paint::Flat);
        if(!grey) {
            const auto rim=skin==CreditSkin::Coala ? 0x9bc7ce : 0x69bde9;
            Oval(r,center-Up*.04f-front*.044f,{1.598f,1.565f,1.59f},Color::Hex(rim),0,Paint::Flat);
        }
        if(skin==CreditSkin::Coala) {
            for(float s:{-1.f,1.f}) {
                const V3 ear=At(.575f*s,.47f,0);
                Ellipse(ear,{.674f,.674f,.37f},body,.029f);
                Ellipse(ear+front*.115f,{.478f,.478f,.18f},Color::Hex(0x8bb2b7));
            }
        } else Ears(body,shade,light,grey);
        if(grey) Paws(light,light);
        else Slippers(false);
        for(float s : {-1.f,1.f}) {
            if(grey) {
                Spot(front+Up*.135f+right*(s*.223f),.799f,.236f,.48f*blink,eyes);
                for(V3 dot : {V3{.34f,-.19f,1},V3{.74f,-.26f,1},V3{.55f,-.66f,1}})
                    Spot(front+right*(dot.x*s)+Up*dot.y,.799f,.107f,.107f,light);
                continue;
            }
            const V3 gaze=front+Up*.087f+right*(s*.201f);
            Spot(gaze,.799f,.257f,.49f*blink,eyes);
            for(V3 dot : {V3{.34f,-.28f,1},V3{.95f,-.33f,1},V3{.64f,-.85f,1}})
                Spot(front+right*(dot.x*s)+Up*dot.y,.799f,.092f,.092f,light);
        }
    }

    void Hat(Mesh &markings) const
    {
        const auto blue=Color::Hex(0x5e86cb);
        const auto navy=Color::Hex(0x0f1962);
        const auto indigo=Color::Hex(0x4853a3);
        const auto white=Color::Hex(0xfffaff);
        Oval(r,center,{1.6f,1.6f,1.6f},blue,.044f,Paint::Flat);
        Ears(blue,navy,white,true);
        Slippers(true);
        if(!markings.vertices) MakeBlaze(r,markings);
        if(markings.vertices) r.Draw(markings,Basis(right,Up,front,center),white,0,Paint::Flat);
        for(float s : {-1.f,1.f}) {
            const V3 tuft=Normalize(right*s+Up*.37f);
            for(int k=0;k<2;++k) {
                const V3 p=At(s*(.703f-.037f*k),-.17f-.15f*k,.16f);
                r.Draw(r.spike,Basis(Cross(tuft,front)*.24f,-front*.34f,tuft*.47f,p),
                       k ? white : blue,.017f,Paint::Flat);
            }
            const V3 gaze=front+right*(s*.27f)+Up*.048f;
            Spot(gaze,.81f,.201f,.327f*blink,Ink);
            Spot(front+right*(s*.54f)-Up*.167f,.81f,.26f,.098f,Color::Hex(0xffb9ac));
        }
        // The slate-blue top hat lists towards the viewer's left. Its rim,
        // crown and band all share a local axis through the side of the head.
        const V3 axis=Normalize(Up-right*.56f);
        const V3 brim=center+axis*.675f+front*.307f;
        auto layer=[&](float height,float width,float length,Color color,float ink) {
            r.Draw(r.stick,Basis(Cross(axis,front)*width,-front*width,axis*length,brim+axis*height),color,ink);
        };
        layer(0,1.57f,.094f,indigo,.039f);
        layer(.248f,.589f,.454f,indigo,.032f);
        layer(.131f,.635f,.137f,navy,0);
        layer(.137f,.641f,.065f,Color::Hex(0x96b9ff),0);
        layer(.467f,.643f,.07f,indigo,.022f);
    }

    void Spider(Mesh &eyes) const
    {
        // The Small variant has a reduced head and angular legs instead of
        // ordinary Tee feet. Three offset knee joints branch out on each side.
        const auto leg=Color::Hex(0x393939);
        const auto pink=Color::Hex(0xdb83b2);
        Oval(r,center,{1.27f,1.27f,1.27f},Color::Hex(0x3f3f3f),.059f,Paint::Flat);
        for(float s : {-1.f,1.f}) {
            for(int i=-1;i<=1;++i) {
                const float span=i==0 ? 1.09f : .83f;
                const V3 knee=At(s*span*.73f,-.17f,i*.49f);
                const V3 tip=feet+right*(s*span)+Up*.025f+front*(i*.73f);
                const V3 root=At(s*.33f,-.43f,i*.34f);
                for(V3 end:{root,tip}) {
                    const V3 axis=Normalize(end-knee);
                    const V3 x=Normalize(Cross(Up,axis));
                    r.Draw(r.spike,Basis(x*.20f,Cross(axis,x)*.205f,end-knee,(knee+end)*.5f),
                           leg,.026f,Paint::Flat);
                }
            }
        }
        if(!eyes.vertices) MakeSpiderEyes(r,eyes);
        // Compensate for the curvature as the eyes close towards the equator.
        const float expand=1+.06f*(1-blink*blink);
        if(eyes.vertices) r.Draw(eyes,Basis(right*expand,Up*blink,front*expand,center),
                                 Color::Hex(0xff0000),0,Paint::Flat);
        const V3 knot=At(-.314f,.505f,.334f);
        const V3 ribbon=Normalize(right+Up*.57f);
        for(float s : {-1.f,1.f}) {
            const V3 axis=ribbon*s;
            r.Draw(r.spike,Basis(Cross(axis,front)*.383f,-front*.172f,axis*.437f,
                                 knot-axis*.218f),pink,.025f);
        }
        Ellipse(knot+front*.051f,{.246f,.235f,.192f},pink,.023f);
    }
};

} // namespace

void DrawCreditModel(Renderer &r,CreditSkin skin,V3 feet,V3 front,float time,CreditMarkings &markings)
{
    const float phase=std::fmod(time+std::abs(feet.x*.413f+feet.z*.228f),5.3f);
    const float blink=std::clamp(std::abs(phase-3.72f)*17.f,.06f,1.f);
    const float height=skin==CreditSkin::Spider ? .816f : Simulation::BodyOffset.y;
    // A slight three-quarter pose keeps the far paw behind the near one.
    if(skin==CreditSkin::Kitty || skin==CreditSkin::Coala || skin==CreditSkin::Hat || skin==CreditSkin::Spider)
        front=Normalize(front+Cross(Up,front)*.42f);
    const Figure figure{r,feet,feet+Up*height,Cross(Up,front),front,blink};
    switch(skin) {
    case CreditSkin::Default:    figure.Default(); break;
    case CreditSkin::Hat:        figure.Hat(markings.blaze); break;
    case CreditSkin::Spider:     figure.Spider(markings.spiderEyes); break;
    case CreditSkin::Kitty:
    case CreditSkin::GreyKitty:
    case CreditSkin::Coala:     figure.Kitty(skin); break;
    }
}

} // namespace tee::art
