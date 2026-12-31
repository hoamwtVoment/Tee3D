#include "Game.h"
#include "ClientSettings.h"
#include "Localization.h"
#include "PlayerText.h"
#include "UserDirectory.h"
#include <fstream>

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
    i18n::English(preferences::Read(*this,playertext::Name));
    if(profile.name.empty()) {
        paused=true;
        profile.Edit();
    }
}

void App::SaveSettings() const
{
    preferences::Save(*this,i18n::IsEnglish());
}
} // namespace tee
