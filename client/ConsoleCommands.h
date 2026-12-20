#pragma once

#include <charconv>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tee {
struct App;
struct ConsolePage;

namespace commands {
struct Command {
    std::string_view name,usage,description;
    // A false result prints this entry's usage. No interpreter or script execution.
    bool (*run)(App &,ConsolePage &,std::string_view);
};
using Registry=std::vector<Command>;
void RegisterGraphics(Registry &local);
void RegisterAdmin(Registry &remote);
void RegisterPlayer(Registry &local);
void RegisterStatus(Registry &both);

std::string_view Trim(std::string_view text);
std::string Lower(std::string_view text);
std::string Decimal(float value);

template<class T>
std::optional<T> Number(std::string_view text,T low,T high)
{
    if(text.empty()) return {};
    T value{};
    const char *end=text.data()+text.size();
    const auto result=std::from_chars(text.data(),end,value);
    if(result.ec!=std::errc{} || result.ptr!=end || !(value>=low && value<=high))
        return {};
    return value;
}
} // namespace commands
} // namespace tee
