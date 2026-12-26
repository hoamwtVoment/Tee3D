#include "Game.h"
#include "ClearMemory.h"
#include "Localization.h"
#include "SystemNotice.h"
#include "PlayerText.h"
#include "Protocol.h"
#include "ControlPacket.h"
#include "Transport.h"
#include "Tuning.h"
#include <atomic>
#include <chrono>
#include <mutex>
#include <sstream>
#include <thread>

namespace tee {
namespace {
// Old rooms send these literal protocol strings without a "system" prefix.
// Never treat an arbitrary server response as a translation key.
std::string_view LegacyNotice(std::string_view line)
{
    if(line=="Map changed.") return "地图已更换";
    if(line=="Room reset.") return "房间已重置";
    if(line=="Vote passed.") return "投票通过";
    if(line=="Vote rejected.") return "投票未通过";
    if(line=="Vote already running or cooling down.") return "投票进行中或冷却中";
    if(line=="Please wait before switching.") return "请稍后再切换队伍";
    return {};
}
}

struct NetworkClient::Session {
    explicit Session(const ServerAddress &target) : endpoint(target) {}
    const ServerAddress endpoint;
    std::string title;
    std::atomic_bool stop{};
    std::mutex mutex;
    int number{};
    int ping{-1};
    std::string error;
    std::deque<std::string> frames,commands;
    std::deque<MoveSample> sent;
    wire::ControlsState input;
    bool haveInput{},predictionReady{},udp{};
    std::string retrying,untrustedPin;

    void Run() {
        Transport transport;
        std::string packet;
        for(int attempt=0;!stop;++attempt) {
            if(transport.Connect(endpoint) && !stop && transport.Receive(packet)) break;
            if(stop) return;
            if(!transport.UntrustedPin().empty()) {
                std::scoped_lock guard(mutex);
                untrustedPin=transport.UntrustedPin();
                return; // No application data is exchanged on the unverified stream.
            }
            if(attempt || transport.LastFailure()==Transport::Failure::Identity ||
               transport.LastFailure()==Transport::Failure::Setup) {
                Fail(transport.Error());
                return;
            }
            {
                std::scoped_lock guard(mutex);
                retrying=transport.Error();
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(350));
        }
        if(stop) return;
        if(packet=="full") { Fail("房间已满"); return; }
        if(packet.size()<9 || !packet.starts_with("hello ") || packet[6]<'1' ||
           packet[6]>'8' || packet[7]!=' ') {
            Fail("服务器版本不匹配");
            return;
        }
        title=playertext::Name(std::string_view(packet).substr(8));
        if(title.empty()) {
            Fail("服务器版本不匹配");
            return;
        }
        const int assigned=packet[6]-'0';
        if(!transport.StartRealtime(assigned)) { Fail("房间握手失败"); return; }
        int untilSample=0;
        uint32_t sequence=0;
        using Clock=std::chrono::steady_clock;
        using namespace std::chrono_literals;
        auto next=Clock::now(),last=next;
        // Input is paced by our own clock, not by incoming snapshot bursts.
        while(!stop) {
            const auto delay=std::chrono::ceil<std::chrono::milliseconds>(next-Clock::now());
            const int result=transport.Next(packet,int(std::clamp(delay,0ms,20ms).count()));
            const auto now=Clock::now();
            if(result<0) { Fail("连接已断开"); return; }
            if(now-last>6s) { Fail("等待服务器快照超时"); return; }
            if(result>0) {
                if(packet=="kicked") { Fail("你已被踢出房间"); return; }
                if(packet=="removed") { Fail("已离开房间"); return; }
                last=now;
            }
            const bool due=now>=next;
            if(due) next=std::max(next+20ms,now+5ms);
            std::deque<std::string> outgoing;
            std::string movement;
            {
                std::scoped_lock guard(mutex);
                if(stop) return;
                number=assigned;
                udp=transport.Udp();
                if(due && --untilSample<=0) {
                    ping=transport.Ping();
                    untilSample=12;
                }
                if(result>0) {
                    if(frames.size()>=16) {
                        // On a stalled render thread, discard plain snapshots
                        // before the reliable ones carrying chat and events.
                        const auto plain=std::find_if(frames.begin(),frames.end(),[](const auto &frame) {
                            const auto end=frame.find('\n');
                            return end!=frame.npos && end>0 && frame[end-1]==' ';
                        });
                        frames.erase(plain==frames.end() ? frames.begin() : plain);
                    }
                    frames.push_back(std::move(packet));
                }
                outgoing.swap(commands);
                if(haveInput && due) {
                    // Probe once alongside a normal input. An older server
                    // ignores the probe and continues receiving working controls.
                    const bool sequenced=predictionReady || !sequence;
                    if(sequenced) {
                        if(sent.size()==Prediction::MaxSamples) sent.pop_front();
                        sent.push_back({++sequence,input.down|input.edge,input.yaw,input.pitch,
                                        input.zoom,input.view==1,input.view==2});
                    }
                    // Consume clears edges, so the probe cannot repeat a
                    // jump or click even if it crosses a server tick.
                    if(!predictionReady) outgoing.push_back(input.Consume());
                    if(sequenced) movement=input.Consume()+" "+std::to_string(sequence);
                }
            }
            for(auto &line:outgoing) {
                if(stop) return;
                const bool ok=transport.Send(line);
                ClearMemory(line.data(),line.size());
                if(!ok) { Fail("连接已断开"); return; }
            }
            if(!movement.empty() && !stop && !transport.SendInput(movement)) {
                Fail("发送操作失败"); return;
            }
        }
        Fail("连接已断开");
    }
    void Fail(const char *reason) {
        std::scoped_lock guard(mutex);
        error=reason;
    }
};

NetworkClient::~NetworkClient() { Disconnect(); }

std::string NetworkClient::Status() const
{
    if(id) return i18n::Format("已连接   #{0}",{std::to_string(id)});
    return i18n::Text(status);
}

bool NetworkClient::Connect(std::string_view target)
{
    if(link) return false;
    const auto endpoint=ServerAddress::Parse(target);
    if(!endpoint) {
        status="请输入有效的 IPv4 地址，端口范围 1-65535";
        return false;
    }
    address=endpoint->Text();
    status="正在连接";
    link=std::make_shared<Session>(*endpoint);
    // This worker only owns a session, never a pointer into App or D3D.
    std::thread([session=link] {
        try { session->Run(); }
        catch(...) { session->Fail("连接失败"); }
    }).detach();
    return true;
}

void NetworkClient::AnswerPin(App &app,bool accept)
{
    if(!link || pendingPin.empty()) return;
    const auto endpoint=link->endpoint;
    const bool saved=accept && endpoint.RememberPin(pendingPin);
    Disconnect();
    if(saved) {
        app.ConnectRoom(endpoint.Text()); // New TLS handshake checks the saved fingerprint.
    } else if(accept) {
        status="无法保存房间指纹，请检查配置目录";
        app.console.Notice(i18n::Text(status),true);
    }
}

void NetworkClient::Disconnect()
{
    if(link) link->stop=true;
    link.reset();
    pendingPin.clear();
    id=0;
    pingMs=-1;
    udp=false;
    social=false;
    prediction.Reset();
    motion={};
    lastAck=0;
    extrapolated=0;
    roomTitle="Tee 3D";
    status.clear();
}

bool NetworkClient::Command(std::string line)
{
    if(!Connected() || line.size()>512) return false;
    std::scoped_lock guard(link->mutex);
    if(link->commands.size()>=24) return false;
    link->commands.push_back(std::move(line));
    return true;
}

void NetworkClient::Controls(App &app,bool blocked,int emote)
{
    if(!Connected()) return;
    std::scoped_lock guard(link->mutex);
    auto &c=link->input;
    c.down=0;
    c.yaw=app.yaw;
    c.pitch=app.pitch;
    c.zoom=app.cameraDistance;
    c.view=app.firstPerson ? 1 : social && app.shoulderView ? 2 : 0;
    link->haveInput=true;
    if(app.pendingSlot) c.slot=std::exchange(app.pendingSlot,0);
    if(blocked) { c.edge=c.slot=0; c.emote=-1; return; }
    const auto &f=app.inputFrame;
    const auto &k=f.keysDown;
    c.down=k['W']+2*k['A']+4*k['S']+8*k['D']+16*k[VK_SPACE]+32*k[VK_CONTROL]+
           128*f.mouseDown[0]+256*f.mouseDown[1]+2048*(social && app.chat.open);
    c.edge|=64*f.keysPressed[VK_SPACE]+512*f.mousePressed[0]+1024*f.mousePressed[1];
    if(emote>=0) c.emote=emote;
}

void NetworkClient::Predict(App &app,float dt)
{
    if(!lastAck || app.paused || app.console.open || app.spectator || app.respawn>0) return;
    // Don't continue running into the distance during a network interruption.
    constexpr float horizon=Prediction::MaxSamples/tuning::TickRate;
    dt=std::min(dt,horizon-extrapolated);
    if(dt<=0) return;
    extrapolated+=dt;
    prediction.Advance(app,dt);
}

void NetworkClient::Poll(App &app)
{
    if(!link) return;
    std::deque<std::string> frames;
    std::deque<MoveSample> sent;
    std::string error;
    int number;
    {
        std::scoped_lock guard(link->mutex);
        frames.swap(link->frames);
        sent.swap(link->sent);
        number=link->number;
        pingMs=link->ping;
        udp=link->udp;
        if(!id && !link->retrying.empty()) status=i18n::Format("{0}，正在重试",{i18n::Tr(link->retrying)});
        error=link->error;
        if(!link->untrustedPin.empty()) {
            pendingPin.swap(link->untrustedPin);
            app.inputFrame={}; // Ignore clicks made before the dialog appeared.
        }
    }
    auto failure=[&](std::string_view text){
        app.DisconnectRoom(text);
        status=text;
        app.SetMessage(status);
        app.console.Notice(i18n::Format("网络断开：{0}",{text}),true);
    };
    if(!error.empty()) { failure(i18n::Tr(error)); return; }
    for(const auto &move:sent) prediction.Sent(move);
    if(frames.empty()) return;
    const V3 previous=app.player;
    const float previousStride=app.stride;
    bool reset=app.paused || app.console.open;
    uint32_t ack=0;
    for(const auto &packet:frames) {
        const auto end=packet.find('\n');
        Vote v;
        int map,kind;
        std::istringstream h(packet.substr(0,end));
        h.imbue(std::locale::classic());
        if(end==packet.npos || end>1024 ||
           !(h>>map>>kind>>v.target>>v.remaining>>v.yes>>v.no>>v.total>>v.choice) ||
           map<0 || map>255 || kind<0 || kind>2) {
            failure(i18n::Tr("服务器数据错误"));
            return;
        }
        const auto *installed=ArenaMaps().Find(ArenaId(map));
        if(!installed) {
            failure(i18n::Format("未安装服务器地图 ID {0}",{std::to_string(map)}));
            return;
        }
        // A legacy room has no fingerprint. Check every marked snapshot
        // before switching worlds, including after votes and UDP resync.
        h>>std::ws;
        if(h.peek()=='m') {
            const auto before=h.tellg();
            std::string tag;
            h>>tag;
            if(tag=="map1") {
                uint32_t checksum;
                if(!(h>>checksum) || checksum!=installed->checksum) {
                    failure(i18n::Format("地图校验不一致：{0}",{installed->name}));
                    return;
                }
            } else h.seekg(before);
        }
        v.type=Proposal(kind);
        v.active=v.remaining>0;
        std::string notice;
        std::getline(h>>std::ws,notice);
        const bool joined=!id;
        if(joined) {
            id=number;
            app.SendName();
            app.chat={};
            app.killFeed={};
            app.input.SetGameplayCapture(!app.paused && !app.console.open);
            app.localAdmin=false;
            app.offline=std::make_unique<Simulation>(static_cast<Simulation &>(app));
            app.offline->inputFrame={};
            roomTitle=link->title;
            status.clear();
            app.console.Notice(i18n::Format("加入游戏：{0}  · 玩家 #{1}",{roomTitle,std::to_string(id)}));
            app.chat.System(i18n::Text("你加入了游戏"));
        }
        const bool changed=joined || map!=int(app.arena.id);
        const float yaw=app.yaw,pitch=app.pitch;
        if(changed) {
            const float sensitivity=app.sensitivity,zoom=app.cameraDistance;
            const int mode=app.ViewMode();
            app.InitWorld(ArenaId(map));
            app.killFeed.Clear();
            app.sensitivity=sensitivity;
            app.cameraDistance=zoom;
            app.SetViewMode(mode);
            app.emotes={};
            app.menu.ResetList();
        }
        const bool observer=app.spectator;
        const V3 freeEye=app.spectatorEye;
        const bool dead=app.respawn>0;
        const float time=app.time;
        wire::Reader data{std::string_view(packet).substr(end+1)};
        try {
            wire::Transfer(data,app);
            ack=0;
            if(!data.data.empty()) wire::PredictionState(data,app,ack);
            if(!data.data.empty()) {
                wire::SocialState(data,app);
                social=true;
            }
            if(!data.data.empty()) throw wire::Reader::Invalid{};
        } catch(const wire::Reader::Invalid &) {
            failure(i18n::Tr("服务器数据错误"));
            return;
        }
        // A forced respawn can teleport a living player, skipping the
        // dead/alive transition normally used to invalidate input history.
        const bool spawned=std::any_of(app.effects.begin(),app.effects.end(),[&](const Effect &e){
            return e.kind==EffectKind::Spawn && e.age<=1.f/tuning::TickRate &&
                   LenSq(e.pos-app.arena.spawn-App::BodyOffset)<.0001f;
        });
        reset|=changed || observer!=app.spectator || dead!=(app.respawn>0) || app.time<time || spawned;
        for(const auto &bot:app.bots) if(bot.peerId && bot.kicked && bot.peerId!=id)
            app.chat.ClearPeer(bot.peerId);
        motion.Push(app,changed || observer!=app.spectator);
        if(!changed && observer==app.spectator) {
            // Do not rewind the local mouse to the delayed server view.
            app.yaw=yaw;
            app.pitch=pitch;
            if(observer) app.spectatorEye=freeEye;
        }
        if(app.vote.active && !v.active) app.menu.ClearSelection();
        app.vote=v;
        auto systemLine=[&](const std::string &text){
            app.chat.System(text);
            app.console.Notice(i18n::Format("系统：{0}",{text}));
        };
        if(notice.starts_with("frag ")) {
            app.killFeed.Receive(notice);
        } else if(notice.starts_with("system ")) {
            // Legacy text is opaque; only static, whole-message keys translate.
            systemLine(i18n::Text(std::string_view(notice).substr(7)));
        } else if(notice.starts_with("sys1 ")) {
            if(auto event=SystemNotice::Decode(notice)) systemLine(event->Render(i18n::Format));
        } else if(notice.starts_with("names ")) {
            app.ReceiveNames(std::string_view(notice).substr(6));
        } else if(notice.starts_with("chat ") && notice.size()>7 && notice[5]>='1' && notice[5]<='8') {
            const int peer=notice[5]-'0';
            const auto hex=std::string_view(notice).substr(7);
            const auto name=app.PeerName(peer);
            app.chat.Receive(peer,hex,name);
            const auto text=playertext::Decode(hex,playertext::MaxChat);
            const auto sender=name.empty() ? i18n::Format("玩家 #{0}",{std::to_string(peer)}) : name;
            app.console.Notice(i18n::Format("聊天  {0}：{1}",{sender,text}));
        } else if(auto key=LegacyNotice(notice); !key.empty()) {
            systemLine(i18n::Text(key));
        } else if(!notice.empty()) {
            app.console.RemoteNotice(std::move(notice));
        }
        // Persist only after authentication and a valid first snapshot.
        if(joined) link->endpoint.Save();
        if(!app.paused && !app.console.open) app.PlaySounds();
        app.sounds.clear();
    }
    if(ack && !lastAck) {
        std::scoped_lock guard(link->mutex);
        link->predictionReady=true;
    }
    lastAck=ack;
    extrapolated=0;
    prediction.Reconcile(app,ack,previous,previousStride,reset);
    app.UpdateCamera();
}

bool App::ConnectRoom(std::string_view address)
{
    if(credits) return false;
    if(!network.Connect(address)) return false;
    localAdmin=false;
    console.ResetRemote();
    console.Notice(i18n::Format("正在连接游戏：{0}",{network.Address()}));
    return true;
}

void App::DisconnectRoom(std::string_view reason)
{
    if(reason.empty()) reason=i18n::Tr("你已退出房间");
    if(network.Connected() || network.Connecting())
        console.Notice(i18n::Format("离开游戏：{0}",{reason}));
    network.Disconnect();
    killFeed={};
    peerNames={};
    localAdmin=false;
    console.ResetRemote();
    pendingSlot=0;
    if(offline) {
        chat={};
        chat.System(std::string(reason));
        input.SetGameplayCapture(!paused && !console.open);
        const float sens=sensitivity,zoom=cameraDistance;
        static_cast<Simulation &>(*this)=std::move(*offline);
        sensitivity=sens;
        cameraDistance=zoom;
        offline.reset();
        vote={};
        emotes={};
        menu={};
        UpdateCamera();
    }
    console.Notice(i18n::Text("本地游戏"));
}

} // namespace tee
