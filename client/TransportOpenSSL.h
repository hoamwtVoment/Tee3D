#pragma once

namespace tee {
// Linux implementation of the same pinned, length-prefixed stream as Schannel.
// Only the worker owns the socket. All retries share the operation's deadline.
struct Transport::Stream {
    using Clock=std::chrono::steady_clock;
    static constexpr auto Timeout=std::chrono::seconds(6);
    std::unique_ptr<RealtimeClient> live;
    sockaddr_in address{};
    Failure stage{Failure::Setup};
    std::string peerPin;
    int socket{-1};
    SSL *ssl{};
    Clock::time_point deadline{};

    ~Stream()
    {
        SSL_free(ssl);
        if(socket>=0) close(socket);
    }

    bool Wait(short events)
    {
        pollfd p{socket,events,0};
        for(;;) {
            const auto left=std::chrono::ceil<std::chrono::milliseconds>(deadline-Clock::now());
            if(left.count()<=0) { stage=Failure::Timeout; return false; }
            const int ready=poll(&p,1,int(left.count()));
            if(ready<0 && errno==EINTR) continue;
            if(!ready) stage=Failure::Timeout;
            return ready>0 && (p.revents&events);
        }
    }

    template<class Operation>
    int Retry(Operation operation)
    {
        while(Clock::now()<deadline) {
            ERR_clear_error();
            const int n=operation();
            if(n>0) return n;
            const int error=SSL_get_error(ssl,n);
            if(error!=SSL_ERROR_WANT_READ && error!=SSL_ERROR_WANT_WRITE) return -1;
            if(!Wait(error==SSL_ERROR_WANT_READ ? POLLIN : POLLOUT)) return -1;
        }
        stage=Failure::Timeout;
        return -1;
    }

    bool Open(const ServerAddress &target)
    {
        const auto pin=target.TrustedPin();
        if(pin.size()!=64) { stage=Failure::Identity; return false; }
        address.sin_family=AF_INET;
        address.sin_port=htons(target.Port());
        if(inet_pton(AF_INET,target.Host(),&address.sin_addr)!=1) return false;
        socket=::socket(AF_INET,SOCK_STREAM|SOCK_NONBLOCK|SOCK_CLOEXEC,IPPROTO_TCP);
        const int on=1;
        if(socket<0 || setsockopt(socket,IPPROTO_TCP,TCP_NODELAY,&on,sizeof(on))) return false;
        stage=Failure::Network;
        deadline=Clock::now()+Timeout;
        if(connect(socket,reinterpret_cast<sockaddr*>(&address),sizeof(address))) {
            int error=errno;
            if(error==EINPROGRESS) {
                if(!Wait(POLLOUT)) return false;
                socklen_t length=sizeof(error);
                if(getsockopt(socket,SOL_SOCKET,SO_ERROR,&error,&length)) return false;
            }
            if(error==ECONNREFUSED) stage=Failure::Refused;
            if(error==ETIMEDOUT) stage=Failure::Timeout;
            if(error) return false;
        }
        stage=Failure::Handshake;
        std::unique_ptr<SSL_CTX,decltype(&SSL_CTX_free)> ctx(SSL_CTX_new(TLS_client_method()),SSL_CTX_free);
        if(!ctx || !SSL_CTX_set_min_proto_version(ctx.get(),TLS1_2_VERSION)) return false;
        ssl=SSL_new(ctx.get());
        if(!ssl || !SSL_set_fd(ssl,socket) || Retry([this]{return SSL_connect(ssl);})!=1)
            return false;

        // Rooms use self-signed certificates. Trust only the configured DER fingerprint
        // for this IP and port, before accepting any application data.
        stage=Failure::Identity;
        std::unique_ptr<X509,decltype(&X509_free)> peer(SSL_get_peer_certificate(ssl),X509_free);
        unsigned char digest[EVP_MAX_MD_SIZE]{};
        unsigned size{};
        if(!peer || !X509_digest(peer.get(),EVP_sha256(),digest,&size) || size!=32) return false;
        constexpr char hex[]="0123456789abcdef";
        for(unsigned i=0;i<size;++i) {
            peerPin+=hex[digest[i]>>4];
            peerPin+=hex[digest[i]&15];
        }
        return peerPin==pin;
    }

    bool WriteFrame(std::string_view message)
    {
        deadline=Clock::now()+Timeout;
        const uint32_t length=htonl(uint32_t(message.size()));
        std::string packet(reinterpret_cast<const char*>(&length),sizeof(length));
        packet.append(message);
        const int n=Retry([&]{return SSL_write(ssl,packet.data(),int(packet.size()));});
        OPENSSL_cleanse(packet.data(),packet.size());
        return n==int(packet.size());
    }

    bool ReadAll(char *out,int length)
    {
        while(length>0) {
            const int n=Retry([&]{return SSL_read(ssl,out,length);});
            if(n<=0) return false;
            out+=n;
            length-=n;
        }
        return true;
    }

    bool ReadFrame(std::string &message)
    {
        deadline=Clock::now()+Timeout;
        uint32_t length{};
        if(!ReadAll(reinterpret_cast<char*>(&length),sizeof(length))) return false;
        length=ntohl(length);
        if(!length || length>MaxMessage) return false;
        message.resize(length);
        return ReadAll(message.data(),int(length));
    }
};
} // namespace tee
