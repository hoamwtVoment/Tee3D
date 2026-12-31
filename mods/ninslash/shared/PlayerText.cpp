#include "PlayerText.h"
#include <charconv>
#include <cstdint>

namespace ninslash::playertext {
namespace {
bool Read(std::string_view &text,uint32_t &cp)
{
    const auto c=static_cast<unsigned char>(text.front());
    text.remove_prefix(1);
    if(c<128) { cp=c; return c>=32 && c!=127; }
    if(c<0xc2 || c>0xf4) return false;
    int left=c<0xe0 ? 1 : c<0xf0 ? 2 : 3;
    const uint32_t minimum=left==1 ? 0x80 : left==2 ? 0x800 : 0x10000;
    cp=c&(0x3fu>>left);
    while(left--) {
        if(text.empty() || (text.front()&0xc0)!=0x80) return false;
        cp=(cp<<6)|(text.front()&63);
        text.remove_prefix(1);
    }
    return cp>=minimum && cp>0x9f && cp<=0x10ffff && !(cp>=0xd800 && cp<=0xdfff)
        && cp!=0x2028 && cp!=0x2029;
}
}

std::string Encode(std::string_view text)
{
    constexpr char digits[]="0123456789abcdef";
    std::string hex;
    hex.reserve(text.size()*2);
    for(unsigned char c:text) {
        hex+=digits[c>>4];
        hex+=digits[c&15];
    }
    return hex;
}

std::string Decode(std::string_view hex,size_t limit)
{
    if(hex.empty() || hex.size()>limit*2 || hex.size()%2) return {};
    std::string bytes;
    bytes.reserve(hex.size()/2);
    for(size_t i=0;i<hex.size();i+=2) {
        unsigned value{};
        const char *p=hex.data()+i;
        const auto parsed=std::from_chars(p,p+2,value,16);
        if(parsed.ec!=std::errc{} || parsed.ptr!=p+2) return {};
        bytes+=char(value);
    }
    std::string_view remaining(bytes);
    uint32_t cp;
    while(!remaining.empty()) if(!Read(remaining,cp)) return {};
    return bytes;
}

size_t Letters(std::string_view text)
{
    size_t count=0;
    for(unsigned char c:text) if((c&0xc0)!=0x80) ++count;
    return count;
}

std::string Name(std::string_view text)
{
    std::string name;
    size_t letters=0,last=0;
    while(!text.empty() && letters<MaxLetters) {
        const auto before=text;
        uint32_t cp;
        if(!Read(text,cp)) return {};
        if(cp==0xfeff || cp==0xad || (cp>=0x200b && cp<=0x200f) ||
           (cp>=0x202a && cp<=0x202e) || (cp>=0x2060 && cp<=0x206f)) continue;
        const bool space=cp==32 || cp==0xa0 || cp==0x3000 || (cp>=0x2000 && cp<=0x200a);
        if(!letters && space) continue;
        const size_t bytes=before.size()-text.size();
        if(name.size()+bytes>MaxBytes) break;
        name.append(before.substr(0,bytes));
        if(!space) last=name.size();
        ++letters;
    }
    name.resize(last);
    return name;
}
} // namespace ninslash::playertext
