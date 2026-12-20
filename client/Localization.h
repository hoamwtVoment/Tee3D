#pragma once

#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>

namespace tee::i18n {

// UI thread only. Player names and message bodies are arguments, never keys.
bool Load(const std::filesystem::path &file);
void English(bool enabled);
bool IsEnglish();
std::string_view Tr(std::string_view source);
std::string Format(std::string_view pattern,std::initializer_list<std::string_view> args);

} // namespace tee::i18n
