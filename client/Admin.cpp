#include "Game.h"
#include <bcrypt.h>
#include <charconv>
#include <fstream>

namespace tee {
namespace {

// Only this Windows account has an offline verifier. It is deliberately
// absent from the binary, source tree and redistributable client assets.
bool LocalPassword(std::string_view password)
{
    wchar_t base[MAX_PATH]{};
    const auto size=GetEnvironmentVariableW(L"LOCALAPPDATA",base,MAX_PATH);
    if(!size || size>=MAX_PATH || password.empty() || password.size()>192) return false;
    std::string expected;
    std::ifstream(std::filesystem::path(base)/L"Tee3D/Admin/rcon.sha256")>>expected;
    if(expected.size()!=64) return false;
    BYTE bytes[32]{};
    if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,
         reinterpret_cast<PUCHAR>(const_cast<char*>(password.data())),
         ULONG(password.size()),bytes,sizeof(bytes))!=0) return false;
    constexpr char hex[]="0123456789abcdef";
    int diff=0;
    for(int i=0;i<32;++i) {
        diff|=expected[2*i]^hex[bytes[i]>>4];
        diff|=expected[2*i+1]^hex[bytes[i]&15];
    }
    SecureZeroMemory(bytes,sizeof(bytes));
    return !diff;
}

} // namespace

void App::AdminCommand(std::string_view command,std::string_view arg)
{
    if(network.Connected()) {
        // This never confers privileges on the client. Server authenticates
        // and authorizes every action against the sending connection.
        network.Command(std::string(command)+(arg.empty()?"":" "+std::string(arg)));
        return;
    }
    if(network.Connecting()) { console.Notice("Wait for the connection.",true); return; }
    if(command=="rcon_auth") {
        localAdmin=LocalPassword(arg);
        console.Notice(localAdmin?"RCON authenticated (local).":"RCON rejected.",!localAdmin);
    } else if(command=="rcon_logout") {
        localAdmin=false;
        console.Notice("RCON logged out.");
    } else if(!localAdmin) {
        console.Notice("Admin only. Use rcon_auth <password>.",true);
    } else if(command=="tune_reset") {
        rules={};
        console.Notice("Tuning reset.");
    } else if(command=="tune") {
        const auto space=arg.find(' ');
        if(space==arg.npos) { console.Notice("Use tune <name> <value>.",true); return; }
        std::string feedback;
        const bool ok=tuning::Edit(rules,arg.substr(0,space),arg.substr(space+1),feedback);
        console.Notice(feedback,!ok);
    } else if(command=="force_vote") {
        if(!vote.active) console.Notice("No active vote.",true);
        else {
            ResolveLocalVote(arg=="yes" ? VoteOutcome::ForcedYes : VoteOutcome::ForcedNo);
            console.Notice("Vote resolved.");
        }
    } else if(command=="map" || command=="reset") {
        const bool reset=command=="reset";
        if(reset) bots.clear();
        ChangeMap(reset?arena.id:arg=="dm1"?ArenaId::DM1:ArenaId::Baseplate);
        console.Notice(std::string("Loaded ")+ArenaName(arena.id));
    } else if(command=="kick") {
        int target=0;
        std::from_chars(arg.data(),arg.data()+arg.size(),target);
        if(target<101 || target>=101+int(bots.size()) || bots[target-101].kicked) {
            console.Notice("Use status to see valid IDs.",true);
            return;
        }
        ResolveLocalVote(VoteOutcome::Cancelled);
        MoveBotOut(target-101,true);
        console.Notice("Player removed.");
    } else if(command=="respawn") {
        hook={};
        if(spectator) SetSpectator(false);
        else SpawnPlayer();
        UpdateCamera();
        console.Notice("Respawned.");
    } else if(command=="give" && arg=="shrine") {
        if(GrantShrine()) console.Notice("伏魔御厨子  ·  R 展开");
        else console.Notice("Join alive without a pending or active shrine.",true);
    } else if(command=="give" && arg=="all") {
        if(respawn>0 || spectator) { console.Notice("Join or respawn first.",true); return; }
        health=armor=10;
        GrantAll();
        console.Notice("Inventory refilled.");
    }
}
} // namespace tee
