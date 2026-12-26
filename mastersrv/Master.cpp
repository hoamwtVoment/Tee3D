#include "ServerSocket.h"
#include "DirectoryRegistry.h"
#include <openssl/rand.h>
#include <cstdio>

namespace net=tee::net;

int main(int argc,char **argv)
{
    if(!net::Start()) return 1;
    using namespace tee::directory;
    Endpoint bindTo{0,DefaultPort};
    uint32_t localIp=0;
    for(int i=1;i<argc;++i) {
        const std::string_view option=argv[i];
        if(option=="--bind" && ++i<argc) {
            const auto addr=Resolve(argv[i]);
            if(!addr) return 2;
            bindTo=*addr;
        } else if(option=="--local-ip" && ++i<argc) {
            const auto addr=Resolve(argv[i]);
            if(!addr || !addr->Public()) return 2;
            localIp=addr->ip;
        } else {
            std::fprintf(stderr,"Usage: tee3d-master [--bind IPv4:port] [--local-ip publicIPv4]\n");
            return 2;
        }
    }
    const auto fd=net::OpenDatagram();
    const auto addr=Native(bindTo);
    if(fd==net::InvalidSocket || bind(fd,reinterpret_cast<const sockaddr*>(&addr),sizeof(addr))!=0) {
        std::perror("Tee3D master bind");
        return 1;
    }
    Registry registry(localIp);
    std::printf("Tee3D master listening on UDP %s\n",bindTo.Text().c_str());
    std::fflush(stdout);
    auto nextExpiry=Registry::Clock::now();
    for(;;) {
        pollfd ready{fd,POLLIN,0};
        const int pending=net::Poll(ready,1000);
        if(pending<0 && !net::Interrupted()) return 1;
        const auto now=Registry::Clock::now();
        if(now>=nextExpiry) {
            registry.Expire(now);
            nextExpiry=now+std::chrono::seconds(1);
        }
        if(pending<=0) continue;
        Endpoint from;
        const auto msg=ReceivePacket(fd,from);
        if(msg.empty()) continue;
        std::string token;
        if(msg.starts_with(Heartbeat) && msg.size()==4+TokenSize) {
            token.resize(TokenSize);
            if(RAND_bytes(reinterpret_cast<unsigned char*>(token.data()),TokenSize)!=1) continue;
        }
        const auto reply=registry.Handle(from,msg,now,token);
        if(!reply.empty()) SendPacket(fd,from,reply);
    }
}
