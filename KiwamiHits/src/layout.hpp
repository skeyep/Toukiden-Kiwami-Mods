#pragma once
#include "hits.hpp"
#include "settings.hpp"
#include "camera/projection.hpp"
#include <iterator>
#include <cstring>

namespace kh::ui {
#include "glyphs.inc"
struct Vec { float x=0,y=0; };
struct Vertex {float x,y,u,v,kind,opacity,span,light;};
static_assert(sizeof(Vertex)==32);
constexpr unsigned maxHits=32, maxQuads=maxHits*(48+16);
struct Quads {
    Vertex verts[maxQuads*6];
    unsigned count=0;
    float dx=0,dy=0,encoding=1;
    void start(float width,float height,bool srgb) noexcept {
        count=0;dx=2/width;dy=-2/height;encoding=srgb?-1.f:1.f;
    }
    void add(Vec center,float w,float h,float angle,float kind,float opacity,
             float light,float span=1,Vec from={-1,-1},Vec to={1,1}) noexcept {
        if(count+6>std::size(verts)||opacity<.003f||w<=0||h<=0) return;
        float c=std::cos(angle)*.5f,s=std::sin(angle)*.5f;
        float x=center.x*dx-1,y=center.y*dy+1;
        Vec a{w*c*dx,w*s*dy},b{-h*s*dx,h*c*dy};
        const auto point=[&](float pu,float pv,float u,float v) {
            return Vertex{x+pu*a.x+pv*b.x,y+pu*a.y+pv*b.y,u,v,kind,opacity,span*encoding,light};
        };
        auto* z=verts+count;
        z[0]=point(-1,-1,from.x,from.y);
        z[1]=point(1,-1,to.x,from.y);
        z[2]=point(-1,1,from.x,to.y);
        z[3]=z[1];z[4]=point(1,1,to.x,to.y);z[5]=z[2];
        count+=6;
    }
};
inline float unit(float x) noexcept {return std::clamp(x,0.f,1.f);}
inline float ease(float x) noexcept {x=unit(x);return x*x*(3-2*x);}
inline float out(float x) noexcept {x=1-unit(x);return 1-x*x*x;}
struct Text {
    unsigned cells[48]{};
    unsigned length=0;
    float nameW=0,numberW=0;
    static constexpr float wordSpace=8.f, nameSize=21.f, digitSize=28.f;
    float width() const noexcept {return nameW+wordSpace+numberW;}
    bool make(const Hit& hit) noexcept {
        wchar_t line[48]{};
        if(!caption(hit,line))return false;
        nameW=numberW=0;length=0;
        bool digits=false;
        for(wchar_t ch:line){
            if(!ch) break;
            if(ch==L' '){
                if(digits||!length)return false;
                cells[length++]=~0u;digits=true;continue;
            }
            const auto* g=std::lower_bound(std::begin(glyphs),std::end(glyphs),ch,
                [](const Glyph& e,wchar_t v){return e.ch<v;});
            if(g==std::end(glyphs)||g->ch!=ch)return false;
            cells[length++]=unsigned(g-glyphs);
            if(digits)numberW+=digitSize*g->advance;
            else nameW+=nameSize*g->advance;
        }
        return digits&&nameW>0&&numberW>0;
    }
    void paint(Quads& q,Vec center,float scale,bool critical,float fade,float flash) const noexcept {
        bool digits=false;
        float x=center.x-width()*scale*.5f;
        const float du=float(cellSize)/sheetWidth,dv=float(cellSize)/sheetHeight;
        for(unsigned i=0;i<length;++i){
            auto j=cells[i];
            if(j==~0u){digits=true;x+=wordSpace*scale;continue;}
            float cap=(digits?digitSize:nameSize)*scale;
            float step=cap*glyphs[j].advance,span=cap/bodySize;
            float u=float(j%(sheetWidth/cellSize))*du,v=float(j/(sheetWidth/cellSize))*dv;
            q.add({x+step*.5f,center.y+(digits?-1.f:1.3f)*scale},span*cellSize,span*cellSize,
                0,(critical?2.f:0.f)+(digits?1.f:0.f),fade,flash,span,{u,v},{u+du,v+dv});
            x+=step;
        }
    }
};
struct Box {
    float x=0,y=0,w=0,h=0;
    bool collides(const Box& other) const noexcept {
        return std::abs(x-other.x)<(w+other.w)*.5f && std::abs(y-other.y)<(h+other.h)*.5f-.05f;
    }
};
struct Item {
    Hit hit{};
    Text text{};
    unsigned serial=0;
    float raised=0,offsetX=0;
};
struct Drawing {
    Box box{};
    const Item* item=nullptr;
    Vec contact{};
    float scale=0,age=0,fade=0,flash=0;
};
struct Layer {
    Item live[maxHits]{};
    unsigned size=0,serial=0;
    Drawing shown[maxHits]{};
    unsigned visible=0;
    void clear() noexcept {size=visible=0;}
    void push(const Hit& h) noexcept {
        Item item{};
        if(!valid(h.point)||!item.text.make(h))return;
        if(size>=maxHits){
            std::memmove(live,live+1,(maxHits-1)*sizeof(Item));
            --size;
        }
        item.hit=h;item.serial=++serial;
        live[size++]=item;
    }
    void expire(uint64_t now,float seconds) noexcept {
        unsigned dst=0;
        for(unsigned i=0;i<size;++i)if(now<live[i].hit.born ||
            float(now-live[i].hit.born)<seconds*1000.f){
            if(dst!=i)live[dst]=live[i];++dst;
        }
        size=dst;
    }
    // Keep the most recent hit nearest its contact. Older captions can move up
    // or to a free side column, and retain the offset if the camera moves.
    void arrange(const khcam::Frame& cam,float w,float h,uint64_t now,const Settings& cfg) noexcept {
        visible=0;
        const float pixel=std::min(w/1280.f,h/720.f),margin=8*pixel;
        for(unsigned i=size;i>0;){
            auto& it=live[--i];
            auto& hit=it.hit;
            auto p=hit.point;
            khcam::Screen anchor{};
            if(!khcam::project(cam,p.x,p.y,p.z,w,h,anchor)) continue;
            float age=now>hit.born?float(now-hit.born)*.001f:0.f;
            float portion=unit(age/cfg.lifetime);
            float fade=1-ease((portion-.71f)/.29f);
            if(fade<.035f)continue;
            float kick=1-.19f*(1-ease(age/.038f))+.155f*ease(age/.042f)*(1-ease((age-.042f)/.103f));
            float lift=cfg.lift+22*out(age/.19f)+18*portion+19*ease((portion-.68f)/.32f);
            float scale=cfg.scale*pixel*(hit.critical?1.13f:1.f);
            scale=std::min(scale,(w-margin*2)/(it.text.width()*1.17f+12));
            float actual=kick*scale;
            float bw=(it.text.width()+9)*std::max(scale,actual),bh=38*std::max(scale,actual);
            const float top=bh*.5f+margin,bottom=h-top,left=bw*.5f+margin,right=w-left;
            if(right<left||bottom<top)continue;
            float startX=anchor.x,startY=anchor.y-lift*pixel;
            auto fit=[&](Box& b) {
                for(unsigned j=0;j<visible;++j){
                    const auto& prev=shown[j].box;
                    if(b.collides(prev)){
                        b.y=prev.y-(prev.h+b.h)*.5f;
                        j=unsigned(-1);
                    }
                    if(b.y<top)return false;
                }
                return true;
            };
            Box b{std::clamp(startX+it.offsetX*pixel,left,right),
                std::clamp(startY-it.raised*pixel,top,bottom),bw,bh};
            bool room=fit(b);
            for(unsigned k=0;!room&&k<6;++k){
                float dir=((it.serial+k)%2)?1.f:-1.f;
                b.x=std::clamp(startX+dir*float(k/2+1)*bw,left,right);
                b.y=std::clamp(startY,top,bottom);
                room=fit(b);
            }
            if(!room)continue;
            if(b.x>left && b.x<right)it.offsetX=(b.x-startX)/pixel;
            if(b.y>top && b.y<bottom)it.raised=std::max(0.f,(startY-b.y)/pixel);
            shown[visible++]={b,&it,{anchor.x,anchor.y},actual,age,fade,1-ease(age/.18f)};
        }
    }
    void paint(Quads& q,const Settings& cfg) const noexcept {
        for(unsigned i=visible;i>0;){
            const auto& d=shown[--i];
            const auto& item=*d.item;
            Vec center{d.box.x,d.box.y};
            const bool crit=item.hit.critical;
            float scale=d.scale,age=d.age;
            auto& text=item.text;
            const float rim=center.x+text.width()*scale*.5f;
            const float numX=rim-.5f*text.numberW*scale;
            if(crit&&cfg.criticalEffects&&age<.50f){
                float streak=1-ease((age-.055f)/.24f),r=out((age+.03f)/.155f);
                float a=(item.serial%2)?-.78f:-1.03f;
                q.add({numX,center.y},164*scale*r,23*scale*streak,a,4,streak,0);
                q.add({numX,center.y},91*scale*r,11*scale*streak,a+1.64f,4,.76f*streak,0);
                float sparks=1-ease((age-.085f)/.35f);
                for(unsigned j=0;j<9;++j){
                    float dir=a+.21f+float(j)*2.40f;
                    float len=(22+float((j*13)%33)*out(age/.36f)+21*r)*scale;
                    q.add({numX+std::cos(dir)*len,center.y+std::sin(dir)*len*.72f},
                        (5+float(j%3)*4)*scale*sparks,(1.8f+float(j%2))*scale,dir,6,sparks,float(j%3)*.5f);
                }
            }
            item.text.paint(q,center,scale,crit,d.fade,d.flash);
            if(crit&&cfg.criticalEffects&&age<.53f){
                float star=(.75f+.25f*out(age/.12f))*(1-ease((age-.11f)/.42f));
                q.add({rim-1.3f*scale,center.y-13*scale},48*scale*star,55*scale*star,.2f,5,star,0);
            }
        }
    }
};
} // namespace kh::ui
