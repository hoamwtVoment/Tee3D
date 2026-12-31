#pragma once
#include "../shared/Config.h"
#include "ServerAddress.h"
#include "UserDirectory.h"
#ifndef _WIN32
#include <unistd.h>
#endif

namespace tee::preferences {
// Each mode loads its legacy data first. Never interpret settings as commands.
template<class App, class Normalize>
bool Read(App &app,Normalize normalize)
{
    bool english=false;
    // Old installations keep their previous preferences until each setting
    // is overridden. Only named options are read, never console commands.
    const auto dir=UserDir();
    if(!dir.empty()) {
        const auto path=dir/L"client.cfg";
        size_t badLine;
        cfg::Read(path,[&](const std::string &key,const std::string &value){
            if(key=="language") {
                if(value!="en" && value!="zh-CN") return false;
                english=value=="en";
                return true;
            }
            if(key=="zoom") return cfg::Number(value,4.65f,11.f,app.cameraDistance);
            if(key=="volume") return cfg::Number(value,0.f,1.f,app.volume);
            if(key=="mute") return cfg::Flag(value,app.muted);
            if(key=="fps") return cfg::Flag(value,app.showFps);
            if(key=="ninslash") { bool obsolete; return cfg::Flag(value,obsolete); } // Former Ninja preference.
            if(key=="master_server") return cfg::Address(value);
            if(key=="player_name") {
                if(normalize(value)!=value) return false;
                app.profile.name=value;
                return true;
            }
            float number;
            if(key=="fov" && cfg::Number(value,45.f,105.f,number)) app.r.SetFov(number);
            else if(key=="sensitivity" && cfg::Number(value,.1f,5.f,number)) app.sensitivity=number*.0032f;
            else return false;
            return true;
        },badLine);
        if(badLine) app.console.Notice("Invalid client.cfg setting at line "+std::to_string(badLine),true);
    }
    return english;
}

template<class App>
void Save(const App &app,bool english)
{
    const auto path=UserDir();
    if(path.empty()) return;
    std::error_code error;
    std::filesystem::create_directories(path,error);
    if(error) return;
    const auto file=path/"client.cfg";
#ifdef _WIN32
    const auto pid=GetCurrentProcessId();
#else
    const auto pid=getpid();
#endif
    const auto tmp=path/("client.cfg."+std::to_string(pid)+".tmp");
    std::ofstream out(tmp);
    out.imbue(std::locale::classic());
    out<<std::setprecision(9)
       <<"player_name "<<std::quoted(app.profile.name)<<'\n'
       <<"language "<<(english ? "en" : "zh-CN")<<'\n'
       <<"zoom "<<app.cameraDistance<<"\nfov "<<app.r.fovDegrees
       <<"\nsensitivity "<<app.sensitivity/.0032f<<"\nvolume "<<app.volume
       <<"\nmute "<<app.muted<<"\nfps "<<app.showFps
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
} // namespace tee::preferences
