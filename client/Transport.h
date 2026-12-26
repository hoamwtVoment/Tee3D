#pragma once

#include <memory>
#include <string>
#include <string_view>

namespace tee {
class ServerAddress;

// Single-worker, synchronous, length-prefixed TLS stream. A failed I/O
// operation drops the stream; a subsequent Connect starts a fresh one.
class Transport {
public:
    Transport();
    ~Transport();
    Transport(const Transport &)=delete;
    Transport &operator=(const Transport &)=delete;

    bool Connect(const ServerAddress &target);
    bool Send(std::string_view message);
    bool Receive(std::string &message);
    bool StartRealtime(int seat);
    bool SendInput(std::string_view line);
    int Next(std::string &message,int timeoutMs);
    bool Udp() const;
    size_t UdpFrames() const;
    size_t ReceivedBytes() const;
    enum class Failure { None, Setup, Timeout, Network, Refused, Handshake, Identity, Welcome };
    Failure LastFailure() const { return failure; }
    const char *Error() const;
    const std::string &UntrustedPin() const { return untrustedPin; }
    int Ping() const;

private:
    struct Stream;
    std::unique_ptr<Stream> stream;
    Failure failure{};
    std::string untrustedPin;
};

} // namespace tee
