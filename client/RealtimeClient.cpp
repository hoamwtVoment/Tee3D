#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "RealtimeClient.h"
#include "ClearMemory.h"

namespace tee {
namespace {
void CloseUdp(directory::Socket &fd)
{
    if(fd==directory::InvalidSocket) return;
#ifdef _WIN32
    closesocket(fd);
#else
    close(fd);
#endif
    fd=directory::InvalidSocket;
}
} // namespace

RealtimeClient::~RealtimeClient()
{
    CloseUdp(fd);
    ClearMemory(cipher.key.data(),cipher.key.size());
}

bool RealtimeClient::Live() const
{
    return lastPacket!=Clock::time_point{} && Clock::now()-lastPacket<std::chrono::milliseconds(220);
}

bool RealtimeClient::Send(std::string_view text)
{
    std::string packet;
    return fd!=directory::InvalidSocket && cipher.Seal(seat,false,text,packet) &&
        send(fd,packet.data(),int(packet.size()),0)==int(packet.size());
}

void RealtimeClient::Probe()
{
    if(fd==directory::InvalidSocket || Clock::now()<nextProbe) return;
    probeSent=Clock::now();
    nextProbe=probeSent+std::chrono::seconds(1);
    Send("P");
}

bool RealtimeClient::SendInput(std::string_view input)
{
    if(!Live()) { recent.clear(); return false; }
    std::string payload="U";
    wire::Put(payload,history.newest);
    for(auto &line:recent) { payload+=line; payload+='\n'; }
    payload+=input;
    recent.emplace_back(input);
    if(recent.size()>2) recent.pop_front();
    return Send(payload);
}

int RealtimeClient::Receive(std::string &packet)
{
    char buffer[wire::Datagram::Limit+1];
    const auto n=recv(fd,buffer,sizeof(buffer),0);
    if(n<=0 || !cipher.Open(seat,false,{buffer,size_t(n)},packet)) return 0;
    if(packet=="P") {
        lastPacket=Clock::now();
        auto elapsed=std::chrono::steady_clock::now()-probeSent;
        ping=std::max(1,int(std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count()));
        return 0;
    }
    if(history.Unpack(packet)!=wire::History::Frame) return 0;
    ++udpFrames;
    bytes+=n;
    lastPacket=Clock::now();
    return 1;
}

int RealtimeClient::Reliable(std::string &packet)
{
    if(packet=="removed" || packet=="kicked") return 1;
    bytes+=packet.size();
    if(!negotiated && packet.starts_with("udp1 ") && packet.size()==5+cipher.key.size()) {
        negotiated=true;
        std::memcpy(cipher.key.data(),packet.data()+5,cipher.key.size());
        ClearMemory(packet.data(),packet.size());
#ifdef _WIN32
        fd=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
        u_long mode=1;
        if(fd!=directory::InvalidSocket && ioctlsocket(fd,FIONBIO,&mode)!=0) CloseUdp(fd);
#else
        fd=socket(AF_INET,SOCK_DGRAM|SOCK_NONBLOCK,IPPROTO_UDP);
#endif
        if(fd!=directory::InvalidSocket &&
           connect(fd,reinterpret_cast<sockaddr*>(&address),sizeof(address))!=0)
            CloseUdp(fd);
        Probe();
        return 0;
    }
    if(!negotiated) return legacy.Decode(packet) ? 1 : -1;
    const auto result=history.Unpack(packet);
    if(result==wire::History::Invalid) return -1;
    return result==wire::History::Frame ? 1 : 0;
}
} // namespace tee
