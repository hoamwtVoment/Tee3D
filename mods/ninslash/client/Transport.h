#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "ServerAddress.h"

namespace ninslash {

// Single-worker, synchronous, length-prefixed TLS stream. A failed I/O
// operation drops the stream; a subsequent Connect starts a fresh one.
class Transport {
public:
    Transport();
    ~Transport();
    Transport(const Transport &)=delete;
    Transport &operator=(const Transport &)=delete;

    bool Connect(const ServerAddress &target,bool lobby=false);
    bool Send(std::string_view message);
    bool Receive(std::string &message);
    bool StartRealtime(int seat,int channel=0);
    bool SendInput(std::string_view line);
    int Next(std::string &message,int timeoutMs);
    bool Udp() const;
    size_t UdpFrames() const;
    size_t ReceivedBytes() const;
    enum class Failure { None, Setup, Timeout, Network, Refused, Handshake, Identity, Welcome };
    Failure LastFailure() const { return failure; }
    const std::string &UntrustedPin() const { return untrustedPin; }
    const char *Error() const;
    int Ping() const;

private:
    struct Stream;
    std::unique_ptr<Stream> stream;
    std::string untrustedPin;
    Failure failure{};
};

} // namespace ninslash
