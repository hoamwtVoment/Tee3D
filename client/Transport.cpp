#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define SECURITY_WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mstcpip.h>
#include <windows.h>
#include <security.h>
#include <schannel.h>
#include <wincrypt.h>
#else
#include <cerrno>
#include <netinet/tcp.h>
#include <poll.h>
#include <openssl/err.h>
#include <openssl/ssl.h>
#endif

#include "Transport.h"
#include "RealtimeClient.h"
#include "ServerAddress.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <vector>

namespace tee {
constexpr size_t MaxMessage=65536;
}

#ifdef _WIN32
#include "TransportSchannel.h"
#else
#include "TransportOpenSSL.h"
#endif

namespace tee {
Transport::Transport()=default;
Transport::~Transport()=default;

int Transport::Ping() const
{
    if(!stream) return -1;
    if(Udp() && stream->live->ping>0) return stream->live->ping;
#ifdef _WIN32
    DWORD version=0,received=0;
    TCP_INFO_v0 info{};
    if(WSAIoctl(stream->socket,SIO_TCP_INFO,&version,sizeof(version),&info,sizeof(info),
                &received,nullptr,nullptr)!=0 || !info.RttUs) return -1;
    return std::max(1,int((info.RttUs+500)/1000));
#else
    tcp_info info{};
    socklen_t size=sizeof(info);
    if(getsockopt(stream->socket,IPPROTO_TCP,TCP_INFO,&info,&size)!=0 || !info.tcpi_rtt) return -1;
    return std::max(1,int((info.tcpi_rtt+500)/1000));
#endif
}

bool Transport::Connect(const ServerAddress &target)
{
    stream.reset();
    failure=Failure::Setup;
    auto candidate=std::make_unique<Stream>();
    untrustedPin.clear();
    if(!candidate->Open(target)) {
        failure=candidate->stage;
        if(failure==Failure::Identity && candidate->peerPin.size()==64 && target.CanRememberPin())
            untrustedPin=candidate->peerPin;
        return false;
    }
    // Neither Send nor Receive can see an unverified stream.
    stream=std::move(candidate);
    failure=Failure::None;
    return true;
}

const char *Transport::Error() const
{
    switch(failure) {
    case Failure::Timeout: return "TCP 连接超时";
    case Failure::Refused: return "服务器拒绝连接";
    case Failure::Network: return "无法连接服务器 TCP 端口";
    case Failure::Handshake: return "TLS 握手失败";
    case Failure::Identity: return "服务器证书不匹配";
    case Failure::Welcome: return "已连接，但未收到房间信息";
    default: return "网络初始化失败";
    }
}

bool Transport::StartRealtime(int seat)
{
    if(!stream || seat<1 || seat>8) return false;
    stream->live=std::make_unique<RealtimeClient>();
    stream->live->seat=seat;
    stream->live->address=stream->address;
    return Send("i ninja1") && Send("i ninjaaudio1") && Send("i map1") && Send("i sys1") && Send("i social1") && Send("i kill1") && Send("i delta1") && Send("i udp1");
}

bool Transport::Udp() const
{
    return stream && stream->live && stream->live->Live();
}

size_t Transport::UdpFrames() const { return stream && stream->live ? stream->live->udpFrames : 0; }
size_t Transport::ReceivedBytes() const { return stream && stream->live ? stream->live->bytes : 0; }

bool Transport::SendInput(std::string_view line)
{
    return (stream && stream->live && stream->live->SendInput(line)) || Send(line);
}

int Transport::Next(std::string &message,int timeoutMs)
{
    if(!stream || !stream->live) return -1;
    auto &s=*stream;
    auto &rt=*s.live;
    rt.Probe();
#ifdef _WIN32
    if(!s.pending && s.plaintext.empty()) {
        fd_set ready{};
        FD_SET(s.socket,&ready);
        if(rt.fd!=INVALID_SOCKET) FD_SET(rt.fd,&ready);
        timeval delay{0,1000L*std::clamp(timeoutMs,0,100)};
        const int count=select(0,&ready,nullptr,nullptr,&delay);
        if(count<=0) return count;
        if(!FD_ISSET(s.socket,&ready)) return rt.Receive(message);
    }
#else
    if(!SSL_pending(s.ssl)) {
        pollfd ready[]={{s.socket,POLLIN,0},{rt.fd,POLLIN,0}};
        const int count=poll(ready,2,std::clamp(timeoutMs,0,100));
        if(count<0 && errno==EINTR) return 0;
        if(count<=0) return count;
        if(!ready[0].revents) return rt.Receive(message);
    }
#endif
    if(!s.ReadFrame(message)) return -1;
    return rt.Reliable(message);
}

bool Transport::Send(std::string_view message)
{
    if(!stream || message.empty() || message.size()>MaxMessage) return false;
    if(stream->WriteFrame(message)) return true;
    stream.reset();
    return false;
}

bool Transport::Receive(std::string &message)
{
    message.clear();
    if(stream && stream->ReadFrame(message)) return true;
    failure=Failure::Welcome;
    stream.reset();
    return false;
}

} // namespace tee
