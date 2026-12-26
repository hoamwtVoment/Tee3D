#pragma once

#include <deque>
#include <string>
#include <string_view>

namespace tee {
struct App;
class Renderer;

struct Chat {
    bool open{};
    void Update(App &app,float dt);
    void Draw(Renderer &r,bool spectator,bool feedbackVisible);
    void Receive(int id,std::string_view hex,std::string name={});
    void System(std::string text);
    std::string_view LastSystem() const;
    void ClearPeer(int id);
    std::string_view Recent(int id,float &opacity) const;
    void DrawBubble(Renderer &r,int id,bool typing,float x,float nameTop,
                    float font,float opacity,float clock) const;

private:
    struct Entry {
        int sender{};
        std::string text,name;
        float age{};
        bool bubble{true};
    };
    void Push(Entry entry);
    std::deque<Entry> history;
    std::string draft;
    int self{},scroll{};
};
} // namespace tee
