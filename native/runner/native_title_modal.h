#pragma once
// Native menu confirmation: original source geometry, glyphs and icons from
// the scoped memory-card dialog. Never reads or interprets a graphics packet.
#include "native_menu_scene_proposal.h"
#include <bit>
#include "native_title_card_dim_direct.h"
#include "native_title_card_dim_zero.h"
#include "native_title_card_dim_gpu.h"
#include "native_title_modal_solid_source.h"
#include "native_card_text_group_order.h"
namespace drakengard {
inline constexpr uint32_t NativeModalObject=0x4f9630u, NativeModalTitleObject=0x504b40u, NativeModalMemoryCardObject=0x50c740u;
inline bool nativeModalTitleState(uint8_t s) noexcept{return s==6||s==10||s==11;}
inline bool nativeModalCaller(uint32_t r) noexcept{return r==0x2eeb0cu||r==0x2eeb40u;}
inline bool nativeModalIconCaller(uint32_t r) noexcept {
    switch(r){case 0x2dd0b4u:case 0x2dd108u:case 0x2dd168u:case 0x2dd1c4u:case 0x2dd220u:case 0x2dd27cu:case 0x2dd310u:case 0x2dd3a4u:case 0x2afd84u:case 0x2afdd8u:case 0x2afe38u:case 0x2afe94u:case 0x2afef0u:case 0x2aff4cu:case 0x2affe0u:case 0x2b0074u:return true;default:return false;}
}
struct NativeTitleModalSolid {int32_t y{},innerY{};std::array<uint8_t,4> color{},edge{};bool border{};uint32_t caller{0x2ef50cu};};
// Called once after original mode-update returns, before any packet writes.
inline bool captureNativeTitleModalSolid(std::span<const uint8_t> ram,uint32_t object,uint32_t arg2,uint32_t link,NativeTitleModalSolid& out)noexcept {
    if(object!=NativeModalObject||arg2!=4||(link!=0x2c1650u&&link!=0x2c166cu)||!nativeHudRange(object,0xc68,ram.size()))return false;
    auto f=[&](uint32_t off){return std::bit_cast<float>(nativeHudU32(ram,object+off));};
    const float y=f(0xc48),inner=f(0xc54);if(!std::isfinite(y)||!std::isfinite(inner)||y<0||y>240||inner<0||inner>240)return false;
    const auto mode1=ram[object+0xc42],mode2=ram[object+0xc43];if(mode1>3||mode2>3)return false;
    NativeTitleModalSolid s{int32_t(y),int32_t(inner)};
    for(size_t c=0;c<3;++c){auto a=nativeHudU16(ram,object+0xc58+2*c),b=nativeHudU16(ram,object+0xc5e + 2*c);if(a>255||b>255)return false;s.color[c]=uint8_t(a);s.edge[c]=uint8_t(b);}
    auto a=nativeHudU16(ram,object+0xc64);if(a>128)return false;s.color[3]=uint8_t(a);s.edge[3]=128;s.border=mode1>=2&&mode2==0;out=s;return true;
}
// A single host-created neutral texel permits the existing native rectangle
// renderer to draw an untextured semantic primitive. It is not game material.
inline NativeHudArchiveRef nativeTitleModalNeutralMaterial(){
    static auto ref=[](){std::vector<uint8_t> bytes(80);for(unsigned i=16;i<20;++i)bytes[i]=128;NativeHudTexture t{0,80,0,16,16,64,1,1,4};return std::make_shared<const NativeHudSceneArchive>(NativeHudSceneArchive{0xffffff01u,std::move(bytes),{t},{0x4d4f44414cull}});}();return ref;
}
inline NativeHudSceneFrame nativeTitleModalSolidFrame(uint64_t frame,const NativeTitleModalSolid& s){
    NativeHudSceneFrame out{frame,{}};auto material=nativeTitleModalNeutralMaterial();const auto& t=material->textures[0];
    auto add=[&](int y,int height,std::array<uint8_t,4> c){if(height<=0||!c[3])return;NativeHudSceneSubmission d{};d.ordinal=uint32_t(out.draws.size());d.sourceFunction=0x2c1624u;d.gameCaller=s.caller;d.archive=material;d.contentId=material->identities[0];d.rect.destination={0,float(y),640,float(height)};d.rect.source={0,0,1,1};d.rect.rgbaScale={c[0]/128.f,c[1]/128.f,c[2]/128.f,c[3]/128.f};d.rect.texture={t.texelOffset,t.paletteOffset,t.bitsPerTexel,t.width};d.rect.textureHeight=1;d.rect.depth=0xffff;out.draws.push_back(std::move(d));};
    // fn2c1624: RGB c58/5a/5c; first alpha c64; second alpha constant 0x4d.
    add(s.y,480-2*s.y,s.color);auto c=s.color;c[3]=0x4d;add(s.innerY,480-2*s.innerY,c);
    // Optional original two-pixel upper/lower border.
    if(s.border){add(s.innerY,2,s.edge);add(478-s.innerY,2,s.edge);}return out;
}
struct NativeTitleCardDim {uint8_t alpha{};uint32_t caller{};std::optional<NativeTitleCardDimGpuPlan> gpu;};
inline bool captureNativeTitleCardDim(std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr,NativeTitleCardDim& out,uint64_t frame)noexcept{
 if((gpr[31]!=0x2eeb78u&&gpr[31]!=0x2eeba8u)||gpr[4]!=155||gpr[5]||gpr[6]||gpr[7]!=640||gpr[8]!=480||gpr[9]!=8||gpr[10]!=8||gpr[11]!=8||!nativeHudRange(gpr[29],4,ram.size()))return false;const auto a=nativeHudU32(ram,gpr[29]);if(a>128)return false;out={uint8_t(a),gpr[31]};if(!a)return true; // original zero alpha is visually inert, no new claim
 if(gpr[12]!=a||gpr[23]!=NativeModalMemoryCardObject||!nativeHudRange(NativeModalMemoryCardObject,0x158,ram.size())||nativeHudU32(ram,NativeModalMemoryCardObject+0x134)!=a||nativeHudU32(ram,NativeModalMemoryCardObject+0x154)==5u||(gpr[31]==0x2eeb78u)!=(nativeHudU32(ram,NativeModalMemoryCardObject+0x130)==1u))return false;
 out.gpu=readNativeTitleCardDimGpuPlan(ram,frame,gpr[31],a);return bool(out.gpu);
}
// A semantic marker retains the exact slot155 position; no texture/material
// or fake vertices. Only the dedicated native integer GPU operation consumes it.
inline NativeHudSceneSubmission nativeTitleCardDimMarker(const NativeTitleCardDim& s){NativeHudSceneSubmission d{};d.sourceFunction=0x2e8874u;d.gameCaller=s.caller;d.rect.destination={0,0,640,480};d.rect.rgbaScale={8.f/128,8.f/128,8.f/128,s.alpha/128.f};d.rect.depth=0xffff;return d;}
inline bool nativeTitleCardDimMarkerMatches(const NativeHudSceneSubmission& d,const NativeTitleCardDimGpuPlan& p)noexcept{return nativeTitleCardDimGpuPlanValid(p)&&p.alpha&&d.sourceFunction==0x2e8874u&&d.gameCaller==p.caller&&!d.archive&&!d.contentId&&!d.entryIndex&&!d.alternateQuad&&d.rect.destination==std::array<float,4>{0,0,640,480}&&d.rect.rgbaScale==std::array<float,4>{8.f/128,8.f/128,8.f/128,p.alpha/128.f}&&d.rect.depth==0xffffu;}
inline NativeHudSceneSubmission nativeTitleModalSolidMarker(const NativeTitleModalSolidGpuPlan& p){NativeHudSceneSubmission d{};d.sourceFunction=0x2c1624u;d.gameCaller=p.caller;d.rect.depth=0xffffu;return d;}
inline bool nativeTitleModalSolidMarkerMatches(const NativeHudSceneSubmission& d,const NativeTitleModalSolidGpuPlan& p)noexcept{return nativeTitleModalSolidGpuPlanValid(p)&&d.sourceFunction==0x2c1624u&&d.gameCaller==p.caller&&!d.archive&&!d.contentId&&!d.entryIndex&&!d.alternateQuad&&d.rect.depth==0xffffu;}
struct NativeTitleCardDrawGroup {uint32_t slot{};size_t end{};};
inline bool composeNativeTitleCard(uint64_t id,const NativeHudSceneFrame& source,std::span<const NativeTitleCardDrawGroup> groups,const std::optional<NativeTitleModalSolid>& solid,const std::optional<NativeTitleCardDim>& dim,std::shared_ptr<const NativeHudSceneFrame>& result,std::span<const NativeCardTextDirectGroupReceipt> direct={},std::vector<NativeTitleModalGlyphRange>* directRanges=nullptr,const std::optional<NativeTitleModalSolidGpuPlan>& solidGpu={})noexcept{
 try{struct Item{uint32_t slot;NativeHudSceneSubmission draw;size_t directIndex{SIZE_MAX},sourceIndex{SIZE_MAX};};std::vector<Item> items;size_t first=0,nextDirect=0;
 for(size_t ordinal=0;ordinal<groups.size();++ordinal){const auto& g=groups[ordinal];if(g.slot>=166||g.end<first||g.end>source.draws.size())return false;size_t tag=SIZE_MAX;
  if(nextDirect<direct.size()&&direct[nextDirect].groupOrdinal<ordinal+1)return false;
  if(nextDirect<direct.size()&&direct[nextDirect].groupOrdinal==ordinal+1){const auto& r=direct[nextDirect];if(r.slot!=g.slot||r.first!=first||r.end!=g.end||!nativeCardTextDirectReceiptMatches(r,source))return false;tag=nextDirect++;}
  while(first<g.end){items.push_back({g.slot,source.draws[first],tag,first});++first;}}
 if(first!=source.draws.size()||nextDirect!=direct.size()||(!direct.empty()&&!directRanges))return false;
 if(dim&&dim->alpha){if(!dim->gpu||dim->gpu->frame!=id||dim->gpu->alpha!=dim->alpha||dim->gpu->caller!=dim->caller||!nativeTitleCardDimGpuPlanValid(*dim->gpu))return false;items.push_back({155,nativeTitleCardDimMarker(*dim)});}if(solidGpu){if(solid||solidGpu->frame!=id||!nativeTitleModalSolidGpuPlanValid(*solidGpu))return false;items.push_back({158,nativeTitleModalSolidMarker(*solidGpu)});}else if(solid){auto solids=nativeTitleModalSolidFrame(id,*solid);for(auto& d:solids.draws)items.push_back({158,std::move(d)});}
 std::stable_sort(items.begin(),items.end(),[](const auto& a,const auto& b){return a.slot<b.slot;});NativeHudSceneFrame out{id,{}};std::vector<NativeTitleModalGlyphRange> ranges;
 for(auto& i:items){i.draw.ordinal=uint32_t(out.draws.size());if(i.directIndex!=SIZE_MAX&&!appendNativeCardTextComposedDraw(direct[i.directIndex],i.sourceIndex,i.draw,ranges))return false;out.draws.push_back(std::move(i.draw));}
 if(!coherentNativeCardTextComposedRanges(id,out,direct,ranges))return false;if(directRanges)*directRanges=std::move(ranges);result=std::make_shared<const NativeHudSceneFrame>(std::move(out));return true;}catch(...){return false;}
}
struct NativeTitleModalFrame {uint64_t frameId{};std::shared_ptr<const NativeHudSceneFrame> ordered;std::optional<NativeTitleModalSolid> solid;size_t sprites{},glyphAttempts{},sentinels{},seals{};std::shared_ptr<const NativeHudSceneFrame> composed;size_t solidDraws{};bool cardScope{};uint32_t selection{},dialogType{},dialogMode{},cardAction{};std::optional<NativeTitleCardDimGpuPlan> cardDimGpu;std::vector<NativeTitleModalGlyphRange> directGlyphRanges;std::vector<NativeCardTextDirectGroupReceipt> directGlyphSourceReceipts;std::optional<NativeTitleModalSolidGpuPlan> solidGpu;};
inline bool coherentNativeTitleModalFrame(const NativeTitleModalFrame& f,uint64_t id)noexcept{
    if(!id||f.frameId!=id||!f.ordered||f.ordered->frameId!=id||!f.composed||f.composed->frameId!=id||f.composed->draws.size()!=f.ordered->draws.size()+f.solidDraws||f.glyphAttempts<f.sentinels||f.ordered->draws.size()!=f.sprites+f.glyphAttempts-f.sentinels||(!f.seals&&(f.sprites||f.glyphAttempts)))return false;
    for(size_t i=0;i<f.ordered->draws.size();++i){const auto& d=f.ordered->draws[i];if(d.ordinal!=i||!d.archive||d.entryIndex>=d.archive->textures.size()||d.entryIndex>=d.archive->identities.size()||!d.contentId||d.contentId!=d.archive->identities[d.entryIndex]||d.rect.depth!=0xffffu)return false;if(d.sourceFunction==0x2a6708u){if(d.archive->rootIndex!=NativeHudBuiltinFontRootIndex)return false;}else if(d.sourceFunction!=0x2a931cu||d.archive->rootIndex!=1075u||!nativeModalIconCaller(d.gameCaller))return false;}
    size_t dimCount=0,solidCount=0;for(size_t i=0;i<f.composed->draws.size();++i){const auto& d=f.composed->draws[i];if(d.ordinal!=i)return false;if(d.sourceFunction==0x2e8874u){++dimCount;if(!f.cardScope||!f.cardDimGpu||f.cardDimGpu->frame!=id||!nativeTitleCardDimMarkerMatches(d,*f.cardDimGpu))return false;}if(d.sourceFunction==0x2c1624u&&f.solidGpu){++solidCount;if(f.solid||!f.cardScope||f.solidGpu->frame!=id||!nativeTitleModalSolidMarkerMatches(d,*f.solidGpu))return false;}}
    if(f.solidGpu&&f.solidGpu->updateMode==1u&&(f.sprites||f.glyphAttempts||f.sentinels||f.seals||f.solidDraws!=1u||f.dialogMode!=6u||f.dialogType||f.cardAction||f.cardDimGpu||!f.directGlyphSourceReceipts.empty()||!f.directGlyphRanges.empty()))return false;
    if(dimCount!=size_t(bool(f.cardDimGpu))||solidCount!=size_t(bool(f.solidGpu))||(!f.directGlyphSourceReceipts.empty()&&!f.cardScope)||!coherentNativeCardTextComposedRanges(id,*f.composed,f.directGlyphSourceReceipts,f.directGlyphRanges))return false;
    return true;
}
class NativeTitleModalCapture {
    NativeHudSceneCollector sprites_;NativeHudGlyphLiveBridge glyphs_;uint64_t frame_{};uint32_t sp_{},ra_{},pack_{};bool seen_{},active_{},returned_{},bad_{};size_t spriteCount_{},glyphCount_{},sealCount_{};std::optional<NativeTitleModalSolid> solid_;NativeTitleSolidSourceReceipt solidSource_;std::optional<NativeTitleCardDim> dim_;std::vector<NativeTitleCardDrawGroup> groups_;NativeCardTextTransaction cardText_;NativeCardFormatterTransaction formatter_;NativeCardFormatterRetainedReceipt formatterRetained_;std::vector<NativeCardTextDirectGroupReceipt> directGlyphReceipts_;size_t directSpritesBefore_{},directAttemptsBefore_{},directSentinelsBefore_{};bool card_{},inner_{};uint32_t innerSp_{},innerRa_{},selection_{},dialogType_{},dialogMode_{},cardAction_{};
    void state(std::span<const uint8_t> ram,uint32_t object)noexcept{if(nativeHudRange(object,0x160,ram.size())){selection_=nativeHudU32(ram,object+0x12c);dialogType_=nativeHudU32(ram,object+0x15c);dialogMode_=nativeHudU32(ram,object+0x14c);cardAction_=nativeHudU32(ram,object+0x154);}}
    bool directTextComplete()const noexcept{
      if(cardText_.active()||formatter_.active()||formatterRetained_.active())return false;if(directGlyphReceipts_.empty())return true;
      if(directGlyphReceipts_.front().kind==NativeTitleModalGlyphKind::DirectCardFormattedText){if(groups_.size()!=2u||sealCount_!=2u||directGlyphReceipts_.size()!=2u||glyphCount_!=34u||glyphs_.stats().sentinels!=4u||spriteCount_||!directSolidSettled())return false;for(size_t i=0;i<2u;++i){const auto& r=directGlyphReceipts_[i];if(r.kind!=NativeTitleModalGlyphKind::DirectCardFormattedText||r.frameId!=frame_||r.groupOrdinal!=i+1u||r.sourceCall!=(i==0?0x2ef018u:0x2ef040u)||r.slot!=159u||groups_[i].slot!=159u||r.first!=15u*i||r.end!=15u*(i+1u)||groups_[i].end!=r.end||r.contentIds.size()!=15u||!nativeCardFormatterYq4Valid(r.sourceYq4,r.groupOrdinal))return false;}return nativeCardFormatterPairYq4(directGlyphReceipts_[0].sourceYq4,directGlyphReceipts_[1].sourceYq4);}

      if(groups_.size()!=NativeCardTextGroupCount||sealCount_!=NativeCardTextGroupCount||directGlyphReceipts_.size()!=NativeCardTextGroupCount||glyphCount_!=NativeCardTextGlyphCount||glyphs_.stats().sentinels||spriteCount_||solid_)return false;
      size_t first=0;for(size_t i=0;i<directGlyphReceipts_.size();++i){const auto& r=directGlyphReceipts_[i];const auto expect=NativeCardTextLineLengths[i/5];if(r.kind!=NativeTitleModalGlyphKind::DirectCardText||r.frameId!=frame_||r.groupOrdinal!=i+1||r.sourceCall!=(i%5==4?0x2ee56cu:0x2ee52cu)||r.slot!=163u||groups_[i].slot!=163u||r.first!=first||r.end!=groups_[i].end||r.end!=first+expect||r.contentIds.size()!=expect)return false;first=r.end;}return first==NativeCardTextGlyphCount;
    }
    bool reject(const char* stage="unknown")noexcept{if(!bad_){static unsigned reports=0;if(reports++<20)std::fprintf(stderr,"[native-title-modal-capture] reject frame=%llu stage=%s seen=%u active=%u sprites=%zu glyphs=%zu seals=%zu\n",(unsigned long long)frame_,stage,unsigned(seen_),unsigned(active_),spriteCount_,glyphCount_,sealCount_);}bad_=true;return false;}
public:
    void reset(uint64_t id)noexcept{if(frame_){sprites_.abort(frame_);glyphs_.abort(frame_);}frame_=id;sp_=ra_=pack_=0;seen_=active_=returned_=bad_=false;spriteCount_=glyphCount_=sealCount_=0;solid_.reset();solidSource_=NativeTitleSolidSourceReceipt{};dim_.reset();groups_.clear();cardText_=NativeCardTextTransaction{};formatter_=NativeCardFormatterTransaction{};formatterRetained_=NativeCardFormatterRetainedReceipt{};directGlyphReceipts_.clear();directSpritesBefore_=directAttemptsBefore_=directSentinelsBefore_=0;card_=inner_=false;innerSp_=innerRa_=selection_=dialogType_=dialogMode_=cardAction_=0;}
    bool active()const noexcept{return active_;}bool seen()const noexcept{return seen_;}bool bad()const noexcept{return bad_;}
    bool group(uint32_t slot)noexcept{try{if(!active_||bad_||cardText_.active()||formatter_.active()||!directGlyphReceipts_.empty()||slot>=166||sealCount_>=512)return reject("source-slot");const auto n=spriteCount_+glyphCount_-glyphs_.stats().sentinels;if(!groups_.empty()&&n<groups_.back().end)return reject("source-order");groups_.push_back({slot,n});++sealCount_;return true;}catch(...){return reject("source-slot-exception");}}
    bool beginCard(std::span<const uint8_t> ram,uint32_t object,uint32_t sp,uint32_t ra)noexcept{
        if(!frame_||seen_||!ra||(ra&3u)||(sp&15u)||sp<0x10080u||sp>=0x2000000u||object!=NativeModalMemoryCardObject||!nativeHudRange(object,0x178,ram.size())||!nativeHudRange(NativeModalTitleObject,0x19c,ram.size()))return reject("card-entry");pack_=nativeHudU32(ram,NativeModalTitleObject+0x198);if(!sprites_.begin(frame_)||!glyphs_.begin(frame_))return reject("card-assets");state(ram,object);sp_=sp;ra_=ra;seen_=active_=card_=true;return true;
    }
    bool endCard(uint32_t sp,uint32_t ra)noexcept{if(!active_||!card_||inner_||!directTextComplete()||ra!=ra_||uint64_t(sp)+0x80!=sp_)return reject("card-return");active_=false;returned_=true;
        // A matched no-draw callback is not a visible modal owner. Abort only
        // its empty collectors; never discard rejected or actual draw attempts.
        if(!bad_&&!spriteCount_&&!glyphCount_&&!sealCount_&&!solid_&&!solidSource_.active()&&(!dim_||!dim_->alpha)){sprites_.abort(frame_);glyphs_.abort(frame_);seen_=returned_=card_=false;dim_.reset();}
        return true;}
    bool cardTextEnd(std::span<const uint8_t> ram,uint32_t sp)noexcept{if(!card_||!nativeHudRange(uint64_t(sp)+0x70,4,ram.size()))return reject("card-text-return");return group(nativeHudU32(ram,sp+0x70));}
    bool cardTextSourceActive()const noexcept{return cardText_.active()||formatter_.active();}bool cardTextSourceHasGroups()const noexcept{return !directGlyphReceipts_.empty();}
    bool cardTextSourceBegin(std::span<const uint8_t> ram,std::span<const uint32_t,32> g,uint32_t call,const NativeCardTextBankReceipt& bank,const NativeHudBuiltinFont& font)noexcept{
      if(!active_||!card_||inner_||bad_||dim_||solid_||spriteCount_||cardText_.active()||formatter_.active()||formatterRetained_.active()||groups_.size()!=directGlyphReceipts_.size()||sealCount_!=groups_.size()||groups_.size()>=NativeCardTextGroupCount)return reject("card-text-native-owner");
      try{if(groups_.empty()){groups_.reserve(NativeCardTextGroupCount);directGlyphReceipts_.reserve(NativeCardTextGroupCount);}auto p=prepareNativeCardTextSource(ram,g,call,NativeCardTextWitnessedMask,uint32_t(groups_.size()+1),sp_,ra_,bank,font);if(!p)return reject("card-text-native-preflight");
        directSpritesBefore_=spriteCount_;directAttemptsBefore_=glyphCount_;directSentinelsBefore_=glyphs_.stats().sentinels;
        std::fprintf(stderr,"[native-card-text-source-claim] frame=%llu group=%u call=%x slot=%u asset=%u bytes=%x source=%x glyphs=%zu alpha=%u root=%x cursor=%x bank_hash=%016llx\n",(unsigned long long)frame_,p->groupOrdinal,p->call,p->slot,bank.asset,bank.size,p->source,p->glyphs.size(),p->alpha,p->root,p->cursor,(unsigned long long)bank.contentHash);
        if(!cardText_.begin(std::move(*p)))return reject("card-text-native-claim");return true;}catch(...){return reject("card-text-native-claim-exception");}
    }
    bool cardTextSourceWrapperEnter(std::span<const uint8_t> ram,std::span<const uint32_t,32> g)noexcept{return cardText_.wrapperEnter(ram,g)||reject("card-text-native-wrapper-enter");}
    bool cardTextSourceGlyphEnter(std::span<const uint8_t> ram,std::span<const uint32_t,32> g)noexcept{if(formatter_.active()){if(!formatter_.glyphEntry(ram,g))return reject("card-formatter-native-glyph-enter");return glyph(ram,g);}if(!cardText_.glyphEntry(ram,g))return reject("card-text-native-glyph-enter");return glyph(ram,g);}
    bool cardTextSourceGlyphBodySkip(std::span<const uint32_t,32> g)noexcept{return formatter_.active()?(formatter_.glyphBodySkip(g)||reject("card-formatter-native-glyph-body")):(cardText_.glyphBodySkip(g)||reject("card-text-native-glyph-body"));}
    bool cardTextSourceGlyphReturn(std::span<const uint32_t,32> g)noexcept{return formatter_.active()?(formatter_.glyphReturn(g)||reject("card-formatter-native-glyph-return")):(cardText_.glyphReturn(g)||reject("card-text-native-glyph-return"));}
    bool cardTextSourceIteratorReturn(std::span<const uint8_t> ram,std::span<const uint32_t,32> g)noexcept{return cardText_.iteratorReturn(ram,g)||reject("card-text-native-iterator-return");}
    bool cardTextSourceWrapperReturn(std::span<const uint8_t> ram,std::span<const uint32_t,32> g,const NativeHudBuiltinFont& font)noexcept{
      if(!cardText_.wrapperReturn(ram,g))return reject("card-text-native-wrapper-return");auto* p=cardText_.plan();if(!p)return reject("card-text-native-group-plan");
      try{const size_t first=groups_.empty()?0:groups_.back().end,n=spriteCount_+glyphCount_-glyphs_.stats().sentinels;auto receipt=makeNativeCardTextDirectGroupReceipt(frame_,p->groupOrdinal,first,n,*p,font,directSpritesBefore_,spriteCount_,directAttemptsBefore_,glyphCount_,directSentinelsBefore_,glyphs_.stats().sentinels);if(!receipt)return reject("card-text-native-group-receipt");
        groups_.push_back({p->slot,n});directGlyphReceipts_.push_back(std::move(*receipt));++sealCount_;return true;}catch(...){return reject("card-text-native-group-exception");}
    }
    bool cardTextSourceResume(std::span<const uint8_t> ram,std::span<const uint32_t,32> g,uint32_t pc)noexcept{
      const auto* p=cardText_.plan();if(!p||directGlyphReceipts_.empty()||directGlyphReceipts_.back().groupOrdinal!=p->groupOrdinal)return reject("card-text-native-resume-scope");const auto ordinal=p->groupOrdinal,slot=p->slot,root=p->root,cursor=p->cursor;const auto count=p->glyphs.size();
      if(!cardText_.resume(ram,g,pc))return reject("card-text-native-resume");std::fprintf(stderr,"[native-card-text-source-settled] frame=%llu group=%u pc=%x slot=%u attempts=%zu visible=%zu root=%x cursor=%x original_iterator_return=1 original_wrapper_return=1 original_group_resume=1 arena_unchanged=1 legacy_group_packets=0\n",(unsigned long long)frame_,ordinal,pc,slot,count,directGlyphReceipts_.back().contentIds.size(),root,cursor);if(ordinal==NativeCardTextGroupCount&&!directTextComplete())return reject("card-text-native-full-closure");return true;
    }
    bool formatterSourceActive()const noexcept{return formatter_.active();}bool formatterRetainedActive()const noexcept{return formatterRetained_.active();}
    bool formatterSourceBegin(std::span<const uint8_t> ram,std::span<const uint32_t,32> g,uint32_t call,const NativeCardFormatterAssetReceipt& asset,const NativeHudBuiltinFont& font)noexcept{
      if(!active_||!card_||inner_||bad_||dim_||!directSolidSettled()||spriteCount_||cardText_.active()||formatter_.active()||formatterRetained_.groups()||formatterRetained_.active()||groups_.size()!=directGlyphReceipts_.size()||sealCount_!=groups_.size()||groups_.size()>=2u||(!directGlyphReceipts_.empty()&&directGlyphReceipts_.front().kind!=NativeTitleModalGlyphKind::DirectCardFormattedText))return reject("card-formatter-native-owner");
      try{if(groups_.empty()){groups_.reserve(2);directGlyphReceipts_.reserve(2);}auto p=prepareNativeCardFormatterSource(ram,g,call,uint32_t(groups_.size()+1u),sp_,ra_,asset,font,true);if(!p){nativeCardFormatterPreflightDiagnostic(ram,asset,g,call,uint32_t(groups_.size()+1u));return reject("card-formatter-native-preflight");}if(p->groupOrdinal==2u&&!nativeCardFormatterPairYq4(directGlyphReceipts_.front().sourceYq4,int32_t(p->y*16u)))return reject("card-formatter-native-pair-y");directSpritesBefore_=spriteCount_;directAttemptsBefore_=glyphCount_;directSentinelsBefore_=glyphs_.stats().sentinels;std::fprintf(stderr,"[native-card-formatter-source-claim] frame=%llu group=%u call=%x slot=159 source=%x table=%x attempts=17 sentinels=2 width=157 authored_s4=%u source_y=%u root=%x cursor=%x bank_hash=%016llx\n",(unsigned long long)frame_,p->groupOrdinal,p->call,p->source,p->table,p->baseY,p->y,p->root,p->cursor,(unsigned long long)asset.contentHash);return formatter_.begin(std::move(*p))||reject("card-formatter-native-claim");}catch(...){return reject("card-formatter-native-claim-exception");}
    }
    bool formatterSourceEnter(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return formatter_.formatterEnter(r,g)||reject("card-formatter-native-enter");}
    bool formatterSourceSetup(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return formatter_.setupReady(r,g)||reject("card-formatter-native-setup");}
    bool formatterSourceIteratorEnter(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return formatter_.iteratorEnter(r,g)||reject("card-formatter-native-iterator-enter");}
    bool formatterSourceIteratorReturn(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return formatter_.iteratorReturn(r,g)||reject("card-formatter-native-iterator-return");}
    bool formatterSourceFooter(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return formatter_.footerReady(r,g)||reject("card-formatter-native-footer");}
    bool formatterSourceMeasureEnter(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return formatter_.measureEnter(r,g)||reject("card-formatter-native-measure-enter");}
    bool formatterSourceMeasureReturn(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return formatter_.measureReturn(r,g)||reject("card-formatter-native-measure-return");}
    bool formatterSourceReturn(std::span<const uint8_t> r,std::span<const uint32_t,32> g,const NativeHudBuiltinFont& font)noexcept{
      if(!formatter_.formatterReturn(r,g))return reject("card-formatter-native-return");const auto* p=formatter_.plan();if(!p)return reject("card-formatter-native-group-plan");
      try{const size_t first=groups_.empty()?0:groups_.back().end,n=spriteCount_+glyphCount_-glyphs_.stats().sentinels;auto receipt=makeNativeCardFormatterDirectGroupReceipt(frame_,p->groupOrdinal,first,n,*p,font,directSpritesBefore_,spriteCount_,directAttemptsBefore_,glyphCount_,directSentinelsBefore_,glyphs_.stats().sentinels);if(!receipt)return reject("card-formatter-native-group-receipt");groups_.push_back({159u,n});directGlyphReceipts_.push_back(std::move(*receipt));++sealCount_;return true;}catch(...){return reject("card-formatter-native-group-exception");}
    }
    bool formatterSourceWrapperReturn(std::span<const uint8_t> r,std::span<const uint32_t,32> g)noexcept{return formatter_.wrapperReturn(r,g)||reject("card-formatter-native-wrapper-return");}
    bool formatterSourceResume(std::span<const uint8_t> r,std::span<const uint32_t,32> g,uint32_t pc)noexcept{
      const auto* p=formatter_.plan();if(!p||directGlyphReceipts_.empty()||directGlyphReceipts_.back().groupOrdinal!=p->groupOrdinal)return reject("card-formatter-native-resume-scope");const auto ordinal=p->groupOrdinal,root=p->root,cursor=p->cursor;if(!formatter_.resume(r,g,pc))return reject("card-formatter-native-resume");std::fprintf(stderr,"[native-card-formatter-source-settled] frame=%llu group=%u pc=%x slot=159 attempts=17 sentinels=2 visible=15 width=157 root=%x cursor=%x original_scanner=1 original_iterator_return=1 original_measurement_return=1 original_wrapper_return=1 original_group_resume=1 arena_unchanged=1 legacy_group_packets=0\n",(unsigned long long)frame_,ordinal,pc,root,cursor);if(ordinal==2u&&!directTextComplete())return reject("card-formatter-native-full-closure");return true;
    }
    bool formatterRetainedBegin(std::span<const uint8_t> ram,std::span<const uint32_t,32> g,uint32_t call,const NativeCardFormatterAssetReceipt& asset,const NativeHudBuiltinFont& font)noexcept{
      if(!active_||!card_||inner_||bad_||dim_||!directSolidSettled()||spriteCount_||cardText_.active()||formatter_.active()||formatterRetained_.active()||!directGlyphReceipts_.empty()||groups_.size()!=formatterRetained_.groups()||groups_.size()>=2u||sealCount_!=groups_.size())return reject("card-formatter-retained-owner");auto p=prepareNativeCardFormatterSource(ram,g,call,uint32_t(groups_.size()+1u),sp_,ra_,asset,font,false);if(!p){nativeCardFormatterPreflightDiagnostic(ram,asset,g,call,uint32_t(groups_.size()+1u));return reject("card-formatter-retained-preflight");}directSpritesBefore_=spriteCount_;directAttemptsBefore_=glyphCount_;directSentinelsBefore_=glyphs_.stats().sentinels;return formatterRetained_.begin(std::move(*p))||reject("card-formatter-retained-claim");
    }
    bool formatterRetainedResume(std::span<const uint8_t> ram,std::span<const uint32_t,32> g,uint32_t pc)noexcept{
      const auto* p=formatterRetained_.plan();if(!p||p->groupOrdinal!=groups_.size()||sealCount_!=groups_.size()||groups_.empty()||groups_.back().slot!=159u||groups_.back().end!=15u*p->groupOrdinal||spriteCount_!=directSpritesBefore_||glyphCount_-directAttemptsBefore_!=17u||glyphs_.stats().sentinels-directSentinelsBefore_!=2u)return reject("card-formatter-retained-source-counts");const auto ordinal=p->groupOrdinal,cursor=p->cursor;if(!formatterRetained_.resume(ram,g,pc))return reject("card-formatter-retained-resume");std::fprintf(stderr,"[native-card-formatter-retained-exact] frame=%llu group=%u pc=%x slot=159 attempts=17 sentinels=2 visible=15 width=157 cursor_begin=%x cursor_end=%x exact_original_tail=1\n",(unsigned long long)frame_,ordinal,pc,cursor,nativeHudU32(ram,0x4f9254u));return true;
    }
    bool formatterRetainedExact(std::span<const uint8_t> ram)const noexcept{return directSolidSettled()&&directGlyphReceipts_.empty()&&groups_.size()==2u&&sealCount_==2u&&groups_[0].slot==159u&&groups_[0].end==15u&&groups_[1].slot==159u&&groups_[1].end==30u&&glyphCount_==34u&&glyphs_.stats().sentinels==4u&&!spriteCount_&&formatterRetained_.exact(ram);}
    void directCardDimDiagnostic(std::span<const uint8_t> ram,std::span<const uint32_t,32> regs,uint32_t call)const noexcept{
        std::fprintf(stderr,"[native-title-card-dim-diagnostic] stage=modal frame=%llu seen=%u active=%u card=%u inner=%u bad=%u dim=%u sprites=%zu glyphs=%zu seals=%zu solid=%u card_entry_sp=%x card_entry_ra=%x pack=%x card_action=%u\n",(unsigned long long)frame_,unsigned(seen_),unsigned(active_),unsigned(card_),unsigned(inner_),unsigned(bad_),unsigned(bool(dim_)),spriteCount_,glyphCount_,sealCount_,unsigned(bool(solid_)),sp_,ra_,pack_,cardAction_);
        nativeCardDimPreflightDiagnostic(ram,regs,call,NativeModalMemoryCardObject,sp_,ra_);
    }
    std::optional<NativeTitleCardDimZero> zeroCardDim(std::span<const uint8_t> ram,std::span<const uint32_t,32> regs,uint32_t call)noexcept{
        if(!active_||!card_||inner_||bad_||dim_||spriteCount_||solid_||(solidSource_.active()&&!solidSource_.settled())||!directTextComplete())return {};const auto solidGpu=solidSource_.settledPlan();
        const auto sentinels=glyphs_.stats().sentinels;
        std::array<uint32_t,512> slots{};size_t n=0;
        if(glyphCount_||sealCount_){
          if(!sealCount_||groups_.size()!=sealCount_||groups_.size()>slots.size()||sentinels>=glyphCount_||groups_.back().end!=glyphCount_-sentinels){std::fprintf(stderr,"[native-title-card-dim-zero-reject] reason=unclosed-prior-glyph-groups glyphs=%zu sentinels=%zu seals=%zu groups=%zu\n",glyphCount_,sentinels,sealCount_,groups_.size());return {};}
          for(const auto& group:groups_){if(group.slot!=(solidGpu?159u:163u)){std::fprintf(stderr,"[native-title-card-dim-zero-reject] reason=prior-slot-order slot=%u\n",group.slot);return {};}if(directGlyphReceipts_.empty())slots[n++]=group.slot;}
        }
        if(solidGpu){if(solidGpu->updateMode){if(glyphCount_||sentinels||sealCount_||!groups_.empty()||!directGlyphReceipts_.empty()||n||dialogMode_!=6u||dialogType_||cardAction_)return {};}
          else if(glyphCount_!=34u||sentinels!=4u||sealCount_!=2u||groups_.size()!=2u||groups_[0].end!=15u||groups_[1].end!=30u||(directGlyphReceipts_.empty()&&!formatterRetainedExact(ram)))return {}; }
          auto t=nativeCardDimZeroPreflight(ram,regs,call,NativeModalMemoryCardObject,sp_,ra_,std::span<const uint32_t>(slots.data(),n),solidGpu?&*solidGpu:nullptr);if(!t){if(n)std::fprintf(stderr,"[native-title-card-dim-zero-reject] reason=retained-arena gp=%x groups=%zu\n",regs[28],n);return {};}
        NativeTitleCardDim d;if(!captureNativeTitleCardDim(ram,regs,d,frame_)||d.alpha||d.gpu)return {};
        t->glyphAttempts=glyphCount_;t->sentinels=sentinels;t->seals=sealCount_;t->nativeDirectGroups=directGlyphReceipts_.size();t->nativeDirectDraws=directGlyphReceipts_.empty()?0:glyphCount_-sentinels;dim_=d;return t; // no semantic draw, prior collectors unmodified
    }
    bool endZeroCardDim(uint32_t sp,uint32_t ra,const NativeTitleCardDimZero& t)noexcept{
        const auto solidGpu=solidSource_.settledPlan();if(bool(solidGpu)!=bool(t.solidGpu)||(solidGpu&&!nativeTitleSolidSamePlan(*solidGpu,*t.solidGpu)))return false;
          if(!active_||!card_||inner_||bad_||!dim_||dim_->alpha||dim_->gpu||spriteCount_||solid_||glyphCount_!=t.glyphAttempts||glyphs_.stats().sentinels!=t.sentinels||sealCount_!=t.seals||directGlyphReceipts_.size()!=t.nativeDirectGroups||(!directGlyphReceipts_.empty()&&t.nativeDirectDraws!=glyphCount_-t.sentinels)||!directTextComplete())return false;
        if(!endCard(sp,ra)||active_||bad_)return false;
        return t.visiblePrior()?(seen_&&returned_&&dim_&&!dim_->alpha):(!seen_&&!dim_); // preserve actual prior visible glyph groups
    }
    std::optional<NativeTitleCardDimDirect> directCardDim(std::span<const uint8_t> ram,std::span<const uint32_t,32> regs,uint32_t call)noexcept{
        if(!active_||!card_||inner_||bad_||dim_||spriteCount_||glyphCount_||sealCount_||solid_||solidSource_.active())return {};
        const auto t=nativeCardDimDirectPreflight(ram,regs,call,NativeModalMemoryCardObject,sp_,ra_);if(!t)return {};
        NativeTitleCardDim d;if(!captureNativeTitleCardDim(ram,regs,d,frame_)||d.alpha!=t->alpha)return {};dim_=d;return t;
    }
    bool cardDim(std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr)noexcept{if(!card_||dim_)return reject("card-dim-scope");NativeTitleCardDim d;if(!captureNativeTitleCardDim(ram,gpr,d,frame_))return reject("card-dim-source");dim_=d;return true;}
    bool begin(std::span<const uint8_t> ram,uint32_t object,uint32_t sp,uint32_t ra)noexcept{
        if(card_&&active_){if(inner_||!nativeModalCaller(ra)||object!=NativeModalMemoryCardObject||(sp&15u)||sp>=sp_)return reject("card-inner-entry");state(ram,object);inner_=true;innerSp_=sp;innerRa_=ra;return true;}
        if(!frame_||seen_||!nativeModalCaller(ra)||(sp&15u)||sp<0x100c0u||sp>=0x2000000u||object!=NativeModalMemoryCardObject||!nativeHudRange(object,0x178,ram.size())||!nativeHudRange(NativeModalTitleObject,0x19c,ram.size()))return reject("entry");
        pack_=nativeHudU32(ram,NativeModalTitleObject+0x198);if(!pack_||!sprites_.begin(frame_)||!glyphs_.begin(frame_))return reject("entry-assets");sp_=sp;ra_=ra;seen_=active_=true;return true;
    }
    bool end(uint32_t sp,uint32_t ra)noexcept{if(card_&&active_){if(!inner_||ra!=innerRa_||uint64_t(sp)+0xc0!=innerSp_)return reject("card-inner-return");inner_=false;return true;}if(!active_||ra!=ra_||uint64_t(sp)+0xc0!=sp_)return reject("return");active_=false;returned_=true;return true;}
    bool directSolidSettled()const noexcept{return solidSource_.settled();}
    std::optional<NativeTitleModalSolidGpuPlan> directSolidPlan()const noexcept{return solidSource_.settledPlan();}
    bool solidSourceClaim(std::span<const uint8_t> ram,std::span<const uint32_t,32> g,uint64_t v0,uint64_t t7)noexcept{
      if(!active_||!card_||inner_||bad_||solid_||solidSource_.active()||dim_||spriteCount_||glyphCount_||sealCount_||!groups_.empty()||cardTextSourceActive()||!directGlyphReceipts_.empty())return false;
      auto p=nativeTitleSolidSourcePreflight(ram,g,v0,t7,frame_,sp_,ra_);if(!p||!solidSource_.claim(*p))return false;
      std::fprintf(stderr,"[native-title-solid-source-claim] frame=%llu source=2c1624 link=%x update_mode=%u caller=2eefdc slot=158 root=%x cursor=%x y_bits=%08x inner_y_bits=%08x alpha=%u original_update_v0=%u legacy_packets=0\n",(unsigned long long)frame_,p->plan.updateLink,p->plan.updateMode,p->root,p->cursor,p->plan.yBits,p->plan.innerYBits,p->plan.color[3],p->plan.terminalReturn);return true;
    }
    bool solidSourceResume(std::span<const uint8_t> ram,uint32_t pc,uint32_t sp,uint32_t ra,uint32_t owner,uint64_t v0,uint64_t s0,uint64_t s1)noexcept{return active_&&card_&&!inner_&&!bad_&&!solid_&&!dim_&&solidSource_.resume(ram,frame_,pc,sp,ra,owner,v0,s0,s1);}
    bool solidSourceContinuation(std::span<const uint8_t> ram,uint32_t pc,uint32_t sp,uint32_t owner,uint64_t v0,uint64_t a1=0,uint64_t s0=0)noexcept{
      if(!active_||!card_||inner_||bad_||solid_||dim_)return false;const auto& p=solidSource_.source();
      // Opening source settles at 2EEFEC, then its actual formatter pair runs.
      // Its later ordinary epilogue is not a second source continuation.
      if((pc==0x2ef048u||pc==0x2ef0acu)&&solidSource_.settled()&&!p.plan.updateMode)return true;
      if(!solidSource_.continuation(ram,frame_,pc,sp,owner,v0,a1,s0))return false;
      if(!solidSource_.settled()){if(p.plan.terminalReturn)std::fprintf(stderr,"[native-title-solid-terminal-state-store] frame=%llu source_pc=2eefe8 actual_resume=2ef048 owner138=%u original_v0=1 original_s0=1 arena_unchanged=1\n",(unsigned long long)frame_,nativeCardDimWord(ram,owner+0x138u));return true;}std::fprintf(stderr,"[native-title-solid-source-settled] frame=%llu root=%x cursor=%x actual_parent_resume=1 actual_continuation=%x actual_epilogue=%x update_mode=%u v0=%u original_update_retained=1 arena_unchanged=1 legacy_solid_packets=0\n",(unsigned long long)frame_,p.root,p.cursor,p.plan.terminalReturn?0x2ef048u:0x2eefecu,p.plan.updateMode?pc:0u,p.plan.updateMode,p.plan.terminalReturn);return true;
    }
    bool nativeSolid(std::span<const uint8_t> ram,uint32_t object,uint32_t arg2,uint32_t link)noexcept{
        if(!active_||solid_||solidSource_.active())return reject("solid-scope");NativeTitleModalSolid s;if(!captureNativeTitleModalSolid(ram,object,arg2,link,s))return reject("solid-source");s.caller=card_&&!inner_?0x2eefdcu:0x2ef50cu;solid_=s;return true;
    }
    bool sprite(const NativeMenuUiResource& r,uint32_t pc,std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr)noexcept{
        try{if(!active_||bad_||pc!=0x2a931cu||spriteCount_>=128)return reject();auto word=[&](uint32_t p,uint32_t& v){if(!nativeHudRange(p,4,ram.size()))return false;v=nativeHudU32(ram,p);return true;};const auto caller=nativeHudOuterCaller(gpr,word);if(!nativeModalIconCaller(caller))return reject();NativeHudRectArgs a{};NativeHudTexture t{};uint64_t id{};if(!captureNativeHudRectArgs(gpr,word,a)||a.depth!=0xffff||!readNativeHudGuestTexture(ram,a.zimAddress,t)||!nativeHudContentIdentity(ram,t,id))return reject();auto row=resolveNativeMenuUiRow(r,{1075u,pack_,{}},ram,t,id);if(!row)return reject("sprite-asset");NativeHudSceneSubmission d{uint32_t(spriteCount_),pc,caller,*row,id,r.archive,{}};if(!decodeNativeHudRect(a,r.archive->textures[*row],d.rect)||!sprites_.add(frame_,std::move(d)))return reject();++spriteCount_;return true;}catch(...){return reject();}
    }
    bool glyph(std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr)noexcept{if(!active_||bad_||gpr[31]!=0x2a6c7cu||glyphCount_>=4096)return reject("glyph-scope");NativeHudGlyphTraceData d{};if(!decodeNativeHudGlyphTrace(ram,gpr,d)||d.depth!=0xffff||!glyphs_.capture(frame_,spriteCount_,ram,gpr))return reject("glyph-source");++glyphCount_;return true;}
    bool seal(uint32_t producer,uint32_t pc,uint32_t address)noexcept{if(!active_||bad_||sealCount_>=512||address<0x4f9258u||address>=0x4f94f0u||(address&3u))return reject("seal-slot");if(!((producer==0x2bf9c8u&&(pc==0x2bfdf0u||pc==0x2bfe8cu||pc==0x2bff48u))||(producer==0x2dcea4u&&pc==0x2dd3fcu)||(producer==0x2afb70u&&pc==0x2b00ccu)))return reject("seal-producer");return group((address-0x4f9258u)/4u);}
    bool finish(const NativeHudBuiltinFont& font,std::shared_ptr<const NativeTitleModalFrame>& result)noexcept{
        result.reset();if(!seen_)return !bad_;if(bad_||active_||!returned_||(solidSource_.active()&&!solidSource_.settled())||!directTextComplete()){sprites_.abort(frame_);glyphs_.abort(frame_);return false;}try{if(!sprites_.end(frame_,spriteCount_)||!glyphs_.end(frame_,spriteCount_,true))return false;auto s=sprites_.latest();auto g=glyphs_.latest();std::shared_ptr<const NativeHudSceneFrame> merged;if(!s||!g||!mergeNativeHudGlyphs(*s,font,*g,merged))return false;std::shared_ptr<const NativeHudSceneFrame> composed;std::vector<NativeTitleModalGlyphRange> ranges;if(!composeNativeTitleCard(frame_,*merged,groups_,solid_,dim_,composed,directGlyphReceipts_,&ranges,solidSource_.settledPlan()))return reject("compose-unsealed");const auto n=composed->draws.size()-merged->draws.size();auto f=std::make_shared<const NativeTitleModalFrame>(NativeTitleModalFrame{frame_,std::move(merged),solid_,spriteCount_,glyphCount_,glyphs_.stats().sentinels,sealCount_,std::move(composed),n,card_,selection_,dialogType_,dialogMode_,cardAction_,dim_?dim_->gpu:std::nullopt,std::move(ranges),directGlyphReceipts_,solidSource_.settledPlan()});if(!coherentNativeTitleModalFrame(*f,frame_))return false;result=std::move(f);return true;}catch(...){return false;}
    }
};
} // namespace drakengard
