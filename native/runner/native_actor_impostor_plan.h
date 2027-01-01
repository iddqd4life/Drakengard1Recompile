#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <vector>
#include <optional>
#include <memory>
#include "native_actor_scene.h"
namespace drakengard {
// One verified PAL semantic family, not a generic GS texture emulator.
// Fn28ef18 produces a transparent RGBA8 128x128 source, native depth24,
// origin=(1984,1984), zero GS depth. Fn28fee0 projects and clips each billboard.
// At 290240 save TEX0 from *t6 (validated guest bounds); at 29051c capture
// fp,s6,s1,s5,s2,s7,t6,s3,s4, stack words +10/+14/+18/+20.
// No raw packet bytes, guest pointers or guessed positions retained.
inline constexpr uint64_t nativeActorImpostorTexture=0x6a800a800ull;
inline constexpr uint64_t nativeActorImpostorTexture256=0x6a8012800ull;
struct NativeActorImpostorArgs {
    int32_t centerX{},centerY{},width{},height{},tileWidth{},textureHeight{},tiles{};
    uint32_t depth{},fog{},r{},g{},b{},a{},queueSlot{UINT32_MAX};
};
struct NativeActorImpostorSprite {
    int32_t x0{},y0{},x1{},y1{}; // main GS fixed16 numeric positions
    int32_t u0{},v0{},u1{},v1{}; // source texture fixed16 UV
    uint32_t depth{},rgba{}; uint8_t fog{};uint32_t queueSlot{UINT32_MAX};
};
template<size_t Tiles>
inline bool expandNativeActorImpostorTiles(const NativeActorImpostorArgs& in,std::array<NativeActorImpostorSprite,Tiles>& out) noexcept {
    // Exact 128-wide/128-high. Alpha128 uses PRIM336; live alpha1..127 uses
    // PRIM376 with ALPHA2 0x64|(alpha<<32), fixed source-over /128.
    // A different semantic family is unsupported rather than reinterpreted.
    static_assert(Tiles==2||Tiles==4);
    if(in.tiles!=int32_t(Tiles)||in.textureHeight!=int32_t(Tiles*64)||in.width<=0||in.width>=512||in.height<=1||in.height>=512||
       in.tileWidth!=in.width/int32_t(Tiles)||in.tileWidth<=0||in.centerX<0||in.centerX>65535||in.centerY<0||in.centerY>65535||
       in.depth>65535||in.queueSlot>0xa3u||in.fog!=255||in.r>255||in.g>255||in.b>255||(in.a==0||in.a>128))return false;
    const int32_t left=in.centerX-8*in.width,top=in.centerY-8*in.height+8,bottom=in.centerY+8*in.height-8;
    const int32_t right=left+16*int32_t(Tiles)*in.tileWidth;
    if(left<0||top<0||right>65535||bottom>65535||bottom<=top)return false;
    for(int i=0;i<int(Tiles);++i)out[i]={left+16*in.tileWidth*i,top,left+16*in.tileWidth*(i+1),bottom,
       8+1024*i,8,1016+1024*i,16*in.textureHeight-128,in.depth,
       in.r|(in.g<<8)|(in.b<<16)|(in.a<<24),uint8_t(in.fog),in.queueSlot};
    return true;
}
inline bool expandNativeActorImpostor(const NativeActorImpostorArgs& in,std::array<NativeActorImpostorSprite,2>& out) noexcept {
    return expandNativeActorImpostorTiles(in,out);
}
struct NativeActorImpostorSourceGroup {
    uint32_t sourceOrdinal{},primarySlot{UINT32_MAX},secondarySlot{UINT32_MAX},fogPacked{},firstSprite{},spriteCount{},nonzeroCalls{},clippedCalls{};
    uint32_t sourceSize{128};
    uint32_t zeroCalls{}; // actual 192 source consumers with zero fade
    bool unused192{}; // exact state-only odd OT tail remained unchanged through source frame
    uint32_t direct128Pairs{};
};
struct NativeActorImpostorFrame {
    uint64_t frameId{}; uint32_t sourceOrdinal{},sourcePrimarySlot{UINT32_MAX},sourceSecondarySlot{UINT32_MAX},fogPacked{};
    std::shared_ptr<const NativeActorSceneFrame> actors;
    std::vector<NativeActorImpostorSprite> sprites;
    std::vector<NativeActorImpostorSourceGroup> groups;
    uint32_t sourceSize{128};
    uint32_t direct128Pairs{};
};
// All original source slots are independently captured, and all consumer
// sprites bound to that source before the shared offscreen target is reused.
inline bool nativeActorImpostorGroupsValid(const NativeActorImpostorFrame& f)noexcept {
    if(!f.actors||f.frameId!=f.actors->frameId||f.groups.empty()||f.groups.size()>64||f.sprites.size()>256||
       f.groups.size()>f.actors->draws.size()-nativeActorWorldDrawCount(*f.actors))return false;
    size_t cursor=0;uint32_t prev=0;
    for(size_t n=0;n<f.groups.size();++n){const auto& g=f.groups[n];
        if((g.sourceSize!=128&&g.sourceSize!=192&&g.sourceSize!=256)||g.primarySlot<16||g.primarySlot>=142||(g.primarySlot&1)||g.secondarySlot!=g.primarySlot+1||g.primarySlot<=prev||
           (g.fogPacked>>24)!=1||g.firstSprite!=cursor||(g.sourceSize!=192&&(g.spriteCount&1))||g.spriteCount>f.sprites.size()-cursor||g.sourceOrdinal>=f.actors->draws.size())return false;
        const uint32_t tiles=g.sourceSize==192?1u:g.sourceSize==256?4u:2u;
        if(g.spriteCount%tiles||g.direct128Pairs>(g.sourceSize==128?g.spriteCount/2:0))return false;
        if(g.sourceSize==192){if(g.unused192){if(g.nonzeroCalls||g.zeroCalls||g.clippedCalls||g.spriteCount)return false;}else if((!g.nonzeroCalls&&!g.zeroCalls)||g.nonzeroCalls<g.clippedCalls||g.nonzeroCalls-g.clippedCalls!=g.spriteCount)return false;}else if(g.unused192)return false;
        if(g.sourceSize!=192&&(f.groups.size()>1||g.clippedCalls||!g.spriteCount)&&(!g.nonzeroCalls||g.nonzeroCalls<g.clippedCalls||g.nonzeroCalls-g.clippedCalls!=g.spriteCount/tiles))return false;
        if(!g.spriteCount&&g.sourceSize!=192&&(!g.clippedCalls||g.nonzeroCalls!=g.clippedCalls))return false;
        const auto& d=f.actors->draws[g.sourceOrdinal];if(!nativeActorIsOffscreen(d)||!d.passInputs.hasSlots||d.passInputs.primarySlot!=g.primarySlot||d.passInputs.secondarySlot!=g.secondarySlot)return false;
        for(size_t j=0;j<n;++j)if(f.groups[j].sourceOrdinal==g.sourceOrdinal)return false;
        for(size_t i=cursor;i<cursor+g.spriteCount;++i)if(f.sprites[i].queueSlot!=g.secondarySlot)return false;
        cursor+=g.spriteCount;prev=g.primarySlot;
    }
    size_t covered=0;for(const auto& g:f.groups)for(const auto& d:f.actors->draws)if(nativeActorIsOffscreen(d)&&d.passInputs.hasSlots&&d.passInputs.primarySlot==g.primarySlot&&d.passInputs.secondarySlot==g.secondarySlot)++covered;
    const auto& first=f.groups.front();return covered==f.actors->draws.size()-nativeActorWorldDrawCount(*f.actors)&&cursor==f.sprites.size()&&f.sourceOrdinal==first.sourceOrdinal&&f.sourcePrimarySlot==first.primarySlot&&f.sourceSecondarySlot==first.secondarySlot&&f.fogPacked==first.fogPacked&&f.sourceSize==first.sourceSize;
}
// A one-source view for the existing verified renderer. No texture survives
// from one group into a different source; only that group's own sprite list.
inline std::optional<NativeActorImpostorFrame> nativeActorImpostorGroupFrame(const NativeActorImpostorFrame& f,size_t n){
    if(!nativeActorImpostorGroupsValid(f)||n>=f.groups.size())return std::nullopt;const auto& g=f.groups[n];
    NativeActorImpostorFrame v{f.frameId,g.sourceOrdinal,g.primarySlot,g.secondarySlot,g.fogPacked,f.actors,{},{}};
    v.sourceSize=g.sourceSize;v.direct128Pairs=g.direct128Pairs;
    v.sprites.assign(f.sprites.begin()+g.firstSprite,f.sprites.begin()+g.firstSprite+g.spriteCount);return v;
}
enum class NativeActorImpostorReject : uint32_t { None,Inactive,Producer,SourceSetup,SourceHook,TextureRead,TextureCaller,TextureOverwritten,SpriteRead,SpriteArgs,SpriteOverflow,HookException,PendingTexture,MissingSetup,FrameMismatch,MultipleSources,MissingSource,MissingSprites,SourceSlots,ConsumerSlot,UnexpectedEmpty,AlphaBinding };
struct NativeActorImpostorRejectStats {
    NativeActorImpostorReject reason{};
    uint32_t producerCalls{},setupCalls{},textureCalls{},matchedTextures{},spriteCalls{},matchedSprites{},acceptedPairs{},spriteRejectMask{};
    uint32_t producerSlot{UINT32_MAX},producerWidth{},producerHeight{},sourceFbp{},sourceWidth{},sourceHeight{},sourceNear{},sourceFar{},sourceSlot{UINT32_MAX},sourceCaller{},sourceFog{},actorPrimary{UINT32_MAX},actorSecondary{UINT32_MAX},consumerSlot{UINT32_MAX};
    uint64_t lastTex0{};uint32_t alphaGateCalls{},alphaZero{},alphaNonzero{},alphaMin{UINT32_MAX},alphaMax{},alphaForeign{},lastAlphaSlot{UINT32_MAX};
    std::array<uint32_t,5> clipTaken{};std::array<uint32_t,5> clipLastValue{};
    NativeActorImpostorArgs firstBadArgs{},firstVariantArgs{};bool hasBadArgs{},pendingTexture{},hasSourceSetup{},hasVariantArgs{};
};
inline uint32_t nativeActorImpostorInvalidArgs(const NativeActorImpostorArgs& in)noexcept {
    uint32_t m=0;if(in.tiles!=2)m|=1u;if(in.textureHeight!=128)m|=2u;if(in.width<=0||in.width>=512||in.height<=1||in.height>=512)m|=4u;
    if(in.tileWidth!=in.width/2||in.tileWidth<=0)m|=8u;if(in.centerX<0||in.centerX>65535||in.centerY<0||in.centerY>65535)m|=16u;
    if(in.depth>65535)m|=32u;if(in.queueSlot>0xa3u)m|=64u;if(in.fog!=255)m|=128u;if(in.r>255||in.g>255||in.b>255)m|=256u;if((in.a==0||in.a>128))m|=512u;
    if(!m){const int32_t left=in.centerX-8*in.width,top=in.centerY-8*in.height+8,bottom=in.centerY+8*in.height-8,right=left+32*in.tileWidth;if(left<0||top<0||right>65535||bottom>65535||bottom<=top)m|=1024u;}
    return m;
}
class NativeActorImpostorCollector {
    struct Group {uint32_t slot{},fog{},alphaCalls{},alphaNonzero{},pairs{},lastAlpha{},clipped{},sourceSize{128};bool setup{},alphaPending{},alphaMismatch{};std::vector<NativeActorImpostorSprite> sprites;uint32_t producerCaller{},unusedRoot{},unusedTail{};std::array<uint64_t,2> unusedTag{};bool unusedObserved{},unusedVerified{};uint32_t direct128Pairs{},legacyRoot{},legacyCursor{},legacyTail{};};
    uint64_t id_{}; bool active_{},failed_{},texturePending_{}; uint64_t tex0_{};uint32_t pendingProducer_{UINT32_MAX};size_t spriteCount_{};
    std::vector<Group> groups_;NativeActorImpostorRejectStats stats_{};
    uint32_t pending192_{UINT32_MAX};bool drawn192_{},clipped192_{};
    void note(NativeActorImpostorReject r)noexcept{if(stats_.reason==NativeActorImpostorReject::None)stats_.reason=r;}
    static void bump(uint32_t& n)noexcept{if(n!=UINT32_MAX)++n;}
    Group* group(uint32_t slot)noexcept{for(auto& x:groups_)if(x.slot==slot)return &x;return nullptr;}
public:
    const NativeActorImpostorRejectStats& rejectStats()const noexcept{return stats_;}
    // Current verified source FBO transaction only, before any consumer or
    // later source uses this slot. No new setup or synthetic packet state.
    std::optional<uint32_t> directOrdinarySourceSize(uint64_t id,uint32_t primary,uint32_t secondary)const noexcept {
        if(!active_||id!=id_||failed_||pendingProducer_!=UINT32_MAX||pending192_!=UINT32_MAX||groups_.empty()||texturePending_||stats_.reason!=NativeActorImpostorReject::None)return {};
        const auto& g=groups_.back();if(primary<16u||primary>=142u||(primary&1u)||secondary!=primary+1u||g.slot!=primary||!g.setup||(g.sourceSize!=128u&&g.sourceSize!=256u)||g.alphaCalls||g.alphaPending||g.alphaMismatch||g.pairs||g.clipped||!g.sprites.empty()||stats_.producerSlot!=primary||stats_.producerWidth!=g.sourceSize||stats_.producerHeight!=g.sourceSize||stats_.sourceFbp!=320u||stats_.sourceWidth!=g.sourceSize||stats_.sourceHeight!=g.sourceSize||stats_.sourceSlot!=primary||stats_.sourceNear!=0u||stats_.sourceFar!=0x47c35000u||stats_.sourceCaller!=0x28fea4u)return {};
        return g.sourceSize;
    }
    // The exact 256 source setup transaction finished before its authored
    // restore caller 19e244. A later source group or rejection cannot authorize it.
    std::optional<uint32_t> source256RestoreSlot(uint64_t id)const noexcept {
        if(!active_||id!=id_||failed_||pendingProducer_!=UINT32_MAX||groups_.empty()||texturePending_||stats_.reason!=NativeActorImpostorReject::None)return {};
        const auto& g=groups_.back();
        if(!g.setup||g.sourceSize!=256u||g.alphaCalls||g.pairs||g.clipped||!g.sprites.empty()||stats_.producerWidth!=256u||stats_.producerHeight!=256u||stats_.producerSlot!=g.slot||stats_.sourceFbp!=320u||stats_.sourceWidth!=256u||stats_.sourceHeight!=256u||stats_.sourceSlot!=g.slot||stats_.sourceNear!=0u||stats_.sourceFar!=0x47c35000u||stats_.sourceCaller!=0x28fea4u)return {};
        return g.slot;
    }
    // The real previous original 128 call published its final allocator and
    // builder state. Only repeat calls for that same slot can use compact
    // native append: the first original packet/terminal is retained.
    void noteLegacy128Closed(uint64_t id,uint32_t slot,uint32_t root,uint32_t cursor,uint32_t tail)noexcept {
        if(!active_||id!=id_||failed_||groups_.empty()||texturePending_||stats_.reason!=NativeActorImpostorReject::None)return;
        auto& g=groups_.back();if(g.slot+1!=slot||g.sourceSize!=128||!g.setup||g.alphaPending||g.alphaMismatch||g.pairs<=g.direct128Pairs)return;
        g.legacyRoot=root;g.legacyCursor=cursor;g.legacyTail=tail;
    }
    bool direct128Repeat(uint64_t id,const NativeActorImpostorArgs& args,uint32_t root,uint32_t cursor,uint32_t tail)noexcept {
        if(!active_||id!=id_||failed_||pendingProducer_!=UINT32_MAX||pending192_!=UINT32_MAX||groups_.empty()||texturePending_||stats_.reason!=NativeActorImpostorReject::None||stats_.alphaForeign)return false;
        auto& g=groups_.back();if(!g.setup||g.sourceSize!=128||g.slot+1!=args.queueSlot||g.alphaMismatch||!g.alphaPending||g.lastAlpha!=args.a||g.pairs<=g.direct128Pairs||g.legacyRoot!=root||g.legacyCursor!=cursor||g.legacyTail!=tail||spriteCount_>254||g.sprites.size()>254)return false;
        std::array<NativeActorImpostorSprite,2> pair{};if(!expandNativeActorImpostor(args,pair))return false;
        // Reserve before mutating counters; allocation failure leaves old caller unrestricted.
        try{g.sprites.reserve(g.sprites.size()+2);}catch(...){return false;}
        g.sprites.insert(g.sprites.end(),pair.begin(),pair.end());spriteCount_+=2;g.alphaPending=false;bump(g.pairs);bump(g.direct128Pairs);
        tex0_=nativeActorImpostorTexture;stats_.lastTex0=tex0_;bump(stats_.textureCalls);bump(stats_.matchedTextures);bump(stats_.spriteCalls);bump(stats_.matchedSprites);bump(stats_.acceptedPairs);return true;
    }
    void observeSource(uint64_t id,uint32_t fbp,uint32_t width,uint32_t height,uint32_t nearWord,uint32_t farWord,uint32_t slot,uint32_t caller)noexcept{
        if(!active_||id!=id_)return;stats_.sourceFbp=fbp;stats_.sourceWidth=width;stats_.sourceHeight=height;stats_.sourceNear=nearWord;stats_.sourceFar=farWord;stats_.sourceSlot=slot;stats_.sourceCaller=caller;
    }
    void observeTextureRaw(uint64_t id,uint64_t tex0)noexcept{if(active_&&id==id_)stats_.lastTex0=tex0;}
    void observeAlpha(uint64_t id,uint32_t slot,uint32_t alpha)noexcept{
        if(!active_||id!=id_)return;auto* g=slot>=17&&(slot&1)?group(slot-1):nullptr;if(!g||!g->setup){bump(stats_.alphaForeign);return;}
        bump(stats_.alphaGateCalls);bump(g->alphaCalls);stats_.lastAlphaSlot=slot;if(alpha==0)bump(stats_.alphaZero);else{bump(stats_.alphaNonzero);bump(g->alphaNonzero);}
        if(alpha<stats_.alphaMin)stats_.alphaMin=alpha;if(alpha>stats_.alphaMax)stats_.alphaMax=alpha;
        // Each nonzero call must terminate in exactly one sprite pair or a
        // verified early-return clip before reusing this source slot.
        if(g->alphaPending)g->alphaMismatch=true;
        g->lastAlpha=alpha;g->alphaPending=alpha!=0;if(alpha>128)g->alphaMismatch=true;
    }
    void observeClip(uint64_t id,uint32_t kind,uint32_t raw)noexcept{if(!active_||id!=id_||kind>=stats_.clipTaken.size())return;bump(stats_.clipTaken[kind]);stats_.clipLastValue[kind]=raw;}
    bool clipped(uint64_t id,uint32_t slot,uint32_t alpha,uint32_t raw,uint32_t kind=0)noexcept {
        if(!active_||id!=id_)return false;
        auto* g=slot>=17&&(slot&1)?group(slot-1):nullptr;
        // 29001c branches on nonzero. 2900ac/2900b8 test the
        // signed width/height against 512 and branch on slti == 0.
        const bool exact=(kind==0&&raw==1)||((kind==2||kind==3)&&raw==0);
        if(!exact||!g||!g->setup||!g->alphaPending||alpha==0||alpha>128||alpha!=g->lastAlpha||texturePending_){failed_=true;note(NativeActorImpostorReject::AlphaBinding);return false;}
        g->alphaPending=false;bump(g->clipped);return true;
    }
    void begin(uint64_t id){id_=id;active_=id!=0;failed_=false;texturePending_=false;pendingProducer_=UINT32_MAX;tex0_=0;spriteCount_=0;groups_.clear();stats_={};pending192_=UINT32_MAX;drawn192_=clipped192_=false;}
    void invalidate(uint64_t id,NativeActorImpostorReject why=NativeActorImpostorReject::HookException) noexcept{if(active_&&id==id_){failed_=true;note(why);}}
    bool producer(uint64_t id,uint32_t slot,uint32_t width,uint32_t height){
        if(!active_||id!=id_)return false;bump(stats_.producerCalls);stats_.producerSlot=slot;stats_.producerWidth=width;stats_.producerHeight=height;
        if(pendingProducer_!=UINT32_MAX||group(slot)||groups_.size()>=64||slot<16u||slot>0xa2u||(slot&1u)||width!=128||height!=128){failed_=true;note(NativeActorImpostorReject::Producer);return false;}
        groups_.push_back(Group{slot});pendingProducer_=slot;return true;
    }
    // The 256 producer has a separate, exact original call site. Its
    // consumers remain unverified until the four-tile proof is available.
    bool producer256(uint64_t id,uint32_t slot,uint32_t width,uint32_t height,uint32_t returnPc){
        if(!active_||id!=id_)return false;bump(stats_.producerCalls);stats_.producerSlot=slot;stats_.producerWidth=width;stats_.producerHeight=height;
        if(returnPc!=0x19e214u||width!=256||height!=256||pendingProducer_!=UINT32_MAX||group(slot)||groups_.size()>=64||slot<16u||slot>0xa2u||(slot&1u)){
            failed_=true;note(NativeActorImpostorReject::Producer);return false;
        }
        Group g{slot};g.sourceSize=256;groups_.push_back(std::move(g));pendingProducer_=slot;return true;
    }
    bool producer192(uint64_t id,uint32_t slot,uint32_t width,uint32_t height,uint32_t caller){
        if(!active_||id!=id_)return false;bump(stats_.producerCalls);stats_.producerSlot=slot;stats_.producerWidth=width;stats_.producerHeight=height;
        if((caller!=0x207934u&&caller!=0x1cf878u)||width!=192||height!=192||pendingProducer_!=UINT32_MAX||group(slot)||groups_.size()>=64||slot<16u||slot>0xa2u||(slot&1u)){failed_=true;note(NativeActorImpostorReject::Producer);return false;}
        Group g{slot};g.sourceSize=192;g.producerCaller=caller;groups_.push_back(std::move(g));pendingProducer_=slot;return true;
    }
    // 207d20 stores the state-only packet terminal for this odd slot. 290d38
    // appends an actual consumer by changing that same terminal. Snapshot both
    // root and reserved terminal bytes; compare at the complete field source return.
    void unused192Baseline(uint64_t id,uint32_t slot,uint32_t root,uint32_t tail,std::array<uint64_t,2> tag)noexcept{
        if(!active_||id!=id_||!(slot&1)||slot<17)return;auto* g=group(slot-1);
        if(!g||g->producerCaller!=0x207934u||!g->setup||g->sourceSize!=192)return;
        if(g->unusedObserved){g->unusedRoot=0;return;}g->unusedObserved=true;g->unusedRoot=root;g->unusedTail=tail;g->unusedTag=tag;
    }
    void unused192Finish(uint64_t id,uint32_t slot,uint32_t root,uint32_t tail,std::array<uint64_t,2> tag)noexcept{
        if(!active_||id!=id_||!(slot&1)||slot<17)return;auto* g=group(slot-1);
        if(g&&g->sourceSize==192&&g->producerCaller==0x207934u&&g->unusedObserved&&g->unusedRoot&&g->unusedRoot==root&&g->unusedTail==tail&&g->unusedTag==tag&&!g->alphaCalls&&!g->pairs&&!g->clipped&&g->sprites.empty())g->unusedVerified=true;
    }
    bool consumer192Begin(uint64_t id,uint32_t slot,uint32_t alpha,uint32_t caller,uint32_t mode){
        if(!active_||id!=id_)return false;auto* g=slot>=17&&(slot&1)?group(slot-1):nullptr;
        if((caller!=0x1cfee4u&&caller!=0x1cfd1cu)||mode!=1||!g||!g->setup||g->sourceSize!=192||pending192_!=UINT32_MAX||alpha>128){failed_=true;note(NativeActorImpostorReject::ConsumerSlot);return false;}
        bump(g->alphaCalls);if(alpha)bump(g->alphaNonzero);g->lastAlpha=alpha;pending192_=slot;drawn192_=clipped192_=false;return true;
    }
    void consumer192Clip(uint64_t id,uint32_t slot){if(active_&&id==id_&&pending192_==slot&&!drawn192_)clipped192_=true;}
    bool consumer192Draw(uint64_t id,uint32_t slot,int32_t cx,int32_t cy,int32_t hx,int32_t hy,uint32_t depth,uint32_t fog,uint32_t r,uint32_t g0,uint32_t b,uint32_t a,int32_t umax,int32_t vmax){
        if(!active_||id!=id_)return false;auto* g=slot>=17&&(slot&1)?group(slot-1):nullptr;
        if(!g||pending192_!=slot||drawn192_||clipped192_||g->sourceSize!=192||g->lastAlpha!=a||a>128||depth>65535||fog>255||r>255||g0>255||b>255||hx<0||hy<0||hx>=4096||hy>=4096||cx<hx||cy<hy||cx+hx>65535||cy+hy>65535||umax!=184*16||vmax!=184*16||spriteCount_>=256){failed_=true;note(NativeActorImpostorReject::SpriteArgs);return false;}
        drawn192_=true;if(a&&hx&&hy){g->sprites.push_back({cx-hx,cy-hy,cx+hx,cy+hy,8,8,umax,vmax,depth,r|(g0<<8)|(b<<16)|(a<<24),uint8_t(fog),slot});++spriteCount_;bump(g->pairs);}
        else if(a)bump(g->clipped);return true;
    }
    bool consumer192End(uint64_t id,uint32_t slot){if(!active_||id!=id_)return false;auto* g=slot>=17&&(slot&1)?group(slot-1):nullptr;if(!g||pending192_!=slot||(!drawn192_&&!clipped192_)){failed_=true;note(NativeActorImpostorReject::AlphaBinding);return false;}if(clipped192_&&g->lastAlpha)bump(g->clipped);pending192_=UINT32_MAX;return true;}
    bool sourceSetup(uint64_t id,uint32_t fbp,uint32_t width,uint32_t height,uint32_t nearWord,uint32_t farWord,uint32_t slot,uint32_t fogPacked){
        if(!active_||id!=id_||fbp!=320)return false;bump(stats_.setupCalls);stats_.sourceFog=fogPacked;auto* g=group(slot);
        if(!g||g->setup||width!=g->sourceSize||height!=g->sourceSize||nearWord!=0u||farWord!=0x47c35000u||pendingProducer_!=slot||(fogPacked>>24u)!=1u){failed_=true;note(NativeActorImpostorReject::SourceSetup);return false;}
        g->setup=true;g->fog=fogPacked;pendingProducer_=UINT32_MAX;stats_.hasSourceSetup=true;return true;
    }
    static bool sourceTexture(uint64_t tex)noexcept{return tex==nativeActorImpostorTexture||tex==nativeActorImpostorTexture256;}
    void texture(uint64_t id,uint64_t tex0){if(active_&&id==id_){bump(stats_.textureCalls);if(texturePending_&&sourceTexture(tex0_)){failed_=true;note(NativeActorImpostorReject::TextureOverwritten);}tex0_=tex0;stats_.lastTex0=tex0;texturePending_=true;if(sourceTexture(tex0))bump(stats_.matchedTextures);}}
    void sprite(uint64_t id,const NativeActorImpostorArgs& args){
        if(!active_||id!=id_)return;bump(stats_.spriteCalls);if(!texturePending_)return;texturePending_=false;
        // Diagnostic only. This texture is not authorized for rendering.
        if(tex0_==nativeActorImpostorTexture256&&!stats_.hasVariantArgs){stats_.hasVariantArgs=true;stats_.firstVariantArgs=args;}
        if(!sourceTexture(tex0_))return;bump(stats_.matchedSprites);
        const uint32_t size=tex0_==nativeActorImpostorTexture256?256u:128u;
        auto* g=args.queueSlot>=17&&(args.queueSlot&1)?group(args.queueSlot-1):nullptr;if(!g||!g->setup||g->sourceSize!=size){failed_=true;stats_.consumerSlot=args.queueSlot;note(NativeActorImpostorReject::ConsumerSlot);return;}
        if(size==256){
            std::array<NativeActorImpostorSprite,4> tiles{};
            if(!expandNativeActorImpostorTiles(args,tiles)||spriteCount_>252){failed_=true;note(NativeActorImpostorReject::SpriteArgs);return;}
            if(g->alphaPending||g->alphaCalls){g->alphaMismatch=true;failed_=true;note(NativeActorImpostorReject::AlphaBinding);return;}
            g->sprites.insert(g->sprites.end(),tiles.begin(),tiles.end());spriteCount_+=4;bump(g->pairs);bump(g->alphaNonzero);bump(stats_.acceptedPairs);return;
        }
        std::array<NativeActorImpostorSprite,2> pair{};
        if(!expandNativeActorImpostor(args,pair)||spriteCount_>=256){failed_=true;const auto mask=nativeActorImpostorInvalidArgs(args);if(!stats_.hasBadArgs){stats_.hasBadArgs=true;stats_.firstBadArgs=args;stats_.spriteRejectMask=mask;}note(mask?NativeActorImpostorReject::SpriteArgs:NativeActorImpostorReject::SpriteOverflow);return;}
        if(!g->alphaPending||g->lastAlpha!=args.a)g->alphaMismatch=true;g->alphaPending=false;
        g->sprites.insert(g->sprites.end(),pair.begin(),pair.end());spriteCount_+=2;bump(g->pairs);bump(stats_.acceptedPairs);
    }
    bool finishEmpty(uint64_t id){if(!active_||id!=id_){note(NativeActorImpostorReject::Inactive);return false;}active_=false;stats_.pendingTexture=texturePending_&&sourceTexture(tex0_);const bool ok=!failed_&&groups_.empty()&&!spriteCount_&&!stats_.pendingTexture;if(!ok)note(NativeActorImpostorReject::UnexpectedEmpty);return ok;}
    std::optional<NativeActorImpostorFrame> end(uint64_t id,std::shared_ptr<const NativeActorSceneFrame> frame){
        if(!active_||id!=id_){note(NativeActorImpostorReject::Inactive);return std::nullopt;}active_=false;stats_.pendingTexture=texturePending_&&sourceTexture(tex0_);
        if(failed_||pending192_!=UINT32_MAX)return std::nullopt;if(stats_.pendingTexture){note(NativeActorImpostorReject::PendingTexture);return std::nullopt;}
        if(groups_.empty()||pendingProducer_!=UINT32_MAX){note(NativeActorImpostorReject::MissingSetup);return std::nullopt;}if(!frame||frame->frameId!=id){note(NativeActorImpostorReject::FrameMismatch);return std::nullopt;}
        const auto offscreen=frame->draws.size()-nativeActorWorldDrawCount(*frame);
        // Report the first offscreen draw that cannot be bound to a producer.
        for(const auto& d:frame->draws)if(nativeActorIsOffscreen(d)){
            bool matched=false;for(const auto& g:groups_)if(d.passInputs.hasSlots&&d.passInputs.primarySlot==g.slot&&d.passInputs.secondarySlot==g.slot+1){matched=true;break;}
            if(!matched){stats_.actorPrimary=d.passInputs.hasSlots?d.passInputs.primarySlot:UINT32_MAX;stats_.actorSecondary=d.passInputs.hasSlots?d.passInputs.secondarySlot:UINT32_MAX;note(NativeActorImpostorReject::SourceSlots);return std::nullopt;}
        }if(!offscreen){note(NativeActorImpostorReject::MissingSource);return std::nullopt;}if(offscreen<groups_.size()){note(NativeActorImpostorReject::MultipleSources);return std::nullopt;}
        std::sort(groups_.begin(),groups_.end(),[](const auto& a,const auto& b){return a.slot<b.slot;});
        NativeActorImpostorFrame out{};out.frameId=id;out.actors=frame;out.groups.reserve(groups_.size());out.sprites.reserve(spriteCount_);
        for(const auto& g:groups_){
            if(!g.setup){note(NativeActorImpostorReject::MissingSetup);return std::nullopt;}
            // Until the complete 256 consumer family is verified, even an
            // entirely clipped 256 producer cannot authorize publication.
            if(g.sourceSize==256&&(g.sprites.empty()||g.alphaMismatch||g.alphaPending||g.alphaCalls)){note(NativeActorImpostorReject::ConsumerSlot);return std::nullopt;}
            if(g.sourceSize!=192&&g.sprites.empty()&&(!g.clipped||g.clipped!=g.alphaNonzero)){note(NativeActorImpostorReject::MissingSprites);return std::nullopt;}
            // Stronger gate for newly supported multi-source only; existing
            // single-source offline fixtures need not synthesize alpha events.
            if(g.sourceSize==128&&(groups_.size()>1||g.clipped||g.sprites.empty())&&(stats_.alphaForeign||!g.alphaCalls||g.alphaMismatch||g.alphaPending||g.pairs+g.clipped!=g.alphaNonzero)){note(NativeActorImpostorReject::AlphaBinding);return std::nullopt;}
            if(g.sourceSize==192&&((!g.alphaCalls&&!g.unusedVerified)||g.pairs+g.clipped!=g.alphaNonzero)){note(NativeActorImpostorReject::AlphaBinding);return std::nullopt;}
            size_t ordinal=SIZE_MAX;
            for(size_t i=0;i<frame->draws.size();++i){const auto& d=frame->draws[i];if(!nativeActorIsOffscreen(d))continue;const auto& p=d.passInputs;stats_.actorPrimary=p.hasSlots?p.primarySlot:UINT32_MAX;stats_.actorSecondary=p.hasSlots?p.secondarySlot:UINT32_MAX;
                if(p.hasSlots&&p.primarySlot==g.slot&&p.secondarySlot==g.slot+1&&ordinal==SIZE_MAX)ordinal=i;}
            if(ordinal==SIZE_MAX){note(NativeActorImpostorReject::SourceSlots);return std::nullopt;}
            out.groups.push_back({uint32_t(ordinal),g.slot,g.slot+1,g.fog,uint32_t(out.sprites.size()),uint32_t(g.sprites.size()),g.alphaNonzero,g.clipped,g.sourceSize,g.sourceSize==192?g.alphaCalls-g.alphaNonzero:0u,g.unusedVerified,g.direct128Pairs});out.sprites.insert(out.sprites.end(),g.sprites.begin(),g.sprites.end());
        }
        const auto& first=out.groups.front();out.sourceOrdinal=first.sourceOrdinal;out.sourcePrimarySlot=first.primarySlot;out.sourceSecondarySlot=first.secondarySlot;out.fogPacked=first.fogPacked;out.sourceSize=first.sourceSize;
        if(!nativeActorImpostorGroupsValid(out)){note(NativeActorImpostorReject::ConsumerSlot);return std::nullopt;}return out;
    }
};
// Reference for the exact originally observed fade family; zero alpha is
// skipped by fn19EA90 and remains unsupported for emitted sprites.
inline bool nativeActorImpostorPixelRef(std::array<uint8_t,4> tex,std::array<uint8_t,4> tint,
                                       std::array<uint8_t,4> dst,std::array<uint8_t,4>& out)noexcept {
    out=dst;if(tint[3]==0||tint[3]>128)return false;
    std::array<uint32_t,4> raw{};for(size_t i=0;i<4;++i){const auto v=(uint32_t(tex[i])*tint[i])>>7u;raw[i]=v>255?255:v;}
    if(raw[3]<6)return false;
    for(size_t i=0;i<3;++i){int src=int(raw[i]*255u>>8u);int v=src;
        if(tint[3]!=128){const int n=(src-int(dst[i]))*int(tint[3]);const int q=n>=0?n/128:-((-n+127)/128);v=int(dst[i])+q;}
        out[i]=uint8_t(v<0?0:v>255?255:v);}
    out[3]=uint8_t(raw[3]);return true;
}
// Shader for the main native compositor. Each semantic rect is emitted as two
// GL triangles, with noperspective UVs and shared scene GL_LEQUAL + writes;
// source CT32 texture uses nearest, modulate raw channels /128 and GEQUAL A6.
// Screen origin=(1728,1808); viewport=(640,480), texture source flipped Y.
inline constexpr const char* nativeActorImpostorVertex=R"GLSL(#version 330 core
uniform vec4 uRect; uniform vec4 uUv;
uniform vec2 uOrigin,uSize;
noperspective out vec2 uv;
void main(){
 const vec2 p[6]=vec2[6](vec2(0,0),vec2(1,0),vec2(1,1),vec2(0,0),vec2(1,1),vec2(0,1));
 vec2 t=p[gl_VertexID]; vec2 xy=(mix(uRect.xy,uRect.zw,t)/16.0-uOrigin)*2.0/uSize-1.0;
 gl_Position=vec4(xy.x,-xy.y,0,1);uv=mix(uUv.xy,uUv.zw,t)/16.0;
})GLSL";

}

