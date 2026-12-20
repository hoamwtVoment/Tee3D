#pragma once

#include "SoundEvents.h"
#include <filesystem>
#include <span>

namespace tee::audio {

// A bank owns its sample buffers until all voices have stopped. Keep this
// independent from XAudio2 so a build or pack check never opens a device.
struct Sample {
    std::vector<int16_t> mono;
    uint32_t rate{};
};

Sample Decode(std::span<const uint8_t> wav);
const char *Name(Cue cue);
std::array<float,2> Gains(float volume, float pan);

class Bank {
public:
    size_t Load(const std::filesystem::path &folder);
    size_t Count(Cue cue) const;
    const Sample *Next(Cue cue);

private:
    struct Group {
        std::vector<Sample> variants;
        size_t next{};
    };
    std::array<Group,size_t(Cue::Count)> groups;
};

} // namespace tee::audio

namespace tee {

class Audio {
public:
    Audio();
    ~Audio();
    Audio(const Audio &)=delete;
    Audio &operator=(const Audio &)=delete;

    bool Init(const std::filesystem::path &folder);
    void Play(Cue cue, float volume=1.f, float pan=0.f);
    void SetPaused(bool paused);
    void SetMuted(bool muted);
    void Shutdown();

    // Opt-in, single-cue trace for the loopback test. Poll on the game thread.
    struct Trace {
        Cue cue{Cue::Count};
        unsigned calls{};
        SoundMix mix{};
        bool submitted{}, consumed{};
        std::array<float,2> output{};
    };
    void TraceCue(Cue cue);
    Trace ReadTrace() const;

private:
    struct State;
    std::unique_ptr<State> state;
    bool paused{}, muted{};
    Trace trace;
};

} // namespace tee
