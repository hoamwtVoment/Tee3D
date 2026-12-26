#include "RoomIdentity.h"
#include <openssl/pem.h>
#include <openssl/rand.h>
#include <openssl/rsa.h>
#include <openssl/sha.h>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <sddl.h>
#include <io.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace tee {
namespace {
std::string Hex(const unsigned char *data,size_t count)
{
    constexpr char digits[]="0123456789abcdef";
    std::string result(count*2,'0');
    for(size_t i=0;i<count;++i) {
        result[2*i]=digits[data[i]>>4];
        result[2*i+1]=digits[data[i]&15];
    }
    return result;
}

// Exclusive creation also protects an existing room from simultaneous launches.
bool WriteNew(const char *name,const char *bytes,size_t size)
{
#ifdef _WIN32
    PSECURITY_DESCRIPTOR descriptor{};
    if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(
           L"D:P(A;;FA;;;OW)(A;;FA;;;SY)",SDDL_REVISION_1,&descriptor,nullptr)) return false;
    SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES),descriptor,FALSE};
    HANDLE file=CreateFileA(name,GENERIC_WRITE,0,&security,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    LocalFree(descriptor);
    if(file==INVALID_HANDLE_VALUE) return false;
    DWORD written{};
    const bool ok=WriteFile(file,bytes,DWORD(size),&written,nullptr) && written==size;
    return CloseHandle(file) && ok;
#else
    // Initialization runs before starting any worker threads.
    const auto mask=umask(0077);
    auto *file=std::fopen(name,"wbx");
    umask(mask);
    if(!file) return false;
    const bool ok=std::fwrite(bytes,1,size,file)==size;
    return std::fclose(file)==0 && ok;
#endif
}

bool CreateCertificate()
{
    std::unique_ptr<EVP_PKEY_CTX,decltype(&EVP_PKEY_CTX_free)> generator(
        EVP_PKEY_CTX_new_id(EVP_PKEY_RSA,nullptr),EVP_PKEY_CTX_free);
    EVP_PKEY *raw=nullptr;
    if(!generator || EVP_PKEY_keygen_init(generator.get())<=0 ||
       EVP_PKEY_CTX_set_rsa_keygen_bits(generator.get(),2048)<=0 ||
       EVP_PKEY_keygen(generator.get(),&raw)<=0) return false;
    std::unique_ptr<EVP_PKEY,decltype(&EVP_PKEY_free)> key(raw,EVP_PKEY_free);
    std::unique_ptr<X509,decltype(&X509_free)> cert(X509_new(),X509_free);
    auto *x=cert.get();
    if(!x || !X509_set_version(x,2) || !ASN1_INTEGER_set(X509_get_serialNumber(x),1) ||
       !X509_gmtime_adj(X509_getm_notBefore(x),-300) ||
       !X509_gmtime_adj(X509_getm_notAfter(x),10L*365*86400) ||
       !X509_set_pubkey(x,key.get())) return false;
    X509_NAME *name=X509_get_subject_name(x);
    if(!name || !X509_NAME_add_entry_by_txt(name,"CN",MBSTRING_ASC,
            reinterpret_cast<const unsigned char *>("Tee3D Room"),-1,-1,0) ||
       !X509_set_issuer_name(x,name) || X509_sign(x,key.get(),EVP_sha256())<=0) return false;
    std::unique_ptr<BIO,decltype(&BIO_free)> pem(BIO_new(BIO_s_mem()),BIO_free);
    if(!pem || !PEM_write_bio_X509(pem.get(),x) ||
       !PEM_write_bio_PrivateKey(pem.get(),key.get(),nullptr,nullptr,0,nullptr,nullptr)) return false;
    char *bytes=nullptr;
    const auto count=BIO_get_mem_data(pem.get(),&bytes);
    if(count<=0) return false;
    const bool ok=WriteNew("room.pem",bytes,size_t(count));
    OPENSSL_cleanse(bytes,size_t(count));
    return ok;
}

bool CreateVerifier()
{
    unsigned char random[16],digest[SHA256_DIGEST_LENGTH];
    if(RAND_bytes(random,sizeof(random))!=1) return false;
    auto password=Hex(random,sizeof(random));
    OPENSSL_cleanse(random,sizeof(random));
    const bool hashed=SHA256(reinterpret_cast<const unsigned char *>(password.data()),
                             password.size(),digest)!=nullptr;
    const bool saved=hashed && WriteNew("rcon.sha256",Hex(digest,sizeof(digest)).c_str(),64);
#ifdef _WIN32
    const bool terminal=_isatty(_fileno(stdout))!=0;
#else
    const bool terminal=isatty(fileno(stdout))!=0;
#endif
    if(saved && terminal) {
        std::printf("RCON password (shown once, save it now): %s\n",password.c_str());
        std::fflush(stdout);
    } else if(saved) {
        std::fputs("RCON password not printed to redirected output. To reset, stop the room, move "
                   "rcon.sha256 aside and restart in a terminal.\n",stderr);
    }
    OPENSSL_cleanse(password.data(),password.size());
    return saved;
}
}

bool PrepareRoomIdentity(SSL_CTX *context,std::string &verifier,std::string &fingerprint)
{
    namespace fs=std::filesystem;
    std::error_code ec;
    const bool cert=fs::exists("room.pem",ec);
    if(ec) return false;
    const bool admin=fs::exists("rcon.sha256",ec);
    if(ec || !context) return false;
    if(!cert && (admin || !CreateCertificate())) {
        std::fputs("Cannot create room.pem. Check directory permissions or restore the original "
                   "room.pem if rcon.sha256 already exists.\n",stderr);
        return false;
    }
    if(SSL_CTX_use_certificate_chain_file(context,"room.pem")!=1 ||
       SSL_CTX_use_PrivateKey_file(context,"room.pem",SSL_FILETYPE_PEM)!=1 ||
       SSL_CTX_check_private_key(context)!=1) {
        std::fputs("Invalid room.pem: expected a certificate and its matching private key.\n",stderr);
        return false;
    }
    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned count=0;
    if(!X509_digest(SSL_CTX_get0_certificate(context),EVP_sha256(),digest,&count) || count!=32)
        return false;
    fingerprint=Hex(digest,count);
    if(!admin && !CreateVerifier()) {
        std::fputs("Cannot create rcon.sha256 in the room working directory.\n",stderr);
        return false;
    }
    std::ifstream file("rcon.sha256");
    std::string extra;
    if(!(file>>verifier) || verifier.size()!=64 ||
       verifier.find_first_not_of("0123456789abcdefABCDEF")!=std::string::npos || (file>>extra)) {
        std::fputs("Invalid rcon.sha256: expected one SHA-256 digest (64 hex digits).\n",stderr);
        return false;
    }
    for(char &c:verifier) if(c>='A' && c<='F') c=char(c-'A'+'a');
    return true;
}
} // namespace tee
