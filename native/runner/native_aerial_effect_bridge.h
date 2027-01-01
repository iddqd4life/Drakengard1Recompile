#pragma once
#include "native_aerial_effect_source.h"
#include <span>
#include <cstring>
namespace drakengard {
// Source bridge consumes scalar arguments/locals at original semantic PCs,
// never assembled GIF stores. Caller provides verified current frame and typed
// source sprite identity. Frame consumer must attach the returned immutable
// plan to that same ordered slot143 source group, not publish any HUD overlay.
class NativeAerialEffectBridge {
    NativeAerialSourceCapture capture_;
    uint64_t frame_{};uint32_t sp_{},stripes_{},final_{};bool active_{},rejected_{};
    static uint32_t word(std::span<const uint8_t> ram,uint32_t a){uint32_t v{};std::memcpy(&v,ram.data()+a,4);return v;}
    bool fail(){active_=false;rejected_=true;return false;}
public:
    void reset(){*this={};}
    bool rejected()const{return rejected_;}
    bool active()const{return active_;}
    bool sourceSprite(uint64_t frame,std::span<const uint32_t,32> g,uint64_t id){
        if(!active_||frame!=frame_||g[29]!=sp_||g[31]!=0x1cc3b4||!capture_.sprite(0x2a9754,g[31],id))return fail();return true;
    }
    std::shared_ptr<const AerialPlan> source(uint32_t pc,uint64_t frame,std::span<const uint8_t> ram,std::span<const uint32_t,32> g){
        const uint32_t sp=g[29];const auto rg=[&](size_t i){return int32_t(g[i]);};
        if(pc!=0x1cc050&&pc!=0x1cc560&&pc!=0x1cc840&&pc!=0x1ccc68&&pc!=0x1cce28&&pc!=0x1cd0dc&&pc!=0x1cd324&&pc!=0x1cd6ac&&pc!=0x1cd96c)return {};
        if(!frame||sp>ram.size()||ram.size()-sp<0x170){fail();return {};}
        const auto w=[&](uint32_t o){return int32_t(word(ram,sp+o));};
        if(pc==0x1cc050){if(active_){fail();return {};}const AerialQ4 bbox{w(0xd0),w(0xd4),w(0xd8),w(0xdc)};const AerialQ4 color{w(0xc4),w(0xc8),w(0xcc),w(0xc0)};if(std::any_of(color.begin(),color.end(),[](int32_t q){return q<0||q>255;})){fail();return {};}
            active_=capture_.begin(frame,sp,word(ram,sp+0x158),bbox,{uint8_t(color[0]),uint8_t(color[1]),uint8_t(color[2]),uint8_t(color[3])});frame_=frame;sp_=sp;stripes_=final_=0;rejected_=!active_;return {};}
        if(!active_||frame_!=frame||sp_!=sp||word(ram,sp+0x158)!=0x2115ec){fail();return {};}
        bool ok=false;switch(pc){
            case 0x1cc560:ok=capture_.panel({0x6c00,rg(17),rg(12),rg(16)});break;
            case 0x1cc840:ok=capture_.crop({rg(10),rg(8),rg(15),rg(14)},{rg(25),rg(30),w(0xe0),rg(23)});break;
            case 0x1ccc68:ok=capture_.stripe(stripes_++,rg(24),rg(22),{rg(25),rg(30),w(0xe0),rg(23)});break;
            case 0x1cce28:ok=capture_.center({w(0xe8),w(0xf0),w(0xf8),w(0x100)});break;
            case 0x1cd0dc:ok=capture_.feedback(rg(12),rg(15),uint32_t(w(0xc0)));break;
            case 0x1cd324:ok=capture_.alpha(rg(7));break;
            case 0x1cd6ac:ok=(g[24]==final_)&&capture_.final(final_++,rg(25),rg(22),rg(21));break;
            case 0x1cd96c:{
                // Original address 0x4F94F0−0x5C corresponds to world slot143.
                // Native caller still must verify this exact seal and group order.
                if(g[2]!=0x4f94f0){fail();return {};}
                auto plan=capture_.seal(frame,sp,143,pc);active_=false;rejected_=!plan;return plan;
            }
        }if(!ok)fail();return {};
    }
};
} // namespace drakengard
