#include "Tuning.h"
#include <charconv>

namespace ninslash::tuning {
namespace {
std::string Decimal(float n)
{
    char buffer[32];
    auto result=std::to_chars(buffer,buffer+sizeof(buffer),n);
    return {buffer,result.ptr};
}
}

const Parameter *Find(std::string_view name)
{
    for(const auto &p:Parameters) if(p.name==name) return &p;
    return nullptr;
}

std::string Describe(const Parameter &p,const Rules &rules)
{
    return std::string(p.name)+" = "+Decimal(rules.*p.field)+"   (default "+
        Decimal(Rules{}.*p.field)+", "+Decimal(p.low)+".."+Decimal(p.high)+")";
}

bool Edit(Rules &rules,std::string_view name,std::string_view value,std::string &result)
{
    const auto *p=Find(name);
    if(!p) { result="Unknown tune. Type tune_dump."; return false; }
    float n{};
    const auto end=value.data()+value.size();
    const auto parsed=std::from_chars(value.data(),end,n);
    if(parsed.ec!=std::errc{} || parsed.ptr!=end || !p->Valid(n)) {
        result="Invalid value. "+Describe(*p,rules);
        return false;
    }
    rules.*p->field=n;
    result=Describe(*p,rules);
    return true;
}
} // namespace ninslash::tuning
