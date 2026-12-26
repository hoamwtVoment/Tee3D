#include "Game.h"

namespace tee {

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

void App::UpdateCamera()
{
    SyncCamera();
    if(FollowCamera()) return;
    r.View(camEye,camTarget,CameraUp());
}

void App::SetConsole(bool visible,bool remote)
{
    if(visible) menu.address={};
    if(visible) console.Show(remote);
    if(!visible && console.open) console.Close();
    emotes.Cancel();
    scoreboard=false;
    inputFrame={};
    input.SetGameplayCapture(!visible && !paused);
    audio.SetPaused(visible || paused);
}

void App::UpdateInput(float dt)
{
    if(credits) {
        UpdateCredits(dt);
        return;
    }
    if(network.Connected() || (!paused && !console.open)) killFeed.Advance(dt);
    network.Poll(*this);
    if(!network.PendingPin().empty()) {
        if(console.open) SetConsole(false);
        SetPaused(true);
        UpdatePause();
        return;
    }
    if(start.SyncRoom(*this)) return;
    if(paused && menu.page==Menu::ConfirmCredits) {
        if(network.Connected()) network.Controls(*this,true);
        UpdatePause();
        return;
    }
    if(profile.open) {
        if(network.Connected()) network.Controls(*this,true);
        profile.Update(*this);
        return;
    }
    if(!paused && !console.open) {
        const bool typing=chat.open;
        if(!typing && inputFrame.keysPressed['T']) {
            inputFrame={};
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
    const bool remote=inputFrame.keysPressed[VK_F2];
    const bool toggle=inputFrame.keysPressed[VK_F1] || remote;
    if(network.Connected() && (paused || console.open || inputFrame.keysPressed[VK_ESCAPE] || toggle))
        network.Controls(*this,true);
    if(toggle || (console.open && inputFrame.keysPressed[VK_ESCAPE])) {
        SetConsole(toggle && (!console.open || console.remoteActive!=remote),remote);
        return;
    }
    if(console.open) {
        console.Update(*this,inputFrame);
        inputFrame={};
        if(!console.open) SetConsole(false);
        UpdateCamera();
        return;
    }
    if(!start.Active() && vote.active && (inputFrame.keysPressed[VK_F3] || inputFrame.keysPressed[VK_F4])) {
        CastVote(!inputFrame.keysPressed[VK_F4]);
        return;
    }
    // Skip the transition frame too: a click on Resume must never reach play.
    if(paused || inputFrame.keysPressed[VK_ESCAPE]) {
        UpdatePause();
        return;
    }
    if(inputFrame.keysPressed['M']) {
        muted=!muted;
        audio.SetMuted(muted);
        SetMessage(muted ? Feedback::Muted : Feedback::Audible);
    }
    if(!network.Connected() && vote.active && (vote.remaining-=dt)<=.0001f)
        ResolveLocalVote(VoteOutcome::Timeout);
    int sentEmote=-1;
    if(spectator) WatchInput();
    if(spectator || respawn>0) emotes={};
    else sentEmote=emotes.Update(inputFrame,dt);
    if(network.Connected()) {
        messageTime=std::max(0.f,messageTime-dt);
        const int before=weapon;
        ReadControls();
        if(before!=weapon) pendingSlot=weapon+1;
        network.Controls(*this,false,sentEmote);
        if(spectator) MoveSpectator(dt);
        else network.Predict(*this,dt);
        UpdateCamera();
        return;
    }
    Step(dt);
    for(const auto &event:deaths) killFeed.Local(event,profile.name);
    PlaySounds();
    if(!FollowCamera()) r.View(camEye,camTarget,CameraUp());
}

SoundMix App::MixSound(const SoundEvent &event) const
{
    V3 listener=player+BodyOffset;
    V3 right=Right();
    if(spectator) {
        // A packet can arrive before FollowCamera has updated the render view.
        // Never attenuate a followed player's sounds from the parked free eye.
        listener=spectatorEye;
        if(following>=0 && following<int(bots.size())) {
            const auto &target=bots[following];
            if(!target.kicked && !target.spectator && (target.alive || target.respawn>0)) {
                listener=target.pos+BodyOffset;
                right={std::cos(target.yaw),0,std::sin(target.yaw)};
                if(followOrbit==3 && !followFirst) right=-right;
            }
        }
    }
    auto mix=Spatialize(event,listener,right);
    mix.volume*=volume;
    return mix;
}

void App::PlaySounds()
{
    for(const auto &event:sounds) {
        const auto mix=MixSound(event);
        audio.Play(event.cue,mix.volume,mix.pan);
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

} // namespace tee
