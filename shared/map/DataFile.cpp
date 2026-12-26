#include "DataFile.h"
#include <bit>
#include <cstring>
#include <utility>

namespace tee::datafile {
uint32_t Word(std::string_view bytes,size_t offset)
{
    static_assert(std::endian::native==std::endian::little);
    uint32_t value;
    std::memcpy(&value,bytes.data()+offset,4);
    return value;
}

// Tee3D uses the item-only subset. Validate the complete type directory,
// offset table and sizes before handing any views to a layer decoder.
std::string Index(std::string_view file,std::vector<Item> &items)
{
    if(file.size()<36 || file.size()>65536 || !file.starts_with("DATA") ||
       Word(file,4)!=4 || Word(file,8)!=file.size()-16 || Word(file,12)!=file.size()-16 ||
       Word(file,24)!=0 || Word(file,32)!=0) return "invalid DATA v4 header";
    const auto types=Word(file,16),count=Word(file,20),size=Word(file,28);
    if(!types || types>count || count>512 || size%4) return "invalid DATA counts";
    const size_t offsets=36+12*types,begin=offsets+4*count;
    if(begin>file.size() || size!=file.size()-begin) return "invalid DATA directory size";

    std::vector<Item> index;
    index.reserve(count);
    uint32_t lastType=0;
    size_t cursor=0;
    for(uint32_t i=0;i<types;++i) {
        const size_t base=36+12*i;
        const auto type=Word(file,base),start=Word(file,base+4),n=Word(file,base+8);
        if(type>65535 || (i && type<=lastType) || start!=index.size() || !n || n>count-start)
            return "invalid DATA type range";
        lastType=type;
        uint32_t lastId=0;
        for(uint32_t j=0;j<n;++j) {
            if(Word(file,offsets+4*index.size())!=cursor || size-cursor<8)
                return "invalid DATA item offset";
            const auto key=Word(file,begin+cursor),length=Word(file,begin+cursor+4);
            const auto id=key&65535;
            if((key>>16)!=type || (j && id<=lastId) || length%4 || length>size-cursor-8)
                return "invalid DATA item key or length";
            index.push_back({type,id,file.substr(begin+cursor+8,length)});
            cursor+=8+length;
            lastId=id;
        }
    }
    if(cursor!=size || index.size()!=count) return "incomplete DATA directory";
    items=std::move(index);
    return {};
}
} // namespace tee::datafile
