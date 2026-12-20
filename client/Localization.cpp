#include "Localization.h"
#include <array>
#include <fstream>
#include <map>

namespace tee::i18n {
namespace {

using Table=std::map<std::string,std::string,std::less<>>;
Table english;
bool enabled{};

int Slot(std::string_view s)
{
    if(s.size()<3 || s[0]!='{' || s[1]<'0' || s[1]>'9' || s[2]!='}') return -1;
    return s[1]-'0';
}

auto Slots(std::string_view s)
{
    std::array<size_t,10> counts{};
    while(!s.empty()) {
        const int index=Slot(s);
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
    std::string text;
    auto s=Tr(pattern);
    while(!s.empty()) {
        const int index=Slot(s);
        if(index>=0 && size_t(index)<args.size()) {
            text.append(args.begin()[index]);
            s.remove_prefix(3);
        } else {
            text+=s.front();
            s.remove_prefix(1);
        }
    }
    return text;
}

} // namespace tee::i18n
