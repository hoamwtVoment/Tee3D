#include "DatagramRoom.h"
#include "DirectorySocket.h"
#include <openssl/crypto.h>
#include <openssl/rand.h>
#include <charconv>


namespace tee {
bool DatagramRoom::Bind(sockaddr_in address)
{
    fd=net::OpenDatagram();
    if(fd==net::InvalidSocket) return false;
    if(bind(fd,reinterpret_cast<const sockaddr*>(&address),sizeof(address))==0) return true;
    net::Close(fd);
    fd=net::InvalidSocket;
    return false;
}

std::string DatagramRoom::Offer(int id)
{
    if(fd==net::InvalidSocket || peers[id]) return {};
    auto lane=std::make_unique<Lane>();
    auto &key=lane->cipher.key;
    if(RAND_bytes(key.data(),int(key.size()))!=1) return {};
    std::string offer="udp1 ";
    offer.append(reinterpret_cast<const char*>(key.data()),key.size());
    peers[id]=std::move(lane);
    return offer;
}

void DatagramRoom::Leave(int id)
{
    if(peers[id]) {
        auto &key=peers[id]->cipher.key;
        OPENSSL_cleanse(key.data(),key.size());
        peers[id].reset();
    }
}

bool DatagramRoom::Send(int id,Lane &lane,std::string_view message)
{
    std::string packet;
    if(!lane.cipher.Seal(id,true,message,packet)) return false;
    return sendto(fd,packet.data(),int(packet.size()),0,
        reinterpret_cast<sockaddr*>(&lane.peer),sizeof(lane.peer))==int(packet.size());
}

void DatagramRoom::Advertise(directory::Endpoint endpoint,std::string_view name)
{
    master=endpoint;
    roomName=name;
}

void DatagramRoom::Read(Controller &room,uint64_t frame,int users)
{
    if(fd==net::InvalidSocket) return;
    if(!master && !users) return;
    if(master) {
        using namespace std::chrono_literals;
        const auto now=std::chrono::steady_clock::now();
        const bool changed=users!=announcedUsers || room.Map()!=announcedMap;
        if(announcedUsers<0 || now-lastHeartbeat>=(changed ? 1s : 10s)) {
            std::string hello(directory::Heartbeat);
            hello.resize(4+directory::TokenSize);
            directory::SendPacket(fd,*master,hello);
            lastHeartbeat=now;
            announcedUsers=users;
            announcedMap=room.Map();
        }
    }
    for(int budget=0;budget<48;++budget) {
        char buffer[wire::Datagram::Limit+1];
        sockaddr_in from{};
        net::AddressLength size=sizeof(from);
        const auto n=recvfrom(fd,buffer,sizeof(buffer),0,reinterpret_cast<sockaddr*>(&from),&size);
        if(n<0) return;
        if(n<=0 || size!=sizeof(from)) continue;
        // Browser traffic never enters a session or consumes a player slot.
        if(master && n==4+directory::TokenSize) {
            const std::string_view packet(buffer,size_t(n));
            const auto source=directory::Address(from);
            if(packet.starts_with(directory::Ping)) {
                directory::SendPacket(fd,source,std::string(directory::Pong)+std::string(packet.substr(4)));
                continue;
            }
            if(source==*master && packet.starts_with(directory::Challenge)) {
                const directory::Entry entry{{},roomName,"DM",ArenaName(room.Map()),users,Room::MaxUsers};
                directory::SendPacket(fd,source,std::string(directory::Register)+std::string(packet.substr(4))+
                    directory::Describe(entry));
                continue;
            }
        }
        const int id=static_cast<unsigned char>(buffer[0]);
        if(id<1 || id>Room::MaxUsers || !peers[id] || room.Kicked(id)) continue;
        Lane &lane=*peers[id];
        std::string data;
        if(!lane.cipher.Open(id,true,{buffer,size_t(n)},data)) continue;
        lane.peer=from;
        if(data=="P") { Send(id,lane,"P"); continue; }
        if(data.size()<5 || data.front()!='U') continue;
        std::string_view payload(data);
        payload.remove_prefix(1);
        const auto ack=wire::Get(payload);
        if(ack>lane.ack && lane.history.Find(ack)) {
            lane.ack=ack;
            lane.progress=frame;
        }
        lane.heard=frame;
        payload.remove_prefix(4);
        // A datagram may repeat the last two movement inputs. Never dispatch
        // chat, votes, names or administrator commands from this channel.
        for(int i=0;i<3 && !payload.empty();++i) {
            const size_t end=payload.find('\n');
            const auto input=payload.substr(0,end);
            if(input.size()>128 || !input.starts_with("i ") ||
               std::count(input.begin(),input.end(),' ')!=8) break;
            uint32_t seq=0;
            const auto last=input.data()+input.size();
            const auto parsed=std::from_chars(input.data()+input.rfind(' ')+1,last,seq);
            if(parsed.ec==std::errc{} && parsed.ptr==last && seq>lane.lastInput) {
                lane.lastInput=seq;
                room.Command(id,input);
            }
            if(end==payload.npos) break;
            payload.remove_prefix(end+1);
        }
    }
}

std::string DatagramRoom::Snapshot(int id,Controller &room,uint64_t frame)
{
    if(!peers[id]) return room.Frame(id);
    Lane &lane=*peers[id];
    bool notice=false;
    auto data=room.Frame(id,&notice);
    if(data.empty()) return {};
    const bool live=lane.ack && frame-lane.heard<=10 && frame-lane.progress<=10;
    // TLS is ordered. A later TLS frame may delta from the last reliable
    // one even while UDP is unavailable or the initial probe is pending.
    const bool udp=live && !notice && lane.ack>=lane.barrier;
    const auto base=udp ? lane.ack : std::max(lane.ack,lane.reliable);
    auto packet=lane.history.Pack(std::move(data),base);
    if(udp && Send(id,lane,packet)) return {};
    lane.reliable=lane.history.newest;
    // Keep the next snapshots on the ordered channel until the receiver
    // has seen this notice, so late TCP never loses chat or a vote result.
    if(notice) lane.barrier=lane.reliable;
    return packet;
}
} // namespace tee
