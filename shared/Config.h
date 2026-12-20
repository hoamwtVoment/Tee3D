#pragma once
#include <charconv>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string_view>

namespace tee::cfg {

// One key and one value per line. Config files are data, not command scripts.
template<class Set>
bool Read(const std::filesystem::path &path,Set set,size_t &badLine)
{
    badLine=0;
    std::ifstream input(path,std::ios::binary);
    if(!input) return false;
    std::string line;
    size_t number=0;
    while(std::getline(input,line)) {
        ++number;
        if(number==1 && line.starts_with("\xef\xbb\xbf")) line.erase(0,3);
        if(line.size()>2048 || line.find('\0')!=line.npos || number>1024) {
            badLine=number;
            return false;
        }
        std::istringstream fields(line);
        std::string key,value;
        if(!(fields>>key) || key.starts_with('#')) continue;
        if(!(fields>>std::quoted(value)) || ((fields>>std::ws) && fields.peek()!='#' && !fields.eof()) ||
           !set(key,value)) {
            if(!badLine) badLine=number;
        }
    }
    return !input.bad() && !badLine;
}

template<class T>
bool Number(std::string_view text,T low,T high,T &dest)
{
    T n{};
    const auto last=text.data()+text.size();
    const auto r=std::from_chars(text.data(),last,n);
    if(r.ec!=std::errc{} || r.ptr!=last || !std::isfinite(n) || n<low || n>high) return false;
    dest=n;
    return true;
}

inline bool Flag(std::string_view value,bool &dest)
{
    if(value!="1" && value!="0") return false;
    dest=value=="1";
    return true;
}

inline bool Address(std::string_view value)
{
    if(value.empty() || value.size()>255 || value.find_first_not_of(
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-.:")!=value.npos) return false;
    const auto colon=value.find(':');
    int port;
    return colon==value.npos || (colon!=0 && Number(value.substr(colon+1),1024,65535,port));
}
} // namespace tee::cfg
