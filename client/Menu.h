#pragma once
#include <string>

namespace tee {

struct Menu {
    enum Page { Game, Players, Server, Vote, Browser, Settings, About, ConfirmCredits };
    enum Slider { None, Volume, Sensitivity, Zoom, Fov };
    Page page{Game};
    Slider dragging{None};
    struct AddressEdit {
        std::string draft;
        bool focused{}, selected{};
    } address;
    int category{};   // Map, kick, spectate
    int target{-1};   // Map id or bot index, never the visible row number
    int selectedPeer{}; // Keep the same person selected when the roster is reordered
    int rosterPage{};

    void ClearSelection() { target=-1; selectedPeer=0; }
    void ResetList() { ClearSelection(); rosterPage=0; }
};

} // namespace tee
