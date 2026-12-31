#include "Arena.h"

namespace ninslash {

const char *ArenaName(ArenaId id)
{
    if(Generated(id)) return "Random";
    return id==ArenaId::DM1 ? "DM1" : "Baseplate";
}

ArenaId ParseMap(std::string_view text)
{
    if(text=="dm1") return ArenaId::DM1;
    if(text=="baseplate") return ArenaId::Baseplate;
    if(text.size()!=6 || text.front()=='0') return ArenaId(-1);
    int value=0;
    for(char c:text) {
        if(c<'0' || c>'9') return ArenaId(-1);
        value=value*10+(c-'0');
    }
    return ArenaId(value);
}

std::string ArenaLabel(ArenaId id)
{
    if(!Generated(id)) return ArenaName(id);
    return std::string(Mirrored(id) ? "镜像空岛 #" : "随机空岛 #")+std::to_string(int(id));
}

namespace {
// dm1.map, game layer (60 x 50). Rows grow downwards. Keep the silhouette
// in X/Y, but stagger the landings in Z so there are routes behind the
// upper islands and through the space underneath the central bridge.
constexpr float X(float edge) { return (edge-30.5f)*1.28f; }
constexpr float Y(int row) { return float(42-row)*1.16f; }
constexpr V3 Tile(int col,int row,float z) { return {X(col+.5f),Y(row),z}; }
}

void Arena::Load(ArenaId which,std::vector<Bot> &bots,std::vector<Pickup> &pickups)
{
    *this=Arena{};
    id=which;
    if(id==ArenaId::Baseplate) return;
    if(Generated(id)) { Generate(bots,pickups); return; }
    halfWidth=X(58)-.9f;
    halfDepth=21.f;
    auto ledge=[&](int first,int last,int row,float nearZ,float farZ,float thickness) {
        solids.push_back({{X(float(first)),Y(row)-thickness,nearZ},
                          {X(float(last+1)),Y(row),farZ}});
    };
    // Valley, terraced banks and the two low side paths.
    ledge(3,57,42,-22,22,4.5f);
    ledge(3,26,38,-22,22,Y(38));
    ledge(43,57,38,-22,22,Y(38));
    ledge(8,16,37,-22,11,Y(37)-Y(38));
    ledge(17,18,34,-6,7,Y(34)-Y(38));
    ledge(52,57,34,-22,5,Y(34)-Y(38));
    ledge(8,10,30,5,16,Y(30)-Y(37));
    ledge(3,7,30,6,16,Y(30)-Y(38));

    // The crook in the middle is open at either end. Its lower shelf
    // extends forward; jump around the nose to reach the health alcove.
    ledge(30,42,31,2,15,2.5f);
    ledge(43,45,30,3,14,3.66f);
    ledge(26,29,28,-3,9,2.25f);
    ledge(24,25,22,-6,8,Y(22)-Y(28)+2.25f);
    ledge(26,41,22,-6,8,2.05f);
    ledge(15,19,26,-5,4,2.1f);

    // West garden and the high, split crown across the back lane.
    ledge(3,6,22,-2,14,3.4f);
    ledge(7,7,23,-2,12,2.24f);
    ledge(4,18,14,-17,-2,2.35f);
    ledge(22,28,10,-20,-9,2.3f);
    ledge(29,32,9,-20,-9,3.46f);
    ledge(33,39,12,-20,-10,2.5f);
    // East steps, lookout and an additional landing on the back route.
    ledge(45,52,12,-13,-2,3.f);
    ledge(49,57,20,-5,10,3.2f);
    ledge(54,57,29,-6,4,2.3f);
    ledge(32,38,35,-21,-13,3.3f);
    ledge(17,23,31,-21,-14,2.4f);

    // Position the player on the front side of the bridge facing across
    // the valley. Use landing heights rather than spawning midair.
    spawn=Tile(31,22,5.5f);
    startYaw=-.58f;
    auto target=[&](V3 point,int team,Weapon w) {
        V3 face=spawn-point;
        Bot b{point,std::atan2(face.x,-face.z),team,w};
        b.spawn=point;
        bots.push_back(b);
    };
    bots.clear();
    target(Tile(10,14,-6),0,Hammer);
    target(Tile(49,12,-7),1,Gun);
    target(Tile(44,30,8),1,Shotgun);
    target(Tile(20,38,10),0,Rifle);

    pickups.clear();
    auto item=[&](int col,int row,float z,PickupType kind,Weapon w=Gun) {
        pickups.push_back({w,Tile(col,row,z),0,true,kind});
    };
    // Ordinary hearts (not a seasonal replacement). Split the upright
    // stacks in depth so each one can be picked up from a standing start.
    for(int col:{28,34,39}) item(col,22,1,PickupType::HealthItem);
    for(int col:{31,34,37}) item(col,42,0,PickupType::HealthItem);
    for(float z:{.5f,5.5f}) item(27,28,z,PickupType::HealthItem);
    for(int col:{26,28}) item(col,28,3,PickupType::HealthItem);
    item(27,28,3,PickupType::ArmorItem);
    for(float z:{-7.f,-11.f}) item(4,14,z,PickupType::ArmorItem);
    for(float z:{-5.f,-9.f}) item(52,12,z,PickupType::ArmorItem);
    for(float z:{-2.f,1.f}) item(56,29,z,PickupType::ArmorItem);
    for(float z:{-3.f,0.f}) item(4,38,z,PickupType::ArmorItem);
    item(8,14,-9,PickupType::WeaponItem,Shotgun);
    item(53,20,3,PickupType::WeaponItem,Shotgun);
    item(4,22,6,PickupType::WeaponItem,Grenade);
    item(54,34,-12,PickupType::WeaponItem,Grenade);
    item(29,22,5.5f,PickupType::WeaponItem,ArcPistol);
    item(34,22,5.5f,PickupType::WeaponItem,Sword);
    item(40,22,-4,PickupType::WeaponItem,Bazooka);
    item(26,10,-14,PickupType::WeaponItem,Cluster);
    item(41,31,8,PickupType::WeaponItem,Chainsaw);
    item(17,26,1,PickupType::WeaponItem,Harpoon);
    item(36,35,-16,PickupType::WeaponItem,Scythe);
    item(21,31,-16,PickupType::WeaponItem,Bouncer);
    item(35,42,8,PickupType::WeaponItem,Flamer);
    item(30,42,-6,PickupType::WeaponItem,SpikedBat);
    item(14,14,-12,PickupType::WeaponItem,Cryo);
    item(48,12,-10,PickupType::WeaponItem,SawLauncher);
    item(12,37,-5,PickupType::WeaponItem,Shuriken);
    item(50,38,10,PickupType::WeaponItem,Claw);
    item(9,30,9,PickupType::WeaponItem,Boomerang);
}

} // namespace ninslash
