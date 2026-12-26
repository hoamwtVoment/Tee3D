#include "ServerAddress.h"
#include "RoomPin.h"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include "UserDirectory.h"
#ifndef _WIN32
#include <unistd.h>
#endif

#define CHECK(condition) do { if(!(condition)) { \
    std::fprintf(stderr,"ServerAddressTests line %d: %s\n",__LINE__,#condition); std::exit(1); \
} } while(false)

int main()
{
    using tee::ServerAddress;
    namespace fs=std::filesystem;
#ifdef _WIN32
    const auto root=fs::temp_directory_path()/("Tee3D-Address-"+std::to_string(GetCurrentProcessId()));
    CHECK(fs::create_directory(root));
    CHECK(SetEnvironmentVariableW(L"LOCALAPPDATA",root.c_str()));
#else
    const auto root=fs::absolute(fs::temp_directory_path())/("Tee3D-Address-"+std::to_string(getpid()));
    CHECK(fs::create_directory(root));
    CHECK(setenv("XDG_CONFIG_HOME","relative",1)==0);
    CHECK(unsetenv("HOME")==0);
    CHECK(tee::UserDir().empty());
    CHECK(setenv("HOME",root.c_str(),1)==0);
    CHECK(tee::UserDir()==root/".config"/"Tee3D");
    CHECK(setenv("XDG_CONFIG_HOME",root.c_str(),1)==0);
    CHECK(tee::UserDir()==root/"Tee3D");
#endif
    CHECK(ServerAddress::Load().Text()=="127.0.0.1:21451");
    const auto local=ServerAddress::Parse(" 127.0.0.1 \t");
    CHECK(local && local->Port()==21451 && local->Text()=="127.0.0.1:21451");
    const auto low=ServerAddress::Parse("192.0.2.1:1");
    CHECK(low && low->Port()==1);
    const auto room=ServerAddress::Parse("192.0.2.1:65535");
    CHECK(room && room->Text()=="192.0.2.1:65535");
    for(auto bad:{"",":21451","0.0.0.0","255.255.255.255","127.1","127.0.0.","1..3.4",
                  "1.2.3.4.5","1.2.3.256","1.02.3.4","localhost","https://192.0.2.1",
                  "127.0.0.1:","127.0.0.1:0","127.0.0.1:65536","127.0.0.1:-1",
                  "127.0.0.1:1:2","127.0.0.1:12a","127.0.0.1\n127.0.0.2"})
        CHECK(!ServerAddress::Parse(bad));
    CHECK(!ServerAddress::Parse(std::string_view("127.0.0.1\0:80",13)));

    room->Save();
    CHECK(ServerAddress::Load().Text()==room->Text());
    const auto dir=root/"Tee3D";
    CHECK(ServerAddress::Master()=="43.248.3.158:21453");
    std::ofstream(dir/"client.cfg")<<"master_server 127.0.0.1:21453\n";
    CHECK(ServerAddress::Master()=="127.0.0.1:21453");
    std::ofstream(dir/"client.cfg")<<"master_server test.example:12345\n";
    CHECK(ServerAddress::Master()=="test.example:12345");
    CHECK(ServerAddress::Load().Text()==room->Text());
    fs::remove(dir/"client.cfg");
    std::ofstream(dir/"server.txt")<<"invalid";
    CHECK(ServerAddress::Load().Text()==local->Text());
    CHECK(room->TrustedPin()==tee::CertificatePin);
    CHECK(fs::create_directory(dir/"trusted"));
    const auto pin=dir/"trusted"/"192.0.2.1_65535.sha256";
    std::ofstream(pin)<<"bad";
    CHECK(room->TrustedPin().empty());
    std::ofstream(pin)<<std::string(64,'B')<<"\n";
    CHECK(room->TrustedPin()==std::string(64,'b'));
    const auto otherPort=ServerAddress::Parse("192.0.2.1:65534");
    const auto otherIp=ServerAddress::Parse("192.0.2.2:65535");
    CHECK(otherPort && otherPort->TrustedPin()==tee::CertificatePin);
    CHECK(otherIp && otherIp->TrustedPin()==tee::CertificatePin);
    CHECK(!room->CanRememberPin() && !room->RememberPin(std::string(64,'c')));
    CHECK(room->TrustedPin()==std::string(64,'b'));
    fs::remove(pin);
    CHECK(room->CanRememberPin());
    CHECK(!room->RememberPin("wrong") && !room->RememberPin(std::string(64,'z')));
    CHECK(room->RememberPin(std::string(64,'a')));
    CHECK(!room->RememberPin(std::string(64,'b')) && room->TrustedPin()==std::string(64,'a'));
    fs::remove(pin);
    fs::remove(dir/"trusted");
    fs::remove(dir/"server.txt");
    fs::remove(dir);
    fs::remove(root);
    std::puts("Address parsing, persistence and per-room pins passed");
}
