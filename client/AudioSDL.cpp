#include "Audio.h"
#include <SDL_audio.h>
#include <SDL.h>

namespace tee {
namespace {
constexpr int Rate=48000;

struct DeviceLock {
    SDL_AudioDeviceID device;
    explicit DeviceLock(SDL_AudioDeviceID id) : device(id) { SDL_LockAudioDevice(device); }
    ~DeviceLock() { SDL_UnlockAudioDevice(device); }
};
}

struct Audio::State {
    struct Voice {
        const audio::Sample *sample{};
        double position{};
        std::array<float,2> gain{};
    };
    audio::Bank bank;
    std::array<Voice,24> voices{};
    SDL_AudioDeviceID device{};
    Voice *traced{};
    bool consumed{},silent{},initialized{};

    ~State()
    {
        // Stop callbacks before releasing the sample bank.
        if(device) SDL_CloseAudioDevice(device);
        if(initialized) SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }

    static void SDLCALL Mix(void *opaque,Uint8 *buffer,int length)
    {
        auto &state=*static_cast<State *>(opaque);
        auto *output=reinterpret_cast<float *>(buffer);
        const size_t count=length/sizeof(float);
        std::fill_n(output,count,0.f);
        for(auto &voice:state.voices) {
            if(!voice.sample) continue;
            const auto &pcm=voice.sample->mono;
            const double step=double(voice.sample->rate)/Rate;
            for(size_t i=0;i+1<count;i+=2) {
                const size_t index=size_t(voice.position);
                if(index>=pcm.size()) { voice.sample=nullptr; break; }
                const float fraction=float(voice.position-index);
                const float a=pcm[index],b=pcm[std::min(index+1,pcm.size()-1)];
                const float value=(a+fraction*(b-a))/32768.f;
                output[i]+=value*voice.gain[0];
                output[i+1]+=value*voice.gain[1];
                voice.position+=step;
            }
            if(state.traced==&voice) state.consumed=true;
        }
        for(size_t i=0;i<count;++i)
            output[i]=state.silent ? 0.f : std::clamp(output[i],-1.f,1.f);
    }
};

Audio::Audio()=default;
Audio::~Audio()=default;

bool Audio::Init(const std::filesystem::path &folder)
{
    Shutdown();
    auto next=std::make_unique<State>();
    if(!next->bank.Load(folder) || SDL_InitSubSystem(SDL_INIT_AUDIO)!=0) return false;
    next->initialized=true;
    next->silent=muted;
    SDL_AudioSpec want{};
    want.freq=Rate;
    want.format=AUDIO_F32SYS;
    want.channels=2;
    want.samples=512;
    want.callback=State::Mix;
    want.userdata=next.get();
    next->device=SDL_OpenAudioDevice(nullptr,0,&want,nullptr,0);
    if(!next->device) return false;
    state=std::move(next);
    if(!paused) SDL_PauseAudioDevice(state->device,0);
    return true;
}

void Audio::Play(Cue cue,float volume,float pan)
{
    if(cue==trace.cue) {
        ++trace.calls;
        trace.mix={volume,pan};
    }
    if(!state || paused || muted || !(volume>0)) return;
    DeviceLock guard(state->device);
    for(auto &voice:state->voices) {
        if(voice.sample) continue;
        const auto *sample=state->bank.Next(cue);
        if(!sample) return;
        voice={sample,0,audio::Gains(volume,pan)};
        if(cue==trace.cue) {
            trace.submitted=true;
            trace.output=voice.gain;
            state->traced=&voice;
            state->consumed=false;
        }
        return;
    }
}

void Audio::TraceCue(Cue cue)
{
    trace={};
    trace.cue=cue;
    if(!state) return;
    DeviceLock guard(state->device);
    state->traced=nullptr;
    state->consumed=false;
}

Audio::Trace Audio::ReadTrace() const
{
    Trace result=trace;
    if(state) {
        DeviceLock guard(state->device);
        result.consumed=state->consumed;
        if(state->silent) result.output={};
    }
    return result;
}

void Audio::SetPaused(bool value)
{
    paused=value;
    if(state) SDL_PauseAudioDevice(state->device,value ? 1 : 0);
}

void Audio::SetMuted(bool value)
{
    muted=value;
    if(!state) return;
    DeviceLock guard(state->device);
    state->silent=value;
}

void Audio::Shutdown()
{
    state.reset();
    trace={};
}
} // namespace tee
