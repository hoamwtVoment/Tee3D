#pragma once
#include "SnapshotDelta.h"
#include <array>
#include <cstdint>
#include <cstring>
#include <utility>

namespace ninslash::wire {
inline void Put(std::string &bytes,uint32_t x) {
    bytes.append(reinterpret_cast<const char*>(&x),4);
}
inline uint32_t Get(std::string_view bytes) {
    uint32_t n=0;
    if(bytes.size()>=4) std::memcpy(&n,bytes.data(),4);
    return n;
}

// Every UDP delta names its source snapshot. A skipped datagram can never
// corrupt the next snapshot: the sender only uses an acknowledged baseline.
struct History {
    struct Entry { uint32_t number{}; std::string data; };
    std::array<Entry,32> slots{};
    uint32_t newest{};
    const Entry *Find(uint32_t n) const {
        const auto &e=slots[n%slots.size()];
        return n && e.number==n ? &e : nullptr;
    }
    void Store(uint32_t n,std::string data) {
        slots[n%slots.size()]={n,std::move(data)};
        newest=n;
    }
    std::string Pack(std::string raw,uint32_t base) {
        std::string payload;
        if(const auto *old=Find(base)) {
            SnapshotDelta change{old->data};
            payload=change.Encode(raw);
        }
        if(payload.empty() || static_cast<unsigned char>(payload[0])!=SnapshotDelta::Tag) {
            base=0;
            payload=raw;
        }
        std::string packet="S";
        Put(packet,newest+1);
        Put(packet,base);
        packet+=payload;
        Store(newest+1,std::move(raw));
        return packet;
    }
    enum Result { Invalid, Skip, Frame };
    Result Unpack(std::string &packet) {
        if(packet.size()<10 || packet[0]!='S') return Invalid;
        const auto id=Get(std::string_view(packet).substr(1));
        const auto base=Get(std::string_view(packet).substr(5));
        if(!id || base>=id) return Invalid;
        if(id<=newest) return Skip;
        SnapshotDelta change;
        if(base) {
            const auto *past=Find(base);
            if(!past) return Skip;
            change.baseline=past->data;
        }
        packet.erase(0,9);
        if(!change.Decode(packet)) return Invalid;
        Store(id,packet);
        return Frame;
    }
};

// Authenticated datagrams are negotiated only through the pinned TLS
// connection. 32 random bytes per connection, disjoint direction nonces.
struct Datagram {
    static constexpr size_t KeyBytes=32, Header=12, Tag=16, Limit=1200;
    std::array<unsigned char,KeyBytes> key{};
    uint64_t sent{},received{};
    bool Seal(int seat,bool server,std::string_view text,std::string &packet);
    bool Open(int seat,bool server,std::string_view packet,std::string &text);
};
} // namespace ninslash::wire
