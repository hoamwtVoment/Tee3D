#include "Game.h"

namespace ninslash {

// A player passing behind the subject must never push the camera. Fade
// just the intervening model (and its label), including when following.
float App::PeerOpacity(const Bot &bot) const
{
    if(LenSq(camEye-r.eye)>.0001f) return 1;
    const Bot *tracked=spectator && following>=0 && following<int(bots.size()) ? &bots[following] : nullptr;
    if(tracked==&bot) return followFirst ? 0.f : bodyOpacity;
    if(spectator ? (!tracked || followFirst) : (firstPerson || respawn>0)) return 1;
    const V3 focus=(tracked ? tracked->pos : player)+BodyOffset;
    const V3 segment=camEye-focus,delta=bot.pos+BodyOffset-focus;
    const float u=Dot(delta,segment)/std::max(.0001f,LenSq(segment));
    if(u<=0) return 1;
    const float gap=Len(delta-segment*std::min(u,1.f));
    const float t=std::clamp((gap-.82f)/.97f,0.f,1.f);
    return t*t*(3-2*t);
}

Outfit App::BotOutfit(size_t index) const
{
    const int peer=bots[index].peerId;
    if(peer>0 && peer<int(peerOutfits.size())) return peerOutfits[peer];
    // Training dummies precede remote seats in snapshots.
    return index<botOutfits.size() ? botOutfits[index] : Outfit{};
}

Outfit App::DefaultBot(size_t slot)
{
    switch(slot%4) {
    case 0: return Outfit::Robo();
    case 1: return {false,{2,7,0,1,2,2,0},{0xffb784,0xb53e35,0x281525,0xcc4037,0xe97030,0x413349,0x613030}};
    case 2: return {false,{1,1,1,0,4,0,1},{0x83c580,0x374531,0x12282b,0x52716b,0x2a8576,0x83c580,0xddcd91}};
    default: return {false,{0,9,0,0,0,0,0},{0xd79a73,0x396dc6,0x34282d,0xc94243,0x467abb,0xd79a73,0x384378}};
    }
}

void App::SendOutfit()
{
    if(network.Connected()) network.Command("i skin1 "+outfit.Encode());
}

void App::ApplyOutfit(const Outfit &value)
{
    outfit=value;
    if(!outfit.tee && outfit!=Outfit{} && outfit!=Outfit::Robo()) custom=outfit;
    SendOutfit();
}

void App::SendPack(int equip)
{
    if(network.Connected())
        network.Command("i kit1 "+module::Encode(blueprints)+" "+std::to_string(equip));
}

void App::EditPack(int index,int recipe,bool equip)
{
    if(index<0 || index>=int(blueprints.size()) || (recipe && !module::Valid(recipe))) return;
    // Moving an existing blueprint swaps pockets instead of cloning its ammo.
    if(recipe) {
        auto old=std::find(blueprints.begin(),blueprints.end(),recipe);
        if(old!=blueprints.end()) *old=blueprints[index];
    }
    blueprints[index]=recipe;
    Install(blueprints);
    if(recipe && equip) Select(recipe);
    SendPack(recipe && equip ? index+1 : 0);
    SavePack();
}

void App::OpenPack()
{
    SetPaused(true);
    menu={};
    menu.page=Menu::Backpack;
    menu.angle=.27f;
    const auto current=std::find(blueprints.begin(),blueprints.end(),weapon);
    if(module::Valid(weapon) && current!=blueprints.end()) menu.pocket=int(current-blueprints.begin());
    if(int id=blueprints[menu.pocket]) {
        menu.frame=module::Frame(id);
        menu.tip=module::Tip(id);
    }
}

void App::UpdateCamera()
{
    SyncCamera();
    if(FollowCamera()) return;
    r.View(camEye,camTarget,CameraUp());
}

void App::SetConsole(bool visible)
{
    if(visible) { menu.address={}; CancelTrigger(); }
    if(visible && !console.open) console.Toggle();
    if(!visible && console.open) console.Close();
    emotes.Cancel();
    scoreboard=false;
    inputFrame={};
    input.SetGameplayCapture(!visible && !paused);
    audio.SetPaused(visible || paused);
}

void App::RollMap()
{
    const int base=Mirrored(randomMap) ? 550000 : 100000;
    const int offset=int(GetTickCount64()%449999)+1;
    randomMap=ArenaId(base+(int(randomMap)-base+offset)%450000);
    if(Generated(startMap)) startMap=randomMap;
}

void App::EnterHome(bool resume)
{
    if(network.Connected() || network.Connecting()) DisconnectRoom();
    SetPaused(true);
    audio.SetPaused(true);
    profile.open=false;
    home=true;
    canResume=resume;
    menu={};
    menu.page=Menu::Home;
    inputFrame={};
}

void App::PlayLocal(bool resume)
{
    if(!resume) {
        const int mode=ViewMode(), selected=weapon;
        const float sens=sensitivity, zoom=cameraDistance;
        InitWorld(startMap);
        Install(blueprints);
        if(allWeapons) GrantAll();
        if(Owns(selected)) Select(selected);
        if(!trainingBots) bots.clear();
        else aiLevel=difficulty;
        sensitivity=sens;
        ChangeView(false,zoom);
        SetViewMode(mode);
        following=-1;
        followFirst=false;
        localAdmin=false;
        pendingSlot=0;
        vote={};
        chat={};
        emotes={};
    }
    home=false;
    canResume=true;
    menu={};
    SetPaused(false);
    UpdateCamera();
}

void App::UpdateInput(float dt)
{
    network.Poll(*this);
    if(profile.open) {
        if(network.Connected()) network.Controls(*this,true);
        profile.Update(*this);
        return;
    }
    if(home) {
        homeTime+=dt;
        if(network.Connected()) {
            home=false;
            menu={};
            SetPaused(false);
            UpdateCamera();
        } else UpdatePause();
        return;
    }
    if(!paused && !console.open) {
        const bool typing=chat.open;
        if(!typing && inputFrame.keysPressed['T']) {
            inputFrame={};
            CancelTrigger();
            chat.open=true;
            emotes.Cancel();
            input.SetGameplayCapture(false);
        }
        chat.Update(*this,dt);
        if(typing || chat.open) {
            inputFrame={};
            if(!chat.open) input.SetGameplayCapture(true);
        }
    }
    if(network.Connected() && (paused || console.open || inputFrame.keysPressed[VK_ESCAPE]
                              || inputFrame.keysPressed[VK_F1]))
        network.Controls(*this,true);
    if(inputFrame.keysPressed[VK_F1] || (console.open && inputFrame.keysPressed[VK_ESCAPE])) {
        SetConsole(!console.open);
        return;
    }
    if(console.open) {
        console.Update(*this,inputFrame);
        if(!console.open) SetConsole(false);
        UpdateCamera();
        return;
    }
    if(vote.active && (inputFrame.keysPressed[VK_F3] || inputFrame.keysPressed[VK_F4])) {
        CastVote(!inputFrame.keysPressed[VK_F4]);
        return;
    }
    // Skip the transition frame too: a click on Resume must never reach play.
    if(paused || inputFrame.keysPressed[VK_ESCAPE]) {
        UpdatePause();
        return;
    }
    if(inputFrame.keysPressed['I']) {
        OpenPack();
        return;
    }
    if(inputFrame.keysPressed[VK_F9]) {
        SetPaused(true);
        menu={};
        menu.page=Menu::Armory;
        menu.angle=.24f;
        if(weapon>=ArcPistol && weapon<WeaponCount) menu.weapon=weapon;
        return;
    }
    if(inputFrame.keysPressed[VK_F8]) {
        const Outfit next=outfit==Outfit{} ? Outfit::Robo() :
                          outfit==Outfit::Robo() ? Outfit::Tee() :
                          outfit.tee ? custom : Outfit{};
        ApplyOutfit(next);
        SetMessage(outfit.tee ? "TEE" : outfit==Outfit::Robo() ? "NINSLASH ROBO" :
                   outfit==Outfit{} ? "NINSLASH" : "CUSTOM");
    }
    if(inputFrame.keysPressed['M']) {
        muted=!muted;
        audio.SetMuted(muted);
        SetMessage(muted ? "SOUND OFF" : "SOUND ON");
    }
    if(!network.Connected() && vote.active && (vote.remaining-=dt)<=.0001f)
        ResolveLocalVote(VoteOutcome::Timeout);
    const bool selecting=emotes.open;
    if(spectator) WatchInput();
    if(spectator || respawn>0) emotes={};
    else emotes.Update(inputFrame,dt);
    if(network.Connected()) {
        messageTime=std::max(0.f,messageTime-dt);
        fragFlash=std::max(0.f,fragFlash-dt);
        const int before=weapon;
        ReadControls();
        if(before!=weapon) pendingSlot=weapon+1;
        network.Controls(*this,false,selecting && !emotes.open && emotes.remaining>2.149f ? emotes.active : -1);
        if(spectator) MoveSpectator(dt);
        else network.Predict(*this,dt);
        UpdateCamera();
        return;
    }
    Step(dt);
    PlaySounds();
    if(!FollowCamera()) r.View(camEye,camTarget,CameraUp());
}

void App::PlaySounds()
{
    for(const auto &event:sounds) {
        const auto mix=Spatialize(event,spectator ? camEye : player+BodyOffset,spectator ? r.cameraRight : Right());
        audio.Play(event.cue,mix.volume*volume,mix.pan);
    }
}

void App::Frame(float dt)
{
    if(dt>0) fps=fps>0 ? std::lerp(fps,1.f/dt,1-std::exp(-dt*4)) : 1.f/dt;
    inputFrame = input.ConsumeFrame();
    UpdateInput(std::clamp(dt, 0.0f, .1f));
    if(network.Connected()) {
        auto &visible=network.motion.SampleFrame(std::clamp(dt,0.f,.1f));
        // Only the render pass sees interpolated positions. Do not feed
        // them back into collision detection, targeting or prediction.
        bots.swap(visible);
        if(spectator && following>=0) FollowCamera();
        DrawScene();
        bots.swap(visible);
    } else DrawScene();
    r.Present();
}

} // namespace ninslash
