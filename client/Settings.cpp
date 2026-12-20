#include "Game.h"
#include "PlayerText.h"
#include <fstream>

namespace tee {
namespace {
std::filesystem::path Preferences()
{
    wchar_t base[MAX_PATH]{};
    const auto size=GetEnvironmentVariableW(L"LOCALAPPDATA",base,MAX_PATH);
    if(!size || size>=MAX_PATH) return {};
    return std::filesystem::path(base)/L"Tee3D/settings.txt";
}
}

void App::LoadSettings()
{
    std::ifstream file(Preferences());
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
        std::string token;
        if(file>>token) {
            if(token=="1") outfit=Outfit::Robo();
            else if(token=="2") outfit=Outfit::Tee();
            else Outfit::Decode(token,outfit);
        }
    }
    const auto path=Preferences();
    if(!path.empty()) {
        std::ifstream builds(path.parent_path()/L"backpack.txt");
        std::string encoded;
        if(builds>>encoded && module::Decode(encoded,blueprints)) Install(blueprints);
        std::ifstream fits(path.parent_path()/L"outfits.txt");
        std::string token;
        if(fits>>token) Outfit::Decode(token,outfit);
        if(fits>>token) Outfit::Decode(token,custom);
        for(auto &bot:botOutfits)
            if(fits>>token) Outfit::Decode(token,bot);
    }
    if(profile.name.empty()) {
        paused=true;
        profile.Edit();
    }
}

// Keep wardrobe data separate so an older client saving settings cannot erase it.
void App::SaveOutfits() const
{
    const auto path=Preferences();
    if(path.empty()) return;
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(),error);
    if(error) return;
    std::ofstream fits(path.parent_path()/L"outfits.txt");
    fits<<outfit.Encode()<<'\n'<<custom.Encode()<<'\n';
    for(const auto &bot:botOutfits) fits<<bot.Encode()<<'\n';
}

void App::SavePack() const
{
    const auto path=Preferences();
    if(path.empty()) return;
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(),error);
    if(!error) std::ofstream(path.parent_path()/L"backpack.txt")<<module::Encode(blueprints)<<'\n';
}

void App::SaveSettings() const
{
    const auto path=Preferences();
    if(path.empty()) return;
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(),error);
    if(!error) std::ofstream(path)<<cameraDistance<<' '<<r.fovDegrees<<' '<<sensitivity
                                 <<' '<<volume<<' '<<muted<<' '<<showFps<<'\n'<<profile.name<<'\n';
    SaveOutfits();
}
} // namespace tee
