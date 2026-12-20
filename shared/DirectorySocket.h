#pragma once
#include "Directory.h"
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include <charconv>

namespace tee::directory {
#ifdef _WIN32
using Socket=SOCKET;
constexpr auto InvalidSocket=INVALID_SOCKET;
#else
using Socket=int;
constexpr auto InvalidSocket=-1;
#endif

inline sockaddr_in Native(Endpoint endpoint)
{
    sockaddr_in address{};
    address.sin_family=AF_INET;
    address.sin_addr.s_addr=htonl(endpoint.ip);
    address.sin_port=htons(endpoint.port);
    return address;
}

inline Endpoint Address(sockaddr_in address)
{
    return {ntohl(address.sin_addr.s_addr),ntohs(address.sin_port)};
}

// Resolve only at setup or on a background worker, never on the game tick.
inline std::optional<Endpoint> Resolve(std::string_view target)
{
    if(target.empty() || target.size()>260 || target.find('\0')!=target.npos) return {};
    uint16_t port=DefaultPort;
    const auto split=target.find(':');
    if(split!=target.npos) {
        const auto end=target.data()+target.size();
        const auto r=std::from_chars(target.data()+split+1,end,port);
        if(r.ec!=std::errc{} || r.ptr!=end) return {};
        target=target.substr(0,split);
    }
    if(target.empty() || port<1024) return {};
    addrinfo hints{},*result=nullptr;
    hints.ai_family=AF_INET;
    hints.ai_socktype=SOCK_DGRAM;
    if(getaddrinfo(std::string(target).c_str(),nullptr,&hints,&result)!=0) return {};
    auto endpoint=Address(*reinterpret_cast<const sockaddr_in*>(result->ai_addr));
    freeaddrinfo(result);
    endpoint.port=port;
    if(!endpoint.Valid()) return {};
    return endpoint;
}

inline bool SendPacket(Socket fd,Endpoint destination,std::string_view msg)
{
    const auto address=Native(destination);
    return !msg.empty() && msg.size()<=PacketLimit &&
        sendto(fd,msg.data(),int(msg.size()),0,reinterpret_cast<const sockaddr*>(&address),sizeof(address))==int(msg.size());
}

inline std::string ReceivePacket(Socket fd,Endpoint &source)
{
    char data[PacketLimit+1];
    sockaddr_in address{};
#ifdef _WIN32
    int size=sizeof(address);
#else
    socklen_t size=sizeof(address);
#endif
    const auto n=recvfrom(fd,data,sizeof(data),0,reinterpret_cast<sockaddr*>(&address),&size);
    if(n<=0 || n>PacketLimit || size!=sizeof(address)) return {};
    source=Address(address);
    return {data,size_t(n)};
}

} // namespace tee::directory
