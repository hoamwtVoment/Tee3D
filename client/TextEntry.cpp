#include "TextEntry.h"
#include "PlayerText.h"
#include <algorithm>
#ifndef _WIN32
#include <SDL.h>
#endif

namespace tee {
namespace {

constexpr size_t Limit=playertext::MaxChat; // Server limit in UTF-8 bytes, not characters.

void Append(std::string &to,std::string_view text)
{
#ifdef _WIN32
    if(text.empty() || !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),int(text.size()),nullptr,0))
        return;
#endif
    // Keep complete code points, even when an IME commits a whole phrase.
    while(!text.empty()) {
        const auto c=static_cast<unsigned char>(text.front());
        const size_t n=c<128 ? 1 : c<0xe0 ? 2 : c<0xf0 ? 3 : 4;
        if(n>text.size() || (c>=128 && c<0xc2) || c>0xf4) return;
        for(size_t j=1;j<n;++j) if((text[j]&0xc0)!=0x80) return;
        if(n>=3) {
            const auto second=static_cast<unsigned char>(text[1]);
            if((c==0xe0 && second<0xa0) || (c==0xed && second>=0xa0) ||
               (c==0xf0 && second<0x90) || (c==0xf4 && second>=0x90)) return;
        }
        if(c<32 || c==127 || (c==0xc2 && static_cast<unsigned char>(text[1])<0xa0) ||
           text.starts_with("\u2028") || text.starts_with("\u2029") || to.size()+n>Limit)
            break;
        to.append(text.substr(0,n));
        text.remove_prefix(n);
    }
}

void Paste(NativeWindow window,std::string &draft)
{
#ifdef _WIN32
    if(!window || !OpenClipboard(window)) return;
    if(HANDLE data=GetClipboardData(CF_UNICODETEXT)) {
        const size_t capacity=std::min(Limit,GlobalSize(data)/sizeof(wchar_t));
        if(auto *chars=static_cast<const wchar_t*>(GlobalLock(data))) {
            size_t n=0;
            while(n<capacity && chars[n]>=32) ++n;
            if(n && chars[n-1]>=0xd800 && chars[n-1]<=0xdbff) --n;
            char bytes[Limit*3];
            const int used=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,chars,int(n),bytes,
                                               int(sizeof(bytes)),nullptr,nullptr);
            if(used>0) Append(draft,{bytes,size_t(used)});
            GlobalUnlock(data);
        }
    }
    CloseClipboard();
#else
    if(!window) return;
    if(auto *text=SDL_GetClipboardText()) {
        Append(draft,text);
        SDL_free(text);
    }
#endif
}

} // namespace

void EditLine(NativeWindow window,const InputFrame &frame,std::string &draft)
{
    const auto &keys=frame.keysPressed;
    if(frame.keysDown[VK_CONTROL] && keys['V']) Paste(window,draft);
    else Append(draft,frame.text);
    if(keys[VK_BACK] && !draft.empty()) {
        size_t i=draft.size()-1;
        while(i && (draft[i]&0xc0)==0x80) --i;
        draft.resize(i);
    }
}
} // namespace tee
