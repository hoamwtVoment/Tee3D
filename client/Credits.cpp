#include "Game.h"
#include "Credits.h"
#include "CreditModels.h"

namespace tee {

using Skin=art::CreditSkin;
const std::array<Exhibit,8> Credits::exhibits{{
    {"hoamwtvoment","创始人 · 开发者","发起并开发 Tee3D。","",Skin::Hat,{0,8,-10}},
    {"100123","测试员","参与游戏测试。","",Skin::Spider,{7,8,-7}},
    {"101024","测试员","参与游戏测试，反馈游戏性能问题。","",Skin::Coala,{10,8,0}},
    {"kghlkjo  /  kg","测试员","参与游戏测试，反馈视野与音效问题。","",Skin::GreyKitty,{7,8,7}},
    {"假分身","测试员","参与游戏测试。","",Skin::Default,{0,8,10}},
    {"GPT-6.3 Astra","AI 辅助开发","协助项目开发。","",Skin::Default,{-7,8,7}},
    {"ffs","社区推广 · 开发者","在 Teeworlds Discord 和 QQ 群推广项目。","PR #2：Ninslash 角色、换装、武器、模块背包、3D 开始菜单和种子地图。",Skin::Default,{-10,8,0}},
    {"bau","测试员 · 玩法开发者","参与游戏测试，加入 DDRace 和锤飞。","",Skin::Kitty,{-7,8,-7}},
}};

Credits::Credits(float sensitivity)
{
    auto &arena=scene.arena;
    arena.halfWidth=arena.halfDepth=30;
    arena.spawn={0,8,0};
    arena.solids={
        {{-14,5,-10},{14,8,10}},
        {{-10,5,-14},{10,8,-10}},
        {{-10,5,10},{10,8,14}},
        {{-10,3,-9},{10,5,9}},
        {{-6,1,-5},{6,3,5}}
    };
    scene.player=arena.spawn;
    scene.sensitivity=sensitivity;
    scene.pitch=-.14f;
    scene.SyncCamera();
}

const Exhibit *Credits::Nearby() const
{
    const Exhibit *best=nullptr;
    float distanceSq=4.6f*4.6f;
    for(const auto &ex:exhibits) {
        const float d=LenSq(scene.player-ex.position);
        if(d<distanceSq) {
            distanceSq=d;
            best=&ex;
        }
    }
    return best;
}

void Credits::Update(const InputFrame &input,float dt)
{
    scene.inputFrame=input;
    scene.inputFrame.mousePressed[0]=scene.inputFrame.mouseDown[0]=false;
    scene.Step(dt);
    if(scene.player.y<3) {
        scene.player=scene.arena.spawn;
        scene.velocity={};
        scene.hook={};
        scene.grounded=scene.doubleJump=true;
        scene.pitch=-.14f;
    }
    // Keep visitors outside the plinths and their figures, even at low FPS.
    for(const auto &ex:exhibits) {
        V3 offset=scene.player-ex.position;
        offset.y=0;
        if(LenSq(offset)>=2.25f || scene.player.y<7) continue;
        const V3 normal=LenSq(offset)>.0001f ? Normalize(offset) : V3{0,0,1};
        scene.player+=normal*(1.5f-Len(offset));
        scene.velocity=scene.velocity-normal*std::min(0.f,Dot(scene.velocity,normal));
    }
    scene.SyncCamera();
}

void App::EnterCredits()
{
    if(network.Connected() || network.Connecting()) {
        if(menu.page!=Menu::ConfirmCredits) {
            menu.page=Menu::ConfirmCredits;
            return;
        }
        DisconnectRoom();
    }
    credits=std::make_unique<Credits>(sensitivity);
    SetPaused(false);
}

void App::UpdateCredits(float dt)
{
    if(inputFrame.keysPressed[VK_ESCAPE]) {
        credits.reset();
        SetPaused(true);
        menu.page=Menu::About;
        UpdateCamera();
        return;
    }
    credits->Update(inputFrame,dt);
    const auto &scene=credits->scene;
    for(const auto &event:scene.sounds) {
        const auto mix=Spatialize(event,scene.player+BodyOffset,scene.Right());
        audio.Play(event.cue,mix.volume*volume,mix.pan);
    }
}

} // namespace tee
