#include "Audio.h"
#include <xaudio2.h>

namespace tee {
namespace {
constexpr UINT32 Rate=48000;
}

struct Audio::State {
    audio::Bank bank;
    IXAudio2 *engine{};
    IXAudio2MasteringVoice *master{};
    std::array<IXAudio2SourceVoice *,24> voices{};
    IXAudio2SourceVoice *tracedVoice{};
    bool ownsCom{};

    ~State()
    {
        // XAudio2 borrows the PCM pointers, so destroy voices before the bank.
        if(engine) engine->StopEngine();
        for(auto *v:voices) if(v) v->DestroyVoice();
        if(master) master->DestroyVoice();
        if(engine) engine->Release();
        if(ownsCom) CoUninitialize();
    }

    bool Open()
    {
        const HRESULT com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        ownsCom=SUCCEEDED(com);
        // WIC may already have initialized an STA on this same game thread.
        if(!ownsCom && com!=RPC_E_CHANGED_MODE) return false;
        if(FAILED(XAudio2Create(&engine)) ||
           FAILED(engine->CreateMasteringVoice(&master,2,Rate))) return false;

        const WAVEFORMATEX mono{WAVE_FORMAT_PCM,1,Rate,Rate*2,2,16,0};
        for(auto &voice:voices) {
            if(FAILED(engine->CreateSourceVoice(&voice,&mono,0,4.f)) ||
               FAILED(voice->Start())) return false;
        }
        return true;
    }
};

Audio::Audio()=default;
Audio::~Audio()=default;

bool Audio::Init(const std::filesystem::path &folder)
{
    Shutdown();
    auto next=std::make_unique<State>();
    if(!next->bank.Load(folder) || !next->Open()) return false;
    state=std::move(next);
    if(paused) state->engine->StopEngine();
    if(muted) state->master->SetVolume(0);
    return true;
}

void Audio::Play(Cue cue, float volume, float pan)
{
    if(cue==trace.cue) {
        ++trace.calls;
        trace.mix={volume,pan};
    }
    if(!state || paused || muted || !(volume>0)) return;
    for(auto *voice:state->voices) {
        XAUDIO2_VOICE_STATE current{};
        voice->GetState(&current,XAUDIO2_VOICE_NOSAMPLESPLAYED);
        if(current.BuffersQueued) continue;

        const auto *sample=state->bank.Next(cue);
        if(!sample) return;
        const auto gains=audio::Gains(volume,pan);
        if(FAILED(voice->SetOutputMatrix(state->master,1,2,gains.data())) ||
           FAILED(voice->SetFrequencyRatio(float(sample->rate)/Rate))) return;
        XAUDIO2_BUFFER buffer{};
        buffer.Flags=XAUDIO2_END_OF_STREAM;
        buffer.AudioBytes=UINT32(sample->mono.size()*sizeof(int16_t));
        buffer.pAudioData=reinterpret_cast<const BYTE *>(sample->mono.data());
        if(SUCCEEDED(voice->SubmitSourceBuffer(&buffer)) && cue==trace.cue) {
            trace.submitted=true;
            state->tracedVoice=voice;
        }
        return;
    }
}

void Audio::TraceCue(Cue cue)
{
    trace={};
    trace.cue=cue;
    if(state) state->tracedVoice=nullptr;
}

Audio::Trace Audio::ReadTrace() const
{
    Trace result=trace;
    if(state && state->tracedVoice) {
        XAUDIO2_VOICE_STATE playback{};
        state->tracedVoice->GetState(&playback);
        // END_OF_STREAM resets SamplesPlayed when the buffer has drained.
        result.consumed=playback.SamplesPlayed>0 || !playback.BuffersQueued;
        state->tracedVoice->GetOutputMatrix(state->master,1,2,result.output.data());
        float master=0;
        state->master->GetVolume(&master);
        for(auto &gain:result.output) gain*=master;
    }
    return result;
}

void Audio::SetPaused(bool value)
{
    if(paused==value) return;
    paused=value;
    if(!state) return;
    if(paused) state->engine->StopEngine();
    else state->engine->StartEngine();
}

void Audio::SetMuted(bool value)
{
    muted=value;
    if(state) state->master->SetVolume(value ? 0.f : 1.f);
}

void Audio::Shutdown()
{
    trace={};
    state.reset();
}

} // namespace tee
