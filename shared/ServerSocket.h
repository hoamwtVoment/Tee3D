#pragma once
#include "DirectorySocket.h"
#ifndef _WIN32
#include <cerrno>
#include <netinet/tcp.h>
#include <poll.h>
#endif

namespace tee::net {
using directory::Socket;
using directory::InvalidSocket;

#ifdef _WIN32
using AddressLength=int;
inline bool Start()
{
    WSADATA data{};
    return WSAStartup(MAKEWORD(2,2),&data)==0;
}
inline void Close(Socket fd) { closesocket(fd); }
inline bool Interrupted() { return WSAGetLastError()==WSAEINTR; }
inline int Poll(pollfd &item,int ms) { return WSAPoll(&item,1,ms); }
#else
using AddressLength=socklen_t;
inline bool Start() { return true; }
inline void Close(Socket fd) { close(fd); }
inline bool Interrupted() { return errno==EINTR; }
inline int Poll(pollfd &item,int ms) { return poll(&item,1,ms); }
#endif

inline Socket OpenDatagram()
{
#ifdef _WIN32
    const Socket fd=socket(AF_INET,SOCK_DGRAM,0);
    if(fd==InvalidSocket) return fd;
    u_long enabled=1;
    if(ioctlsocket(fd,FIONBIO,&enabled)==0) return fd;
    Close(fd);
    return InvalidSocket;
#else
    return socket(AF_INET,SOCK_DGRAM|SOCK_NONBLOCK,0);
#endif
}

template<typename T>
inline bool Option(Socket fd,int level,int key,const T &value)
{
    return setsockopt(fd,level,key,reinterpret_cast<const char*>(&value),sizeof(value))==0;
}
} // namespace tee::net
