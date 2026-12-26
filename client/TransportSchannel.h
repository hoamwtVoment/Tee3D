#pragma once

namespace tee {
namespace {

constexpr ULONGLONG TimeoutMs=6000;

bool Pinned(CtxtHandle &context,std::string_view pin,std::string &peerPin)
{
    PCCERT_CONTEXT cert=nullptr;
    if(QueryContextAttributesW(&context,SECPKG_ATTR_REMOTE_CERT_CONTEXT,&cert)!=SEC_E_OK ||
       !cert) return false;
    BYTE digest[32]{};
    DWORD size=sizeof(digest);
    const bool ok=CryptHashCertificate2(L"SHA256",0,nullptr,cert->pbCertEncoded,
                                       cert->cbCertEncoded,digest,&size)!=FALSE;
    CertFreeCertificateContext(cert);
    constexpr char hex[]="0123456789abcdef";
    if(!ok || size!=sizeof(digest) || pin.size()!=2*sizeof(digest)) return false;
    for(auto byte:digest) {
        peerPin+=hex[byte>>4];
        peerPin+=hex[byte&15];
    }
    return peerPin==pin;
}

} // namespace

struct Transport::Stream {
    std::unique_ptr<RealtimeClient> live;
    sockaddr_in address{};
    Failure stage{Failure::Setup};
    std::string peerPin;
    SOCKET socket=INVALID_SOCKET;
    bool winsock{};
    CredHandle credentials{};
    CtxtHandle context{};
    SecPkgContext_StreamSizes sizes{};
    std::array<char,65536> encrypted{};
    size_t pending{};
    std::string plaintext;
    std::vector<char> record;
    ULONGLONG deadline{};

    Stream()
    {
        SecInvalidateHandle(&credentials);
        SecInvalidateHandle(&context);
    }

    ~Stream()
    {
        live.reset();
        if(SecIsValidHandle(&context)) DeleteSecurityContext(&context);
        if(SecIsValidHandle(&credentials)) FreeCredentialsHandle(&credentials);
        if(socket!=INVALID_SOCKET) closesocket(socket);
        if(winsock) WSACleanup();
    }

    // Use one deadline for all partial operations, not a fresh timeout for
    // each fragment of a handshake or frame.
    bool Wait(bool writing) const
    {
        const auto now=GetTickCount64();
        if(now>=deadline) return false;
        const DWORD ms=DWORD(deadline-now);
        timeval tv{long(ms/1000),long(ms%1000)*1000};
        fd_set ready{},failed{};
        FD_SET(socket,&ready);
        FD_SET(socket,&failed);
        return select(0,writing ? nullptr : &ready,writing ? &ready : nullptr,&failed,&tv)>0 &&
               FD_ISSET(socket,&ready) && !FD_ISSET(socket,&failed);
    }

    bool Open(const ServerAddress &target)
    {
        const auto pin=target.TrustedPin();
        if(pin.empty()) { stage=Failure::Identity; return false; }
        WSADATA info{};
        if(WSAStartup(MAKEWORD(2,2),&info)!=0) return false;
        winsock=true;
        deadline=GetTickCount64()+TimeoutMs;
        sockaddr_in addr{};
        addr.sin_family=AF_INET;
        addr.sin_port=htons(static_cast<u_short>(target.Port()));
        if(InetPtonA(AF_INET,target.Host(),&addr.sin_addr)!=1) return false;
        socket=::socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
        u_long nonblocking=1;
        const BOOL on=TRUE;
        if(socket==INVALID_SOCKET || ioctlsocket(socket,FIONBIO,&nonblocking)!=0 ||
           setsockopt(socket,IPPROTO_TCP,TCP_NODELAY,reinterpret_cast<const char*>(&on),sizeof(on))!=0)
            return false;
        address=addr;
        stage=Failure::Network;
        if(connect(socket,reinterpret_cast<const sockaddr*>(&addr),sizeof(addr))!=0) {
            if(WSAGetLastError()!=WSAEWOULDBLOCK) return false;
            const bool ready=Wait(true);
            int error=0,len=sizeof(error);
            if(getsockopt(socket,SOL_SOCKET,SO_ERROR,reinterpret_cast<char*>(&error),&len)!=0) return false;
            if(error==WSAECONNREFUSED) stage=Failure::Refused;
            else if(error==WSAETIMEDOUT || (!ready && GetTickCount64()>=deadline)) stage=Failure::Timeout;
            if(!ready || error!=0) return false;
        }
        stage=Failure::Handshake;
        return Handshake(target.Host(),pin);
    }

    bool WriteAll(const char *bytes,size_t size)
    {
        while(size) {
            if(GetTickCount64()>=deadline) return false;
            const int n=send(socket,bytes,int(size),0);
            if(n==SOCKET_ERROR && WSAGetLastError()==WSAEWOULDBLOCK && Wait(true)) continue;
            if(n<=0) return false;
            bytes+=n;
            size-=n;
        }
        return true;
    }

    bool ReadMore()
    {
        while(pending<encrypted.size() && GetTickCount64()<deadline) {
            const int n=recv(socket,encrypted.data()+pending,int(encrypted.size()-pending),0);
            if(n==SOCKET_ERROR && WSAGetLastError()==WSAEWOULDBLOCK && Wait(false)) continue;
            if(n<=0) return false;
            pending+=n;
            return true;
        }
        return false;
    }

    // Schannel consumes a prefix in place. Bytes marked EXTRA may be a
    // second record, even application data arriving with the last handshake.
    void KeepExtra(size_t extra)
    {
        if(extra) std::memmove(encrypted.data(),encrypted.data()+pending-extra,extra);
        pending=extra;
    }

    bool Handshake(const char *ip,std::string_view pin)
    {
        SCHANNEL_CRED auth{};
        auth.dwVersion=SCHANNEL_CRED_VERSION;
        auth.grbitEnabledProtocols=SP_PROT_TLS1_2_CLIENT;
        auth.dwFlags=SCH_CRED_MANUAL_CRED_VALIDATION|SCH_CRED_NO_DEFAULT_CREDS|SCH_USE_STRONG_CRYPTO;
        TimeStamp expiry{};
        if(AcquireCredentialsHandleA(nullptr,const_cast<char*>(UNISP_NAME_A),SECPKG_CRED_OUTBOUND,
                                     nullptr,&auth,nullptr,nullptr,&credentials,&expiry)!=SEC_E_OK)
            return false;
        constexpr ULONG flags=ISC_REQ_CONFIDENTIALITY|ISC_REQ_STREAM|ISC_REQ_REPLAY_DETECT|
                              ISC_REQ_SEQUENCE_DETECT|ISC_REQ_ALLOCATE_MEMORY|ISC_REQ_MANUAL_CRED_VALIDATION;
        bool first=true;
        while(GetTickCount64()<deadline) {
            if(!first && !pending && !ReadMore()) return false;
            SecBuffer in[2]={{ULONG(pending),SECBUFFER_TOKEN,encrypted.data()},{}};
            SecBuffer out{0,SECBUFFER_TOKEN,nullptr};
            SecBufferDesc input{SECBUFFER_VERSION,2,in},output{SECBUFFER_VERSION,1,&out};
            ULONG attributes{};
            const auto result=InitializeSecurityContextA(&credentials,first ? nullptr : &context,
                const_cast<char*>(ip),flags,0,SECURITY_NATIVE_DREP,first ? nullptr : &input,
                0,&context,&output,&attributes,&expiry);
            if(out.pvBuffer) {
                const bool sent=WriteAll(static_cast<const char*>(out.pvBuffer),out.cbBuffer);
                FreeContextBuffer(out.pvBuffer);
                if(!sent) return false;
            }
            if(result==SEC_E_INCOMPLETE_MESSAGE && !first) {
                if(!ReadMore()) return false;
                continue;
            }
            if(result!=SEC_E_OK && result!=SEC_I_CONTINUE_NEEDED) return false;
            first=false;
            KeepExtra(in[1].BufferType==SECBUFFER_EXTRA ? in[1].cbBuffer : 0);
            if(result==SEC_E_OK) {
                if(!(attributes&ISC_RET_CONFIDENTIALITY) || !Pinned(context,pin,peerPin)) {
                    stage=Failure::Identity;
                    return false;
                }
                if(QueryContextAttributesW(&context,SECPKG_ATTR_STREAM_SIZES,&sizes)!=SEC_E_OK ||
                   sizes.cbMaximumMessage<4) return false;
                record.resize(size_t(sizes.cbHeader)+sizes.cbMaximumMessage+sizes.cbTrailer);
                return true;
            }
        }
        return false;
    }

    bool WriteFrame(std::string_view message)
    {
        deadline=GetTickCount64()+TimeoutMs;
        const auto length=htonl(ULONG(message.size()));
        ULONG prefix=sizeof(length);
        while(!message.empty()) {
            const ULONG count=std::min(ULONG(message.size()),sizes.cbMaximumMessage-prefix);
            char *payload=record.data()+sizes.cbHeader;
            if(prefix) std::memcpy(payload,&length,prefix);
            std::memcpy(payload+prefix,message.data(),count);
            SecBuffer buffers[4]={
                {sizes.cbHeader,SECBUFFER_STREAM_HEADER,record.data()},
                {prefix+count,SECBUFFER_DATA,payload},
                {sizes.cbTrailer,SECBUFFER_STREAM_TRAILER,payload+prefix+count},{}
            };
            SecBufferDesc desc{SECBUFFER_VERSION,4,buffers};
            if(EncryptMessage(&context,0,&desc,0)!=SEC_E_OK) return false;
            const size_t size=buffers[0].cbBuffer+buffers[1].cbBuffer+buffers[2].cbBuffer;
            if(!WriteAll(record.data(),size)) return false;
            prefix=0;
            message.remove_prefix(count);
        }
        return true;
    }

    bool Fill(size_t size)
    {
        while(plaintext.size()<size) {
            if(!pending && !ReadMore()) return false;
            SecBuffer buffers[4]={{ULONG(pending),SECBUFFER_DATA,encrypted.data()},{},{},{}};
            SecBufferDesc desc{SECBUFFER_VERSION,4,buffers};
            const auto result=DecryptMessage(&context,&desc,0,nullptr);
            if(result==SEC_E_INCOMPLETE_MESSAGE) {
                if(!ReadMore()) return false;
                continue;
            }
            // A close alert, bad record or renegotiation terminates this session.
            if(result!=SEC_E_OK) return false;
            size_t extra=0;
            for(const auto &b:buffers) {
                if(b.BufferType==SECBUFFER_DATA && b.cbBuffer)
                    plaintext.append(static_cast<const char*>(b.pvBuffer),b.cbBuffer);
                if(b.BufferType==SECBUFFER_EXTRA) extra=b.cbBuffer;
            }
            if(extra>=pending) return false;
            KeepExtra(extra);
        }
        return true;
    }

    bool ReadFrame(std::string &message)
    {
        deadline=GetTickCount64()+TimeoutMs;
        ULONG length{};
        if(!Fill(sizeof(length))) return false;
        std::memcpy(&length,plaintext.data(),sizeof(length));
        length=ntohl(length);
        if(!length || length>MaxMessage || !Fill(sizeof(length)+length)) return false;
        message.assign(plaintext.data()+sizeof(length),length);
        plaintext.erase(0,sizeof(length)+length);
        return true;
    }
};
} // namespace tee
