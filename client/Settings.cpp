#include "Game.h"
#include "Config.h"
#include "Localization.h"
#include "PlayerText.h"
#include "UserDirectory.h"
#include <fstream>
#ifndef _WIN32
#include <unistd.h>
#endif

namespace tee {
namespace {
std::filesystem::path Preferences()
{
    const auto dir=UserDir();
    if(dir.empty()) return {};
    return dir/"settings.txt";
}
}

void App::LoadSettings()
{
    i18n::English(false);
    const auto legacy=Preferences();
    std::ifstream file(legacy);
    float zoom,fov,sens,gain;
    bool silent,stats;
    if((file>>zoom>>fov>>sens>>gain>>silent>>stats) && zoom>=4.65f && zoom<=11 &&
       fov>=45 && fov<=105 && sens>=.000319f && sens<=.01601f && gain>=0 && gain<=1) {
        cameraDistance=zoom;
        r.SetFov(fov);
        sensitivity=sens;
        volume=gain;
        muted=silent;
        showFps=stats;
        std::string line;
        if(std::getline(file>>std::ws,line)) profile.name=playertext::Name(line);
    }
    // Old installations keep their previous preferences until each setting
    // is overridden. Only named options are read, never console commands.
    if(!legacy.empty()) {
        const auto path=legacy.parent_path()/L"client.cfg";
        size_t badLine;
        cfg::Read(path,[&](const std::string &key,const std::string &value){
            if(key=="language") {
                if(value!="en" && value!="zh-CN") return false;
                i18n::English(value=="en");
                return true;
            }
            if(key=="zoom") return cfg::Number(value,4.65f,11.f,cameraDistance);
            if(key=="volume") return cfg::Number(value,0.f,1.f,volume);
            if(key=="mute") return cfg::Flag(value,muted);
            if(key=="fps") return cfg::Flag(value,showFps);
            if(key=="master_server") return cfg::Address(value);
            if(key=="player_name") {
                if(playertext::Name(value)!=value) return false;
                profile.name=value;
                return true;
            }
            float number;
            if(key=="fov" && cfg::Number(value,45.f,105.f,number)) r.SetFov(number);
            else if(key=="sensitivity" && cfg::Number(value,.1f,5.f,number)) sensitivity=number*.0032f;
            else return false;
            return true;
        },badLine);
        if(badLine) console.Notice("Invalid client.cfg setting at line "+std::to_string(badLine),true);
    }
    if(profile.name.empty()) {
        paused=true;
        profile.Edit();
    }
}

void App::SaveSettings() const
{
    const auto path=Preferences();
    if(path.empty()) return;
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(),error);
    if(error) return;
    const auto file=path.parent_path()/"client.cfg";
#ifdef _WIN32
    const auto pid=GetCurrentProcessId();
#else
    const auto pid=getpid();
#endif
    const auto tmp=path.parent_path()/("client.cfg."+std::to_string(pid)+".tmp");
    std::ofstream out(tmp);
    out.imbue(std::locale::classic());
    out<<std::setprecision(9)
       <<"player_name "<<std::quoted(profile.name)<<'\n'
       <<"language "<<(i18n::IsEnglish() ? "en" : "zh-CN")<<'\n'
       <<"zoom "<<cameraDistance<<"\nfov "<<r.fovDegrees
       <<"\nsensitivity "<<sensitivity/.0032f<<"\nvolume "<<volume
       <<"\nmute "<<muted<<"\nfps "<<showFps
       <<"\nmaster_server "<<std::quoted(ServerAddress::Master())<<'\n';
    out.close();
#ifdef _WIN32
    if(out && MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) return;
#else
    if(out) {
        std::filesystem::rename(tmp,file,error);
        if(!error) return;
    }
#endif
    std::filesystem::remove(tmp,error);
}
} // namespace tee
