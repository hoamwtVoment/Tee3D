#include "Localization.h"
#include "MessageFormat.h"
#include "Simulation.h"
#include <array>
#include <fstream>
#include <map>

namespace tee::i18n {
namespace {

using Table=std::map<std::string,std::string,std::less<>>;
Table english;
bool enabled{};

auto Slots(std::string_view s)
{
    std::array<size_t,10> counts{};
    while(!s.empty()) {
        const int index=MessageSlot(s);
        if(index>=0) ++counts[index];
        s.remove_prefix(index<0 ? 1 : 3);
    }
    return counts;
}

} // namespace

bool Load(const std::filesystem::path &file)
{
    std::ifstream in(file,std::ios::binary);
    if(!in) return false;
    Table next;
    std::string line;
    while(std::getline(in,line)) {
        if(!line.empty() && line.back()=='\r') line.pop_back();
        if(line.empty() || line.front()=='#') continue;
        const auto tab=line.find('\t');
        if(tab==0 || tab==line.npos || tab+1==line.size() || line.find('\t',tab+1)!=line.npos ||
           line.find('\0')!=line.npos || line.size()>4096) return false;
        auto key=line.substr(0,tab),value=line.substr(tab+1);
        if(Slots(key)!=Slots(value) || !next.emplace(std::move(key),std::move(value)).second)
            return false;
    }
    if(!in.eof() || next.empty()) return false;
    english.swap(next);
    return true;
}

void English(bool value) { enabled=value; }
bool IsEnglish() { return enabled; }

std::string_view Tr(std::string_view source)
{
    if(enabled) {
        const auto it=english.find(source);
        if(it!=english.end()) return it->second;
    }
    return source;
}

std::string Format(std::string_view pattern,std::initializer_list<std::string_view> args)
{
    return Substitute(Tr(pattern),args);
}

std::string HudMessage(const Simulation &game)
{
    using Feedback=Simulation::Feedback;
    switch(game.feedback) {
    case Feedback::Literal: return game.message;
    case Feedback::MapError: return Format("地图加载失败：{0}",{game.arena.error});
    case Feedback::Frag: return Text("击杀成功");
    case Feedback::Respawn: return Text("等待重生");
    case Feedback::Empty: return Text("弹药耗尽");
    case Feedback::Refill: {
        constexpr const char *names[]={"锤子","手枪","霰弹枪","榴弹发射器","激光枪","忍者刀"};
        static_assert(std::size(names)==WeaponCount);
        if(game.feedbackValue<0 || game.feedbackValue>=WeaponCount) return {};
        return Format("{0} · 弹药补满",{Tr(names[game.feedbackValue])});
    }
    case Feedback::Health: return Format("生命 +{0}",{std::to_string(game.feedbackValue)});
    case Feedback::Armor: return Format("护甲 +{0}",{std::to_string(game.feedbackValue)});
    case Feedback::Muted: return Text("音效已关闭");
    case Feedback::Audible: return Text("音效已开启");
    }
    return {};
}

} // namespace tee::i18n
