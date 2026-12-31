#include "Game.h"
#include "PlayerText.h"
#include "Protocol.h"
#include "Transport.h"
#include "Tuning.h"
#include <atomic>
#include <chrono>
#include <mutex>
#include <sstream>
#include <thread>

namespace ninslash {
namespace {
struct ControlsState {
    int down{},edge{},slot{},view{},emote{-1};
    float yaw{},pitch{},zoom{6.75f};
    std::string Consume() {
        std::ostringstream line;
        line.imbue(std::locale::classic());
        line<<"i "<<(down|edge)<<' '<<slot<<' '<<view<<' '<<emote<<' '<<yaw<<' '<<pitch<<' '<<zoom;
        edge=slot=0;
        emote=-1;
        return line.str();
    }
};
}

struct NetworkClient::Session {
    explicit Session(const ServerAddress &target) : endpoint(target) {}
    const ServerAddress endpoint;
    std::string request;
    std::optional<std::vector<RoomInfo>> listing;
    std::string title;
    std::atomic_bool stop{};
    std::mutex mutex;
    int number{};
    int ping{-1};
    std::string error;
    std::deque<std::string> frames,commands;
    std::deque<MoveSample> sent;
    ControlsState input;
    bool haveInput{},predictionReady{},udp{};
    std::string retrying,untrustedPin;

    void Run() {
        Transport transport;
        std::string packet;
        for(int attempt=0;!stop;++attempt) {
            if(transport.Connect(endpoint,!request.empty()) && !stop && transport.Receive(packet)) break;
            if(stop) return;
            if(!transport.UntrustedPin().empty()) {
                std::scoped_lock guard(mutex);
                untrustedPin=transport.UntrustedPin();
                return;
            }
            if(attempt || transport.LastFailure()==Transport::Failure::Identity ||
               transport.LastFailure()==Transport::Failure::Setup) {
                Fail(transport.Error());
                return;
            }
            {
                std::scoped_lock guard(mutex);
                retrying=std::string(transport.Error())+"，正在重试";
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(350));
        }
        if(stop) return;
        int channel=0;
        if(!request.empty()) {
            if(packet!="rooms1") { Fail("服务器未开启房间列表，可尝试直连"); return; }
            if(!transport.Send(request) || !transport.Receive(packet)) { Fail("房间请求失败"); return; }
            if(request=="list") {
                std::vector<RoomInfo> rows;
                if(!ParseRooms(packet,rows)) { Fail("房间列表格式错误"); return; }
                std::scoped_lock guard(mutex);
                listing=std::move(rows);
                return;
            }
            if(packet=="gone") { Fail("房间已关闭，请刷新列表"); return; }
            if(packet=="duplicate") { Fail("房间名已存在，请换个名称"); return; }
            if(packet=="limit") { Fail("服务器房间数量已达上限"); return; }
            if(packet=="full") { Fail("房间已满，请刷新列表"); return; }
            std::istringstream reply(packet);
            std::string tag,name;
            int seat;
            if(!(reply>>tag>>seat>>channel) || tag!="joined" || seat<1 || seat>8 ||
               channel<1 || channel>MaxRooms*8 || (channel-1)%8+1!=seat ||
               !std::getline(reply>>std::ws,name)) { Fail("房间信息无效"); return; }
            packet="hello "+std::to_string(seat)+" "+name;
        }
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
        if(!transport.StartRealtime(assigned,channel)) { Fail("房间握手失败"); return; }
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
                SecureZeroMemory(line.data(),line.size());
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

bool NetworkClient::Create(std::string_view target,std::string_view name,ArenaId map)
{
    auto request=CreateRequest(name,map);
    if(request.empty()) { status="请输入房间名称"; return false; }
    return Connect(target,std::move(request));
}

bool NetworkClient::Join(int number)
{
    for(const auto &row:rooms) if(row.number==number && row.users<8)
        return Connect(address,"join "+std::to_string(number));
    status="房间不可用，请刷新列表";
    return false;
}

bool NetworkClient::Connect(std::string_view target,std::string request)
{
    if(link) return false;
    const auto endpoint=ServerAddress::Parse(target);
    if(!endpoint) {
        status="请输入有效的 IPv4 地址，端口范围 1-65535";
        return false;
    }
    if(address!=endpoint->Text() || request=="list" || request.empty()) {
        rooms.clear();
        listed=false;
    }
    address=endpoint->Text();
    status=request=="list" ? "正在获取房间列表" : request.starts_with("create ") ? "正在创建房间" : "正在连接";
    link=std::make_shared<Session>(*endpoint);
    link->request=std::move(request);
    // This worker only owns a session, never a pointer into App or D3D.
    std::thread([session=link] {
        try { session->Run(); }
        catch(...) { session->Fail("连接失败"); }
    }).detach();
    return true;
}

void NetworkClient::Disconnect()
{
    if(link) link->stop=true;
    link.reset();
    rooms.clear();
    listed=false;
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

void NetworkClient::Command(std::string line)
{
    if(!Connected() || line.size()>512) return;
    std::scoped_lock guard(link->mutex);
    if(link->commands.size()<24) link->commands.push_back(std::move(line));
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
    std::optional<std::vector<RoomInfo>> listing;
    std::deque<std::string> frames;
    std::deque<MoveSample> sent;
    std::string error,pin;
    int number;
    {
        std::scoped_lock guard(link->mutex);
        listing=std::move(link->listing);
        frames.swap(link->frames);
        sent.swap(link->sent);
        number=link->number;
        pingMs=link->ping;
        udp=link->udp;
        if(!id && !link->retrying.empty()) status=link->retrying;
        error=link->error;
        pin.swap(link->untrustedPin);
    }
    if(!pin.empty()) {
        // This TLS session was discarded. Confirm on the UI thread, then
        // reconnect and verify the saved pin before sending any request.
        const auto endpoint=link->endpoint;
        const auto request=link->request;
        const auto text=endpoint.Text()+"\nSHA-256:\n"+pin.substr(0,32)+"\n"+pin.substr(32);
        const std::wstring prompt=std::wstring(text.begin(),text.end())+
            L"\n\n请与房主核对服务器窗口的指纹。确认一致并连接？\nVerify with the host before trusting this room.";
        link.reset();
        if(!app.hwnd || MessageBoxW(app.hwnd,prompt.c_str(),L"Tee 3D - Ninslash",
                MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)
            status="已取消连接";
        else if(!endpoint.RememberPin(pin)) status="无法保存房间指纹，请检查配置目录";
        else Connect(endpoint.Text(),request);
        return;
    }
    if(listing) {
        rooms=std::move(*listing);
        listed=true;
        link->endpoint.Save(RoomHistory);
        link.reset();
        status=rooms.empty() ? "暂无房间，可以创建一个" : "共 "+std::to_string(rooms.size())+" 个房间";
        return;
    }
    auto failure=[&](std::string_view text){
        app.DisconnectRoom(text);
        status=text;
        app.SetMessage(status);
        app.console.Notice("Room disconnected.",true);
    };
    if(!error.empty()) { failure(error); return; }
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
           !ValidMap(map) || kind<0 || kind>2) {
            failure("服务器数据错误");
            return;
        }
        v.type=Proposal(kind);
        v.active=v.remaining>0;
        std::string notice;
        std::getline(h>>std::ws,notice);
        const bool joined=!id;
        if(joined) {
            id=number;
            app.SendName();
            app.SendOutfit();
            app.SendPack();
            app.chat={};
            app.input.SetGameplayCapture(!app.paused && !app.console.open);
            app.localAdmin=false;
            app.offline=std::make_unique<Simulation>(static_cast<Simulation &>(app));
            app.offline->inputFrame={};
            roomTitle=link->title;
            status="已连接   #"+std::to_string(id);
            app.console.Notice("Joined room as Player #"+std::to_string(id));
        }
        const bool changed=joined || map!=int(app.arena.id);
        const float yaw=app.yaw,pitch=app.pitch;
        if(changed) {
            const float sensitivity=app.sensitivity,zoom=app.cameraDistance;
            const int mode=app.ViewMode();
            app.InitWorld(ArenaId(map));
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
        const int priorKills=app.kills;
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
            failure("服务器数据错误");
            return;
        }
        if(!changed && app.kills>priorKills) app.fragFlash=.26f;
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
        if(notice.starts_with("system ")) {
            app.chat.System(notice.substr(7));
        } else if(notice.starts_with("skins ")) {
            std::array<Outfit,9> updated{};
            std::istringstream entries(notice.substr(6));
            std::string entry;
            while(entries>>entry) {
                if(entry.size()>2 && entry[0]>='1' && entry[0]<='8' && entry[1]==':')
                    Outfit::Decode(std::string_view(entry).substr(2),updated[entry[0]-'0']);
            }
            app.peerOutfits=updated;
        } else if(notice.starts_with("names ")) {
            app.ReceiveNames(std::string_view(notice).substr(6));
        } else if(notice.starts_with("chat ") && notice.size()>7 && notice[5]>='1' && notice[5]<='8') {
            const int peer=notice[5]-'0';
            app.chat.Receive(peer,std::string_view(notice).substr(7),app.PeerName(peer));
        } else if(!notice.empty()) {
            app.console.Notice(notice);
            app.SetMessage(notice);
        }
        // Persist only after authentication and a valid first snapshot.
        if(joined) link->endpoint.Save(RoomHistory);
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
    if(!network.Connect(address)) return false;
    localAdmin=false;
    console.Notice("Connecting to room...");
    return true;
}

void App::DisconnectRoom(std::string_view reason)
{
    network.Disconnect();
    peerNames={};
    peerOutfits={};
    localAdmin=false;
    pendingSlot=0;
    if(offline) {
        chat={};
        chat.System(std::string(reason));
        input.SetGameplayCapture(!paused && !console.open);
        const float sens=sensitivity;
        static_cast<Simulation &>(*this)=std::move(*offline);
        sensitivity=sens;
        offline.reset();
        Install(blueprints);
        vote={};
        emotes={};
        menu={};
        UpdateCamera();
    }
    console.Notice("Local play.");
}

} // namespace ninslash
