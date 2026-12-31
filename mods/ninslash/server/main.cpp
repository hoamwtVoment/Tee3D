#include "Lobby.h"
#include "DatagramRoom.h"
#include <openssl/ssl.h>
#include <openssl/sha.h>
#include <arpa/inet.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <unistd.h>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include "../../../server/RoomIdentity.h"
#include "../../../shared/Config.h"
#include <filesystem>
#include <mutex>
#include <thread>
#include <stdexcept>

namespace {
using namespace std::chrono_literals;
constexpr char Name[]="Tee3D";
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

ninslash::Lobby lobby(Authenticate);
ninslash::DatagramRoom realtime;
std::mutex lock;
std::atomic<int> sockets{};
uint64_t frame{};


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

void Play(SSL *session,int fd,const ninslash::Lobby::Admission &ticket)
{
    if(!Send(session,ticket.reply) || !ticket.game) return;
    auto &room=*ticket.game;
    const int id=ticket.seat;
    uint64_t last=0;
    for(;;) {
        std::string packet;
        bool removed,kicked;
        {
            std::scoped_lock guard(lock);
            removed=room.Kicked(id);
            kicked=removed && room.SendKickReason(id);
            if(!removed && frame!=last) {
                packet=realtime.Snapshot(ticket.channel,id,room,frame);
                last=frame;
            }
        }
        if(removed) { Send(session,kicked ? "kicked" : "removed"); return; }
        if(!packet.empty() && !Send(session,packet)) return;
        pollfd wait{fd,POLLIN,0};
        if(!SSL_pending(session)) {
            const int ready=poll(&wait,1,5);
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
            if(input=="i udp1") offer=realtime.Offer(ticket.channel,room);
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

void Client(SSL_CTX *context,int fd)
{
    timeval timeout{5,0};
    int yes=1;
    setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));
    setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));
    setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&yes,sizeof(yes));
    SSL *session=SSL_new(context);
    if(session && SSL_set_fd(session,fd) && SSL_accept(session)==1) {
        ninslash::Lobby::Admission ticket;
        try {
            // Separate the lobby handshake from legacy direct connections.
            std::string request="quick";
            const char *host=SSL_get_servername(session,TLSEXT_NAMETYPE_host_name);
            if(host && std::string_view(host)==ninslash::LobbyHost) {
                uint32_t n=0;
                if(!Send(session,"rooms1") || !Receive(session,&n,4) || !ntohl(n) || ntohl(n)>256)
                    throw std::runtime_error("Invalid lobby request");
                request.resize(ntohl(n));
                if(!Receive(session,request.data(),int(request.size()))) throw std::runtime_error("Lobby closed");
            }
            {
                std::scoped_lock guard(lock);
                ticket=lobby.Request(request);
            }
            Play(session,fd,ticket);
        } catch(const std::exception &) {
            // Reject this connection without logging user commands.
        }
        if(ticket.game) {
            std::scoped_lock guard(lock);
            realtime.Leave(ticket.channel);
            lobby.Leave(ticket);
        }
        SSL_shutdown(session);
    }
    SSL_free(session);
    close(fd);
    --sockets;
}

void SimulationLoop()
{
    auto wake=std::chrono::steady_clock::now();
    for(;;) {
        {
            std::scoped_lock guard(lock);
            realtime.Read(frame);
            lobby.Tick();
            ++frame;
        }
        wake=std::max(wake+20ms,std::chrono::steady_clock::now());
        std::this_thread::sleep_until(wake);
    }
}
}

int main(int argc,char **argv)
{
    std::signal(SIGPIPE,SIG_IGN);
    bool localCheck=false;
    unsigned port=0;
    std::filesystem::path state="ninslash";
    for(int i=1;i<argc;++i) {
        const std::string_view arg=argv[i];
        if(arg=="--check-local") localCheck=true;
        else if(arg=="--state-dir" && i+1<argc) state=argv[++i];
        else if(arg!="--port" || i+1>=argc || !tee::cfg::Number(argv[++i],1u,65535u,port)) {
            std::fputs("Usage: tee3d-ninslash-server [--port 1..65535] [--state-dir PATH] [--check-local]\n",stderr);
            return 1;
        }
    }
    if(!port) port=localCheck ? 21452 : 21451;
    std::error_code error;
    std::filesystem::create_directories(state,error);
    if(!error) std::filesystem::current_path(state,error);
    if(error) {
        std::fputs("Cannot open Ninslash state directory.\n",stderr);
        return 1;
    }
    SSL_CTX *ctx=SSL_CTX_new(TLS_server_method());
    std::string fingerprint;
    if(!ctx || SSL_CTX_set_min_proto_version(ctx,TLS1_2_VERSION)!=1 ||
       !tee::PrepareRoomIdentity(ctx,verifier,fingerprint)) {
        SSL_CTX_free(ctx);
        return 1;
    }
    std::printf("Ninslash certificate SHA-256: %s\n",fingerprint.c_str());
    const int server=socket(AF_INET,SOCK_STREAM,0);
    int reuse=1;
    setsockopt(server,SOL_SOCKET,SO_REUSEADDR,&reuse,sizeof(reuse));
    sockaddr_in addr{};
    addr.sin_family=AF_INET;
    addr.sin_addr.s_addr=htonl(localCheck?INADDR_LOOPBACK:INADDR_ANY);
    addr.sin_port=htons(static_cast<uint16_t>(port));
    if(bind(server,reinterpret_cast<sockaddr*>(&addr),sizeof(addr)) || listen(server,16)) {
        std::perror("Tee3D listen");
        return 2;
    }
    const bool udp=realtime.Bind(addr);
    std::printf("%s %s %d\n",Name,udp ? "TCP+UDP" : "TCP",int(ntohs(addr.sin_port)));
    std::fflush(stdout);
    std::thread(SimulationLoop).detach();
    for(;;) {
        const int fd=accept(server,nullptr,nullptr);
        if(fd<0) { if(errno==EINTR) continue; return 3; }
        if(sockets>=ninslash::MaxRooms*ninslash::Room::MaxUsers+16) { close(fd); continue; }
        ++sockets;
        try { std::thread(Client,ctx,fd).detach(); }
        catch(...) { --sockets; close(fd); }
    }
}
