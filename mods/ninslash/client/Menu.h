#pragma once
#include <string>
#include "Outfit.h"
#include "Arena.h"

namespace ninslash {

struct Menu {
    enum Page { Game, Players, Server, Vote, Settings, Wardrobe, Armory, Backpack, Home, Start, Online, Guide, Quit };
    enum Slider { None, Volume, Sensitivity, Zoom, Fov, RedChannel, GreenChannel, BlueChannel, Rotate };
    Outfit draft;
    int part{},botSlot{-1},weapon{5};
    int pocket{},frame{},tip{};
    bool stock{}, editingSeed{};
    std::string seedDraft;
    float angle{},previewX{},previewY{},previewSize{};
    Page page{Game};
    Slider dragging{None};
    struct AddressEdit {
        std::string draft;
        bool focused{}, selected{};
    } address;
    bool creating{}, editingRoom{}, selectRoomName{};
    std::string roomName,roomTarget;
    ArenaId roomMap{ArenaId::DM1};
    int roomPage{};
    int category{};   // Map, kick, spectate
    int target{-1};   // Map id or bot index, never the visible row number
    int selectedPeer{}; // Keep the same person selected when the roster is reordered
    int rosterPage{};

    void ClearSelection() { target=-1; selectedPeer=0; }
    void ResetList() { ClearSelection(); rosterPage=0; }
};

} // namespace ninslash
