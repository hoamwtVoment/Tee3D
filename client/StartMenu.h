#pragma once

namespace tee {
struct App;

// A launch screen and the same subpages used by the pause menu. Only a
// connection begun here should return here when its room disappears.
class StartMenu {
public:
    void Open(App &app);
    bool Active() const { return page!=Closed; }
    bool AtHome() const { return page==Home; }
    bool SyncRoom(App &app);
    void Panel(App &app,bool draw);
    void DrawBackground(App &app) const;
private:
    enum Page { Closed, Home, Section } page{Closed};
    bool returnFromRoom{};
    bool playedLocal{};
    int choice{};
};
} // namespace tee
