#include "Chat.h"
#include "Localization.h"
#include "Game.h"

#include "PlayerText.h"
#include "TextEntry.h"

namespace tee {
namespace {

// Line breaks must not split a UTF-8 character. Always consume one glyph
// even in a very narrow window, so resizing cannot stall the client.
std::vector<std::string_view> Wrap(Renderer &r,std::string_view text,float width,float font)
{
    std::vector<std::string_view> lines;
    size_t start=0;
    float used=0;
    for(size_t i=0;i<text.size();) {
        size_t next=i+1;
        while(next<text.size() && (text[next]&0xc0)==0x80) ++next;
        const float advance=r.MeasureText(text.substr(i,next-i),font);
        if(i!=start && used+advance>width) {
            // Prefer the previous space over splitting an English word.
            // Keep hard wrapping for Chinese text and long unbroken names.
            auto split=i;
            if(static_cast<unsigned char>(text[i])<128 && text[i]!=' ') {
                const auto space=text.rfind(' ',i-1);
                if(space!=text.npos && space>=start && space-start>=(i-start)/2)
                    split=space+1;
            }
            lines.push_back(text.substr(start,split-start));
            start=i=split;
            used=0;
            continue;
        }
        used+=advance;
        i=next;
    }
    lines.push_back(text.substr(start));
    return lines;
}
} // namespace

void Chat::Receive(int id,std::string_view hex,std::string name)
{
    if(id<0 || id>8) return;
    auto clean=playertext::Decode(hex,playertext::MaxChat);
    if(clean.find_first_not_of(' ')==std::string::npos) return;
    Push({id,std::move(clean),std::move(name)});
}

void Chat::System(std::string text)
{
    if(!text.empty()) Push({-1,std::move(text),"系统"});
}

std::string_view Chat::LastSystem() const
{
    for(auto it=history.rbegin();it!=history.rend();++it)
        if(it->sender<0) return it->text;
    return {};
}

void Chat::Push(Entry entry)
{
    if(history.size()>=16) history.pop_front();
    history.push_back(std::move(entry));
    if(scroll) scroll=std::min(scroll+1,int(history.size())-1);
}

void Chat::ClearPeer(int id)
{
    // The room can recycle an id. Keep the transcript, not the old
    // occupant's speech above whoever takes this seat next.
    for(auto &entry:history) if(entry.sender==id) entry.bubble=false;
}

std::string_view Chat::Recent(int id,float &opacity) const
{
    opacity=0;
    if(id<0) return {};
    for(auto it=history.rbegin();it!=history.rend() && it->age<5.f;++it) {
        if(it->sender!=id || !it->bubble) continue;
        opacity=std::min(1.f,(5.f-it->age)/.55f);
        return it->text;
    }
    return {};
}

void Chat::DrawBubble(Renderer &r,int id,bool typing,float x,float nameTop,
                      float font,float opacity,float clock) const
{
    float fade;
    const auto text=Recent(id,fade);
    if(!typing && text.empty()) return;
    const float a=opacity*(typing ? 1.f : fade);
    if(a<=0 || font<=0) return;

    const float s=font/21.f, step=font*1.17f;
    const float maxText=std::min(310*s,r.width*.36f);
    float bottom=nameTop-16*s;
    if(maxText<32*s || bottom<step+18*s) return;
    auto lines=typing ? std::vector<std::string_view>{} : Wrap(r,text,maxText,font);
    const int count=typing ? 1 : std::min({3,int(lines.size()),int((bottom-18*s)/step)});
    if(count<=0) return;
    // Keep the full message in chat. Shorten only the overhead preview,
    // taking whole code points off the last line to make room for dots.
    std::string shortened;
    if(int(lines.size())>count) {
        auto &last=lines[count-1];
        const float limit=maxText-r.MeasureText("...",font);
        while(!last.empty() && r.MeasureText(last,font)>limit) {
            size_t end=last.size()-1;
            while(end && (last[end]&0xc0)==0x80) --end;
            last=last.substr(0,end);
        }
        shortened=std::string(last)+"...";
        last=shortened;
        lines.resize(count);
    }
    float width=32*s;
    for(auto line:lines) width=std::max(width,r.MeasureText(line,font));
    width+=26*s;
    const float height=count*step+12*s;
    const float left=std::clamp(x-width*.5f,5*s,r.width-5*s-width);
    // Don't put an opaque speech balloon over the crosshair.
    if(left<r.width*.5f+18*s && left+width>r.width*.5f-18*s &&
       bottom-height<r.height*.5f+18*s && bottom>r.height*.5f-18*s)
        bottom=r.height*.5f-18*s;
    if(bottom-height<4*s) return;
    const float anchor=std::clamp(x,left+13*s,left+width-13*s);
    const float ink[]={.055f,.085f,.14f,.96f*a};
    const float paper[]={1,.99f,.94f,.99f*a},ice[]={.84f,.95f,1,.99f*a};
    const auto fill=typing ? ice : paper;
    auto dot=[&](float cx,float cy,float radius,const float color[4]) {
        r.RoundRect(cx-radius,cy-radius,2*radius,2*radius,radius,color);
    };
    const float y=bottom-height;
    r.RoundRect(left-2*s,y-2*s,width+4*s,height+4*s,15*s,ink);
    dot(anchor-2*s,bottom+2*s,6*s,ink);
    dot(anchor+2*s,bottom+10*s,3*s,ink);
    r.RoundRect(left,y,width,height,13*s,fill);
    dot(anchor-2*s,bottom+2*s,4*s,fill);
    dot(anchor+2*s,bottom+10*s,1.5f*s,fill);
    if(typing) {
        for(int i=-1;i<=1;++i)
            dot(left+width*.5f+i*11*s,y+height*.5f+std::sin(clock*8-i*1.2f)*2*s,3*s,ink);
    } else {
        float lineY=y+6*s+(step-font)*.5f;
        for(auto line:lines) {
            r.Label(left+(width-r.MeasureText(line,font))*.5f,lineY,font,line,ink);
            lineY+=step;
        }
    }
}

void Chat::Update(App &app,float dt)
{
    self=app.network.Id();
    for(auto &entry:history) entry.age+=dt;
    if(!open) { draft.clear(); scroll=0; return; }
    const auto &frame=app.inputFrame;
    const auto &keys=frame.keysPressed;
    scroll=std::clamp(scroll+frame.wheel/WHEEL_DELTA+keys[VK_PRIOR]-keys[VK_NEXT],
                      0,std::max(0,int(history.size())-1));
    if(keys[VK_ESCAPE]) {
        draft.clear();
        open=false;
        return;
    }
    EditLine(app.hwnd,frame,draft);
    if(keys[VK_RETURN]) {
        if(draft.find_first_not_of(' ')!=std::string::npos) {
            auto hex=playertext::Encode(draft);
            if(app.network.Connected()) {
                if(!app.network.Command("chat "+hex)) {
                    System(i18n::Text("消息未发送：发送队列已满，请稍后重试"));
                    return;
                }
            } else if(app.network.Connecting()) {
                System(i18n::Text("正在连接，进入房间后再发送消息"));
                return;
            } else {
                Receive(0,hex,app.profile.name);
                app.console.Notice(i18n::Format("聊天  {0}：{1}",{i18n::Tr("你"),draft}));
            }
        }
        draft.clear();
        open=false;
    }
}

void Chat::Draw(Renderer &r,bool spectator,bool feedbackVisible)
{
    if(!open && history.empty()) return;
    const float s=std::min({std::clamp(r.height/900.f,.78f,1.8f),r.width/760.f,r.height/480.f});
    if(s<=0) return;
    const float font=23*s,row=28*s,x=17*s,w=std::min(514*s,r.width*.45f);
    float bottom=r.height-18*s;
    // Leave room for the centered spectator guide and pickup/status text.
    // In a narrow window a translated line can span both HUD columns.
    if(spectator && !open) bottom=r.height-94*s;
    if(feedbackVisible) bottom=r.height-(spectator ? 138 : 69)*s;
    const float limit=std::min(r.height*(open ? .56f : .72f),bottom-140*s);
    if(open) {
        constexpr float panel[]={.055f,.095f,.14f,.87f},white[]={1,1,1,1},gold[]={1,.83f,.42f,1};
        constexpr float muted[]={.75f,.81f,.88f,.9f};
        const auto mode=i18n::Tr(self ? "聊天" : "本地");
        const float field=x+std::max(68*s,r.MeasureText(mode,20*s)+22*s);
        const float available=w-(field-x)-15*s;
        auto lines=Wrap(r,draft,available,font);
        const int count=std::min(3,int(lines.size()));
        const float h=row*count+14*s;
        r.RoundRect(x,bottom-h,w,h,10*s,panel);
        r.Label(x+12*s,bottom-h+9*s,20*s,mode,gold);
        if(draft.empty()) {
            const auto hint=i18n::Tr("回车发送   Esc 取消   滚轮查看");
            const float size=19*s*std::min(1.f,available/std::max(1.f,r.MeasureText(hint,19*s)));
            r.Label(field+5*s,bottom-h*.5f-size*.5f,size,hint,muted);
        }
        for(int i=0;i<count;++i) {
            const auto line=lines[lines.size()-count+i];
            const float y=bottom-h+7*s+row*i;
            r.Label(field,y,font,line,white);
            if(i==count-1) r.RoundRect(field+r.MeasureText(line,font)+2*s,y+3*s,2*s,18*s,s,gold);
        }
        bottom-=h+6*s;
    }
    const auto first=history.rbegin()+(open ? scroll : 0);
    for(auto it=first;it!=history.rend();++it) {
        const float a=open ? 1.f : std::clamp(9.f-it->age,0.f,1.f);
        if(a<=0) break;
        const bool mine=it->sender==self;
        const bool system=it->sender<0;
        const std::string name=system ? i18n::Text("系统") : !it->name.empty() ? it->name : mine ? i18n::Text("你") : "#"+std::to_string(it->sender);
        const float nameSize=font*std::min(1.f,(w*.32f)/std::max(1.f,r.MeasureText(name,font)));
        const float inset=std::max(54*s,r.MeasureText(name,nameSize)+23*s);
        float size=font,step=row;
        auto lines=Wrap(r,it->text,w-inset-13*s,size);
        // A long message must still show on short windows. Shrink only the
        // newest visible entry, and never let older entries reach the reticle.
        while(it==first && bottom-step*float(lines.size())-8*s<limit && size>13*s) {
            size-=2*s;
            step=size+3*s;
            lines=Wrap(r,it->text,w-inset-13*s,size);
        }
        const float h=step*float(lines.size())+8*s;
        if(bottom-h<limit) break;
        bottom-=h;
        const float bg[]={.045f,.08f,.13f,.47f*a},white[]={1,1,1,a};
        const float sender[]={mine ? 1.f : .49f,.84f,mine ? .47f : 1.f,a};
        const float mint[]={.47f,1.f,.79f,a},ivory[]={.87f,1.f,.94f,a};
        float textWidth=0;
        for(auto line:lines) textWidth=std::max(textWidth,r.MeasureText(line,size));
        r.RoundRect(x,bottom,std::min(w,inset+textWidth+13*s),h,9*s,bg);
        r.Label(x+11*s,bottom+5*s+(size-nameSize)*.5f,nameSize,name,system ? mint : sender,1.3f*s);
        float y=bottom+5*s;
        for(auto line:lines) {
            r.Label(x+inset,y,size,line,system ? ivory : white,1.3f*s);
            y+=step;
        }
        bottom-=4*s;
    }
}
} // namespace tee
