#pragma once

#include <deque>
#include <string>
#include <string_view>

struct InputFrame;

namespace ninslash {
struct App;

// This is a local game command line, never an operating-system shell.
struct Console {
    bool open{};
    void Toggle();
    void Close();
    void Update(App &app, const InputFrame &frame);
    void Draw(App &app);
    void Notice(std::string text,bool error=false);

private:
    friend struct ConsoleTest;
    enum class Tone { Info, Prompt, Result, Error };
    struct Entry { std::string text; Tone tone; };
    std::deque<Entry> log;
    std::deque<std::string> history;
    std::string line, draft, prefix;
    size_t cursor{}, historyDepth{}, scroll{};
    int completion{-1};
    bool started{};

    void Write(std::string text,Tone tone=Tone::Info);
    std::string DisplayLine() const;
    void Edit(std::string text);
    void Recall(bool older);
    void Complete(bool reverse);
    void Submit(App &app);
    void Execute(App &app,std::string_view text);
};

} // namespace ninslash
