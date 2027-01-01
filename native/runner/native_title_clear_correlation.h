#pragma once
// Source-side correlation only. Never uses GS packets/VRAM or changes draws.
#include <cstdint>
#include <cstring>
namespace drakengard {
struct NativeTitleClearDescriptor {uint32_t enabled{},width{},height{};uint64_t rgbaq{};bool operator==(const NativeTitleClearDescriptor&)const=default;};
inline bool nativeTitleClearDescriptorValid(const NativeTitleClearDescriptor& d)noexcept{return d.enabled==1&&d.width==640&&d.height==480&&(d.rgbaq>>32)==0x3f800000u&&((d.rgbaq>>24)&255u)==128;}
// fn28b0e4 (field initializer 140cc8) writes RGBA with alpha128 and Q=0.
// The title setter 28b0ac instead writes Q=1. Both are authentic full clears.
inline bool nativeLoadingClearDescriptorValid(const NativeTitleClearDescriptor& d)noexcept{return nativeTitleClearDescriptorValid(d)||(d.enabled==1&&d.width==640&&d.height==480&&(d.rgbaq>>32)==0&&((d.rgbaq>>24)&255u)==128);}
struct NativeTitleClearCorrelationProof {uint64_t candidate{},outer{},generation{},cycle{},version{};uint32_t root{},entryRa{};NativeTitleClearDescriptor descriptor{};explicit operator bool()const noexcept{return candidate&&outer&&generation&&cycle&&version&&root;}};
class NativeTitleClearCorrelation {
 uint64_t generation_{},cycle_{},version_{};uint32_t root_{},displaySp_{},displayRa_{};bool display_{},attached_{},outerActive_{},rebuildValid_{};
 uint64_t outer_{},outerGen_{},pendingCandidate_{},pendingOuter_{},pendingGen_{};uint32_t pendingRoot_{};
 bool fieldClearAllowed_{};
 bool descriptorValid(const NativeTitleClearDescriptor& d)const noexcept{return fieldClearAllowed_?nativeLoadingClearDescriptorValid(d):nativeTitleClearDescriptorValid(d);}
 NativeTitleClearDescriptor rebuilt_{},outerDescriptor_{},pendingDescriptor_{};NativeTitleClearCorrelationProof staged_{};
 static bool validRoot(uint32_t r)noexcept{return r>=0x10000&&!(r&15u)&&r<=0x2000000u-164*16;}
 static bool validSp(uint32_t s)noexcept{return s>=0x10020u&&s<0x2000000u&&!(s&15u);}
 void dropPending()noexcept{pendingCandidate_=pendingOuter_=pendingGen_=0;pendingRoot_=0;}
public:
 explicit NativeTitleClearCorrelation(bool fieldClearAllowed=false)noexcept:fieldClearAllowed_(fieldClearAllowed){}
 void rootWrite(uint32_t pc,uint32_t root)noexcept{++generation_;root_=(pc==0x27f4f8||pc==0x284df4)&&validRoot(root)?root:0;outerActive_=display_=attached_=false;dropPending();staged_={};}
 void outerBegin(uint64_t outer,uint32_t root,NativeTitleClearDescriptor d)noexcept{dropPending();outer_=outer;outerGen_=generation_;outerDescriptor_=d;outerActive_=outer&&root_&&root==root_&&!display_;}
 bool outerEnd(uint64_t outer,uint64_t candidate,uint32_t root,NativeTitleClearDescriptor d,bool matched)noexcept{const bool ok=outerActive_&&outer_==outer&&outerGen_==generation_&&root==root_&&d==outerDescriptor_&&descriptorValid(d)&&matched&&candidate&&!display_;outerActive_=false;dropPending();if(ok){pendingCandidate_=candidate;pendingOuter_=outer;pendingGen_=generation_;pendingRoot_=root;pendingDescriptor_=d;}return ok;}
 void invalidateRebuild()noexcept{rebuildValid_=false;}
 void rebuild(NativeTitleClearDescriptor d,uint64_t rgbaq,uint32_t endpoint16)noexcept{++version_;rebuildValid_=descriptorValid(d)&&rgbaq==d.rgbaq&&(endpoint16&65535u)==d.width*16&&(endpoint16>>16)==d.height*16;rebuilt_=d;}
 void displayBegin(uint32_t sp,uint32_t ra,uint32_t root)noexcept{++cycle_;staged_={};attached_=false;display_=!display_&&!outerActive_&&validSp(sp)&&ra==0x27f288u&&root_&&root==root_;displaySp_=sp;displayRa_=ra;if(!display_)dropPending();}
 void attach(uint32_t root,NativeTitleClearDescriptor d)noexcept{if(attached_){staged_={};dropPending();return;}attached_=true;if(display_&&pendingCandidate_&&pendingGen_==generation_&&pendingRoot_==root_&&root==root_&&rebuildValid_&&d==rebuilt_&&d==pendingDescriptor_)staged_={pendingCandidate_,pendingOuter_,generation_,cycle_,version_,root_,displayRa_,d};dropPending();}
 NativeTitleClearCorrelationProof displayEnd(uint32_t sp,uint32_t ra,uint32_t root)noexcept{const bool ok=display_&&attached_&&uint64_t(sp)+16==displaySp_&&ra==displayRa_&&root_==root;display_=attached_=false;dropPending();auto proof=ok?staged_:NativeTitleClearCorrelationProof{};staged_={};return proof;}
 uint32_t traceFlags()const noexcept{return uint32_t(display_)|uint32_t(attached_)<<1|uint32_t(outerActive_)<<2|uint32_t(rebuildValid_)<<3|uint32_t(bool(staged_))<<4;} uint64_t pendingCandidate()const noexcept{return pendingCandidate_;} uint64_t generation()const noexcept{return generation_;} uint64_t cycle()const noexcept{return cycle_;} uint64_t version()const noexcept{return version_;} uint32_t root()const noexcept{return root_;}
};
}

