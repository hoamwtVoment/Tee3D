#include "Realtime.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#else
#include <openssl/evp.h>
#endif

namespace ninslash::wire {
namespace {
using Byte=unsigned char;
bool Crypt(bool encrypt,Byte *key,Byte *nonce,Byte *tag,Byte *in,int length,Byte *out)
{
#ifdef _WIN32
    BCRYPT_KEY_HANDLE handle{};
    if(BCryptGenerateSymmetricKey(BCRYPT_AES_GCM_ALG_HANDLE,&handle,nullptr,0,key,Datagram::KeyBytes,0)!=0)
        return false;
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO auth;
    BCRYPT_INIT_AUTH_MODE_INFO(auth);
    auth.pbNonce=nonce;
    auth.cbNonce=Datagram::Header;
    auth.pbTag=tag;
    auth.cbTag=Datagram::Tag;
    ULONG count=0;
    const auto call=encrypt ? BCryptEncrypt : BCryptDecrypt;
    const auto status=call(handle,in,length,&auth,nullptr,0,out,length,&count,0);
    BCryptDestroyKey(handle);
    return status==0 && count==ULONG(length);
#else
    auto *ctx=EVP_CIPHER_CTX_new();
    if(!ctx) return false;
    int size=0,extra=0;
    const bool ok=EVP_CipherInit_ex(ctx,EVP_aes_256_gcm(),nullptr,key,nonce,encrypt)==1 &&
        EVP_CipherUpdate(ctx,out,&size,in,length)==1 &&
        (encrypt || EVP_CIPHER_CTX_ctrl(ctx,EVP_CTRL_GCM_SET_TAG,Datagram::Tag,tag)==1) &&
        EVP_CipherFinal_ex(ctx,out+size,&extra)==1 && size+extra==length &&
        (!encrypt || EVP_CIPHER_CTX_ctrl(ctx,EVP_CTRL_GCM_GET_TAG,Datagram::Tag,tag)==1);
    EVP_CIPHER_CTX_free(ctx);
    return ok;
#endif
}
}

bool Datagram::Seal(int seat,bool server,std::string_view text,std::string &packet)
{
    if(text.empty() || text.size()>Limit-Header-Tag || sent==UINT64_MAX) return false;
    packet.assign(Header+Tag+text.size(),0);
    auto *p=reinterpret_cast<Byte*>(packet.data());
    p[0]=Byte(seat);
    p[1]=Byte(server);
    ++sent;
    std::memcpy(p+4,&sent,8);
    return Crypt(true,key.data(),p,p+Header,reinterpret_cast<Byte*>(const_cast<char*>(text.data())),
                 int(text.size()),p+Header+Tag);
}

bool Datagram::Open(int seat,bool server,std::string_view packet,std::string &text)
{
    if(packet.size()<=Header+Tag || packet.size()>Limit) return false;
    auto *p=reinterpret_cast<Byte*>(const_cast<char*>(packet.data()));
    if(p[0]!=seat || p[1]!=Byte(!server) || p[2] || p[3]) return false;
    uint64_t n=0;
    std::memcpy(&n,p+4,8);
    if(n<=received) return false;
    std::string result(packet.size()-Header-Tag,0);
    if(!Crypt(false,key.data(),p,p+Header,p+Header+Tag,int(result.size()),
              reinterpret_cast<Byte*>(result.data()))) return false;
    received=n;
    text=std::move(result);
    return true;
}
} // namespace ninslash::wire
