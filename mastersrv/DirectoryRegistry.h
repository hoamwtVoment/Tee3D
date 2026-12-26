#pragma once
#include "Directory.h"
#include <chrono>
#include <map>

namespace tee::directory {

class Registry {
public:
    using Clock=std::chrono::steady_clock;
    using Time=Clock::time_point;
    explicit Registry(uint32_t localPublicIp=0) : localIp(localPublicIp) {}
    void Expire(Time now);
    std::string Handle(Endpoint from,std::string_view data,Time now,std::string_view randomToken);
private:
    struct Pending { Time expiry; std::string token; };
    struct Listing { Time expiry; Entry entry; };
    uint32_t localIp;
    std::map<Endpoint,Pending> challenges;
    std::map<Endpoint,Listing> listings;
};

} // namespace tee::directory
