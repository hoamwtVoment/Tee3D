#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace ninslash {
// IDs are stable across clients. Append new options, never reorder them.
enum Part { Head, Topper, Eyes, Mask, Body, Hands, Feet, PartCount };
inline constexpr int PartSizes[]={6,15,20,6,6,4,3};
struct Outfit {
    bool tee{};
    std::array<int,PartCount> part{};
    std::array<uint32_t,PartCount> rgb{0xf3be98,0x282232,0x211c29,0xcd3948,0x717e91,0xf3be98,0x555a69};
    bool operator==(const Outfit &) const = default;

    static Outfit Robo() {
        return {false,{5,1,12,0,3,3,2},{0xabb4bd,0x293949,0x35ffc0,0x465367,0x465367,0xa9b4be,0x708295}};
    }
    static Outfit Tee() { return {true}; }

    // One fixed-length hexadecimal token. No filenames or arbitrary text.
    std::string Encode() const {
        std::string result(1,tee ? '1' : '0');
        for(int i=0;i<PartCount;i++) {
            const uint32_t value=(uint32_t(part[i])<<24)|rgb[i];
            for(int shift=28;shift>=0;shift-=4)
                result+="0123456789abcdef"[(value>>shift)&15];
        }
        return result;
    }
    static bool Decode(std::string_view text,Outfit &out) {
        if(text.size()!=1+8*PartCount || (text[0]!='0' && text[0]!='1')) return false;
        Outfit value;
        value.tee=text[0]=='1';
        text.remove_prefix(1);
        for(int i=0;i<PartCount;i++) {
            uint32_t bits=0;
            for(char c:text.substr(0,8)) {
                if(c>='0' && c<='9') bits=bits*16+c-'0';
                else if(c>='a' && c<='f') bits=bits*16+c-'a'+10;
                else return false;
            }
            text.remove_prefix(8);
            value.part[i]=int(bits>>24);
            if(value.part[i]>=PartSizes[i]) return false;
            value.rgb[i]=bits&0xffffff;
        }
        out=value;
        return true;
    }
};
} // namespace ninslash
