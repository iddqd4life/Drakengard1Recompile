#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <optional>
#include <memory>
namespace drakengard {
using AerialQ4=std::array<int32_t,4>;
using AerialColor=std::array<uint8_t,4>;
enum class AerialTarget:uint8_t {Mask,Reduction,Main};
enum class AerialSample:uint8_t {Solid,OriginalZim,MaskBeforeCrop,MaskAfterCrop,ReductionBeforeFeedback,ReductionAfterFeedback};
struct AerialDraw {uint32_t pc{};AerialTarget target{};AerialSample sample{};AerialQ4 dst{},uv{};AerialColor rgba{};bool additive{},sharedDepth{},nearest{};};
struct AerialPlan {uint64_t frame{};uint32_t group{};uint64_t textureId{};std::array<AerialDraw,43> draws{};};
// CPU-only direct source transaction. This header intentionally has no GS packet access.
// A single owner must supply current native source data and independently bind
// textureId to an immutable typed HUD sprite submission before render.
class NativeAerialSourceCapture {
    enum Phase {Idle,Mask,Sprite,Panel,Crop,Stripes,Center,Feedback,Alpha,Final,Done,Failed};
    Phase phase_=Idle;uint64_t frame_{};uint32_t group_{};uint64_t texture_{};
    AerialQ4 bbox_{},panel_{},uv_{};AerialColor color_{};uint8_t falloff_{};
    uint32_t stripes_{},feedback_{},final_{};AerialPlan plan_{};size_t n_{};
    static constexpr AerialColor White{128,128,128,128},Black{0,0,0,128};
    static constexpr bool ordered(AerialQ4 q){return q[0]<q[2]&&q[1]<q[3];}
    static constexpr int32_t floor16(int32_t x){return x&~15;}
    void push(uint32_t pc,AerialTarget t,AerialSample s,AerialQ4 d,AerialQ4 uv,AerialColor c,bool a=false,bool z=false,bool near=false){if(n_>=plan_.draws.size()){phase_=Failed;return;}plan_.draws[n_++]={pc,t,s,d,uv,c,a,z,near};}
    bool check(bool c){if(!c)phase_=Failed;return c;}
public:
    bool begin(uint64_t frame,uint32_t group,uint32_t caller,AerialQ4 bbox,AerialColor color){
        *this={}; if(!check(frame&&group&&caller==0x2115ec&&ordered(bbox)&&std::all_of(bbox.begin(),bbox.end(),[](int32_t q){return q>=32&&q<=65503;})))return false;
        frame_=frame;group_=group;bbox_=bbox;color_=color;plan_.frame=frame;plan_.group=group;phase_=Mask;
        push(0x1cc0a4,AerialTarget::Mask,AerialSample::Solid,{bbox[0]-16,bbox[1]-16,bbox[2]+16,bbox[3]+16},{},Black);return true;
    }
    bool sprite(uint32_t leaf,uint32_t caller,uint64_t textureId){if(!check(phase_==Mask&&leaf==0x2a9754&&caller==0x1cc3b4&&textureId))return false;
        texture_=textureId;plan_.textureId=textureId;phase_=Sprite;push(0x1cc3ac,AerialTarget::Mask,AerialSample::OriginalZim,{},{},{},true,true);return true;}
    bool panel(AerialQ4 p){if(!check(phase_==Sprite&&ordered(p)&&p[0]==0x6c00&&p[1]>=0x7100&&p[2]<=0x93f0&&p[3]<=0x8ef0))return false;
        panel_=p;phase_=Panel;push(0x1cc5cc,AerialTarget::Mask,AerialSample::Solid,p,{},Black);return true;}
    bool crop(AerialQ4 clip,AerialQ4 uv){
        const AerialQ4 c{std::max(bbox_[0],0x6c00),std::max(bbox_[1],0x7100),std::min(bbox_[2],0x93f0),std::min(bbox_[3],0x8ef0)};
        const AerialQ4 u{floor16(c[0])-0x6bf8,floor16(c[1])-0x70f8,floor16(c[2])-0x6bf8,floor16(c[3])-0x70f8};
        if(!check(phase_==Panel&&ordered(c)&&clip==c&&uv==u))return false;
        const AerialQ4 d{panel_[0]+c[0]-bbox_[0],panel_[1]+c[1]-bbox_[1],panel_[2]+c[2]-bbox_[2],panel_[3]+c[3]-bbox_[3]};
        if(!check(ordered(d)))return false;
        phase_=Crop;push(0x1cc8c4,AerialTarget::Mask,AerialSample::MaskBeforeCrop,d,u,White);
        push(0x1ccb64,AerialTarget::Reduction,AerialSample::Solid,{0x6bf8,0x70f8,0x73f8,0x74f8},{},Black);
        uv_={8,floor16(panel_[1])-0x70f8,panel_[2]-0x6c08,floor16(panel_[3])-0x7108};
        return check(uv_[2]-uv_[0]>=64&&uv_[3]-uv_[1]>=64);
    }
    bool stripe(uint32_t index,int32_t cursor,int32_t span,AerialQ4 uv){
        const int32_t i=int32_t(index);if(!check((phase_==Crop||phase_==Stripes)&&index==stripes_&&index<5&&cursor==0x6bf8+0x200*i-0x20*i*(i-1)&&span==0x200-0x40*i&&uv==uv_))return false;
        phase_=Stripes;++stripes_;push(0x1ccd00,AerialTarget::Reduction,AerialSample::MaskAfterCrop,{cursor+32,0x7118,cursor+span-32,span+0x70d8},uv,White,true);
        push(0x1ccd2c,AerialTarget::Reduction,AerialSample::MaskAfterCrop,{cursor+24,0x7110,cursor+span-24,span+0x70e0},{uv[0]+32,uv[1]+32,uv[2]-32,uv[3]-32},White,true);return true;
    }
    bool center(AerialQ4 uv){if(!check(phase_==Stripes&&stripes_==5&&uv==uv_))return false;
        phase_=Center;push(0x1cce80,AerialTarget::Reduction,AerialSample::MaskAfterCrop,{0x6ff8,0x73d8,0x7078,0x7458},uv,White,true);return true;}
    bool feedback(int32_t u,int32_t v,uint32_t alpha){if(!check((phase_==Center||phase_==Feedback)&&feedback_<16&&u==0x408+32*int32_t(feedback_%4)&&v==0x2e8+32*int32_t(feedback_/4)&&alpha==color_[3]))return false;
        phase_=Feedback;++feedback_;push(0x1cd12c,AerialTarget::Reduction,AerialSample::ReductionBeforeFeedback,{0x6bf8,0x74b8,0x6c38,0x74f8},{u,v,u+32,v+32},{128,128,128,uint8_t(alpha)},true);return true;}
    bool alpha(int32_t a){if(!check(phase_==Feedback&&feedback_==16&&a>=0&&a<=128))return false;phase_=Alpha;falloff_=uint8_t(a);push(0x1cd4fc,AerialTarget::Main,AerialSample::ReductionAfterFeedback,{0x6c00,0x7100,0x93f0,0x8ef0},{16,0x3e0,16,0x3e0},{color_[0],color_[1],color_[2],falloff_},true,false,true);return true;}
    bool final(uint32_t index,int32_t cursor,int32_t span,int32_t vend){const int32_t i=int32_t(index);if(!check((phase_==Alpha||phase_==Final)&&index==final_&&index<5&&cursor==8+0x200*i-0x20*i*(i-1)&&span==0x200-0x40*i&&vend==span-16))return false;
        phase_=Final;++final_;const int32_t d=64*i;const AerialQ4 uv{cursor+8,16,cursor+span-24,vend};const AerialColor c{color_[0],color_[1],color_[2],uint8_t(48-4*i)};
        push(0x1cd76c,AerialTarget::Main,AerialSample::ReductionAfterFeedback,{bbox_[0]-d,bbox_[1]-d,bbox_[2]+d,bbox_[3]+d},uv,c,true);
        push(0x1cd798,AerialTarget::Main,AerialSample::ReductionAfterFeedback,{bbox_[0]+d,bbox_[1]+d,bbox_[2]-d,bbox_[3]-d},uv,c,true);return true;}
    std::shared_ptr<const AerialPlan> seal(uint64_t frame,uint32_t group,uint32_t slot,uint32_t pc){if(!check(phase_==Final&&final_==5&&n_==plan_.draws.size()&&frame==frame_&&group==group_&&slot==143&&pc==0x1cd96c))return {};phase_=Done;return std::make_shared<const AerialPlan>(plan_);}
    std::shared_ptr<const AerialPlan> sealNativeSource(uint64_t frame,uint32_t group,uint32_t pc){if(!check(phase_==Final&&final_==5&&n_==plan_.draws.size()&&frame==frame_&&group==group_&&pc==0x1cbe40u))return {};phase_=Done;return std::make_shared<const AerialPlan>(plan_);}
    bool failed()const{return phase_==Failed;}
};
} // namespace drakengard
