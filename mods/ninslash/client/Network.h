#pragma once
#include <memory>
#include <string>
#include <string_view>
#include "Prediction.h"
#include "ServerAddress.h"
#include "Vote.h"
#include "RoomList.h"

namespace ninslash {
struct App;

class NetworkClient {
public:
    struct Session;
    ~NetworkClient();
    bool Connected() const { return id!=0; }
    bool Connecting() const { return link && id==0; }
    int Id() const { return id; }
    int Ping() const { return pingMs; }
    bool Udp() const { return udp; }
    uint32_t Ack() const { return lastAck; }
    std::string_view Status() const { return status; }
    const std::string &Address() const { return address; }
    std::string_view RoomTitle() const { return roomTitle; }
    bool Connect(std::string_view target,std::string request={});
    bool Refresh(std::string_view target) { return Connect(target,"list"); }
    bool Create(std::string_view target,std::string_view name,ArenaId map);
    bool Join(int number);
    const std::vector<RoomInfo> &Rooms() const { return rooms; }
    bool Listed() const { return listed; }
    void Disconnect();
    void Command(std::string line);
    void Controls(App &app,bool blocked,int emote=-1);
    void Poll(App &app);
    void Predict(App &app,float dt);
    RemoteMotion motion;
private:
    std::vector<RoomInfo> rooms;
    bool listed{};
    std::shared_ptr<Session> link;
    Prediction prediction;
    uint32_t lastAck{};
    float extrapolated{};
    int id{};
    int pingMs{-1};
    bool udp{},social{};
    std::string address=ServerAddress::Load(RoomHistory).Text();
    std::string roomTitle="Tee 3D";
    std::string status;
};

} // namespace ninslash
