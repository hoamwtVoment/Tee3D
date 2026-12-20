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
#include "Chat.h"
#include "Profile.h"

namespace tee {

// Visual remnants never participate in hit tests, collision or snapshots.
struct ShrineOutro {
    static constexpr float Duration=.90f;
    Shrine cast;
    float elapsed{};
    bool cutIn{};
    float Progress() const { return std::clamp(elapsed/Duration,0.f,1.f); }
    float Strength(float duration=Duration) const {
        const float u=std::clamp(elapsed/duration,0.f,1.f);
        return 1-u*u*(3-2*u);
    }
};

struct ShrineMix {
    float age{-1},gain{};
};

struct App : Simulation {
    HWND hwnd{};
    Renderer r;
    Input input;
    Audio audio;
    Console console;
    EmoteWheel emotes;
    Menu menu;
    Vote vote;
    NetworkClient network;
    Chat chat;
    Profile profile;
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
    bool skipShrineCamera{};
    std::array<ShrineOutro,9> shrineOutros{}; // local, then peers 1..8
    bool ShowingShrine() const;
    ShrineMix ShrineMusic() const;
    void ApplyInput(float dt);
    int pendingSlot{};
    void PlaySounds();
    std::unique_ptr<Simulation> offline;
    bool ConnectRoom() { return ConnectRoom(network.Address()); }
    bool ConnectRoom(std::string_view address);
    void DisconnectRoom(std::string_view reason="你已退出房间");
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

    void SetConsole(bool visible);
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
