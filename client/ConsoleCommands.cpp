#include "ConsoleCommands.h"
#include "Game.h"

namespace tee::commands {
std::string_view Trim(std::string_view text)
{
    while(!text.empty() && text.front()==' ') text.remove_prefix(1);
    while(!text.empty() && text.back()==' ') text.remove_suffix(1);
    return text;
}

std::string Lower(std::string_view text)
{
    std::string result(text);
    for(char &c:result) if(c>='A' && c<='Z') c=char(c-'A'+'a');
    return result;
}

std::string Decimal(float value)
{
    char buffer[40];
    const auto result=std::to_chars(buffer,buffer+sizeof(buffer),value,std::chars_format::fixed,2);
    return result.ec==std::errc{} ? std::string(buffer,result.ptr) : "?";
}

void RegisterStatus(Registry &both)
{
    both.push_back({"status","status","Show participant IDs, player, camera and audio settings.",
        [](App &app,ConsolePage &out,std::string_view) {
        out.Notice(std::string("Map  ")+ArenaName(app.arena.id)+(app.spectator?"    Spectator":""));
        std::string players=app.network.Id() ? "You #"+std::to_string(app.network.Id()) : "You (local)";
        for(size_t i=0;i<app.bots.size();++i) {
            const auto &bot=app.bots[i];
            if(bot.kicked) continue;
            players+=bot.peerId ? "    Player #"+std::to_string(bot.peerId) :
                                  "    Bot #"+std::to_string(101+i);
            if(bot.peerId>0 && bot.peerId<int(app.peerNames.size()) && !app.peerNames[bot.peerId].empty())
                players+=" "+app.peerNames[bot.peerId];
            if(bot.spectator) players+=" (spectator)";
        }
        out.Notice(std::move(players));
        out.Notice("HP "+std::to_string(int(app.health))+"    Armor "+std::to_string(int(app.armor))+
              "    "+app.WeaponName(Weapon(app.weapon))+"    Frags "+std::to_string(app.kills));
        out.Notice("Position   "+Decimal(app.player.x)+"    "+Decimal(app.player.y)+"    "+Decimal(app.player.z));
        constexpr const char *views[]={"Third person","First person","Shoulder","Front view"};
        out.Notice(std::string(views[app.ViewMode()])+"    Zoom "+Decimal(app.cameraDistance)+
              "    Sensitivity "+Decimal(app.sensitivity/.0032f)+"x");
        out.Notice("Volume "+std::to_string(std::lround(100*app.volume))+"%"+(app.muted?" (muted)":"")+
              "    FPS counter "+(app.showFps?"on":"off"));
        return true;
    }});
}

void RegisterPlayer(Registry &local)
{
    local.push_back({"connect","connect [IPv4[:port]]","Join a room. Omit the address to reuse the last one.",
        [](App &app,ConsolePage &out,std::string_view arg) {
            if(app.network.Connected() || app.network.Connecting()) {
                out.Notice("Disconnect before joining another room.",true);
                return true;
            }
            return arg.empty() ? app.ConnectRoom() : app.ConnectRoom(arg);
        }});
    local.push_back({"disconnect","disconnect","Leave the room and return to local play.",
        [](App &app,ConsolePage &,std::string_view) { app.DisconnectRoom(); return true; }});
    local.push_back({"echo","echo <text>","Print text as-is.",
        [](App &,ConsolePage &out,std::string_view arg) { out.Notice(std::string(arg)); return true; }});
    local.push_back({"weapon","weapon 1..6","1 Hammer, 2 Gun, 3 Shotgun, 4 Grenade, 5 Laser, 6 Ninja (timed pickup).",
        [](App &app,ConsolePage &out,std::string_view arg) {
            const auto slot=Number<int>(arg,1,WeaponCount);
            if(!slot) return false;
            if(!app.Owns(*slot-1)) { out.Notice("Pick it up first.",true); return true; }
            app.Select(*slot-1);
            if(app.network.Connected()) app.pendingSlot=*slot;
            out.Notice(std::string("Selected ")+app.WeaponName(Weapon(app.weapon)));
            return true;
        }});
    local.push_back({"sensitivity","sensitivity 0.1..5","Set mouse sensitivity as a multiplier. Default: 1.",
        [](App &app,ConsolePage &out,std::string_view arg) {
            const auto value=Number<float>(arg,.1f,5.f);
            if(!value) return false;
            app.sensitivity=*value*.0032f;
            out.Notice("Mouse sensitivity: "+Decimal(*value)+"x");
            return true;
        }});
    local.push_back({"volume","volume 0..100","Set sound volume in percent.",
        [](App &app,ConsolePage &out,std::string_view arg) {
            const auto value=Number<int>(arg,0,100);
            if(!value) return false;
            app.volume=float(*value)/100;
            out.Notice("Volume: "+std::to_string(*value)+"%"+(app.muted?" (muted)":""));
            return true;
        }});
    local.push_back({"mute","mute [0|1]","Toggle sound or set the mute switch.",
        [](App &app,ConsolePage &out,std::string_view arg) {
            if(!arg.empty() && arg!="0" && arg!="1") return false;
            app.muted=arg.empty() ? !app.muted : arg=="1";
            app.audio.SetMuted(app.muted);
            out.Notice(app.muted?"Sound muted.":"Sound unmuted.");
            return true;
        }});
}
} // namespace tee::commands
