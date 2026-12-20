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

void App::SetConsole(bool visible)
{
    if(visible) menu.address={};
    if(visible && !console.open) console.Toggle();
    if(!visible && console.open) console.Close();
    emotes.Cancel();
    scoreboard=false;
    inputFrame={};
    input.SetGameplayCapture(!visible && !paused);
    audio.SetPaused(visible || paused);
}

bool App::ShowingShrine() const
{
    return !skipShrineCamera && !paused && !console.open && !profile.open &&
           !scoreboard && !chat.open && !emotes.open;
}

void App::UpdateInput(float dt)
{
    // The room can remove a cast on any snapshot, including while a menu
    // is open. Remember the last visible pose, not just the local R key.
    const bool connected=network.Connected(),cutIn=ShowingShrine();
    const auto map=arena.id;
    const float previousTime=time;
    std::array<Shrine,9> previous{};
    previous[0]=shrine;
    for(const auto &other:otherShrines) previous[other.peerId]=other;
    ApplyInput(dt);
    if(map!=arena.id || connected!=network.Connected() || time<previousTime) {
        shrineOutros={};
        return;
    }
    std::array<bool,9> live{};
    live[0]=shrine.Active();
    for(const auto &other:otherShrines) live[other.peerId]=true;
    for(size_t i=0;i<shrineOutros.size();++i) {
        auto &out=shrineOutros[i];
        if(live[i] || (!i && (respawn>0 || spectator))) {
            out={};
        } else if(previous[i].Active() && previous[i].age<Shrine::End-.15f) {
            out={previous[i],0,!i && cutIn && previous[i].age<9.1f};
        } else if(out.cast.Active() && (connected || (!paused && !console.open))) {
            out.elapsed+=dt;
            if(out.Progress()>=1) out={};
        }
    }
}

void App::ApplyInput(float dt)
{
    network.Poll(*this);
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
    if(!shrine.Active()) skipShrineCamera=false;
    if(inputFrame.keysPressed['R'] && network.Connected() && (hasShrine || shrine.Active()))
        network.Command("i shrine");
    if(shrine.Active() && (inputFrame.mouseDown[0] || inputFrame.mouseDown[1] ||
       inputFrame.mousePressed[0] || inputFrame.mousePressed[1] ||
       inputFrame.keysDown['W'] || inputFrame.keysDown['A'] ||
       inputFrame.keysDown['S'] || inputFrame.keysDown['D'] ||
       inputFrame.keysDown[VK_SPACE])) skipShrineCamera=true;
    if(network.Connected()) {
        messageTime=std::max(0.f,messageTime-dt);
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
        audio.Play(event.cue,mix.volume*volume*(shrine.Active() ? .29f : 1.f),mix.pan);
    }
}

ShrineMix App::ShrineMusic() const
{
    if(shrine.Active()) return {shrine.age,.9f};
    const V3 listener=spectator ? camEye : player;
    for(const auto &other:otherShrines)
        if(other.Contains(listener)) return {other.age,.55f};
    for(const auto &out:shrineOutros) {
        if(!out.cast.Active() || (out.cast.peerId && !out.cast.Contains(listener))) continue;
        // A cancelled wind-up must not trigger the chorus while fading.
        const float end=out.cast.age<Shrine::Open ? Shrine::Open : Shrine::End;
        const float duration=std::min(ShrineOutro::Duration,end-out.cast.age);
        if(out.elapsed<duration)
            return {out.cast.age+out.elapsed,(out.cast.peerId ? .55f : .9f)*out.Strength(duration)};
    }
    return {};
}

void App::Frame(float dt)
{
    if(dt>0) fps=fps>0 ? std::lerp(fps,1.f/dt,1-std::exp(-dt*4)) : 1.f/dt;
    inputFrame = input.ConsumeFrame();
    UpdateInput(std::clamp(dt, 0.0f, .1f));
    const auto mix=ShrineMusic();
    audio.SyncShrine(mix.age,volume*mix.gain);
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
