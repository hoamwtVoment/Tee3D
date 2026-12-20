#include "Benchmark.h"
#include "Game.h"
#include "Visibility.h"
#include <chrono>
#include <numeric>
#include <ostream>

namespace tee {
namespace {
using Clock=std::chrono::steady_clock;
constexpr int Frames=300;
constexpr int Warmup=40;

// This deliberately measures rendering without vsync, network jitter, sound
// hardware or a window on the desktop. Fixed inputs make two runs comparable.
void Scene(App &app,int scene)
{
    app.InitWorld(ArenaId::DM1);
    app.bots.clear();
    app.effects.clear();
    app.showFps=false;
    app.UpdateCamera();
    if(!scene) return;
    const auto right=app.Right();
    const V3 forward=Normalize(Cross(V3{0,1,0},right));
    for(int i=0;i<7;++i) {
        Bot bot;
        bot.pos=app.player+forward*(i<4 ? 6.f : -13.f)+right*(float(i%4)-1.5f)*3;
        bot.yaw=app.yaw+PI;
        bot.weapon=Weapon(i%WeaponCount);
        bot.peerId=i+2;
        bot.hooking=true;
        bot.hookPoint=bot.pos+V3{0,4,0}+right*3;
        app.bots.push_back(bot);
    }
    if(scene==2) {
        for(int i=0;i<12;++i)
            app.effects.push_back({EffectKind::Burst,app.player+forward*(i<6 ? 9.f : -20.f)+
                                   right*(float(i%6)-2.5f)*3+V3{0,1,0}});
    }
}
} // namespace

HRESULT RunBenchmark(App &app,const std::filesystem::path &folder,std::ostream &log)
{
    HRESULT hr=app.r.Resize(1280,720);
    if(FAILED(hr)) return hr;
    ComPtr<ID3D11Device> device;
    app.r.sphere.vertices->GetDevice(&device);
    ComPtr<ID3D11DeviceContext> context;
    device->GetImmediateContext(&context);
    D3D11_QUERY_DESC desc{D3D11_QUERY_EVENT,0};
    ComPtr<ID3D11Query> done;
    hr=device->CreateQuery(&desc,&done);
    if(FAILED(hr)) return hr;
    ComPtr<IDXGIDevice> dxgi;
    ComPtr<IDXGIAdapter> adapter;
    DXGI_ADAPTER_DESC gpu{};
    if(SUCCEEDED(device.As(&dxgi)) && SUCCEEDED(dxgi->GetAdapter(&adapter)) &&
       SUCCEEDED(adapter->GetDesc(&gpu))) {
        char name[512]{};
        WideCharToMultiByte(CP_UTF8,0,gpu.Description,-1,name,sizeof(name),nullptr,nullptr);
        log<<"Adapter: "<<name<<std::endl;
    }
    log<<std::dec<<"DM1 1280x720, "<<Frames<<" frames after "<<Warmup
       <<" warmup; serial render + GPU completion, no present"<<std::endl;
    constexpr const char *names[]={"empty","8-players","8-players+12-bursts"};
    struct Samples {
        std::array<double,Frames> times{},submit{};
    };
    desc.Query=D3D11_QUERY_PIPELINE_STATISTICS;
    ComPtr<ID3D11Query> counters;
    hr=device->CreateQuery(&desc,&counters);
    if(FAILED(hr)) return hr;

    for(int scene=0;scene<3;++scene) {
        Scene(app,scene);
        Samples samples[2];
        // Validate both paths at the same animation time. A repeat without
        // changing the culling mode measures driver-level pixel variation.
        for(int pass=0;pass<3;++pass) {
            Visibility::reference=pass!=2;
            app.time=.18f;
            for(auto &effect:app.effects) effect.age=.17f;
            context->Begin(counters.Get());
            app.DrawScene();
            context->End(counters.Get());
            constexpr const char *suffix[]={"-reference","-repeat","-culled"};
            const auto name=std::string(names[scene])+suffix[pass];
            hr=app.r.SaveFrame(folder/(name+".png"));
            if(FAILED(hr)) return hr;
            D3D11_QUERY_DATA_PIPELINE_STATISTICS stats{};
            const auto start=Clock::now();
            while((hr=context->GetData(counters.Get(),&stats,sizeof(stats),0))==S_FALSE) {
                if(Clock::now()-start>std::chrono::seconds(10)) return HRESULT_FROM_WIN32(WAIT_TIMEOUT);
                SwitchToThread();
            }
            if(FAILED(hr)) return hr;
            log<<name<<" primitives="<<stats.IAPrimitives<<" vertices="<<stats.VSInvocations<<std::endl;
        }

        // Alternate AB and BA within each pair so GPU clock and foreground
        // workload changes affect both variants rather than a whole run.
        for(int i=-Warmup;i<Frames;++i) {
            app.time=(i+Warmup)/60.f;
            for(size_t j=0;j<app.effects.size();++j)
                app.effects[j].age=.03f+.009f*((i+Warmup+int(j)*3)%34);
            for(int pass=0;pass<2;++pass) {
                const int variant=((i+Warmup)&1)^pass;
                Visibility::reference=variant==0;
                const auto start=Clock::now();
                app.DrawScene();
                context->End(done.Get());
                context->Flush();
                const auto sent=Clock::now();
                while((hr=context->GetData(done.Get(),nullptr,0,D3D11_ASYNC_GETDATA_DONOTFLUSH))==S_FALSE) {
                    if(Clock::now()-start>std::chrono::seconds(10)) return HRESULT_FROM_WIN32(WAIT_TIMEOUT);
                    SwitchToThread();
                }
                if(FAILED(hr)) return hr;
                if(i>=0) {
                    auto &sample=samples[variant];
                    sample.times[i]=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
                    sample.submit[i]=std::chrono::duration<double,std::milli>(sent-start).count();
                }
            }
        }
        for(int variant=0;variant<2;++variant) {
            auto &[times,submit]=samples[variant];
            std::sort(times.begin(),times.end());
            std::sort(submit.begin(),submit.end());
            const double mean=std::accumulate(times.begin(),times.end(),0.)/Frames;
            const double slow=std::accumulate(times.end()-Frames/100,times.end(),0.)/(Frames/100);
            log<<names[scene]<<(variant ? " culled" : " reference")
               <<" fps="<<1000/mean<<" low1="<<1000/slow<<" ms="<<mean
               <<" median_submit_ms="<<submit[Frames/2]<<" median_ms="<<times[Frames/2]<<std::endl;
        }
    }
    Visibility::reference=false;
    return S_OK;
}
} // namespace tee
