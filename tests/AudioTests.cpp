#include "Audio.h"
#include "Simulation.h"

#include <cstdio>
#include <cstdlib>
#include <limits>
#include <set>
#include <fstream>

namespace {
using namespace tee;

#define CHECK(expr) do { if(!(expr)) { \
    std::fprintf(stderr,"line %d: %s\n",__LINE__,#expr); std::exit(1); \
} } while(false)

void CheckDecoder()
{
    // Two frames of 48 kHz stereo, with a padded metadata chunk in front.
    std::array<uint8_t,62> wav{
        'R','I','F','F',54,0,0,0,'W','A','V','E',
        'J','U','N','K',1,0,0,0,42,0,
        'f','m','t',' ',16,0,0,0,1,0,2,0,128,187,0,0,0,238,2,0,4,0,16,0,
        'd','a','t','a',8,0,0,0, 100,0,200,0, 0,128,0,128
    };
    const auto clip=audio::Decode(wav);
    CHECK(clip.rate==48000 && clip.mono.size()==2);
    CHECK(clip.mono[0]==150 && clip.mono[1]==-32768);
    for(size_t end=0;end<wav.size();++end)
        CHECK(audio::Decode({wav.data(),end}).mono.empty());
    wav[49]=255; // Invalid data tag.
    CHECK(audio::Decode(wav).mono.empty());
    wav[49]='a';
    wav[50]=255; // Oversized chunk.
    CHECK(audio::Decode(wav).mono.empty());
    wav[50]=8;
    wav[44]=8; // Unsupported 8-bit encoding.
    CHECK(audio::Decode(wav).mono.empty());
}

void CheckMixer()
{
    for(int i=-12;i<=12;++i) {
        const float pan=.1f*i;
        const auto [l,r]=audio::Gains(.8f,pan);
        CHECK(l>=0 && r>=0 && std::abs(l*l+r*r-.64f)<.00001f);
        if(i<-10) CHECK(r==0);
        if(i>10) CHECK(l==0);
        if(i==0) CHECK(l==r);
    }
    CHECK(audio::Gains(10,1)[1]==1);
    CHECK(audio::Gains(-1,-1)[0]==0);
    CHECK(audio::Gains(std::numeric_limits<float>::quiet_NaN(),0)[0]==0);
    Audio audio;
    // An empty path must fail before opening the sound device.
    CHECK(!audio.Init({}));
    audio.Play(Cue::Spawn);
    audio.SetPaused(true);
    audio.SetMuted(true);
    audio.SetPaused(false);
    audio.Shutdown();
    audio.Shutdown();
}

void CheckEvents()
{
    Simulation s;
    std::array<bool,size_t(Cue::Count)> heard{};
    auto tick=[&](int n=1) {
        for(int i=0;i<n;++i) {
            s.Step(1.f/120);
            for(const auto &ev:s.sounds) {
                heard[size_t(ev.cue)]=true;
                const auto mix=Spatialize(ev,s.player+s.BodyOffset,s.Right());
                CHECK(mix.volume>0 && mix.volume<=1 && std::abs(mix.pan)<=1);
            }
        }
    };
    auto count=[&](Cue cue) {
        return std::count_if(s.sounds.begin(),s.sounds.end(),[&](auto &e){return e.cue==cue;});
    };
    s.InitWorld();
    s.inputFrame.keysPressed[VK_SPACE]=true;
    tick();
    CHECK(count(Cue::Jump)==1);
    tick();
    CHECK(count(Cue::Jump)==0 && count(Cue::AirJump)==1);
    s.inputFrame={};
    tick(150);
    for(int w=Hammer;w<WeaponCount;++w) {
        s.InitWorld();
        s.GrantAll();
        if(w==Hammer) s.bots.front().pos={0,0,-2.2f};
        s.inputFrame.keysPressed['1'+w]=true;
        s.inputFrame.mousePressed[0]=true;
        tick();
        s.inputFrame={};
        tick(48);
    }
    s.InitWorld();
    s.GrantAll();
    s.Select(Rifle);
    s.pitch=-.44f;
    s.inputFrame.mousePressed[0]=true;
    tick();
    s.inputFrame={};
    CHECK(count(Cue::Beam)==1 && count(Cue::Bounce)==0);
    tick(17);
    CHECK(count(Cue::Bounce)==0);
    tick();
    CHECK(count(Cue::Bounce)==1);
    tick();
    CHECK(s.sounds.empty());
    s.InitWorld();
    s.GrantAll();
    s.Select(Rifle);
    s.inputFrame.mouseDown[0]=true;
    tick(180);
    s.inputFrame={};
    tick(360);
    s.ammo[Rifle]=0;
    s.inputFrame.mousePressed[0]=true;
    tick();
    for(float pitch:{-.43f,-.1465f}) {
        s.InitWorld();
        s.pitch=pitch;
        s.inputFrame.mouseDown[1]=true;
        int clips=0;
        for(int frame=0;frame<48;++frame) {
            tick();
            for(const auto &sound:s.sounds) {
                CHECK(s.hook.Attached());
                CHECK(sound.cue==(pitch<-.3f ? Cue::HookPlate : Cue::HookPlayer));
                ++clips;
            }
        }
        CHECK(clips==1);
    }
    for(int releaseFrame:{3,90}) {
        s.InitWorld();
        s.pitch=.12f;
        for(int frame=0;frame<90;++frame) {
            s.inputFrame.mouseDown[1]=frame<releaseFrame;
            tick();
            CHECK(s.sounds.empty());
        }
        CHECK(!s.hook.Visible());
    }
    s.InitWorld();
    s.health=1;
    for(const auto &p:s.pickups) {
        s.player=p.pos;
        tick();
    }
    tick(1500);
    for(size_t n=0;n<heard.size();++n) {
        if(Cue(n)==Cue::HookLaunch || Cue(n)==Cue::HookMiss) {
            CHECK(!heard[n]);
            continue;
        }
        if(!heard[n]) std::fprintf(stderr,"Missing event: %s\n",audio::Name(Cue(n)));
        CHECK(heard[n]);
    }
}

void CheckBank(const std::filesystem::path &dir, int expected)
{
    std::ifstream track(dir.parent_path()/"shrine"/"shrine.wav",std::ios::binary);
    std::vector<uint8_t> wav{std::istreambuf_iterator<char>(track),{}};
    const auto score=audio::Decode(wav);
    CHECK(score.rate==48000 && score.mono.size()==size_t(std::round(Shrine::End*score.rate)));
    auto energy=[&](float t) {
        double sum=0;
        for(size_t n=size_t(t*score.rate);n<size_t((t+.1f)*score.rate);++n)
            sum+=double(score.mono[n])*score.mono[n];
        return sum;
    };
    CHECK(energy(Shrine::Open+.12f)>energy(Shrine::Open-.20f)*12);
    audio::Bank bank;
    CHECK(!bank.Next(Cue::Jump) && !bank.Next(Cue::Count));
    const size_t loaded=bank.Load(dir);
    size_t wavFiles=0, covered=0, frames=0;
    for(const auto &file:std::filesystem::directory_iterator(dir))
        if(file.is_regular_file() && file.path().extension()==L".wav") ++wavFiles;
    for(size_t i=0;i<size_t(Cue::Count);++i) {
        const auto cue=Cue(i);
        const size_t count=bank.Count(cue);
        std::printf("  %s: %zu\n",audio::Name(cue),count);
        if(!count) {
            CHECK(!bank.Next(cue));
            continue;
        }
        ++covered;
        const auto *first=bank.Next(cue);
        std::set<const audio::Sample *> seen;
        for(size_t n=0;n<count;++n) {
            const auto *sample=n ? bank.Next(cue) : first;
            CHECK(sample && !sample->mono.empty() && sample->rate>0);
            CHECK(seen.insert(sample).second);
            CHECK(std::any_of(sample->mono.begin(),sample->mono.end(),[](int16_t x){return x!=0;}));
            frames+=sample->mono.size();
        }
        CHECK(bank.Next(cue)==first);
    }
    std::printf("Decoded %zu/%zu WAV files, %zu/%zu cues, %zu frames.\n",
                loaded,wavFiles,covered,size_t(Cue::Count),frames);
    CHECK(loaded>0 && loaded==wavFiles);
    if(expected>=0) CHECK(loaded==size_t(expected) && covered==size_t(Cue::Count));
    CHECK(!bank.Load({}) && !bank.Next(Cue::Jump));
}

} // namespace

int wmain(int argc, wchar_t **argv)
{
    CheckDecoder();
    CheckMixer();
    CheckEvents();
    if(argc>=2) CheckBank(argv[1],argc>=3 ? std::stoi(argv[2]) : -1);
    if(argc>3 && std::wstring_view(argv[3])==L"--device") {
        const auto hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        Audio output;
        output.SetMuted(true);
        CHECK(output.Init(argv[1]));
        output.SyncShrine(0,.5f);
        output.SyncShrine(Shrine::Open,.5f);
        output.SetPaused(true);
        output.SetPaused(false);
        output.SyncShrine(-1,0);
        output.Shutdown();
        if(SUCCEEDED(hr)) CoUninitialize();
        std::puts("XAudio2 output initialized, paused and stopped (muted)");
    }
    std::puts("Audio checks passed");
    return 0;
}
