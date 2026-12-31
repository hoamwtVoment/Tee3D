#pragma once

#include "Simulation.h"
#include "Input.h"
#include "Renderer.h"
#include "Audio.h"
#include "Console.h"
#include "Emotes.h"
#include "Menu.h"
#include "Vote.h"
#include "Network.h"
#include "ServerBrowser.h"
#include "Chat.h"
#include "KillFeed.h"
#include "Profile.h"
#include "Credits.h"
#include "StartMenu.h"

namespace tee {

struct App : Simulation {
    bool switchMode{};
    NativeWindow hwnd{};
    Renderer r;
    Input input;
    Audio audio;
    Console console;
    EmoteWheel emotes;
    Menu menu;
    Vote vote;
    NetworkClient network;
    ServerBrowser browser;
    Chat chat;
    KillFeed killFeed;
    Profile profile;
    StartMenu start;
    std::array<std::string,9> peerNames;
    void SendName();
    void ReceiveNames(std::string_view names);
    std::string PeerName(int id) const;
    std::string TargetName(int target) const;
    void DrawNameplates();
    int following{-1};
    bool followFirst{};
    int followOrbit{};
    float PeerOpacity(const Bot &bot) const;
    void WatchInput();
    bool FollowCamera();
    bool localAdmin{};
    int pendingSlot{};
    SoundMix MixSound(const SoundEvent &event) const;
    void PlaySounds();
    std::unique_ptr<Simulation> offline;
    std::unique_ptr<Credits> credits;
    void EnterCredits();
    void UpdateCredits(float dt);
    bool ConnectRoom() { return ConnectRoom(network.Address()); }
    bool ConnectRoom(std::string_view address);
    void DisconnectRoom(std::string_view reason={});
    void AdminCommand(std::string_view command,std::string_view arg);
    void StartVote(Proposal type,int target);
    void CastVote(bool yes);
    void ResolveLocalVote(VoteOutcome result);
    void MoveBotOut(int target,bool kick);
    void DrawVote();
    void SetSpectator(bool value,bool announce=true);
    void ChangeMap(ArenaId id);
    float volume{1.f}, fps{};
    bool showFps{true};
    void LoadSettings();
    void SaveSettings() const;
    bool paused{}, muted{};

    void SetConsole(bool visible,bool remote=false);
    void SetPaused(bool value);
    void UpdatePause();
    void DrawPause();
    void UpdateCamera();
    void UpdateInput(float dt);
    void DrawScene(bool hud = true);
    void DrawHUD();
    void Frame(float dt);
};

extern App* gApp;

} // namespace tee
