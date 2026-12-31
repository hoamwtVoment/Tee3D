#pragma once
#include "Controller.h"
#include "RoomList.h"

namespace ninslash {
// Owned under the simulation lock. A live seat pins its controller until
// the transport releases both the UDP lane and the seat.
class Lobby {
public:
    using Verify=std::function<bool(std::string_view)>;
    explicit Lobby(Verify verify):verifyPassword(std::move(verify)) {}
    struct Admission {
        Controller *game{};
        int seat{},channel{};
        std::string reply;
    };
    Admission Request(std::string_view request);
    void Leave(const Admission &session);
    void Tick();
private:
    struct Hosted {
        int number{},users{};
        std::string name;
        std::unique_ptr<Controller> game;
    };
    std::array<Hosted,MaxRooms> hosts{};
    Verify verifyPassword;
    int nextNumber{1};
};
} // namespace ninslash
