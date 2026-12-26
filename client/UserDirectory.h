#pragma once
#include <filesystem>
#ifdef _WIN32
#include <windows.h>
#else
#include <cstdlib>
#endif

namespace tee {
inline std::filesystem::path UserDir()
{
    namespace fs=std::filesystem;
#ifdef _WIN32
    wchar_t base[MAX_PATH]{};
    const auto size=GetEnvironmentVariableW(L"LOCALAPPDATA",base,MAX_PATH);
    if(!size || size>=MAX_PATH) return {};
    return fs::path(base)/L"Tee3D";
#else
    // Relative XDG paths are invalid. Never load trust data from the working directory.
    if(const char *base=std::getenv("XDG_CONFIG_HOME");base && fs::path(base).is_absolute())
        return fs::path(base)/"Tee3D";
    if(const char *home=std::getenv("HOME");home && fs::path(home).is_absolute())
        return fs::path(home)/".config"/"Tee3D";
    return {};
#endif
}
} // namespace tee
