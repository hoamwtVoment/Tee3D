#include "Game.h"
#include "ConsoleCommands.h"
#include "UserDirectory.h"
#include "ClearMemory.h"
#ifdef _WIN32
#include <bcrypt.h>
#else
#include <openssl/sha.h>
#endif
#include <charconv>
#include <fstream>

namespace tee {
namespace {

// The offline verifier belongs to the current user. It is deliberately
// absent from the binary, source tree and redistributable client assets.
bool LocalPassword(std::string_view password)
{
    const auto dir=UserDir();
    if(dir.empty() || password.empty() || password.size()>192) return false;
    std::string expected;
    std::ifstream(dir/"Admin"/"rcon.sha256")>>expected;
    if(expected.size()!=64) return false;
    unsigned char bytes[32]{};
#ifdef _WIN32
    if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,
         reinterpret_cast<PUCHAR>(const_cast<char*>(password.data())),
         ULONG(password.size()),bytes,sizeof(bytes))!=0) return false;
#else
    if(!SHA256(reinterpret_cast<const unsigned char *>(password.data()),password.size(),bytes)) return false;
#endif
    constexpr char hex[]="0123456789abcdef";
    int diff=0;
    for(int i=0;i<32;++i) {
        diff|=expected[2*i]^hex[bytes[i]>>4];
        diff|=expected[2*i+1]^hex[bytes[i]&15];
    }
    ClearMemory(bytes,sizeof(bytes));
    return !diff;
}

} // namespace

void App::AdminCommand(std::string_view command,std::string_view arg)
{
    if(network.Connected()) {
        // This never confers privileges on the client. Server authenticates
        // and authorizes every action against the sending connection.
        if(!network.Command(std::string(command)+(arg.empty()?"":" "+std::string(arg)))) {
            console.remote.Notice("Command queue full. Try again.",true);
        } else if(command=="rcon_auth" || command=="rcon_logout") {
            console.remote.SetMode(Console::Mode::Pending);
        }
        return;
    }
    if(network.Connecting()) { console.remote.Notice("Wait for the connection.",true); return; }
    if(command=="rcon_auth") {
        localAdmin=LocalPassword(arg);
        console.remote.SetMode(localAdmin ? Console::Mode::Admin : Console::Mode::Password);
        console.remote.Notice(localAdmin?"RCON authenticated (local).":"RCON rejected.",!localAdmin);
    } else if(command=="rcon_logout") {
        localAdmin=false;
        console.remote.SetMode(Console::Mode::Password);
        console.remote.Notice("RCON logged out.");
    } else if(!localAdmin) {
        console.remote.Notice("Admin only. Enter the password in F2.",true);
    } else if(command=="tune_reset") {
        rules={};
        console.remote.Notice("Tuning reset.");
    } else if(command=="tune") {
        const auto space=arg.find(' ');
        if(space==arg.npos) { console.remote.Notice("Use tune <name> <value>.",true); return; }
        std::string result;
        const bool ok=tuning::Edit(rules,arg.substr(0,space),arg.substr(space+1),result);
        console.remote.Notice(result,!ok);
    } else if(command=="force_vote") {
        if(!vote.active) console.remote.Notice("No active vote.",true);
        else {
            ResolveLocalVote(arg=="yes" ? VoteOutcome::ForcedYes : VoteOutcome::ForcedNo);
            console.remote.Notice("Vote resolved.");
        }
    } else if(command=="map" || command=="reset") {
        const bool reset=command=="reset";
        const auto *map=reset ? ArenaMaps().Find(arena.id) : ArenaMaps().Find(arg);
        if(!map) { console.remote.Notice("Map not installed.",true); return; }
        if(reset) bots.clear();
        ChangeMap(map->id);
        console.remote.Notice(std::string("Loaded ")+ArenaName(arena.id));
    } else if(command=="kick") {
        int target=0;
        std::from_chars(arg.data(),arg.data()+arg.size(),target);
        if(target<101 || target>=101+int(bots.size()) || bots[target-101].kicked) {
            console.remote.Notice("Use status to see valid IDs.",true);
            return;
        }
        ResolveLocalVote(VoteOutcome::Cancelled);
        MoveBotOut(target-101,true);
        console.remote.Notice("Player removed.");
    } else if(command=="respawn") {
        hook={};
        if(spectator) SetSpectator(false);
        else SpawnPlayer();
        UpdateCamera();
        console.remote.Notice("Respawned.");
    } else if(command=="give" && arg=="ninja") {
        if(respawn>0 || spectator) { console.remote.Notice("Join or respawn first.",true); return; }
        GiveNinja();
        console.remote.Notice("Ninja equipped.");
    } else if(command=="give" && arg=="all") {
        if(respawn>0 || spectator) { console.remote.Notice("Join or respawn first.",true); return; }
        health=armor=10;
        GrantAll();
        console.remote.Notice("Inventory refilled.");
    }
}

namespace commands {
namespace {
bool ChatMute(App &app,ConsolePage &out,std::string_view arg,bool mute)
{
    const auto space=arg.find(' ');
    if(!Number<int>(arg.substr(0,space),1,8) ||
       (space!=arg.npos && (!mute || !Number<int>(Trim(arg.substr(space+1)),1,3600)))) return false;
    if(!app.network.Connected()) out.Notice("Join a room first.",true);
    else app.AdminCommand(mute?"mute_chat":"unmute_chat",arg);
    return true;
}
}

void RegisterAdmin(Registry &remote)
{
    remote.push_back({"rcon_logout","rcon_logout","End administrator access.",
        [](App &app,ConsolePage &,std::string_view) { app.AdminCommand("rcon_logout",{}); return true; }});
    remote.push_back({"reset","reset","Restart the arena and reset the score.",
        [](App &app,ConsolePage &,std::string_view) { app.AdminCommand("reset",{}); return true; }});
    remote.push_back({"respawn","respawn","Return to spawn.",
        [](App &app,ConsolePage &,std::string_view) { app.AdminCommand("respawn",{}); return true; }});
    remote.push_back({"give","give all|ninja","Refill inventory or equip Ninja for 15 seconds.",
        [](App &app,ConsolePage &,std::string_view arg) {
            const auto item=Lower(arg);
            if(item!="all" && item!="ninja") return false;
            app.AdminCommand("give",item);
            return true;
        }});
    remote.push_back({"map","map <name|id>","Load an installed map.",
        [](App &app,ConsolePage &page,std::string_view arg) {
            if(arg.empty()) return false;
            const auto *map=ArenaMaps().Find(arg);
            if(!map) { page.Notice("Map not installed.",true); return true; }
            app.AdminCommand("map",map->name);
            return true;
        }});
    remote.push_back({"force_vote","force_vote yes|no","Decide the current vote.",
        [](App &app,ConsolePage &,std::string_view arg) {
            const auto vote=Lower(arg);
            if(vote!="yes" && vote!="no") return false;
            app.AdminCommand("force_vote",vote);
            return true;
        }});
    remote.push_back({"kick","kick <id>","Remove a player (1-8) or bot (101-104). See status.",
        [](App &app,ConsolePage &,std::string_view arg) {
            const auto id=Number<int>(arg,1,104);
            if(!id || (*id>8 && *id<101)) return false;
            app.AdminCommand("kick",std::to_string(*id));
            return true;
        }});
    remote.push_back({"mute_chat","mute_chat <id> [seconds]","Mute chat for 1-3600 seconds (default 60).",
        [](App &app,ConsolePage &out,std::string_view arg) { return ChatMute(app,out,arg,true); }});
    remote.push_back({"unmute_chat","unmute_chat <id>","Lift a player's chat mute.",
        [](App &app,ConsolePage &out,std::string_view arg) { return ChatMute(app,out,arg,false); }});
    remote.push_back({"tune_dump","tune_dump","List tuning values, defaults and valid ranges.",
        [](App &app,ConsolePage &out,std::string_view) {
            for(const auto &p:tuning::Parameters) out.Notice(tuning::Describe(p,app.rules));
            return true;
        }});
    remote.push_back({"tune_reset","tune_reset","Restore default rules.",
        [](App &app,ConsolePage &,std::string_view) { app.AdminCommand("tune_reset",{}); return true; }});
    remote.push_back({"tune","tune <name> [value]","Read or set a rule. Example: tune gravity 0.35",
        [](App &app,ConsolePage &out,std::string_view arg) {
            const auto space=arg.find(' ');
            const auto key=Lower(arg.substr(0,space));
            if(key.empty()) return false;
            if(space==arg.npos) {
                if(const auto *param=tuning::Find(key)) out.Notice(tuning::Describe(*param,app.rules));
                else out.Notice("Unknown tune. Type tune_dump.",true);
            } else {
                const auto value=Trim(arg.substr(space+1));
                auto check=app.rules;
                std::string message;
                if(!tuning::Edit(check,key,value,message)) out.Notice(message,true);
                else app.AdminCommand("tune",key+" "+std::string(value));
            }
            return true;
        }});
}
} // namespace commands
} // namespace tee
