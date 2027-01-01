#pragma once
// Native menu confirmation: original source geometry, glyphs and icons from
// the scoped memory-card dialog. Never reads or interprets a graphics packet.
#include "native_menu_scene_proposal.h"
#include <bit>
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
struct NativeTitleCardDim {uint8_t alpha{};uint32_t caller{};};
inline bool captureNativeTitleCardDim(std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr,NativeTitleCardDim& out)noexcept{
 if((gpr[31]!=0x2eeb78u&&gpr[31]!=0x2eeba8u)||gpr[4]!=155||gpr[5]||gpr[6]||gpr[7]!=640||gpr[8]!=480||gpr[9]!=8||gpr[10]!=8||gpr[11]!=8||!nativeHudRange(gpr[29],4,ram.size()))return false;const auto a=nativeHudU32(ram,gpr[29]);if(a>128)return false;out={uint8_t(a),gpr[31]};return true;
}
inline NativeHudSceneSubmission nativeTitleCardDimDraw(const NativeTitleCardDim& s){auto a=nativeTitleModalNeutralMaterial();const auto& t=a->textures[0];NativeHudSceneSubmission d{};d.sourceFunction=0x2e8874u;d.gameCaller=s.caller;d.archive=a;d.contentId=a->identities[0];d.rect.destination={0,0,640,480};d.rect.source={0,0,1,1};d.rect.rgbaScale={8.f/128,8.f/128,8.f/128,s.alpha/128.f};d.rect.texture={t.texelOffset,t.paletteOffset,t.bitsPerTexel,t.width};d.rect.textureHeight=1;d.rect.depth=0xffff;return d;}
struct NativeTitleCardDrawGroup {uint32_t slot{};size_t end{};};
inline bool composeNativeTitleCard(uint64_t id,const NativeHudSceneFrame& source,std::span<const NativeTitleCardDrawGroup> groups,const std::optional<NativeTitleModalSolid>& solid,const std::optional<NativeTitleCardDim>& dim,std::shared_ptr<const NativeHudSceneFrame>& result)noexcept{
 try{struct Item{uint32_t slot;NativeHudSceneSubmission draw;};std::vector<Item> items;size_t first=0;for(const auto& g:groups){if(g.slot>=166||g.end<first||g.end>source.draws.size())return false;while(first<g.end)items.push_back({g.slot,source.draws[first++]});}if(first!=source.draws.size())return false;
 if(dim&&dim->alpha)items.push_back({155,nativeTitleCardDimDraw(*dim)});if(solid){auto solids=nativeTitleModalSolidFrame(id,*solid);for(auto& d:solids.draws)items.push_back({158,std::move(d)});}
 std::stable_sort(items.begin(),items.end(),[](const auto& a,const auto& b){return a.slot<b.slot;});NativeHudSceneFrame out{id,{}};for(auto& i:items){i.draw.ordinal=uint32_t(out.draws.size());out.draws.push_back(std::move(i.draw));}result=std::make_shared<const NativeHudSceneFrame>(std::move(out));return true;}catch(...){return false;}
}
struct NativeTitleModalFrame {uint64_t frameId{};std::shared_ptr<const NativeHudSceneFrame> ordered;std::optional<NativeTitleModalSolid> solid;size_t sprites{},glyphAttempts{},sentinels{},seals{};std::shared_ptr<const NativeHudSceneFrame> composed;size_t solidDraws{};bool cardScope{};uint32_t selection{},dialogType{},dialogMode{},cardAction{};};
inline bool coherentNativeTitleModalFrame(const NativeTitleModalFrame& f,uint64_t id)noexcept{
    if(!id||f.frameId!=id||!f.ordered||f.ordered->frameId!=id||!f.composed||f.composed->frameId!=id||f.composed->draws.size()!=f.ordered->draws.size()+f.solidDraws||f.glyphAttempts<f.sentinels||f.ordered->draws.size()!=f.sprites+f.glyphAttempts-f.sentinels||(!f.seals&&(f.sprites||f.glyphAttempts)))return false;
    for(size_t i=0;i<f.ordered->draws.size();++i){const auto& d=f.ordered->draws[i];if(d.ordinal!=i||!d.archive||d.entryIndex>=d.archive->textures.size()||d.entryIndex>=d.archive->identities.size()||!d.contentId||d.contentId!=d.archive->identities[d.entryIndex]||d.rect.depth!=0xffffu)return false;if(d.sourceFunction==0x2a6708u){if(d.archive->rootIndex!=NativeHudBuiltinFontRootIndex)return false;}else if(d.sourceFunction!=0x2a931cu||d.archive->rootIndex!=1075u||!nativeModalIconCaller(d.gameCaller))return false;}
    return true;
}
class NativeTitleModalCapture {
    NativeHudSceneCollector sprites_;NativeHudGlyphLiveBridge glyphs_;uint64_t frame_{};uint32_t sp_{},ra_{},pack_{};bool seen_{},active_{},returned_{},bad_{};size_t spriteCount_{},glyphCount_{},sealCount_{};std::optional<NativeTitleModalSolid> solid_;std::optional<NativeTitleCardDim> dim_;std::vector<NativeTitleCardDrawGroup> groups_;bool card_{},inner_{};uint32_t innerSp_{},innerRa_{},selection_{},dialogType_{},dialogMode_{},cardAction_{};
    void state(std::span<const uint8_t> ram,uint32_t object)noexcept{if(nativeHudRange(object,0x160,ram.size())){selection_=nativeHudU32(ram,object+0x12c);dialogType_=nativeHudU32(ram,object+0x15c);dialogMode_=nativeHudU32(ram,object+0x14c);cardAction_=nativeHudU32(ram,object+0x154);}}
    bool reject(const char* stage="unknown")noexcept{if(!bad_){static unsigned reports=0;if(reports++<20)std::fprintf(stderr,"[native-title-modal-capture] reject frame=%llu stage=%s seen=%u active=%u sprites=%zu glyphs=%zu seals=%zu\n",(unsigned long long)frame_,stage,unsigned(seen_),unsigned(active_),spriteCount_,glyphCount_,sealCount_);}bad_=true;return false;}
public:
    void reset(uint64_t id)noexcept{if(frame_){sprites_.abort(frame_);glyphs_.abort(frame_);}frame_=id;sp_=ra_=pack_=0;seen_=active_=returned_=bad_=false;spriteCount_=glyphCount_=sealCount_=0;solid_.reset();dim_.reset();groups_.clear();card_=inner_=false;innerSp_=innerRa_=selection_=dialogType_=dialogMode_=cardAction_=0;}
    bool active()const noexcept{return active_;}bool seen()const noexcept{return seen_;}bool bad()const noexcept{return bad_;}
    bool group(uint32_t slot)noexcept{try{if(!active_||bad_||slot>=166||sealCount_>=512)return reject("source-slot");const auto n=spriteCount_+glyphCount_-glyphs_.stats().sentinels;if(!groups_.empty()&&n<groups_.back().end)return reject("source-order");groups_.push_back({slot,n});++sealCount_;return true;}catch(...){return reject("source-slot-exception");}}
    bool beginCard(std::span<const uint8_t> ram,uint32_t object,uint32_t sp,uint32_t ra)noexcept{
        if(!frame_||seen_||!ra||(ra&3u)||(sp&15u)||sp<0x10080u||sp>=0x2000000u||object!=NativeModalMemoryCardObject||!nativeHudRange(object,0x178,ram.size())||!nativeHudRange(NativeModalTitleObject,0x19c,ram.size()))return reject("card-entry");pack_=nativeHudU32(ram,NativeModalTitleObject+0x198);if(!sprites_.begin(frame_)||!glyphs_.begin(frame_))return reject("card-assets");state(ram,object);sp_=sp;ra_=ra;seen_=active_=card_=true;return true;
    }
    bool endCard(uint32_t sp,uint32_t ra)noexcept{if(!active_||!card_||inner_||ra!=ra_||uint64_t(sp)+0x80!=sp_)return reject("card-return");active_=false;returned_=true;
        // A matched no-draw callback is not a visible modal owner. Abort only
        // its empty collectors; never discard rejected or actual draw attempts.
        if(!bad_&&!spriteCount_&&!glyphCount_&&!sealCount_&&!solid_&&(!dim_||!dim_->alpha)){sprites_.abort(frame_);glyphs_.abort(frame_);seen_=returned_=card_=false;dim_.reset();}
        return true;}
    bool cardTextEnd(std::span<const uint8_t> ram,uint32_t sp)noexcept{if(!card_||!nativeHudRange(uint64_t(sp)+0x70,4,ram.size()))return reject("card-text-return");return group(nativeHudU32(ram,sp+0x70));}
    bool cardDim(std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr)noexcept{if(!card_||dim_)return reject("card-dim-scope");NativeTitleCardDim d;if(!captureNativeTitleCardDim(ram,gpr,d))return reject("card-dim-source");dim_=d;return true;}
    bool begin(std::span<const uint8_t> ram,uint32_t object,uint32_t sp,uint32_t ra)noexcept{
        if(card_&&active_){if(inner_||!nativeModalCaller(ra)||object!=NativeModalMemoryCardObject||(sp&15u)||sp>=sp_)return reject("card-inner-entry");state(ram,object);inner_=true;innerSp_=sp;innerRa_=ra;return true;}
        if(!frame_||seen_||!nativeModalCaller(ra)||(sp&15u)||sp<0x100c0u||sp>=0x2000000u||object!=NativeModalMemoryCardObject||!nativeHudRange(object,0x178,ram.size())||!nativeHudRange(NativeModalTitleObject,0x19c,ram.size()))return reject("entry");
        pack_=nativeHudU32(ram,NativeModalTitleObject+0x198);if(!pack_||!sprites_.begin(frame_)||!glyphs_.begin(frame_))return reject("entry-assets");sp_=sp;ra_=ra;seen_=active_=true;return true;
    }
    bool end(uint32_t sp,uint32_t ra)noexcept{if(card_&&active_){if(!inner_||ra!=innerRa_||uint64_t(sp)+0xc0!=innerSp_)return reject("card-inner-return");inner_=false;return true;}if(!active_||ra!=ra_||uint64_t(sp)+0xc0!=sp_)return reject("return");active_=false;returned_=true;return true;}
    bool nativeSolid(std::span<const uint8_t> ram,uint32_t object,uint32_t arg2,uint32_t link)noexcept{
        if(!active_||solid_)return reject("solid-scope");NativeTitleModalSolid s;if(!captureNativeTitleModalSolid(ram,object,arg2,link,s))return reject("solid-source");s.caller=card_&&!inner_?0x2eefdcu:0x2ef50cu;solid_=s;return true;
    }
    bool sprite(const NativeMenuUiResource& r,uint32_t pc,std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr)noexcept{
        try{if(!active_||bad_||pc!=0x2a931cu||spriteCount_>=128)return reject();auto word=[&](uint32_t p,uint32_t& v){if(!nativeHudRange(p,4,ram.size()))return false;v=nativeHudU32(ram,p);return true;};const auto caller=nativeHudOuterCaller(gpr,word);if(!nativeModalIconCaller(caller))return reject();NativeHudRectArgs a{};NativeHudTexture t{};uint64_t id{};if(!captureNativeHudRectArgs(gpr,word,a)||a.depth!=0xffff||!readNativeHudGuestTexture(ram,a.zimAddress,t)||!nativeHudContentIdentity(ram,t,id))return reject();auto row=resolveNativeMenuUiRow(r,{1075u,pack_,{}},ram,t,id);if(!row)return reject("sprite-asset");NativeHudSceneSubmission d{uint32_t(spriteCount_),pc,caller,*row,id,r.archive,{}};if(!decodeNativeHudRect(a,r.archive->textures[*row],d.rect)||!sprites_.add(frame_,std::move(d)))return reject();++spriteCount_;return true;}catch(...){return reject();}
    }
    bool glyph(std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr)noexcept{if(!active_||bad_||gpr[31]!=0x2a6c7cu||glyphCount_>=4096)return reject("glyph-scope");NativeHudGlyphTraceData d{};if(!decodeNativeHudGlyphTrace(ram,gpr,d)||d.depth!=0xffff||!glyphs_.capture(frame_,spriteCount_,ram,gpr))return reject("glyph-source");++glyphCount_;return true;}
    bool seal(uint32_t producer,uint32_t pc,uint32_t address)noexcept{if(!active_||bad_||sealCount_>=512||address<0x4f9258u||address>=0x4f94f0u||(address&3u))return reject("seal-slot");if(!((producer==0x2bf9c8u&&(pc==0x2bfdf0u||pc==0x2bfe8cu||pc==0x2bff48u))||(producer==0x2dcea4u&&pc==0x2dd3fcu)||(producer==0x2afb70u&&pc==0x2b00ccu)))return reject("seal-producer");return group((address-0x4f9258u)/4u);}
    bool finish(const NativeHudBuiltinFont& font,std::shared_ptr<const NativeTitleModalFrame>& result)noexcept{
        result.reset();if(!seen_)return !bad_;if(bad_||active_||!returned_){sprites_.abort(frame_);glyphs_.abort(frame_);return false;}try{if(!sprites_.end(frame_,spriteCount_)||!glyphs_.end(frame_,spriteCount_,true))return false;auto s=sprites_.latest();auto g=glyphs_.latest();std::shared_ptr<const NativeHudSceneFrame> merged;if(!s||!g||!mergeNativeHudGlyphs(*s,font,*g,merged))return false;std::shared_ptr<const NativeHudSceneFrame> composed;if(!composeNativeTitleCard(frame_,*merged,groups_,solid_,dim_,composed))return reject("compose-unsealed");const auto n=composed->draws.size()-merged->draws.size();auto f=std::make_shared<const NativeTitleModalFrame>(NativeTitleModalFrame{frame_,std::move(merged),solid_,spriteCount_,glyphCount_,glyphs_.stats().sentinels,sealCount_,std::move(composed),n,card_,selection_,dialogType_,dialogMode_,cardAction_});if(!coherentNativeTitleModalFrame(*f,frame_))return false;result=std::move(f);return true;}catch(...){return false;}
    }
};
} // namespace drakengard
