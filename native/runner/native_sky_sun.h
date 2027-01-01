#pragma once
// Original slot11 two-image sky glow source. No GS packet/VRAM input.
#include "native_display_transaction_completion.h"
#include "native_sky_assets.h"
namespace drakengard {
inline constexpr uint32_t nativeSunExtent=0x14c0u,nativeSunBinding=0x466cf4u;
inline constexpr std::array<uint32_t,2> nativeSunPixels{0x1e0u,0xaa0u},nativeSunPalettes{0x1360u,0x1460u};
inline constexpr uint64_t nativeSunContent=0x77d2e34e44d189b7ull;
inline uint64_t nativeSunPayloadIdentity(std::span<const uint8_t> b)noexcept{
    if(b.size()!=nativeSunExtent)return 0;uint64_t h=14695981039346656037ull;
    for(auto offset:nativeSunPixels)for(auto v:b.subspan(offset,0x800))h=(h^v)*1099511628211ull;
    for(auto offset:nativeSunPalettes)for(auto v:b.subspan(offset,0x40))h=(h^v)*1099511628211ull;return h;
}
struct NativeSkySunAsset {std::vector<uint8_t> bytes;};
inline bool nativeSunSourceLayout(std::span<const uint8_t> b)noexcept{
    if(b.size()!=nativeSunExtent||nativeHudU32(b,0)!=0x4d495a77u||nativeHudU32(b,8)!=2||nativeHudU32(b,12)!=2||nativeHudU32(b,16)!=0x20||nativeHudU32(b,20)!=0x70)return false;
    for(unsigned i=0;i<2;++i){const uint32_t t=0x20+i*0x28,p=0x70+i*0x10;
        if(nativeHudU32(b,t)!=nativeSunPixels[i]-0xa0||nativeHudU16(b,t+12)!=64||nativeHudU16(b,t+14)!=64||nativeHudU32(b,t+20)!=0x800||
           nativeHudU64(b,t+24)!=0x2006c6859940aec0ull||nativeHudU32(b,p)!=nativeSunPalettes[i]-0xa0||nativeHudU32(b,p+4)!=0x40||nativeHudU64(b,p+8)!=0x2006c68001400000ull)return false;}
    return nativeSunPayloadIdentity(b)==nativeSunContent;
}
class NativeSkySunLiveSlot {
    std::mutex mutex_;uint32_t source_{},binding_{},pendingSource_{};std::shared_ptr<const NativeSkySunAsset> asset_,pending_;
public:
    void prepare(std::span<const uint8_t> ram,uint32_t slot,uint32_t source,uint32_t ra)noexcept{
        if(slot!=11)return;try{std::lock_guard lock(mutex_);asset_.reset();pending_.reset();source_=binding_=pendingSource_=0;
            if(ra!=0x19f9f8u||source<0x10000u||!nativeHudRange(source,nativeSunExtent,ram.size()))return;
            auto b=ram.subspan(source,nativeSunExtent);if(!nativeSunSourceLayout(b))return;
            pending_=std::make_shared<const NativeSkySunAsset>(NativeSkySunAsset{{b.begin(),b.end()}});pendingSource_=source;
        }catch(...){}
    }
    void commit(std::span<const uint8_t> ram,uint32_t slot,uint32_t binding)noexcept{
        if(slot!=11)return;try{std::lock_guard lock(mutex_);if(!pending_||!binding||!nativeHudRange(nativeSunBinding,4,ram.size())||nativeHudU32(ram,nativeSunBinding)!=binding){pending_.reset();pendingSource_=0;asset_.reset();source_=binding_=0;return;}
            asset_=std::move(pending_);source_=pendingSource_;binding_=binding;pendingSource_=0;std::fprintf(stderr,"[native-sky-sun-source] slot=11 source=%x binding=%x id=%016llx\n",source_,binding_,(unsigned long long)nativeSunContent);
        }catch(...){}
    }
    std::shared_ptr<const NativeSkySunAsset> selected(std::span<const uint8_t> ram)noexcept{
        try{std::lock_guard lock(mutex_);if(!asset_||!nativeHudRange(nativeSunBinding,4,ram.size())||nativeHudU32(ram,nativeSunBinding)!=binding_||!nativeHudRange(source_,nativeSunExtent,ram.size()))return {};
            // Mutable relocation headers deliberately excluded; exact authored
            // texel/CLUT payload must remain the same for current binding.
            if(nativeSunPayloadIdentity(ram.subspan(source_,nativeSunExtent))!=nativeSunContent)return {};return asset_;
        }catch(...){return {};}
    }
};
inline NativeSkySunLiveSlot nativeSkySunLiveSlot;
struct NativeSkySunVertex {uint16_t x{},y{},u{},v{};};
struct NativeSkySunFrame {uint64_t frameId{};NativeDisplayKey owner;std::shared_ptr<const NativeSkySunAsset> asset;std::array<std::array<NativeSkySunVertex,4>,2> quads{};};
struct NativeSkySunSource {uint32_t pc{},sp{},gp{},slot{},staticVertices{},sourceBase{},projectionResult{};};
inline bool nativeSkySunEnabled()noexcept{static const bool on=[](){const auto* p=std::getenv("DRAKENGARD_NATIVE_SUN_DIRECT");return p&&p[0]=='1'&&!p[1];}();const auto* root=std::getenv("DRAKENGARD_NATIVE_SKY_PACKET_DIRECT");return on&&root&&root[0]=='1'&&!root[1]&&nativeSkyRuntimeAssetsEnabled();}
inline bool nativeSkySunMapGate(std::span<const uint8_t> ram,uint32_t gp,bool& wanted)noexcept{
    wanted=false;if(gp<0x218cu||!nativeHudRange(gp-0x218cu,4,ram.size())||!nativeHudRange(nativeSunBinding,4,ram.size()))return false;
    auto map=nativeHudU32(ram,gp-0x218cu);if(map<0x10000u||!nativeHudRange(map,0xc0,ram.size()))return false;
    wanted=bool(nativeHudU32(ram,map+0xb0u)&0x10u)&&nativeHudU32(ram,nativeSunBinding)!=0;return true;
}
inline bool nativeSkySunOwner(const NativeDisplayKey& k,std::span<const uint8_t> ram)noexcept{return k&&ram.size()==0x2000000u&&nativeHudU32(ram,k.object+0x120u)==0x53e148u&&nativeHudU32(ram,0x4f9250u)==k.root;}
inline bool nativeSkySunCaller(const NativeSkySunSource& s,std::span<const uint8_t> ram)noexcept{
    return s.slot==0&&s.sourceBase==0x466cc8u&&s.staticVertices==0x466ec0u&&s.sp>=0x10000u&&!(s.sp&15u)&&nativeHudRange(s.sp,0x40,ram.size())&&nativeHudU64(ram,s.sp+0x20u)==0x22da98u;
}
inline std::optional<NativeSkySunFrame> prepareNativeSkySun(const NativeDisplayKey& k,const NativeSkySunSource& s,
    std::span<const uint8_t> ram,std::span<const uint8_t> scratch,NativeSkySunLiveSlot& live)noexcept{
    bool wanted=false;if(s.pc!=0x22d8f8u||s.projectionResult!=0||!nativeSkySunOwner(k,ram)||!nativeSkySunCaller(s,ram)||
       !nativeSkySunMapGate(ram,s.gp,wanted)||!wanted||scratch.size()!=0x4000u)return {};
    auto asset=live.selected(ram);if(!asset)return {};
    constexpr std::array<uint32_t,4> uv{0x00080008u,0x000803f8u,0x03f80008u,0x03f803f8u};
    NativeSkySunFrame result{k.frame,k,std::move(asset)};
    for(unsigned layer=0;layer<2;++layer)for(unsigned j=0;j<4;++j){if(nativeHudU32(ram,0x466f00u+4*j)!=uv[j])return {};
        const auto xy=nativeHudU32(scratch,(layer==0?0x130u:0x120u)+4*j);result.quads[layer][j]={uint16_t(xy),uint16_t(xy>>16),uint16_t(uv[j]),uint16_t(uv[j]>>16)};}
    return result;
}
// Primary source proof: exactly one wrapper gate when called; explicit cull or
// exact two-quad capture if enabled. No wrapper on a primary frame means the
// original direct caller14141c was not reached. Unknown/duplicate rejects.
class NativeSkySunCollector {
    uint64_t frame_{};bool gate_{},wanted_{},complete_{},bad_{};NativeDisplayKey key_{};std::optional<NativeSkySunFrame> pending_;std::shared_ptr<const NativeSkySunFrame> latest_;
public:
    void begin(uint64_t f)noexcept{frame_=f;gate_=wanted_=complete_=bad_=false;key_={};pending_.reset();latest_.reset();}
    bool expect(const NativeDisplayKey& k,bool wanted)noexcept{if(frame_!=k.frame||!frame_||gate_||!k)return bad_=true,false;gate_=true;wanted_=wanted;key_=k;return true;}
    bool cull(const NativeDisplayKey& k)noexcept{if(!gate_||!wanted_||complete_||bad_||k!=key_)return bad_=true,false;complete_=true;return true;}
    bool capture(NativeSkySunFrame f)noexcept{if(!gate_||!wanted_||complete_||bad_||f.owner!=key_||f.frameId!=frame_||!f.asset)return bad_=true,false;pending_=std::move(f);complete_=true;return true;}
    void reject()noexcept{bad_=true;}
    bool end(uint64_t f,bool matched)noexcept{if(f!=frame_||!matched||bad_||(wanted_&&!complete_)){frame_=0;pending_.reset();return false;}frame_=0;
        try{if(pending_)latest_=std::make_shared<const NativeSkySunFrame>(std::move(*pending_));pending_.reset();return true;}catch(...){latest_.reset();return false;}}
    std::shared_ptr<const NativeSkySunFrame> latest()const noexcept{return latest_;}
};
inline thread_local NativeSkySunCollector nativeSkySunCollector;
}

