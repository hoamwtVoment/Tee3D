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

namespace ninslash {

struct App : Simulation {
    bool switchMode{};
    bool english{}; // Preserve the common UI preference even for untranslated screens.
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
    Outfit outfit,custom;
    static Outfit DefaultBot(size_t slot);
    std::array<Outfit,4> botOutfits{DefaultBot(0),DefaultBot(1),DefaultBot(2),DefaultBot(3)};
    void SaveOutfits() const;
    std::array<Outfit,9> peerOutfits{};
    Outfit BotOutfit(size_t index) const;
    void ApplyOutfit(const Outfit &value);
    void SendOutfit();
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
    module::Pack blueprints{};
    void SavePack() const;
    void SendPack(int equip=0);
    void EditPack(int index,int recipe,bool equip);
    void OpenPack();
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
    bool home{}, canResume{}, trainingBots{true}, allWeapons{};
    int difficulty{2};
    float homeTime{};
    ArenaId randomMap{ArenaId(314159)};
    void RollMap();
    ArenaId startMap{ArenaId::DM1};
    void EnterHome(bool resume);
    void PlayLocal(bool resume);
    void DrawHome();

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

} // namespace ninslash
