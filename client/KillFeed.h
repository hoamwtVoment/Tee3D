#pragma once
#include "Death.h"
#include <deque>

namespace tee {
class Renderer;

class KillFeed {
public:
    static constexpr float Lifetime=6.f;
    static constexpr size_t Limit=4;
    struct Entry {
        std::string killer,victim;
        int cause;
        bool suicide;
        float age{};
        float Opacity() const { return std::clamp((Lifetime-age)/.75f,0.f,1.f); }
    };
    static float Top(bool stats) { return stats ? 110.f : 12.f; }
    const auto &Entries() const { return entries; }
    void Advance(float dt);
    void Clear() { entries.clear(); }
    void Local(const Death &event,std::string_view player);
    bool Receive(std::string_view notice);
    void Draw(Renderer &r,float scale,bool stats) const;

private:
    std::deque<Entry> entries;
    uint64_t lastSerial{};
    void Push(Entry entry);
};
} // namespace tee
