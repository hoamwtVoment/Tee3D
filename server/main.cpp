#include "Controller.h"
#include "DatagramRoom.h"
#include "ServerSocket.h"
#include "RoomConfig.h"
#include "RoomIdentity.h"
#include <openssl/ssl.h>
#include <openssl/sha.h>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mutex>
#include <thread>

namespace {
namespace net=tee::net;
using namespace std::chrono_literals;
tee::RoomConfig settings;
std::string verifier;

bool Authenticate(std::string_view password)
{
    if(password.empty() || verifier.size()!=64) return false;
    unsigned char digest[SHA256_DIGEST_LENGTH];
    SHA256(reinterpret_cast<const unsigned char*>(password.data()),password.size(),digest);
    char hex[65]={};
    for(size_t i=0;i<sizeof(digest);++i) std::snprintf(hex+2*i,3,"%02x",digest[i]);
    return CRYPTO_memcmp(hex,verifier.data(),64)==0;
}

// Called under the room lock. Never let slow journal/file writes hold up a
// tick, and keep memory bounded even when the log consumer has stopped.
std::deque<std::string> events;
unsigned dropped{};
void Record(const std::string &event)
{
    if(events.size()>=256) { ++dropped; return; }
    events.push_back(event);
}
tee::Controller room(Authenticate,Record);
tee::DatagramRoom realtime;
std::mutex lock;
std::atomic<int> sockets{};
uint64_t frame{};
int users{};

void LogLoop()
{
    std::deque<std::string> pending;
    for(;;) {
        unsigned missed;
        {
            std::scoped_lock guard(lock);
            pending.swap(events);
            missed=dropped;
            dropped=0;
        }
        if(missed) std::fprintf(stderr,"event=log_overflow dropped=%u\n",missed);
        for(const auto &event:pending) std::fprintf(stderr,"%s\n",event.c_str());
        pending.clear();
        std::this_thread::sleep_for(100ms);
    }
}

// Each socket is owned by a single thread. TLS and network backpressure
// never hold the game lock. Slow readers skip old frames instead of queuing.
bool Receive(SSL *session,void *bytes,int length)
{
    char *p=static_cast<char*>(bytes);
    while(length>0) {
        const int n=SSL_read(session,p,length);
        if(n<=0) return false;
        p+=n;
        length-=n;
    }
    return true;
}

bool Send(SSL *session,std::string_view data)
{
    if(data.empty() || data.size()>65536) return false;
    uint32_t count=htonl(uint32_t(data.size()));
    std::string packet(reinterpret_cast<char*>(&count),4);
    packet+=data;
    return SSL_write(session,packet.data(),int(packet.size()))==int(packet.size());
}

void Play(SSL *session,net::Socket fd,int id)
{
    if(!id) { Send(session,"full"); return; }
    if(!Send(session,"hello "+std::to_string(id)+" "+settings.name)) return;
    uint64_t last=0;
    for(;;) {
        std::string packet;
        bool removed,kicked;
        {
            std::scoped_lock guard(lock);
            removed=room.Kicked(id);
            kicked=removed && room.SendKickReason(id);
            if(!removed && frame!=last) {
                packet=realtime.Snapshot(id,room,frame);
                last=frame;
            }
        }
        if(removed) { Send(session,kicked ? "kicked" : "removed"); return; }
        if(!packet.empty() && !Send(session,packet)) return;
        pollfd wait{fd,POLLIN,0};
        if(!SSL_pending(session)) {
            const int ready=net::Poll(wait,5);
            if(ready<0 || (wait.revents&(POLLERR|POLLHUP|POLLNVAL))) return;
            if(!ready) continue;
        }
        uint32_t n;
        if(!Receive(session,&n,4)) return;
        n=ntohl(n);
        if(!n || n>512) return;
        std::string input(n,0);
        if(!Receive(session,input.data(),int(n))) return;
        std::string offer;
        {
            std::scoped_lock guard(lock);
            if(input=="i udp1") offer=realtime.Offer(id);
            else room.Command(id,input);
        }
        OPENSSL_cleanse(input.data(),input.size());
        if(!offer.empty()) {
            const bool ok=Send(session,offer);
            OPENSSL_cleanse(offer.data(),offer.size());
            if(!ok) return;
        }
    }
}

void Client(SSL_CTX *context,net::Socket fd)
{
#ifdef _WIN32
    DWORD timeout=5000;
#else
    timeval timeout{5,0};
#endif
    int yes=1;
    net::Option(fd,SOL_SOCKET,SO_RCVTIMEO,timeout);
    net::Option(fd,SOL_SOCKET,SO_SNDTIMEO,timeout);
    net::Option(fd,IPPROTO_TCP,TCP_NODELAY,yes);
    SSL *session=SSL_new(context);
    if(session && SSL_set_fd(session,static_cast<int>(fd)) && SSL_accept(session)==1) {
        int id=0;
        try {
            {
                std::scoped_lock guard(lock);
                id=room.Join();
                if(id) ++users;
            }
            Play(session,fd,id);
        } catch(const std::exception &) {
            // Reject this connection without logging user commands.
            std::scoped_lock guard(lock);
            Record("event=client_error");
        }
        if(id) {
            std::scoped_lock guard(lock);
            room.Leave(id);
            realtime.Leave(id);
            --users;
        }
        SSL_shutdown(session);
    } else {
        std::scoped_lock guard(lock);
        Record("event=handshake_failed");
    }
    SSL_free(session);
    net::Close(fd);
    --sockets;
}

void SimulationLoop()
{
    auto wake=std::chrono::steady_clock::now();
    for(;;) {
        {
            std::scoped_lock guard(lock);
            realtime.Read(room,frame,users);
            if(users) {
                room.Tick();
                ++frame;
            }
        }
        wake=std::max(wake+20ms,std::chrono::steady_clock::now());
        std::this_thread::sleep_until(wake);
    }
}
}

static int Run(int argc,char **argv)
{
    if(!net::Start()) return 1;
    bool localCheck=false;
    std::optional<tee::directory::Endpoint> master;
    std::string path="server.cfg";
    bool explicitConfig=false;
    std::optional<std::string> masterOverride;
    for(int i=1;i<argc;++i) {
        const std::string_view option=argv[i];
        if(option=="--check-local") localCheck=true;
        else if(option=="--master" && i+1<argc) masterOverride=argv[++i];
        else if(option=="--config" && i+1<argc) {
            path=argv[++i];
            explicitConfig=true;
        } else {
            std::fputs("Usage: tee3d-server [--check-local] [--config file] [--master host[:port]]\n",stderr);
            return 2;
        }
    }
    if(!tee::ArenaMaps().error.empty()) {
        std::fprintf(stderr,"Cannot load maps: %s\n",tee::ArenaMaps().error.c_str());
        return 2;
    }
    std::error_code error;
    if(explicitConfig || std::filesystem::exists(path,error) || error) {
        size_t badLine;
        if(!tee::cfg::Read(path,[](auto &key,auto &value){
            if(settings.Set(key,value)) return true;
            if(key=="sv_map") std::fputs("Unknown sv_map; expected an installed map name or ID.\n",stderr);
            return false;
        },badLine)) {
            std::fprintf(stderr,"Cannot load server config (line %zu).\n",badLine);
            return 2;
        }
    }
    if(masterOverride || (settings.advertise && !localCheck)) {
        master=tee::directory::Resolve(masterOverride.value_or(settings.master));
        if(!master) std::fputs("Master unavailable; starting unlisted.\n",stderr);
    }
    if(localCheck && master && (master->ip>>24)!=127) return 2;
    if(!room.SetStartMap(settings.map)) {
        std::fputs("Cannot load the configured start map.\n",stderr);
        return 2;
    }
#ifndef _WIN32
    std::signal(SIGPIPE,SIG_IGN);
#endif
    std::string fingerprint;
    SSL_CTX *ctx=SSL_CTX_new(TLS_server_method());
    if(!ctx || SSL_CTX_set_min_proto_version(ctx,TLS1_2_VERSION)!=1 ||
       !tee::PrepareRoomIdentity(ctx,verifier,fingerprint)) {
        std::fputs("Room identity initialization failed. Existing files were not replaced.\n",stderr);
        SSL_CTX_free(ctx);
        return 1;
    }
    const auto server=socket(AF_INET,SOCK_STREAM,0);
    if(server==net::InvalidSocket) return 2;
#ifdef _WIN32
    if(!net::Option(server,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,1)) return 2;
#else
    net::Option(server,SOL_SOCKET,SO_REUSEADDR,1);
#endif
    sockaddr_in addr{};
    addr.sin_family=AF_INET;
    addr.sin_addr.s_addr=htonl(localCheck?INADDR_LOOPBACK:INADDR_ANY);
    addr.sin_port=htons(static_cast<uint16_t>(localCheck ? 21452 : settings.port));
    if(bind(server,reinterpret_cast<sockaddr*>(&addr),sizeof(addr)) || listen(server,16)) {
        std::fprintf(stderr,"Cannot listen on TCP port %u. Check sv_port or another running room.\n",unsigned(ntohs(addr.sin_port)));
        return 2;
    }
    const bool udp=realtime.Bind(addr);
    if(udp && master) realtime.Advertise(*master,settings.name);
    std::printf("%s %s %d\n",settings.name.c_str(),udp ? "TCP+UDP" : "TCP",int(ntohs(addr.sin_port)));
    std::printf("Local connection: 127.0.0.1:%u\nCertificate SHA-256: %s\n",
                unsigned(ntohs(addr.sin_port)),fingerprint.c_str());
    std::fflush(stdout);
    std::fprintf(stderr,"event=start port=%u udp=%d listed=%d\n",
                 unsigned(ntohs(addr.sin_port)),int(udp),int(udp && master));
    std::thread(LogLoop).detach();
    std::thread(SimulationLoop).detach();
    for(;;) {
        const net::Socket fd=accept(server,nullptr,nullptr);
        if(fd==net::InvalidSocket) { if(net::Interrupted()) continue; std::perror("Tee3D accept"); return 3; }
        if(sockets>=16) { net::Close(fd); continue; }
        ++sockets;
        try { std::thread(Client,ctx,fd).detach(); }
        catch(...) { --sockets; net::Close(fd); std::fputs("event=thread_failed\n",stderr); }
    }
}

int main(int argc,char **argv)
{
#ifdef _WIN32
    DWORD processes[2]{},mode{};
    const bool ownConsole=argc==1 && GetConsoleProcessList(processes,2)==1 &&
        GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE),&mode);
    if(ownConsole) {
        SetConsoleOutputCP(CP_UTF8);
        wchar_t path[32768]{};
        const DWORD n=GetModuleFileNameW(nullptr,path,DWORD(std::size(path)));
        if(n && n<std::size(path)) {
            std::error_code ec;
            std::filesystem::current_path(std::filesystem::path(path).parent_path(),ec);
            if(ec) {
                std::fputs("Cannot open the server directory. Press Enter to close.\n",stderr);
                std::getchar();
                return 2;
            }
        }
    }
#endif
    const int result=Run(argc,argv);
#ifdef _WIN32
    if(result && ownConsole) {
        std::fputs("Tee3D server could not start. Press Enter to close.\n",stderr);
        std::getchar();
    }
#endif
    return result;
}
