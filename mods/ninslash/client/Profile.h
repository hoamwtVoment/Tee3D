#pragma once
#include <filesystem>
#include <string>

namespace ninslash {
struct App;
struct Profile {
    std::string name;
    bool open{};
    void Edit();
    void Update(App &app);
    void Draw(App &app);
    static std::string ReadConfig(const std::filesystem::path &file);
private:
    std::string draft,hint;
    bool selected{};
    void Panel(App &app,bool draw);
};
}
