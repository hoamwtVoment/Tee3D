#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "DirectorySocket.h"
#include "ServerBrowser.h"
#include <algorithm>
#include <chrono>
#include <random>
#include <thread>

namespace tee {
namespace {
using namespace directory;
using namespace std::chrono_literals;
using Clock=std::chrono::steady_clock;

struct BrowserSocket {
    Socket fd=InvalidSocket;
#ifdef _WIN32
    WSADATA wsa{};
    bool started=WSAStartup(MAKEWORD(2,2),&wsa)==0;
    BrowserSocket() { if(started) fd=socket(AF_INET,SOCK_DGRAM,0); }
    ~BrowserSocket() {
        if(fd!=InvalidSocket) closesocket(fd);
        if(started) WSACleanup();
    }
#else
    BrowserSocket() { fd=socket(AF_INET,SOCK_DGRAM,0); }
    ~BrowserSocket() { if(fd!=InvalidSocket) close(fd); }
#endif

    bool Wait(Clock::time_point deadline) const
    {
        const auto left=std::chrono::duration_cast<std::chrono::microseconds>(deadline-Clock::now()).count();
        if(left<=0) return false;
        timeval timeout{long(left/1000000),long(left%1000000)};
        fd_set read;
        FD_ZERO(&read);
        FD_SET(fd,&read);
#ifdef _WIN32
        return select(0,&read,nullptr,nullptr,&timeout)>0;
#else
        return select(fd+1,&read,nullptr,nullptr,&timeout)>0;
#endif
    }
};

std::string Nonce()
{
    std::random_device rng;
    std::string nonce(TokenSize,0);
    for(char &c:nonce) c=char(rng()&255);
    return nonce;
}

std::optional<ServerBrowser::Rooms> Browse(const std::string &target)
{
    BrowserSocket sock;
    if(sock.fd==InvalidSocket) return {};
    const auto master=Resolve(target);
    if(!master) return {};
    ServerBrowser::Rooms result;
    const auto deadline=Clock::now()+4s;
    const auto nonce=Nonce();
    for(int i=0;i<MaxRooms/PageSize;++i) {
        const auto request=Query(nonce,i);
        std::optional<Page> page;
        for(int attempt=0;!page && attempt<3;++attempt) {
            if(!SendPacket(sock.fd,*master,request)) return {};
            const auto until=std::min(deadline,Clock::now()+600ms);
            while(!page && sock.Wait(until)) {
                Endpoint from;
                const auto data=ReceivePacket(sock.fd,from);
                if(from==*master) page=ParsePage(request,data);
            }
        }
        if(!page) return {};
        for(const auto &entry:page->rooms) {
            if(master->Public() && !entry.address.Public()) continue;
            if(std::none_of(result.begin(),result.end(),[&](const auto &r){return r.address==entry.address;}))
                result.push_back({entry,-1});
        }
        if(!page->more) break;
    }
    // Measure actual game endpoints, not the master. A lost ping must not
    // hide a room: direct connections can still use the reliable channel.
    const auto ping=std::string(Ping)+nonce,pong=std::string(Pong)+nonce;
    std::vector<Clock::time_point> starts;
    for(auto &room:result) {
        starts.push_back(Clock::now());
        SendPacket(sock.fd,room.address,ping);
    }
    auto remaining=result.size();
    const auto until=Clock::now()+700ms;
    while(remaining && sock.Wait(until)) {
        Endpoint from;
        if(ReceivePacket(sock.fd,from)!=pong) continue;
        for(size_t i=0;i<result.size();++i) {
            if(result[i].address!=from || result[i].ping>=0) continue;
            result[i].ping=int(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-starts[i]).count());
            --remaining;
            break;
        }
    }
    return result;
}
} // namespace

void ServerBrowser::Refresh(std::string master)
{
    if(state==Status::Loading) return;
    rooms.clear();
    try {
        // The worker owns only a copied address and its result. Closing the
        // menu or client never waits on a DNS query or touches destroyed UI.
        std::packaged_task<std::optional<Rooms>()> job([target=std::move(master)]{return Browse(target);});
        pending=job.get_future();
        std::thread(std::move(job)).detach();
        state=Status::Loading;
    } catch(const std::exception &) {
        state=Status::Unavailable;
    }
}

void ServerBrowser::Poll()
{
    if(state!=Status::Loading || pending.wait_for(0ms)!=std::future_status::ready) return;
    state=Status::Unavailable;
    try {
        if(auto result=pending.get()) {
            rooms=std::move(*result);
            state=Status::Ready;
        }
    } catch(const std::exception &) {
        // Leave direct connections available if discovery failed.
    }
}
} // namespace tee
