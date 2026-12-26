#pragma once
#include <memory>
#include <string>
#include <string_view>
#include "Prediction.h"
#include "ServerAddress.h"
#include "Vote.h"

namespace tee {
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
    std::string Status() const;
    const std::string &Address() const { return address; }
    std::string_view RoomTitle() const { return roomTitle; }
    bool Connect(std::string_view target);
    const std::string &PendingPin() const { return pendingPin; }
    void AnswerPin(App &app,bool accept);
    void Disconnect();
    bool Command(std::string line);
    void Controls(App &app,bool blocked,int emote=-1);
    void Poll(App &app);
    void Predict(App &app,float dt);
    RemoteMotion motion;
private:
    std::shared_ptr<Session> link;
    Prediction prediction;
    uint32_t lastAck{};
    float extrapolated{};
    int id{};
    int pingMs{-1};
    bool udp{},social{};
    std::string address=ServerAddress::Load().Text();
    std::string roomTitle="Tee 3D";
    std::string status,pendingPin;
};

} // namespace tee
