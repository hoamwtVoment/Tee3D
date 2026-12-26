#pragma once
#include <initializer_list>
#include <string>
#include <string_view>

namespace tee {
using FormatFn=std::string (*)(std::string_view,std::initializer_list<std::string_view>);
inline int MessageSlot(std::string_view s)
{
    if(s.size()<3 || s[0]!='{' || s[1]<'0' || s[1]>'9' || s[2]!='}') return -1;
    return s[1]-'0';
}

// Arguments are literal, even if a nickname contains a placeholder.
inline std::string Substitute(std::string_view pattern,std::initializer_list<std::string_view> args)
{
    std::string text;
    auto s=pattern;
    while(!s.empty()) {
        const int index=MessageSlot(s);
        if(index>=0 && size_t(index)<args.size()) {
            text.append(args.begin()[index]);
            s.remove_prefix(3);
        } else {
            text+=s.front();
            s.remove_prefix(1);
        }
    }
    return text;
}

} // namespace tee
