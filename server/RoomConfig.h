#pragma once
#include "Arena.h"
#include "Config.h"
#include "Directory.h"
#include "PlayerText.h"

namespace tee {
struct RoomConfig {
    std::string name="3d测试啦啦啦咯咯咯";
    int port=21451;
    std::string master=directory::DefaultMaster;
    bool advertise=false;
    ArenaId map{ArenaId::DM1};

    bool Set(std::string_view key,const std::string &value)
    {
        if(key=="sv_port") return cfg::Number(value,1024,65535,port);
        if(key=="sv_register") return cfg::Flag(value,advertise);
        if(key=="sv_name" && !value.empty() && playertext::Name(value)==value) name=value;
        else if(key=="master_server" && cfg::Address(value)) master=value;
        else if(key=="sv_map") {
            const auto *entry=ArenaMaps().Find(value);
            if(!entry) return false;
            map=entry->id;
        } else return false;
        return true;
    }
};
} // namespace tee
