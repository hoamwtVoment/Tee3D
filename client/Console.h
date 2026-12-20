#pragma once

#include <deque>
#include <string>
#include <string_view>
#include <utility>

struct InputFrame;

namespace tee {
struct App;

// The two pages never share editor state, log, completion or history.
struct ConsolePage {
    enum class Mode { Local, Password, Pending, Admin };
    explicit ConsolePage(Mode initial):mode(initial) {}
    Mode mode;
    bool Locked() const { return mode==Mode::Password || mode==Mode::Pending; }
    void Show();
    void Help(std::string_view arg);
    void ClearLog() { log.clear(); scroll=0; }
    void ClearInput();
    void SetMode(Mode value);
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

struct Console {
    using Mode=ConsolePage::Mode;
    ConsolePage local{Mode::Local},remote{Mode::Password};
    bool open{},remoteActive{};
    ConsolePage &Active() { return remoteActive ? remote : local; }
    const ConsolePage &Active() const { return remoteActive ? remote : local; }
    void Show(bool admin);
    void Close();
    void ResetRemote();
    void RemoteNotice(std::string text);
    void Notice(std::string text,bool error=false) { local.Notice(std::move(text),error); }
    void Update(App &app,const InputFrame &frame) { Active().Update(app,frame); }
    void Draw(App &app) { Active().Draw(app); }
};

} // namespace tee
