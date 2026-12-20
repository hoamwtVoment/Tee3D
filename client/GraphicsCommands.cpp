#include "ConsoleCommands.h"
#include "Game.h"

namespace tee::commands {
namespace {
void Zoom(App &app,float distance)
{
    if(app.spectator) app.cameraDistance=distance;
    else if(distance!=app.cameraDistance) app.ChangeView(app.firstPerson,distance);
    app.UpdateCamera();
}
}

void RegisterGraphics(Registry &local)
{
    local.push_back({"fov","fov [45..105]","Vertical field of view in degrees. Default: 56.",
        [](App &app,ConsolePage &out,std::string_view arg) {
            if(!arg.empty()) {
                const auto degrees=Number<float>(arg,45,105);
                if(!degrees) return false;
                app.r.SetFov(*degrees);
            }
            out.Notice("fov = "+Decimal(app.r.fovDegrees)+"    [45..105]    default 56");
            return true;
        }});
    local.push_back({"zoom","zoom [4.65..11]","Third-person camera distance. Default: 6.75.",
        [](App &app,ConsolePage &out,std::string_view arg) {
            if(!arg.empty()) {
                const auto distance=Number<float>(arg,4.65f,11.f);
                if(!distance) return false;
                Zoom(app,*distance);
            }
            out.Notice("zoom = "+Decimal(app.cameraDistance)+"    [4.65..11]    default 6.75");
            return true;
        }});
    local.push_back({"fps","fps [0|1]","Performance overlay. Default: 1.",
        [](App &app,ConsolePage &out,std::string_view arg) {
            if(!arg.empty()) {
                if(arg!="0" && arg!="1") return false;
                app.showFps=arg=="1";
            }
            out.Notice(std::string("fps = ")+(app.showFps?"1":"0")+"    [0|1]    default 1");
            return true;
        }});
    local.push_back({"gfx_reset","gfx_reset","Restore FOV, zoom and performance overlay only.",
        [](App &app,ConsolePage &out,std::string_view) {
            app.r.SetFov(56);
            Zoom(app,6.75f);
            app.showFps=true;
            out.Notice("Restored: fov 56    zoom 6.75    fps 1");
            return true;
        }});
}
} // namespace tee::commands
