#include "CreditModels.h"
#include "Art.h"

namespace tee::art {
namespace {

constexpr Color Ink=Color::Hex(0x0c0910);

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

    void Ears(Color outer,Color inner,Color tuft) const
    {
        for(float s : {-1.f,1.f}) {
            const V3 tip=At(s*.62f,.94f,.04f);
            const V3 axis=Normalize(Up+right*(s*.42f));
            const V3 across=Cross(axis,front);
            // Local +Z is the point of a spike. A flattened cross-section
            // makes the inner ear visible from the side without a second rim.
            auto ear=[&](float width,float depth,float length,V3 point,Color color,float ink) {
                r.Draw(r.spike,Basis(across*width,-front*depth,axis*length,point-axis*(length*.5f)),color,ink);
            };
            ear(.71f,.44f,.69f,tip,outer,.041f);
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

    void Kitty(CreditSkin skin) const
    {
        const bool grey=skin==CreditSkin::GreyKitty;
        // bau wears the original bluekitty palette. kg's custom body and
        // feet use a dark neutral tint, including the paw and cheek markings.
        const auto body=Color::Hex(grey ? 0x505052 : 0xafdce1);
        const auto shade=Color::Hex(grey ? 0x38383b : 0x68bee9);
        const auto light=Color::Hex(grey ? 0x69696b : 0xeaf4f2);
        const auto eyes=Color::Hex(grey ? 0x202022 : 0x004e70);
        Oval(r,center,{1.6f,1.6f,1.6f},body,.054f);
        if(skin==CreditSkin::Coala) {
            for(float s:{-1.f,1.f}) {
                const V3 ear=At(.58f*s,.49f,0);
                Ellipse(ear,{.7f,.7f,.37f},body,.045f);
                Ellipse(ear+front*.115f,{.49f,.49f,.18f},Color::Hex(0x8bb2b7));
            }
        } else Ears(body,shade,light);
        Paws(light,light);
        for(float s : {-1.f,1.f}) {
            const V3 gaze=front+Up*.135f+right*(s*.223f);
            Spot(gaze,.799f,.236f,.48f*blink,eyes);
            if(!grey && blink>.7f) Spot(gaze,.833f,.061f,.196f,{});
            for(V3 dot : {V3{.34f,-.19f,1},V3{.74f,-.26f,1},V3{.55f,-.66f,1}})
                Spot(front+right*(dot.x*s)+Up*dot.y,.799f,.107f,.107f,light);
        }
    }

    void Hat() const
    {
        const auto blue=Color::Hex(0x5e86cb);
        const auto navy=Color::Hex(0x0f1962);
        const auto indigo=Color::Hex(0x4853a3);
        const auto white=Color::Hex(0xfffaff);
        Oval(r,center,{1.6f,1.6f,1.6f},blue,.051f);
        Ears(blue,navy,white);
        Paws(indigo,blue);
        // White bib, a high central blaze and pointed side tufts.
        Ellipse(At(0,-.365f,.49f),{1.26f,.81f,.56f},white);
        Ellipse(At(0,-.19f,.685f),{.56f,.65f,.26f},white);
        for(float s : {-1.f,1.f}) {
            Ellipse(At(s*.57f,-.30f,.27f),{.67f,.24f,.44f},blue,0,s*.31f);
            Ellipse(At(s*.46f,-.41f,.44f),{.57f,.19f,.33f},white,0,s*.31f);
            const V3 gaze=front+right*(s*.29f)+Up*.085f;
            Spot(gaze,.812f,.225f,.435f*blink,Ink);
            if(blink>.7f) Spot(gaze+Up*.104f,.837f,.074f,.114f,white);
            Spot(front+right*(s*.62f)-Up*.18f,.81f,.23f,.094f,Color::Hex(0xffb9ac));
        }
        // The slate-blue top hat lists towards the viewer's left. Its rim,
        // crown and band all share a local axis through the side of the head.
        const V3 axis=Normalize(Up-right*.56f);
        const V3 brim=center+axis*.728f+front*.075f;
        auto layer=[&](float height,float width,float length,Color color,float ink) {
            r.Draw(r.stick,Basis(Cross(axis,front)*width,-front*width,axis*length,brim+axis*height),color,ink);
        };
        layer(0,1.36f,.094f,indigo,.039f);
        layer(.248f,.589f,.454f,indigo,.032f);
        layer(.131f,.635f,.137f,navy,0);
        layer(.137f,.641f,.065f,Color::Hex(0x96b9ff),0);
        layer(.467f,.643f,.07f,indigo,.022f);
    }

    void Spider() const
    {
        // The Small variant has a reduced head and angular legs instead of
        // ordinary Tee feet. Three offset knee joints branch out on each side.
        const auto leg=Color::Hex(0x19181d);
        const auto pink=Color::Hex(0xdb83b2);
        Oval(r,center,{1.27f,1.27f,1.27f},Color::Hex(0x3f3f3f),.059f);
        for(float s : {-1.f,1.f}) {
            for(int i=-1;i<=1;++i) {
                const float span=i==0 ? 1.03f : .83f;
                const V3 knee=At(s*span*.83f,-.24f+i*.065f,i*.42f);
                const V3 tip=feet+right*(s*span)+Up*.069f+front*(i*.62f);
                Rod(r,At(s*.39f,-.32f,i*.24f),knee,.146f,leg,.023f);
                Rod(r,knee,tip,.108f,leg,.021f);
                Ellipse(knee,{.171f,.166f,.165f},leg,.013f);
            }
            const V3 gaze=front+right*(s*.235f)+Up*.025f;
            Spot(gaze,.636f,.227f,.347f*blink,Color::Hex(0xff0000));
            if(blink>.7f) Spot(gaze,.664f,.057f,.126f,{});
        }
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

void DrawCreditModel(Renderer &r,CreditSkin skin,V3 feet,V3 front,float time)
{
    const float phase=std::fmod(time+std::abs(feet.x*.413f+feet.z*.228f),5.3f);
    const float blink=std::clamp(std::abs(phase-3.72f)*17.f,.06f,1.f);
    const float height=skin==CreditSkin::Spider ? .816f : Simulation::BodyOffset.y;
    const Figure figure{r,feet,feet+Up*height,Cross(Up,front),front,blink};
    switch(skin) {
    case CreditSkin::Default:    figure.Default(); break;
    case CreditSkin::Hat:        figure.Hat(); break;
    case CreditSkin::Spider:     figure.Spider(); break;
    case CreditSkin::Kitty:
    case CreditSkin::GreyKitty:
    case CreditSkin::Coala:     figure.Kitty(skin); break;
    }
}

} // namespace tee::art
