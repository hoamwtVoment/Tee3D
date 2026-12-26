#include "Audio.h"

#include <fstream>

namespace tee::audio {
namespace {

constexpr const char *Names[] = {
    "jump", "air_jump", "swing", "hammer_hit", "pop", "spread", "lob", "burst",
    "beam", "bounce", "hook_launch", "hook_player", "hook_plate", "hook_miss",
    "hurt", "frag", "spawn", "pickup", "switch", "no_ammo", "land", "hit_weak",
    "hit_strong", "long_hurt", "armor", "heal", "pickup_lob", "pickup_spread",
    "weapon_spawn", "ninja_pickup", "ninja_attack", "ninja_hit"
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
            if(size<16 || word(pos)!=1 || word(pos+14)!=16) return {};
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
        // All supported targets are little-endian.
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
