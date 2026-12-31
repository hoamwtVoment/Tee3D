#include "Arena.h"

namespace ninslash {
namespace {
// Only integer draws and binary fractions affect geometry. The same map
// number must produce identical colliders on Windows and Linux.
struct Random {
    uint32_t state;
    int Pick(int count) {
        state^=state<<13;
        state^=state>>17;
        state^=state<<5;
        return int((uint64_t(state)*count)>>32);
    }
};

struct Room {
    V3 center;
    float rx,rz;
    bool pillar;
    Weapon weapon;
    PickupType bonus;
};

constexpr int Columns=5, Rows=3, Count=Columns*Rows;
constexpr int Reflect(int i) { return i+Columns-1-2*(i%Columns); }
}

void Arena::Generate(std::vector<Bot> &bots,std::vector<Pickup> &pickups)
{
    bots.clear();
    pickups.clear();
    const bool mirror=Mirrored(id);
    Random rng{uint32_t(int(id)-(mirror ? 450000 : 0))*2654435761u};
    halfWidth=39; halfDepth=23;
    solids.push_back({{-40,-4,-24},{40,0,24}});

    // Grow a spanning tree from a low entry on the valley floor. Adjacent
    // rooms along its paths are at most one jump apart in height.
    std::array<Room,Count> rooms{};
    std::array<bool,Count> visited{};
    bool links[Count][Count]{};
    auto link=[&](int a,int b) {
        links[a][b]=links[b][a]=true;
        if(mirror) links[Reflect(a)][Reflect(b)]=links[Reflect(b)][Reflect(a)]=true;
    };
    auto grow=[&](auto &self,int i,int level)->void {
        const int x=i%Columns,z=i/Columns;
        Room &room=rooms[i];
        visited[i]=true;
        room.center={float((x-2)*16),4.f+3.f*level,float((z-1)*16)};
        room.rx=4.f+rng.Pick(4);
        room.rz=4.f+rng.Pick(4);
        room.pillar=level<=2 && rng.Pick(3)==0;
        room.weapon=Weapon(Shotgun+rng.Pick(WeaponCount-Shotgun));
        room.bonus=rng.Pick(2) ? PickupType::HealthItem : PickupType::ArmorItem;
        if(mirror && x<2) {
            rooms[Reflect(i)]=room;
            rooms[Reflect(i)].center.x*=-1;
            visited[Reflect(i)]=true;
        }
        int neighbors[4],n=0;
        if(x>0) neighbors[n++]=i-1;
        if(x<(mirror ? 2 : Columns-1)) neighbors[n++]=i+1;
        if(z>0) neighbors[n++]=i-Columns;
        if(z<Rows-1) neighbors[n++]=i+Columns;
        while(n) {
            const int index=rng.Pick(n);
            const int next=neighbors[index];
            neighbors[index]=neighbors[--n];
            if(visited[next]) continue;
            link(i,next);
            const int step=level==0 ? 1 : level==5 ? -1 : rng.Pick(5)<3 ? 1 : -1;
            self(self,next,level+step);
        }
    };
    grow(grow,12,0);
    // Optional loops give alternative attack routes without removing the tree.
    for(int i=0;i<Count;++i) {
        if(mirror && i%Columns>2) continue;
        for(int j:{i+1,i+Columns}) {
            if(j>=Count || (j==i+1 && j%Columns==0) || links[i][j]) continue;
            if(std::abs(rooms[i].center.y-rooms[j].center.y)<=3 && rng.Pick(2)) link(i,j);
        }
    }

    for(int i=0;i<Count;++i) {
        const auto &room=rooms[i];
        const V3 p=room.center;
        solids.push_back({{p.x-room.rx,room.pillar ? 0.f : p.y-1.5f,p.z-room.rz},
                          {p.x+room.rx,p.y,p.z+room.rz}});
        for(int j=i+1;j<Count;++j) if(links[i][j]) {
            const auto &other=rooms[j];
            const V3 q=other.center;
            const float y=(p.y+q.y)*.5f;
            if(j==i+1)
                solids.push_back({{p.x+room.rx,y-1,p.z-2},{q.x-other.rx,y,p.z+2}});
            else
                solids.push_back({{p.x-2,y-1,p.z+room.rz},{p.x+2,y,q.z-other.rz}});
        }
        // Keep the central landing clear for players and target dummies.
        pickups.push_back({room.weapon,p+V3{0,0,-2.5f}});
        pickups.push_back({Gun,p+V3{0,0,2.5f},0,true,room.bonus});
        if(!room.pillar) pickups.push_back({room.weapon,{p.x,0,p.z}});
    }
    // Shuffle only after geometry and loot are final, so adding devices
    // does not change existing seeds. Keep a clear lane through each center.
    auto populate=[&](bool right) {
        std::array<Device,6> types{Device::Acid,Device::Saw,Device::Laser,
                                   Device::Flame,Device::Belt,Device::Belt};
        for(int i=5;i>0;--i) std::swap(types[i],types[rng.Pick(i+1)]);
        int index=0;
        for(int left:{0,1,5,6,10,11}) {
            const Room &room=rooms[right ? Reflect(left) : left];
            const float side=rng.Pick(2) ? 1.f : -1.f;
            V3 p=room.center+V3{side*(room.rx-1.55f),0,0};
            Mechanism device{types[index++],p,room.rz-1.5f,rng.Pick(16)*.25f,rng.Pick(2) ? 1.f : -1.f};
            devices.push_back(device);
            if(mirror) {
                device.at.x=-device.at.x;
                devices.push_back(device);
            }
        }
    };
    populate(false);
    if(!mirror) populate(true);

    constexpr int seats[]={10,14,0,4,6,8,11,13};
    for(size_t i=0;i<landings.size();++i) landings[i]=rooms[seats[i]].center;
    spawn=landings[0];
    startYaw=1.1f;
    for(int i:{1,3,5,9}) {
        const V3 p=rooms[i].center, face=spawn-p;
        Bot bot{p,std::atan2(face.x,-face.z),i%Columns<2 ? 0 : 1,rooms[i].weapon};
        bot.spawn=p;
        bots.push_back(bot);
    }
}
} // namespace ninslash
