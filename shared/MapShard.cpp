#include "Simulation.h"

namespace tee {
namespace {
constexpr V3 up{0,1,0};
constexpr float clearance=MapShard::Bound;
constexpr float maxSway=.96f;

float Sample(uint32_t key)
{
    uint32_t n=(key+1)*0x9e3779b9u;
    n=(n^(n>>16))*0x7feb352du;
    n=(n^(n>>15))*0x846ca68bu;
    return float((n^(n>>16))>>8)/16777216.f;
}

// The authority samples the height, not the renderer. Send the result in
// the existing lift field so a rider, a hook and a late joiner all agree.
float Peak(const MapShard &s)
{
    return std::max(s.depth+2.95f,5.3f+3.46f*Sample(s.seed+13));
}

float Hover(const MapShard &s,float age)
{
    const float angle=age*(1.27f+1.15f*Sample(s.seed+27))+6.28f*Sample(s.seed+37);
    const float wave=.76f*std::sin(angle)+.24f*std::sin(1.83f*angle+1.4f);
    return Peak(s)+std::lerp(.58f,maxSway,Sample(s.seed+41))*wave;
}

// Only cut fully exposed columns. Leave a rim on narrow ledges, spare
// spawn and the shrine, and reserve headroom for a standing passenger.
bool FindSlice(const Arena &map,const Shrine &d,int pulse,MapShard &piece)
{
    const auto pose=d.Pose();
    for(int attempt=0;attempt<38;++attempt) {
        const uint32_t key=pulse*883u+attempt*31u;
        const float a=d.yaw+1.04f+2.4f*pulse+2.39996f*attempt+
                      (key ? .96f*(Sample(key)-.5f) : 0.f);
        // Keep the close orbit clear. A chunk directly under the camera
        // used to mask the roof in F7 and push the boom through the Tee.
        const float radius=key ? 9.35f+Sample(key+2)*std::min(25.f,6.f+pulse*1.8f)+attempt*.57f : 9.35f;
        V3 p=d.origin+V3{std::sin(a)*radius,0,-std::cos(a)*radius};
        // Older shards1 rooms used seeds below 0xd000. Preserve their
        // outlines on new viewers without expanding the snapshot.
        piece.seed=uint16_t(0xd000+int(Sample(key+3)*0x3000));
        piece.Shape();
        float extent=.03f;
        for(int i=0;i<piece.edges;++i) extent=std::max(extent,Len(piece.rim[i])+.03f);
        if(std::abs(p.x)>map.halfWidth-extent || std::abs(p.z)>map.halfDepth-extent) continue;
        const V3 local=pose.Local(p-pose.base);
        if(std::abs(local.x)<12 && std::abs(local.z)<9) continue;
        float depth=2.35f;
        p.y=0;
        for(const auto &b:map.solids) {
            if(p.x<b.low.x || p.x>b.high.x || p.z<b.low.z || p.z>b.high.z ||
               b.high.y<0 || b.high.y>d.origin.y+6 || b.high.y<p.y) continue;
            p.y=b.high.y;
            depth=p.y>0 ? b.high.y-b.low.y : 2.35f;
        }
        if(!d.Contains(p) || depth<1 || depth>4.7f || LenSq(p-map.spawn)<16) continue;
        piece.depth=depth;
        bool free=true;
        for(const auto &b:map.solids) {
            if(b.high.x<=p.x-extent || b.low.x>=p.x+extent ||
               b.high.z<=p.z-extent || b.low.z>=p.z+extent) continue;
            if(b.high.y>p.y && b.low.y<p.y+Peak(piece)+maxSway+2.5f) free=false;
            if(b.high.y==p.y && (b.low.x>p.x-extent || b.high.x<p.x+extent ||
                                b.low.z>p.z-extent || b.high.z<p.z+extent)) free=false;
        }
        for(const auto &old:map.shards)
            if(std::hypot(p.x-old.home.x,p.z-old.home.z)<extent+clearance+.32f) free=false;
        if(!free) continue;
        piece.home=p;
        piece.source=d.origin;
        piece.lift=Hover(piece,d.age);
        return true;
    }
    return false;
}
}

void MapShard::Shape()
{
    // Unequal chords, off-centre long axes and skewed ends give each
    // fracture its own silhouette. Convexity keeps the half-plane
    // collision and shader clipping exact even on narrow tips.
    const bool legacy=seed<0xd000;
    edges=legacy ? 6 : 5+int(4*Sample(seed+2));
    const float a=seed*.0183f;
    const V3 x{std::cos(a),0,std::sin(a)},z{-x.z,0,x.x};
    if(legacy) {
        for(int i=0;i<edges;++i) {
            const float angle=i*(PI/3)+.19f*std::sin(seed*.1f+i*2.34f);
            rim[i]=x*(2.35f*std::cos(angle))+z*(1.62f*std::sin(angle));
        }
    } else {
        // Two long cuts through the slab; spend the remaining arc on
        // short chipped corners. Equal-angle sampling looked like drums.
        const float length=2.28f+.80f*Sample(seed+6),back=1.77f+.72f*Sample(seed+5);
        const float width=1.59f+.37f*Sample(seed+9);
        const float first=1.55f+.19f*Sample(seed+60),second=1.31f+.27f*Sample(seed+61);
        const int split=1+int((edges-2)*Sample(seed+59));
        std::array<float,MaxEdges> weights{};
        float sum=0;
        for(int i=1;i<edges;++i) if(i!=split) {
            weights[i]=.75f+.69f*Sample(seed+62+i);
            sum+=weights[i];
        }
        float angle=2*PI*Sample(seed+58);
        for(int i=0;i<edges;++i) {
            const float u=std::cos(angle);
            rim[i]=x*(u*(u>0 ? length : back))+z*(std::sin(angle)*width);
            angle+=i==0 ? first : i==split ? second : (2*PI-first-second)*weights[i]/sum;
        }
    }
    for(int i=0;i<edges;++i) normal[i]=Normalize(Cross(up,rim[(i+1)%edges]-rim[i]));
}

float MapShard::Offset() const
{
    return lift*phase*phase*(3-2*phase);
}

float MapShard::Edge(V3 p,V3 *out) const
{
    float farthest=-1.e9f;
    for(int i=0;i<edges;++i) {
        const float gap=Dot(p-home-rim[i],normal[i]);
        if(gap>farthest) {
            farthest=gap;
            if(out) *out=normal[i];
        }
    }
    return farthest;
}

const MapShard *Arena::Socket(V3 p,float margin) const
{
    for(const auto &s:shards)
        if(std::abs(p.y-s.home.y)<.001f && std::abs(p.x-s.home.x)<clearance &&
           std::abs(p.z-s.home.z)<clearance && s.Edge(p)<-margin) return &s;
    return nullptr;
}

bool MapShard::Cast(V3 p,V3 dir,float &distance,V3 &hit,float margin) const
{
    if(std::abs(p.x-home.x)>clearance+margin+std::abs(dir.x)*distance ||
       std::abs(p.z-home.z)>clearance+margin+std::abs(dir.z)*distance) return false;
    bool result=false;
    auto contact=[&](float t,V3 n) {
        if(t>=-.00001f && t<=distance) {
            distance=std::max(0.f,t);
            hit=n;
            result=true;
        }
    };
    for(int i=0;i<edges;++i) {
        const float speed=Dot(dir,normal[i]);
        if(std::abs(speed)<.000001f) continue;
        const bool inside=speed>0;
        const float t=(Dot(home+rim[i]-p,normal[i])+(inside ? -margin : margin))/speed;
        if(t<-.00001f || t>distance) continue;
        const V3 q=p+dir*t;
        const float y=q.y-home.y-(inside ? 0.f : Offset());
        if(y>=-depth-margin && y<=margin && Edge(q)<=(inside ? -margin : margin)+.0001f)
            contact(t,inside ? -normal[i] : normal[i]);
    }
    if(std::abs(dir.y)>.000001f) {
        const bool down=dir.y<0;
        const float t=(home.y+Offset()+(down ? margin : -depth-margin)-p.y)/dir.y;
        if(Edge(p+dir*t)<=margin) contact(t,down ? up : -up);
        if(down && home.y==0) {
            const float bottom=(-depth+margin-p.y)/dir.y;
            if(Edge(p+dir*bottom)<=-margin) contact(bottom,up);
        }
    }
    return result;
}

void Arena::AdvanceShards(std::span<const Shrine> casts,float dt)
{
    for(auto &s:shards) {
        s.previous=s.Offset();
        const auto active=std::find_if(casts.begin(),casts.end(),[&](const Shrine &d) {
            return d.Active() && d.age>=Shrine::Open && LenSq(s.source-d.origin)<.001f;
        });
        const bool live=active!=casts.end();
        if(live) s.lift=Hover(s,active->age);
        s.phase=std::clamp(s.phase+(live ? dt : -dt)/MapShard::Travel,0.f,1.f);
    }
    // Use crossed strike times rather than a random roll per rendered frame.
    // Two early cuts demonstrate the effect, then one every three seconds.
    for(const auto &d:casts) {
        if(!d.Active() || d.age<Shrine::Open) continue;
        for(int i=0;i<int(MapShard::Limit) && shards.size()<MapShard::Limit;++i) {
            const float when=Shrine::Open+(i ? 1.8f+(i-1)*3.f : .6f);
            if(d.age+.0001f<when) break;
            if(d.age+.0001f-dt>=when) continue;
            MapShard piece;
            if(FindSlice(*this,d,i,piece)) {
                piece.phase=std::clamp((d.age-when+.003f)/MapShard::Travel,.003f,1.f);
                shards.push_back(piece);
            }
        }
    }
}

void Simulation::CarryShards()
{
    for(const auto &s:arena.shards) {
        const float offset=s.Offset(),dy=offset-s.previous;
        if(!dy) continue;
        auto carry=[&](V3 &feet,V3 &v) {
            const float gap=s.Edge(feet);
            if(gap>=BodyRadius) return;
            const float y=feet.y-s.home.y;
            if(std::abs(y-s.previous)<.002f && v.y<=0) feet.y+=dy;
            // Before a descending slab seals a pit, lift a trapped player
            // onto the returning top. A player clear below a bridge stays put.
            else if(s.phase<1 && dy<0 && y<offset && y+BodyOffset.y+BodyRadius>offset-s.depth &&
                    y+BodyOffset.y+BodyRadius>-s.depth) {
                feet.y=s.home.y+offset;
                v.y=std::max(v.y,0.f);
            }
        };
        if(!spectator && respawn<=0) carry(player,velocity);
        for(auto &b:bots) if(!b.peerId && b.alive) carry(b.pos,b.velocity);
        if(hook.Attached() && hook.anchor==-1 && s.Edge(hook.point)<.002f) {
            const float y=hook.point.y-s.home.y-s.previous;
            if(y>=-s.depth-.002f && y<=.002f) hook.point.y+=dy;
        }
    }
    std::erase_if(arena.shards,[](const MapShard &s){ return s.phase<=0; });
}

} // namespace tee
