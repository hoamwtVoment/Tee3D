#include "ServerAddress.h"
#include "Config.h"
#include "Directory.h"
#include "RoomPin.h"
#include <charconv>
#include <filesystem>
#include <fstream>
#include <cstdio>
#include "UserDirectory.h"

namespace tee {
namespace {
namespace fs=std::filesystem;

std::string_view Trim(std::string_view text)
{
    constexpr auto space=" \t\r\n";
    const auto start=text.find_first_not_of(space);
    if(start==text.npos) return {};
    return text.substr(start,text.find_last_not_of(space)-start+1);
}

std::string ReadValue(const fs::path &file)
{
    std::ifstream input(file,std::ios::binary);
    char data[128];
    input.read(data,sizeof(data));
    if(!input.eof() || input.bad()) return {};
    std::string_view value(data,size_t(input.gcount()));
    if(value.starts_with("\xef\xbb\xbf")) value.remove_prefix(3);
    return std::string(Trim(value));
}

bool Decimal(std::string_view text,unsigned max,unsigned &out)
{
    if(text.empty() || (text.size()>1 && text.front()=='0')) return false;
    const char *end=text.data()+text.size();
    const auto result=std::from_chars(text.data(),end,out);
    return result.ec==std::errc{} && result.ptr==end && out<=max;
}
} // namespace

std::optional<ServerAddress> ServerAddress::Parse(std::string_view text)
{
    text=Trim(text);
    if(text.empty() || text.size()>21) return {};
    ServerAddress result;
    const auto separator=text.find(':');
    if(separator!=text.npos) {
        if(!Decimal(text.substr(separator+1),65535,result.port) || !result.port) return {};
        text=text.substr(0,separator);
    }
    result.host=text;
    for(int i=0;i<4;++i) {
        const auto dot=text.find('.');
        if((dot==text.npos)!=(i==3)) return {};
        unsigned octet;
        if(!Decimal(text.substr(0,dot),255,octet)) return {};
        if(i==0 && (!octet || octet>=224)) return {};
        if(dot!=text.npos) text.remove_prefix(dot+1);
    }
    return result;
}

ServerAddress ServerAddress::Load(History history)
{
    const auto dir=UserDir();
    if(dir.empty()) return {};
    return Parse(ReadValue(dir/(history==History::Classic ? "server.txt" : "ninslash-server.txt"))).value_or(ServerAddress{});
}

std::string ServerAddress::Master()
{
    const auto dir=UserDir();
    std::string target=directory::DefaultMaster;
    size_t error;
    if(!dir.empty()) cfg::Read(dir/L"client.cfg",[&](auto &key,auto &value){
        if(key=="master_server" && cfg::Address(value)) target=value;
        return true;
    },error);
    return target;
}

void ServerAddress::Save(History history) const
{
    const auto dir=UserDir();
    if(dir.empty()) return;
    std::error_code ec;
    fs::create_directories(dir,ec);
    if(!ec) std::ofstream(dir/(history==History::Classic ? "server.txt" : "ninslash-server.txt"))<<Text()<<'\n';
}

bool ServerAddress::CanRememberPin() const
{
    const auto dir=UserDir();
    if(dir.empty()) return false;
    std::error_code error;
    const auto file=dir/"trusted"/(host+"_"+std::to_string(port)+".sha256");
    return !fs::exists(file,error) && !error;
}

bool ServerAddress::RememberPin(std::string_view digest) const
{
    if(digest.size()!=64 || digest.find_first_not_of("0123456789abcdef")!=digest.npos ||
       !CanRememberPin()) return false;
    const auto folder=UserDir()/"trusted";
    std::error_code error;
    fs::create_directories(folder,error);
    if(error) return false;
    const auto path=folder/(host+"_"+std::to_string(port)+".sha256");
    // Never replace a saved fingerprint, even if another client just accepted it.
#ifdef _WIN32
    std::FILE *file=nullptr;
    if(_wfopen_s(&file,path.c_str(),L"wbx")!=0) return false;
#else
    auto *file=std::fopen(path.c_str(),"wbx");
#endif
    if(!file) return false;
    const bool ok=std::fwrite(digest.data(),1,digest.size(),file)==digest.size();
    return std::fclose(file)==0 && ok;
}

std::string ServerAddress::TrustedPin() const
{
    // A self-hosted room may use its own certificate, but never silently
    // learn a new pin from a connection or use it on a different port.
    const auto dir=UserDir();
    if(dir.empty()) return CertificatePin;
    const auto file=dir/L"trusted"/(host+"_"+std::to_string(port)+".sha256");
    std::error_code ec;
    if(!fs::exists(file,ec) && !ec) return CertificatePin;
    auto pin=ReadValue(file);
    if(pin.size()!=64 || pin.find_first_not_of("0123456789ABCDEFabcdef")!=pin.npos) return {};
    for(char &c:pin) if(c>='A' && c<='F') c=char(c-'A'+'a');
    return pin;
}
} // namespace tee
