#include "Audio.h"

#include <xaudio2.h>
#include <fstream>

namespace tee::audio {
namespace {

constexpr const char *Names[] = {
    "jump", "air_jump", "swing", "hammer_hit", "pop", "spread", "lob", "burst",
    "beam", "bounce", "hook_launch", "hook_player", "hook_plate", "hook_miss",
    "hurt", "frag", "spawn", "pickup", "switch", "no_ammo", "land", "hit_weak",
    "hit_strong", "long_hurt", "armor", "heal", "pickup_lob", "pickup_spread",
    "weapon_spawn"
};
static_assert(std::size(Names)==size_t(Cue::Count));
constexpr size_t MaxBytes=16*1024*1024;

Sample ReadSample(const std::filesystem::path &path)
{
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    if(!file) return {};
    const auto length=file.tellg();
    if(length<=0 || length>std::streamoff(MaxBytes)) return {};
    std::vector<uint8_t> bytes(static_cast<size_t>(length));
    file.seekg(0);
    if(!file.read(reinterpret_cast<char *>(bytes.data()),std::streamsize(bytes.size())))
        return {};
    return Decode(bytes);
}

} // namespace

// Accept PCM16 mono or stereo WAV. Ignore metadata and unknown chunks,
// respecting the even-byte padding between chunks written by some encoders.
Sample Decode(std::span<const uint8_t> wav)
{
    if(wav.size()<12 || wav.size()>MaxBytes || std::memcmp(wav.data(),"RIFF",4) ||
       std::memcmp(wav.data()+8,"WAVE",4)) return {};

    auto word=[&](size_t p) { return uint16_t(wav[p] | wav[p+1]<<8); };
    auto dword=[&](size_t p) { return word(p) | (uint32_t(word(p+2))<<16); };
    const size_t end=size_t(dword(4))+8;
    if(end>wav.size()) return {};
    size_t data=0, bytes=0;
    unsigned channels=0;
    Sample sample;
    for(size_t pos=12;pos+8<=end;) {
        const uint8_t *id=wav.data()+pos;
        const size_t size=dword(pos+4);
        pos+=8;
        if(size>end-pos) return {};
        if(!std::memcmp(id,"fmt ",4)) {
            if(size<16 || word(pos)!=WAVE_FORMAT_PCM || word(pos+14)!=16) return {};
            channels=word(pos+2);
            sample.rate=dword(pos+4);
            if((channels!=1 && channels!=2) || word(pos+12)!=channels*2 ||
               sample.rate<8000 || sample.rate>192000) return {};
        } else if(!std::memcmp(id,"data",4)) {
            data=pos;
            bytes=size;
        }
        pos+=size+(size&1);
    }
    if(!channels || !bytes || bytes%(channels*2)) return {};
    sample.mono.resize(bytes/(channels*2));
    if(channels==1) {
        // All supported Windows targets are little-endian.
        std::memcpy(sample.mono.data(),wav.data()+data,bytes);
    } else {
        for(auto &v:sample.mono) {
            const int left=int16_t(word(data)), right=int16_t(word(data+2));
            v=int16_t((left+right)/2);
            data+=4;
        }
    }
    return sample;
}

const char *Name(Cue cue)
{
    return size_t(cue)<std::size(Names) ? Names[size_t(cue)] : "";
}

std::array<float,2> Gains(float volume, float pan)
{
    // Constant-power stereo: panning through centre should not sound quieter.
    const float v=std::isfinite(volume) ? std::clamp(volume,0.f,1.f) : 0;
    const float p=std::isfinite(pan) ? std::clamp(pan,-1.f,1.f) : 0;
    return {v*std::sqrt(.5f*(1-p)),v*std::sqrt(.5f*(1+p))};
}

size_t Bank::Load(const std::filesystem::path &folder)
{
    size_t count=0;
    for(size_t i=0;i<groups.size();++i) {
        auto &group=groups[i];
        group={};
        if(folder.empty()) continue;
        for(int n=1;n<=12;++n) {
            std::string path=Names[i];
            if(n!=1) path+=(n<10 ? "-0" : "-")+std::to_string(n);
            Sample sample=ReadSample(folder/(path+".wav"));
            if(sample.mono.empty()) continue;
            group.variants.push_back(std::move(sample));
            ++count;
        }
    }
    return count;
}

size_t Bank::Count(Cue cue) const
{
    return size_t(cue)<groups.size() ? groups[size_t(cue)].variants.size() : 0;
}

const Sample *Bank::Next(Cue cue)
{
    const size_t count=Count(cue);
    if(!count) return nullptr;
    auto &group=groups[size_t(cue)];
    const Sample *sample=&group.variants[group.next];
    group.next=(group.next+1)%count;
    return sample;
}

} // namespace tee::audio

namespace tee {
namespace {
constexpr UINT32 Rate=48000;
}

struct Audio::State {
    audio::Bank bank;
    IXAudio2 *engine{};
    IXAudio2MasteringVoice *master{};
    std::array<IXAudio2SourceVoice *,24> voices{};
    audio::Sample score;
    IXAudio2SourceVoice *shrine{};
    float scoreStart{};
    bool ownsCom{};

    ~State()
    {
        // XAudio2 borrows the PCM pointers, so destroy voices before the bank.
        if(engine) engine->StopEngine();
        if(shrine) shrine->DestroyVoice();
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
    next->score=audio::ReadSample(folder.parent_path()/"shrine"/"shrine.wav");
    state=std::move(next);
    if(paused) state->engine->StopEngine();
    if(muted) state->master->SetVolume(0);
    return true;
}

void Audio::Play(Cue cue, float volume, float pan)
{
    if(!state || paused || muted || !(volume>0)) return;
    for(auto *voice:state->voices) {
        XAUDIO2_VOICE_STATE current{};
        voice->GetState(&current,XAUDIO2_VOICE_NOSAMPLESPLAYED);
        if(current.BuffersQueued) continue;

        const auto *sample=state->bank.Next(cue);
        if(!sample) return;
        const auto gains=audio::Gains(volume,pan);
        voice->SetOutputMatrix(state->master,1,2,gains.data());
        voice->SetFrequencyRatio(float(sample->rate)/Rate);
        XAUDIO2_BUFFER buffer{};
        buffer.Flags=XAUDIO2_END_OF_STREAM;
        buffer.AudioBytes=UINT32(sample->mono.size()*sizeof(int16_t));
        buffer.pAudioData=reinterpret_cast<const BYTE *>(sample->mono.data());
        voice->SubmitSourceBuffer(&buffer);
        return;
    }
}

// A dedicated voice cannot be stolen by a barrage of simultaneous hits.
// Drive it from the simulation clock, including late joins and pause/resume.
void Audio::SyncShrine(float age,float volume)
{
    if(!state) return;
    auto &voice=state->shrine;
    const auto &clip=state->score;
    const bool play=age>=0 && age*Rate<clip.mono.size() && clip.rate==Rate;
    if(voice) {
        XAUDIO2_VOICE_STATE status{};
        voice->GetState(&status);
        if(!play || std::abs(age-state->scoreStart-float(status.SamplesPlayed)/Rate)>.14f) {
            voice->DestroyVoice();
            voice=nullptr;
        }
    }
    if(!play || paused) return;
    if(!voice) {
        const WAVEFORMATEX mono{WAVE_FORMAT_PCM,1,Rate,Rate*2,2,16,0};
        if(FAILED(state->engine->CreateSourceVoice(&voice,&mono))) return;
        XAUDIO2_BUFFER buffer{};
        buffer.Flags=XAUDIO2_END_OF_STREAM;
        buffer.AudioBytes=UINT32(clip.mono.size()*sizeof(int16_t));
        buffer.pAudioData=reinterpret_cast<const BYTE *>(clip.mono.data());
        buffer.PlayBegin=UINT32(age*Rate);
        state->scoreStart=age;
        voice->SetVolume(volume);
        if(FAILED(voice->SubmitSourceBuffer(&buffer)) || FAILED(voice->Start())) {
            voice->DestroyVoice();
            voice=nullptr;
        }
    } else voice->SetVolume(volume);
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
    state.reset();
}

} // namespace tee
