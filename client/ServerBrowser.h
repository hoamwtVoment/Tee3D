#pragma once
#include "Directory.h"
#include <future>

namespace tee {

class ServerBrowser {
public:
    struct Room : directory::Entry {
        int ping{-1};
    };
    enum class Status { Idle,Loading,Ready,Unavailable };
    using Rooms=std::vector<Room>;
    Status State() const { return state; }
    const Rooms &Rows() const { return rooms; }
    void Refresh(std::string master);
    void Poll();
private:
    Status state{Status::Idle};
    Rooms rooms;
    std::future<std::optional<Rooms>> pending;
};

} // namespace tee
