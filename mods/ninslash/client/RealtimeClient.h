#pragma once
#include <winsock2.h>
#include "Realtime.h"
#include <deque>
#include <chrono>

namespace ninslash {
struct RealtimeClient {
    SOCKET fd=INVALID_SOCKET;
    int seat{};
    sockaddr_in address{};
    ULONGLONG lastPacket{},nextProbe{};
    size_t udpFrames{},bytes{};
    std::chrono::steady_clock::time_point probeSent{};
    int ping{-1};
    wire::Datagram cipher;
    wire::History history;
    wire::SnapshotDelta legacy;
    std::deque<std::string> recent;
    bool negotiated{};
    ~RealtimeClient();
    bool Live() const;
    void Probe();
    bool SendInput(std::string_view input);
    // 1: decoded snapshot, 0: probe or stale data, -1: invalid reliable frame.
    int Receive(std::string &packet);
    int Reliable(std::string &packet);
private:
    bool Send(std::string_view text);
};
} // namespace ninslash
