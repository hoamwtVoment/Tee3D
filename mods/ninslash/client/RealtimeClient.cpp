#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "RealtimeClient.h"
#include <windows.h>

namespace ninslash {
RealtimeClient::~RealtimeClient()
{
    if(fd!=INVALID_SOCKET) closesocket(fd);
    SecureZeroMemory(cipher.key.data(),cipher.key.size());
}

bool RealtimeClient::Live() const
{
    return lastPacket && GetTickCount64()-lastPacket<220;
}

bool RealtimeClient::Send(std::string_view text)
{
    std::string packet;
    return fd!=INVALID_SOCKET && cipher.Seal(seat,false,text,packet) &&
        send(fd,packet.data(),int(packet.size()),0)==int(packet.size());
}

void RealtimeClient::Probe()
{
    if(fd==INVALID_SOCKET || GetTickCount64()<nextProbe) return;
    nextProbe=GetTickCount64()+1000;
    probeSent=std::chrono::steady_clock::now();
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
    const int n=recv(fd,buffer,sizeof(buffer),0);
    if(n<=0 || !cipher.Open(seat,false,{buffer,size_t(n)},packet)) return 0;
    if(packet=="P") {
        lastPacket=GetTickCount64();
        auto elapsed=std::chrono::steady_clock::now()-probeSent;
        ping=std::max(1,int(std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count()));
        return 0;
    }
    if(history.Unpack(packet)!=wire::History::Frame) return 0;
    ++udpFrames;
    bytes+=n;
    lastPacket=GetTickCount64();
    return 1;
}

int RealtimeClient::Reliable(std::string &packet)
{
    if(packet=="removed" || packet=="kicked") return 1;
    bytes+=packet.size();
    if(!negotiated && packet.starts_with("udp1 ") && packet.size()==5+cipher.key.size()) {
        negotiated=true;
        std::memcpy(cipher.key.data(),packet.data()+5,cipher.key.size());
        SecureZeroMemory(packet.data(),packet.size());
        fd=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
        u_long mode=1;
        if(fd!=INVALID_SOCKET &&
           (ioctlsocket(fd,FIONBIO,&mode)!=0 ||
            connect(fd,reinterpret_cast<sockaddr*>(&address),sizeof(address))!=0)) {
            closesocket(fd);
            fd=INVALID_SOCKET;
        }
        Probe();
        return 0;
    }
    if(!negotiated) return legacy.Decode(packet) ? 1 : -1;
    const auto result=history.Unpack(packet);
    if(result==wire::History::Invalid) return -1;
    return result==wire::History::Frame ? 1 : 0;
}
} // namespace ninslash
