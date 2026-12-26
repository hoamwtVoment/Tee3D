#include "Game.h"
#include "Showcase.h"
#include "Audio.h"
#include "Version.h"
#include "PlayerText.h"

#include <cstdio>
#include <fstream>

namespace tee {
namespace {

// Action replays at 1/4 speed; UI sequences use real time. All clips
// share a 30 fps output clock. Nothing is captured from the desktop.
constexpr float Tick=1.f/120;
constexpr float Normal=1.f/30;

// Only the event timestamps are stretched. The individual recordings still
// play at their original pitch, even if rendering takes longer than real time.
struct Soundtrack {
    static constexpr size_t Rate=48000, Fps=30;
    std::vector<float> stereo;

    explicit Soundtrack(int frames) : stereo(size_t(frames)*Rate/Fps*2) {}

    void Add(int frame, const audio::Sample &sample, SoundMix mix)
    {
        const auto [left,right]=audio::Gains(mix.volume,mix.pan);
        const size_t first=size_t(frame)*Rate/Fps;
        const auto &src=sample.mono;
        for(size_t i=first;i<stereo.size()/2;++i) {
            const size_t elapsed=(i-first)*sample.rate;
            const size_t j=elapsed/Rate;
            if(j>=src.size()) break;
            const float t=float(elapsed%Rate)/float(Rate);
            const float value=std::lerp(float(src[j]),float(src[std::min(j+1,src.size()-1)]),t);
            stereo[2*i]+=left*value;
            stereo[2*i+1]+=right*value;
        }
    }

    bool Save(const std::filesystem::path &file) const
    {
        // Leave headroom for AAC when a hit, voice and blast overlap. Never
        // normalize a quiet clip up to full volume.
        float peak=0;
        for(float s:stereo) peak=std::max(peak,std::abs(s));
        if(peak<1) return false;
        const float gain=std::min(1.f,30000.f/peak);
        std::vector<int16_t> pcm(stereo.size());
        for(size_t i=0;i<pcm.size();++i)
            pcm[i]=int16_t(std::lround(stereo[i]*gain));
        std::ofstream out(file,std::ios::binary);
        out.write(reinterpret_cast<const char *>(pcm.data()),std::streamsize(pcm.size()*sizeof(int16_t)));
        out.close();
        return bool(out);
    }
};

struct Recorder {
    App &app;
    const std::filesystem::path &folder;
    std::ostream &log;
    audio::Bank bank{};
    std::string_view caption{};

    void Caption()
    {
        if(caption.empty() || app.paused) return;
        constexpr float ink[]={.045f,.075f,.13f,.8f},gold[]={1,.83f,.43f,1};
        const float width=app.r.MeasureText(caption,21)+36;
        const float left=app.r.width-width-23;
        app.r.RoundRect(left,21,width,41,13,ink);
        app.r.Label(left+18,31,21,caption,gold);
        app.r.FlushUI();
    }

    void Reset(Weapon item, size_t targets=0)
    {
        app.InitWorld();
        app.GrantAll();
        app.pickups.clear();
        app.bots.resize(targets);
        app.Select(item);
        app.UpdateCamera();
    }

    template<typename Action>
    HRESULT Take(const char *clip, int frames, Action action)
    {
        Soundtrack track(frames);
        char path[64];
        for(int i=0;i<frames;++i) {
            caption={};
            app.sounds.clear();
            const bool hud=action(i);
            // Follow the actual render view, including the side-on replays.
            const V3 listener=LenSq(app.r.eye-app.camEye)<.0001f ?
                app.player+Simulation::BodyOffset : app.r.eye;
            for(const SoundEvent &sound:app.sounds) {
                const auto *sample=bank.Next(sound.cue);
                log<<clip<<"["<<std::dec<<i<<"]: "<<audio::Name(sound.cue)<<'\n';
                if(!sample) {
                    log<<"Missing recording in resources/audio"<<std::endl;
                    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
                }
                track.Add(i,*sample,Spatialize(sound,listener,app.r.cameraRight));
            }
            app.DrawScene(hud);
            Caption();
            if(std::string_view(clip)=="dm1" && i<76) {
                const float alpha=std::clamp((76-i)/16.f,0.f,1.f);
                const float white[]={1,1,1,alpha},gold[]={1,.84f,.42f,alpha};
                app.r.Label(44,598,48,"TEE 3D",white,2);
                app.r.Label(46,654,23,std::string(Version)+"     /     DM1",gold,1.5f);
                app.r.FlushUI();
            }
            std::snprintf(path,sizeof(path),"%s-%04d.png",clip,i);
            const HRESULT hr=app.r.SaveFrame(folder/path);
            if(FAILED(hr)) {
                log<<path<<": "<<std::hex<<hr<<std::endl;
                return hr;
            }
        }
        if(!track.Save(folder/(std::string(clip)+".s16le"))) {
            log<<clip<<": silent mix or failed to write audio"<<std::endl;
            return E_FAIL;
        }
        log<<clip<<": "<<std::dec<<frames<<" frames"<<std::endl;
        return S_OK;
    }

    HRESULT Bridge()
    {
        app.InitWorld(ArenaId::DM1);
        return Take("dm1",135,[&](int frame) {
            app.inputFrame={};
            app.inputFrame.keysPressed[VK_SPACE]=frame==82;
            app.inputFrame.mousePressed[0]=frame==97;
            app.UpdateInput(Tick);
            if(frame>=80) return true;
            const float t=frame/80.f;
            const float ease=t*t*(3-2*t);
            const V3 eye=Lerp({28,42,68},app.camEye,ease);
            const V3 focus=Lerp({0,18,0},app.camEye+app.aimDir*10,ease);
            app.r.View(eye,focus);
            return false;
        });
    }

    HRESULT Views()
    {
        app.InitWorld(ArenaId::DM1);
        app.SetPaused(true);
        app.menu.page=Menu::Settings;
        return Take("views",214,[&](int i) {
            app.inputFrame={};
            if(i<46) return true;
            if(i==46) app.SetPaused(false);
            app.inputFrame.keysPressed[VK_F6]=i==46;
            app.inputFrame.keysPressed[VK_F5]=i==104;
            app.inputFrame.keysPressed[VK_F7]=i==156;
            app.inputFrame.keysPressed['2']=i==62;
            app.inputFrame.keysPressed['1']=i==168;
            app.inputFrame.mouseDx=i<104 ? 3 : -2;
            app.inputFrame.mouseDy=i<98 ? 1 : i>=156 ? -1 : 0;
            app.UpdateInput(Normal);
            caption=i<104 ? "F6   /   过肩视角" : i<156 ? "F5   /   第一人称" : "F7   /   正面视角";
            return true;
        });
    }

    HRESULT Jump()
    {
        Reset(Gun);
        return Take("jump",138,[&](int i) {
            app.inputFrame={};
            app.inputFrame.keysPressed[VK_SPACE]=i==11 || i==42;
            app.inputFrame.keysDown['D']=i>4 && i<50;
            app.UpdateInput(Normal*.5f);
            caption=!app.doubleJump ? "二段跳   /   双脚变黑" :
                    i>42 ? "落地   /   恢复空中跳跃" : "空格   /   起跳";
            return true;
        });
    }

    HRESULT Occlusion()
    {
        Reset(Gun,2);
        return Take("occlusion",103,[&](int i) {
            // Drive the occluder across a fixed eye-to-subject segment.
            // The fade itself is the same test as in a real room.
            auto &actor=app.bots[1];
            actor.pos=Lerp(app.camEye,app.player+app.BodyOffset,.48f)-app.BodyOffset;
            actor.pos.x+=(i-51)*.082f;
            actor.yaw=PI/2;
            actor.stride=i*.21f;
            actor.peerId=2;
            actor.velocity={2.5f,0,0};
            app.peerNames[2]="夏天";
            app.inputFrame={};
            app.inputFrame.mouseDown[0]=i>=42 && i<68;
            app.UpdateInput(Normal*.5f);
            caption="遮挡淡出   /   镜头保持稳定";
            return true;
        });
    }

    HRESULT Scatter()
    {
        Reset(Shotgun,1);
        return Take("scatter",113,[&](int i) {
            app.inputFrame={};
            app.inputFrame.mousePressed[0]=i==12 || i==82;
            app.UpdateInput(Tick);
            caption="霰弹   /   即时命中";
            if(i>=58) {
                app.r.View({8.6f,2.8f,-4.f},{0,1.15f,-5.6f});
                return false;
            }
            return true;
        });
    }

    HRESULT Conversation()
    {
        app.InitWorld();
        app.chat={};
        app.bots[1].peerId=2;
        app.peerNames[2]="夏天";
        app.bots[3].peerId=3;
        app.peerNames[3]="小风";
        return Take("chat",168,[&](int i) {
            app.inputFrame={};
            app.inputFrame.keysPressed['2']=i==1;
            app.bots[1].typing=i<34;
            app.bots[3].typing=i>=40 && i<86;
            if(i==2) app.chat.System("「小风」 #3 加入了游戏");
            if(i==34) app.chat.Receive(2,playertext::Encode("要不要来一局？"),"夏天");
            if(i==86) app.chat.Receive(3,playertext::Encode("中央桥集合！"),"小风");
            app.inputFrame.keysPressed['T']=i==55;
            if(i==65 || i==73 || i==81) app.inputFrame.text=i==65 ? "好" : i==73 ? "，来" : "啦！";
            app.inputFrame.keysPressed[VK_RETURN]=i==95;
            app.UpdateInput(Normal);
            caption="T   /   输入状态与聊天气泡";
            return true;
        });
    }

    HRESULT Ballot()
    {
        app.InitWorld(ArenaId::DM1);
        app.chat={};
        return Take("vote",157,[&](int i) {
            app.inputFrame={};
            app.inputFrame.keysPressed['2']=i==1;
            if(i==11) app.StartVote(Proposal::Map,int(ArenaId::Baseplate));
            app.inputFrame.keysPressed[VK_F3]=i==81;
            if(i<75) app.inputFrame.mouseDx=1;
            app.UpdateInput(Normal);
            caption=i<81 ? "F3 / F4   ·   换图投票" : "投票结果   /   聊天记录";
            return true;
        });
    }

    HRESULT Observer()
    {
        app.InitWorld(ArenaId::DM1);
        app.chat={};
        return Take("spectator",180,[&](int i) {
            app.inputFrame={};
            if(i==5) app.SetSpectator(true);
            app.inputFrame.keysDown[VK_CONTROL]=i>=23 && i<51;
            app.inputFrame.keysPressed[VK_RIGHT]=i==67;
            app.inputFrame.keysPressed[VK_F7]=i==88;
            if(i==125) app.SetSpectator(false);
            app.inputFrame.keysPressed[VK_SPACE]=i==137;
            app.UpdateInput(Normal);
            caption=i<67 ? "自由旁观   /   穿过平台" : i<125 ? "旁观   /   跟随玩家" : "重新加入游戏";
            return true;
        });
    }

    HRESULT NinjaReplay()
    {
        constexpr int live=42, replay=84;
        return Take("ninja",live+3*replay,[&](int frame) {
            const int view=frame<live ? 0 : 1+(frame-live)/replay;
            const int i=view ? (frame-live)%replay : frame;
            if(!i) {
                app.InitWorld(ArenaId::DM1);
                app.bots.clear();
                app.pickups.clear();
                // Leave the tracking camera clear of the raised eastern ledge.
                app.player={19,4.64f,14};
                app.GiveNinja();
                app.SetViewMode(view==3 ? 1 : 0);
                app.yaw=app.pitch=0;
            }
            app.inputFrame={};
            app.inputFrame.mousePressed[0]=i==12;
            app.Step(view ? Tick : Normal);
            app.UpdateCamera();
            if(view==1 || view==2) {
                const V3 center=app.player+Simulation::BodyOffset;
                const V3 offset=view==1 ? V3{6.8f,2.15f,-2.1f} : V3{-2.3f,2.9f,6.8f};
                app.r.View(center+offset,center+V3{0,.35f,0});
            }
            constexpr const char *labels[]={"1x   /   第三人称","0.25x   /   侧面",
                                            "0.25x   /   背面","0.25x   /   第一人称"};
            caption=labels[view];
            return view==0 || view==3;
        });
    }

    HRESULT Swing()
    {
        constexpr int duration=111;
        return Take("hammer",duration*2,[&](int frame) {
            const int i=frame%duration;
            if(i==0) Reset(Hammer);
            app.inputFrame.mouseDown[0]=i>=12 && i<72;
            app.UpdateInput(Tick);
            if(frame<duration) app.r.View({1.5f,3.96f,5.1f},{0,1.13f,0});
            else app.r.View({-2.65f,2.40f,-5.04f},{0,1.16f,0});
            return false;
        });
    }

    HRESULT Chain()
    {
        constexpr int duration=82;
        return Take("hook",duration*2,[&](int frame) {
            const int i=frame%duration;
            if(i==0) Reset(Hammer,1);
            app.inputFrame.mouseDown[1]=i>=9 && i<=47;
            app.UpdateInput(Tick);
            if(frame<duration) {
                const V3 at=(app.bots[0].pos+app.player)*.5f;
                app.r.View(at+V3{-8.25f,2.78f,1.35f},at+Simulation::BodyOffset);
            }
            return frame>=duration;
        });
    }

    HRESULT Blast()
    {
        constexpr int duration=141;
        return Take("blast",duration*2,[&](int frame) {
            const int i=frame%duration;
            if(i==0) {
                if(frame==0) {
                    app.InitWorld();
                    app.GrantAll();
                    app.Select(Grenade);
                } else {
                    Reset(Grenade,2);
                    app.pitch=-.37f;
                    app.UpdateCamera();
                    // Put the empty patch between the targets, not under
                    // either one. Both then move via the real radial force.
                    const V3 at=app.aimPoint;
                    const V3 offset{-1.36f,0,1.78f};
                    app.bots[0].pos=app.bots[0].spawn=at-offset;
                    app.bots[1].pos=app.bots[1].spawn=at+offset;
                    app.bots[0].yaw=PI-.17f;
                    app.bots[1].yaw=1.99f;
                }
            }
            app.inputFrame.mousePressed[0]=i==12;
            app.UpdateInput(Tick);
            if(frame>=duration) app.r.View({9.5f,5.7f,-.2f},{0,1.28f,-6.6f});
            return frame<duration;
        });
    }

    HRESULT Laser()
    {
        constexpr int duration=69;
        return Take("laser",duration*2,[&](int frame) {
            const int i=frame%duration;
            if(i==0) {
                Reset(Rifle,1);
                app.pitch=-.44f;
                app.bots[0].pos=app.bots[0].spawn={-1.14f,0,-12.05f};
            }
            app.inputFrame.mousePressed[0]=i==12;
            app.UpdateInput(Tick);
            if(frame>=duration) app.r.View({10.55f,2.86f,-6.1f},{0,1.17f,-6.1f});
            return frame<duration;
        });
    }
};

} // namespace

HRESULT RecordMotion(App &app, const std::filesystem::path &folder, std::ostream &log, bool ninjaReplay)
{
    Recorder record{app,folder,log};
    app.profile.name="星河";
    app.showFps=false;
    const auto count=record.bank.Load(app.r.resourceRoot/"audio");
    log<<"Audio bank: "<<std::dec<<count<<" samples"<<std::endl;
    if(!count) return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    HRESULT hr=app.r.Resize(1280,720);
    if(ninjaReplay) return FAILED(hr) ? hr : record.NinjaReplay();
    if(SUCCEEDED(hr)) hr=record.Bridge();
    if(SUCCEEDED(hr)) hr=record.Views();
    if(SUCCEEDED(hr)) hr=record.Jump();
    if(SUCCEEDED(hr)) hr=record.Occlusion();
    if(SUCCEEDED(hr)) hr=record.Swing();
    if(SUCCEEDED(hr)) hr=record.Chain();
    if(SUCCEEDED(hr)) hr=record.Scatter();
    if(SUCCEEDED(hr)) hr=record.Laser();
    if(SUCCEEDED(hr)) hr=record.Blast();
    if(SUCCEEDED(hr)) hr=record.Conversation();
    if(SUCCEEDED(hr)) hr=record.Ballot();
    if(SUCCEEDED(hr)) hr=record.Observer();
    return hr;
}

} // namespace tee
