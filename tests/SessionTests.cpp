#include "Game.h"
#include "Realtime.h"
#include <cstdio>
#include <cstdlib>

void tee::App::DrawScene(bool) {}

#define CHECK(c) do { if(!(c)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#c); std::exit(1); } } while(false)

static void Realtime()
{
    using namespace tee;
    wire::Datagram client,server;
    std::string packet,plain;
    CHECK(client.Seal(2,false,"P",packet));
    CHECK(!server.Open(1,true,packet,plain));
    CHECK(!server.Open(2,false,packet,plain));
    auto damaged=packet;
    damaged.back()^=1;
    CHECK(!server.Open(2,true,damaged,plain));
    CHECK(server.Open(2,true,packet,plain) && plain=="P");
    CHECK(!server.Open(2,true,packet,plain));
    CHECK(server.Seal(2,true,"response",packet));
    CHECK(client.Open(2,false,packet,plain) && plain=="response");
    CHECK(!client.Seal(2,false,std::string(1200,'X'),packet));

    // Deliberately lose one update and deliver it out of order.
    wire::History host,viewer;
    std::string state(80,'0');
    auto key=host.Pack(state,0);
    CHECK(viewer.Unpack(key)==wire::History::Frame && key==state);
    state[9]='X';
    auto lost=host.Pack(state,1);
    state[14]='Y';
    auto next=host.Pack(state,1);
    CHECK(next.size()<state.size() && viewer.Unpack(next)==wire::History::Frame && next==state);
    CHECK(viewer.Unpack(lost)==wire::History::Skip && viewer.newest==3);
    for(int i=0;i<34;++i) host.Pack(state,1);
    auto full=host.Pack(state,1);
    CHECK(viewer.Unpack(full)==wire::History::Frame && full==state);

    RemoteMotion interp;
    Simulation s;
    s.bots.resize(1);
    s.bots[0].yaw=3.1f;
    interp.Push(s,true);
    s.time=.02f;
    s.bots[0].pos.x=.4f;
    s.bots[0].yaw=-3.1f;
    interp.Push(s,false);
    const auto first=interp.SampleFrame(.035f)[0];
    CHECK(first.pos.x>0 && first.pos.x<.4f && std::abs(first.yaw)>3);
    CHECK(interp.SampleFrame(.005f)[0].pos.x>first.pos.x && s.bots[0].pos.x==.4f);
    s.bots[0].pos.x=50;
    s.time=.04f;
    interp.Push(s,false);
    CHECK(interp.SampleFrame(.001f)[0].pos.x==50);
    s.bots[0].weapon=Ninja;
    s.bots[0].attackAge=.02f;
    s.bots[0].pos.x=52;
    s.time=.06f;
    interp.Push(s,false);
    CHECK(std::abs(interp.SampleFrame(.02f)[0].velocity.x-100)<.01f);
    CHECK(LenSq(s.bots[0].velocity)==0);
}

static void MovementPrediction()
{
    using namespace tee;
    Simulation game;
    game.InitWorld();
    game.bots.clear();
    game.pickups={{Grenade,game.player}};
    game.inputFrame.keysDown['D']=true;
    game.inputFrame.mouseDown[0]=true;
    game.PredictMovement(.01f);
    CHECK(game.player.x>0 && game.time==0 && game.attackAge==100);
    CHECK(!game.Owns(Grenade) && game.pickups[0].visible && game.sounds.empty());

    // A delayed snapshot for the first tick must include the same unacked
    // jump as a direct simulation, without duplicating it once acknowledged.
    Simulation sim[4];
    sim[0].InitWorld();
    sim[0].bots.clear();
    sim[0].pickups.clear();
    Prediction prediction;
    for(uint32_t i=1;i<=3;++i) {
        auto &step=sim[i];
        step=sim[i-1];
        step.inputFrame.keysDown['D']=true;
        step.inputFrame.keysPressed[VK_SPACE]=i==2;
        prediction.Sent({i,i==2 ? 8|64 : 8,step.yaw,step.pitch,step.cameraDistance,false});
        step.Step(.02f);
    }
    for(uint32_t ack=1;ack<=3;++ack) {
        auto s=sim[ack];
        s.yaw=.45f;
        s.pitch=.5f;
        s.firstPerson=true;
        s.cameraDistance=5;
        s.health=4;
        s.inputFrame.text="input";
        s.inputFrame.mouseDx=42;
        s.sounds.clear();
        prediction.Reconcile(s,ack,sim[3].player,sim[3].stride,false);
        CHECK(prediction.pending.size()==3-ack);
        CHECK(Len(s.player-sim[3].player)<.0001f && Len(s.velocity-sim[3].velocity)<.0001f);
        CHECK(!s.grounded && s.doubleJump && s.health==4 && s.time==sim[ack].time);
        CHECK(s.yaw==.45f && s.pitch==.5f && s.firstPerson && s.cameraDistance==5);
        CHECK(s.inputFrame.text=="input" && s.inputFrame.mouseDx==42 && s.sounds.empty());
    }
    for(uint32_t i=4;i<40;++i) prediction.Sent({i,8,0,0,6.75f,false});
    CHECK(prediction.pending.size()==Prediction::MaxSamples);
    const auto old=game.player;
    prediction.Reconcile(game,0,{},0,false);
    CHECK(Len(game.player-old)==0);
    prediction.Reconcile(game,20,{},0,true);
    CHECK(prediction.pending.empty() && Len(game.player-old)==0);
    for(bool observing:{true,false}) {
        game.spectator=observing;
        game.respawn=observing ? 0.f : 1.f;
        prediction.Sent({41,8,0,0,6.75f,false});
        prediction.Reconcile(game,40,{},0,false);
        game.PredictMovement(.02f);
        CHECK(prediction.pending.empty() && Len(game.player-old)==0);
    }
}

static void PredictionSmoothing()
{
    using namespace tee;
    auto room=[] {
        Simulation game;
        game.InitWorld();
        game.bots.clear();
        game.pickups.clear();
        return game;
    };

    // A packet changes the correction target, not the displayed position.
    // Splitting one frame into four yields the same convergence even when
    // another copy of the snapshot arrives midway.
    auto settle=[&](int frames) {
        Prediction p;
        auto snapshot=room();
        snapshot.player.x=.5f;
        auto s=snapshot;
        p.Reconcile(s,1,{},0,false);
        CHECK(Len(s.player)<.0001f);
        for(int i=0;i<frames;++i) {
            const V3 previous=s.player;
            if(i==2) {
                s=snapshot;
                p.Reconcile(s,1,previous,0,false);
                CHECK(Len(s.player-previous)<.0001f);
            }
            p.Advance(s,.02f/frames);
            CHECK(s.player.x>previous.x && s.player.x<.5f);
        }
        return s.player.x;
    };
    CHECK(std::abs(settle(1)-settle(4))<.0001f);

    // A perpendicular correction cannot slow strafing, delay a jump,
    // consume a second jump or feed back into the next physics step.
    Prediction p;
    auto s=room();
    auto reference=s;
    p.Reconcile(s,1,{0,0,.4f},0,false);
    for(int i=0;i<30;++i) {
        s.inputFrame.keysDown['D']=true;
        s.inputFrame.keysPressed[VK_SPACE]=i==3;
        reference.inputFrame=s.inputFrame;
        reference.PredictMovement(.01f);
        p.Advance(s,.01f);
        CHECK(std::abs(s.player.x-reference.player.x)<.0001f);
        CHECK(std::abs(s.player.y-reference.player.y)<.0001f);
        CHECK(Len(s.velocity-reference.velocity)<.0001f);
        CHECK(s.doubleJump==reference.doubleJump && s.grounded==reference.grounded);
    }
    CHECK(Len(s.player-reference.player)<.002f);

    s=room();
    s.player.y=.01f;
    s.velocity.y=-4;
    s.grounded=false;
    p.Reconcile(s,1,{0,.2f,0},0,false);
    p.Advance(s,.005f);
    CHECK(s.grounded && s.player.y==0);
    p.Reconcile(s,1,{0,.4f,0},0,false);
    CHECK(s.player.y==0);

    // Valid endpoints but sweeping the character hull clips this corner.
    s.arena.id=ArenaId::DM1;
    s.arena.solids={{{0,0,0},{1,3,1}}};
    s.player={-.9f,0,-.5f};
    const auto corner=s.player;
    p.Reconcile(s,2,{-.5f,0,-.9f},0,false);
    CHECK(Len(s.player-corner)<.0001f);
    s.player={-.8f,3,.5f};
    p.Reconcile(s,2,{-1.1f,3,.5f},0,false);
    CHECK(s.player.x==-.8f);

    s=room();
    p.Reconcile(s,3,{3,0,0},0,false);
    CHECK(s.player.x==0); // Teleports snap immediately.
    p.Reconcile(s,4,{.5f,0,0},0,false);
    CHECK(s.player.x==.5f);
    s=room();
    p.Reconcile(s,5,{.5f,0,0},0,true);
    p.Advance(s,.01f);
    CHECK(Len(s.player)==0);
}

static void ZoomAudio()
{
    using namespace tee;
    App app;
    app.InitWorld();
    app.volume=.75f;
    app.player={0,0,0};
    app.yaw=0;
    const SoundEvent local{Cue::Pop,app.BodyOffset,1.f};
    const SoundEvent distant{Cue::Beam,app.BodyOffset+V3{24,0,0},1.f};
    const auto reference=app.MixSound(distant);
    CHECK(reference.volume>0 && reference.volume<app.volume && reference.pan>0);
    for(bool watching:{false,true}) {
        if(watching) {
            app.SetSpectator(true);
            app.spectatorEye={175,90,-175};
            app.bots[0].pos={};
            app.bots[0].yaw=0;
            app.following=0;
        }
        for(float zoom:{4.65f,6.75f,11.f}) for(float fov:{45.f,56.f,105.f}) {
            app.cameraDistance=zoom;
            app.r.SetFov(fov);
            app.SyncCamera(); // A snapshot has arrived; render view not updated yet.
            CHECK(app.MixSound(local).volume==app.volume);
            app.UpdateCamera();
            CHECK(app.MixSound(local).volume==app.volume);
            CHECK(app.MixSound(distant).volume==reference.volume && app.MixSound(distant).pan==reference.pan);
        }
    }
    app.following=-1;
    CHECK(app.MixSound(local).volume<.01f);
    app.spectatorEye=local.point;
    CHECK(app.MixSound(local).volume==app.volume);
}

int main()
{
    using namespace tee;
    ZoomAudio();
    MovementPrediction();
    {
        Simulation s;
        s.InitWorld();
        s.GiveNinja();
        Prediction replay;
        replay.Sent({2,512,0,0,6.75f,false});
        replay.Sent({3,0,0,0,6.75f,false});
        replay.Reconcile(s,1,s.player,0,false);
        CHECK(s.ninja.dash>0 && s.player.z<-4 && s.fireCooldown>0);
        CHECK(s.bots.front().health==10 && s.kills==0);
    }
    {
        App view;
        view.InitWorld();
        view.UpdateCamera();
        auto &b=view.bots[0];
        CHECK(view.PeerOpacity(b)==1);
        b.pos=Lerp(view.camEye,view.player+view.BodyOffset,.5f)-view.BodyOffset;
        CHECK(view.PeerOpacity(b)==0);
        b.pos=view.camEye-view.BodyOffset;
        CHECK(view.PeerOpacity(b)==0);
        b.pos.x+=2;
        CHECK(view.PeerOpacity(b)==1);
    }
    {
        App app;
        app.InitWorld();
        float alpha;
        app.chat.Receive(2,"e4bda0e5a5bd","Bob");
        app.chat.System("房间测试");
        CHECK(app.chat.Recent(2,alpha)=="你好" && alpha==1);
        app.chat.ClearPeer(2);
        CHECK(app.chat.Recent(2,alpha).empty());
        app.chat.Receive(2,"41","New");
        app.chat.Update(app,4.8f);
        CHECK(app.chat.Recent(2,alpha)=="A" && alpha<.5f);
        app.chat.Update(app,.3f);
        CHECK(app.chat.Recent(2,alpha).empty());
    }
    Realtime();
    PredictionSmoothing();
    {
        App view;
        view.InitWorld();
        view.SetSpectator(true);
        view.spectatorEye={0,1.04f,0};
        view.pitch=view.yaw=0;
        view.bots[2].pos={0,0,-4};
        view.inputFrame.mousePressed[0]=true;
        view.UpdateInput(.01f);
        CHECK(view.following==2);
        view.inputFrame={};
        view.inputFrame.wheel=WHEEL_DELTA;
        view.UpdateInput(.01f);
        CHECK(view.cameraDistance<6.75f);
        view.bots[2].alive=false;
        view.bots[2].respawn=1;
        CHECK(view.FollowCamera() && view.following==2);
        view.bots[2].kicked=true;
        CHECK(!view.FollowCamera() && view.following==-1);
    }
    for(auto map:{ArenaId::Baseplate,ArenaId::DM1}) {
        App view;
        view.InitWorld(map);
        view.SetSpectator(true);
        view.chat.System("测试换图");
        view.ChangeMap(map);
        CHECK(view.spectator && view.chat.LastSystem()=="测试换图");
        view.spectatorEye={0,1,0};
        view.inputFrame.keysDown[VK_CONTROL]=true;
        for(int i=0;i<4;++i) view.UpdateInput(.1f);
        CHECK(view.camEye.y<-7 && Len(view.camEye-view.spectatorEye)<.001f);
        view.inputFrame={};
        view.inputFrame.keysDown[VK_SPACE]=true;
        for(int i=0;i<4;++i) view.UpdateInput(.1f);
        CHECK(std::abs(view.camEye.y-1)<.001f);
        view.SetSpectator(false);
        CHECK(Len(view.player-view.arena.spawn)<.001f);
    }
    App a;
    a.InitWorld(ArenaId::DM1);
    CHECK(!a.network.Connected() && !a.network.Connecting() && !a.localAdmin);
    const float yaw=a.yaw,pitch=a.pitch;
    auto &f=a.inputFrame;
    int lastX=0,lastY=0;
    for(int i=0;i<EmoteWheel::Count;++i) {
        const float angle=2*PI*i/EmoteWheel::Count;
        f={};
        f.keysDown[VK_SHIFT]=true;
        a.UpdateInput(.01f);
        CHECK(a.emotes.selection==i-1 && a.emotes.dx==lastX && a.emotes.dy==lastY);
        const int x=int(135*std::sin(angle)),y=-int(135*std::cos(angle));
        f.mouseDx=x-lastX;
        f.mouseDy=y-lastY;
        lastX=x;
        lastY=y;
        f.mouseDown[0]=f.mouseDown[1]=true;
        a.UpdateInput(.01f);
        CHECK(a.emotes.open && a.emotes.selection==i);
        CHECK(a.yaw==yaw && a.pitch==pitch && !a.hook.Visible() && a.attackAge>1);
        f={};
        a.UpdateInput(.01f);
        CHECK(!a.emotes.open && a.emotes.active==i);
    }
    f.keysDown[VK_SHIFT]=true;
    f.mouseDx=-lastX;
    f.mouseDy=-lastY;
    a.UpdateInput(.01f);
    CHECK(a.emotes.selection==-1);
    f={};
    CHECK(a.emotes.Update(f,0)==-1 && !a.emotes.open);
    // Focus loss cancels a pending selection without sending it or warping.
    f.keysDown[VK_SHIFT]=true;
    f.mouseDx=90;
    a.UpdateInput(.01f);
    CHECK(a.emotes.selection==4);
    a.emotes.Cancel();
    f={};
    CHECK(a.emotes.Update(f,.01f)==-1 && a.emotes.active==EmoteWheel::Count-1);
    f.keysDown[VK_SHIFT]=true;
    a.UpdateInput(.01f);
    CHECK(a.emotes.selection==4 && a.emotes.dx==90 && a.emotes.dy==0);
    CHECK(a.yaw==yaw && a.pitch==pitch);
    a.SetPaused(true);
    CHECK(!a.emotes.open);
    a.SetPaused(false);
    a.SetSpectator(true);
    const auto eye=a.camEye;
    f.keysDown['W']=true;
    f.mouseDown[0]=f.mouseDown[1]=true;
    a.UpdateInput(.06f);
    CHECK(a.spectator && Len(a.camEye-eye)>.8f && !a.hook.Visible() && a.attackAge>1);
    f={};
    f.keysPressed[VK_RIGHT]=true;
    a.UpdateInput(.01f);
    CHECK(a.following==0);
    f={};
    f.keysPressed[VK_F5]=true;
    a.UpdateInput(.01f);
    CHECK(a.followFirst && Len(a.camEye-a.bots[0].pos)<1.3f);
    f={};
    f.mousePressed[1]=true;
    a.UpdateInput(.01f);
    CHECK(a.following==-1);
    f={};
    a.SetSpectator(false);
    CHECK(!a.spectator && Len(a.player-a.arena.spawn)<.01f);
    f.keysPressed['T']=true;
    a.UpdateInput(.01f);
    CHECK(a.chat.open);
    f.text="中文测试";
    f.keysDown['W']=true;
    f.mouseDown[0]=true;
    a.UpdateInput(.05f);
    CHECK(Len(a.player-a.arena.spawn)<.001f && a.attackAge>1);
    f.keysPressed[VK_RETURN]=true;
    a.UpdateInput(.01f);
    CHECK(!a.chat.open && !a.paused);
    a.StartVote(Proposal::Map,1);
    CHECK(!a.vote.active);
    a.StartVote(Proposal::Kick,0);
    f.keysPressed[VK_F4]=true;
    a.UpdateInput(.01f);
    CHECK(!a.vote.active && !a.bots[0].kicked);
    a.StartVote(Proposal::Spectate,1);
    f={};
    f.keysPressed[VK_F3]=true;
    a.UpdateInput(.01f);
    CHECK(!a.bots[1].alive && a.bots[1].spectator);
    a.StartVote(Proposal::Kick,2);
    f={};
    a.SetPaused(true);
    a.UpdateInput(.1f);
    CHECK(a.vote.remaining==15.f);
    a.SetPaused(false);
    for(int i=0;i<160;++i) a.UpdateInput(.1f);
    CHECK(!a.vote.active && !a.bots[2].kicked && !a.bots[1].alive);
    CHECK(a.chat.LastSystem().starts_with("投票超时 · 踢出玩家：机器人 3"));
    a.StartVote(Proposal::Kick,0);
    a.CastVote(true);
    CHECK(a.chat.LastSystem()=="机器人 1 已被踢出");
    a.StartVote(Proposal::Map,0);
    a.CastVote(true);
    CHECK(a.chat.LastSystem().starts_with("投票通过 · 更换地图：Baseplate"));
    CHECK(a.arena.id==ArenaId::Baseplate && a.bots[0].kicked && a.bots[1].spectator);
    CHECK(!a.bots[0].alive && !a.bots[1].alive && a.bots[2].alive && a.kills==0);
    for(const auto &entry:ArenaMaps().entries) {
        if(entry.id==a.arena.id) continue;
        a.StartVote(Proposal::Map,int(entry.id));
        CHECK(a.vote.active);
        a.CastVote(true);
        CHECK(a.arena.id==entry.id && a.bots.size()==entry.bots.size());
        CHECK(a.pickups.size()==entry.pickups.size());
        CHECK(Len(a.player-entry.arena.spawn)<.001f);
    }
    const auto previous=a.arena.id;
    a.ChangeMap(ArenaId(256));
    CHECK(a.arena.id==previous && !a.vote.active);
}
