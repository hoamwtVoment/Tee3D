#pragma once
#include <optional>
#include <string>
#include <string_view>

namespace tee {

// Only validated numeric IPv4 addresses reach the socket and pin lookup.
class ServerAddress {
public:
    static constexpr unsigned DefaultPort=21451;
    static std::optional<ServerAddress> Parse(std::string_view text);
    enum class History { Classic, Ninslash };
    static ServerAddress Load(History history=History::Classic);
    static std::string Master();
    void Save(History history=History::Classic) const;
    std::string TrustedPin() const;
    bool CanRememberPin() const;
    bool RememberPin(std::string_view digest) const;
    std::string Text() const { return host+":"+std::to_string(port); }
    const char *Host() const { return host.c_str(); }
    unsigned Port() const { return port; }

private:
    std::string host="127.0.0.1";
    unsigned port=DefaultPort;
};

} // namespace tee
