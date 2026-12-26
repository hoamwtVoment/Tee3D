#include "Protocol.h"
#include "ServerAddress.h"
#include "Transport.h"
#include <chrono>
#include <csignal>
#include <cstdio>

// Exercise the production client's TLS and UDP stack against the isolated room.
int main(int argc,char **argv)
{
#ifndef _WIN32
    std::signal(SIGPIPE,SIG_IGN);
#endif
    using namespace std::chrono_literals;
    using Clock=std::chrono::steady_clock;
    tee::Transport client;
    const bool connected=client.Connect(*tee::ServerAddress::Parse("127.0.0.1:21452"));
    if(argc==2 && std::string_view(argv[1])=="--reject")
        return !connected && client.LastFailure()==tee::Transport::Failure::Identity ? 0 : 1;
    if(!connected) { std::fprintf(stderr,"%s\n",client.Error()); return 2; }
    std::string data;
    if(!client.Receive(data) || !data.starts_with("hello 1 ") || !client.StartRealtime(1)) return 3;
    auto next=Clock::now();
    const auto end=next+8s;
    uint32_t sequence=0,ack=0;
    while(Clock::now()<end) {
        if(Clock::now()>=next) {
            if(!client.SendInput("i 0 0 0 -1 0 0 6.75 "+std::to_string(++sequence))) return 4;
            next=Clock::now()+20ms;
        }
        const auto before=client.UdpFrames();
        const int result=client.Next(data,10);
        if(result<0) return 5;
        if(!result) continue;
        const auto header=data.find('\n');
        if(header==data.npos) return 6;
        tee::wire::Reader reader{std::string_view(data).substr(header+1)};
        tee::Simulation snapshot;
        try {
            tee::wire::Transfer(reader,snapshot);
            if(!reader.data.empty()) tee::wire::PredictionState(reader,snapshot,ack);
            if(!reader.data.empty()) tee::wire::SocialState(reader,snapshot);
        } catch(const tee::wire::Reader::Invalid &) {
            return 7;
        }
        if(!reader.data.empty() || ack>sequence) return 8;
        if(ack>=10 && before>=5 && client.UdpFrames()>before && client.Udp()) {
            std::printf("Received %zu UDP frames; input %u acknowledged.\n",client.UdpFrames(),ack);
            return 0;
        }
    }
    return 9;
}
