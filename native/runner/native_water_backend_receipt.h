#pragma once
#include "native_water_physical_source.h"
#include "runtime/gs/gs_types.h"
#include "runtime/gs/ps2_gs_psmct32.h"
#include "runtime/gs/ps2_gs_psmt8.h"
#include <cmath>
namespace drakengard {
struct WaterUploadShape {uint32_t sourceOffset,bytes,dbp,dbw,psm,w,h,blocks;};
inline constexpr std::array<WaterUploadShape,4> WaterUploadShapes{{
    {480,4096,0x2b60,2,19,64,64,16},{9056,1024,0x2be0,1,0,16,16,4},
    {4768,4096,0x2ba0,2,19,64,64,16},{10272,1024,0x2be4,1,0,16,16,4}}};
// Proof of exactly these logical blocks, not an entire page. Indexed images
// 16Ã—16 block, RGBA CLUT 8Ã—8 block. All 256 bytes of each block overwritten.
inline bool waterUploadBlocksExact(unsigned n) noexcept {
    if(n>=4)return false;const auto& a=WaterUploadShapes[n];uint32_t mask=0;
    if(a.psm==19){for(unsigned y=0;y<4;++y)for(unsigned x=0;x<4;++x)mask|=1u<<GSPSMT8::blockTable8[y][x];}
    else{for(unsigned y=0;y<2;++y)for(unsigned x=0;x<2;++x)mask|=1u<<GSPSMCT32::blockTable32[y][x];}
    return mask==((1u<<a.blocks)-1)&&a.bytes==a.blocks*256;
}
inline bool waterUploadExact(unsigned n,const GSTransferCommand& c,std::span<const uint8_t> data,
                            const NativeWaterAsset& source,uint32_t liveBase,uint32_t physicalPayload,bool scratch)noexcept {
    if(n>=4||scratch||!liveBase||liveBase>0x2000000u-nativeWaterZimSize||source.zim.size()!=nativeWaterZimSize)return false;
    const auto& a=WaterUploadShapes[n];const auto& d=c.bitbltbuf;
    return c.direction==0&&d.dbp==a.dbp&&d.dbw==a.dbw&&d.dpsm==a.psm&&c.trxpos.dsax==0&&c.trxpos.dsay==0&&
        c.trxpos.dir==0&&c.trxreg.rrw==a.w&&c.trxreg.rrh==a.h&&data.size()==a.bytes&&physicalPayload==liveBase+a.sourceOffset&&
        waterUploadBlocksExact(n)&&std::equal(data.begin(),data.end(),source.zim.begin()+a.sourceOffset);
}
struct WaterInheritedState {
    uint64_t tex1{},clamp{},fba{},scanmsk{},dthe{},colclamp{},dimx{},texa{};bool pabe{},linear{};
    bool operator==(const WaterInheritedState&)const=default;
};
inline uint64_t waterPackedTex0(const GSTex0Reg& t) noexcept {
 return uint64_t(t.tbp0)|(uint64_t(t.tbw)<<14)|(uint64_t(t.psm)<<20)|(uint64_t(t.tw)<<26)|(uint64_t(t.th)<<30)|
 (uint64_t(t.tcc)<<34)|(uint64_t(t.tfx)<<35)|(uint64_t(t.cbp)<<37)|(uint64_t(t.cpsm)<<51)|(uint64_t(t.csm)<<55)|(uint64_t(t.csa)<<56)|(uint64_t(t.cld)<<61);
}
inline uint32_t waterPackedPrim(const GSPrimReg& p)noexcept{return unsigned(p.type)|(unsigned(p.iip)<<3)|(unsigned(p.tme)<<4)|(unsigned(p.fge)<<5)|(unsigned(p.abe)<<6)|(unsigned(p.aa1)<<7)|(unsigned(p.fst)<<8)|(unsigned(p.ctxt)<<9)|(unsigned(p.fix)<<10);}
inline uint32_t waterRgba(const GSVertex& v)noexcept{return v.r|(uint32_t(v.g)<<8)|(uint32_t(v.b)<<16)|(uint32_t(v.a)<<24);}
inline bool waterQ4(float v,uint32_t expect)noexcept{return std::isfinite(v)&&v*16.0f==float(expect);}
inline WaterInheritedState waterInherited(const GSDrawState& s)noexcept{return {s.context.tex1,s.context.clamp,s.context.fba,s.scanmsk,s.dthe,s.colclamp,s.dimx,uint64_t(s.texa.ta0)|(uint64_t(s.texa.aem)<<15)|(uint64_t(s.texa.ta1)<<32),s.pabe,s.linearFilter};}
inline constexpr std::array<uint32_t,7> WaterSpriteCompletionOffsets{0xf8,0x158,0x188,0x1f8,0x208,0x218,0x228};
// Verify known source packet semantics. TEX1 and other inherited fields are
// recorded exactly, not assumed or used to select a native sampler yet.
inline bool waterSpriteExact(const GSPrimitiveBatch& b,const ::native_terrain::WaterAnimation& animation,unsigned n,uint32_t physicalPortOffset)noexcept {
 if(n>=7||b.vertexCount!=2||physicalPortOffset!=WaterSpriteCompletionOffsets[n])return false;
 const auto& c=b.state.context;const auto& a=b.vertices[0];const auto& z=b.vertices[1];const bool textured=n<3;
 if(c.frame.fbp!=315||c.frame.fbw!=4||unsigned(c.frame.psm)!=0||c.frame.fbmsk!=(textured?0u:0x00ffffffu)||
    c.scissor.x0!=0||c.scissor.y0!=0||c.scissor.x1!=255||c.scissor.y1!=255||c.xyoffset.ofx||c.xyoffset.ofy||
    c.test!=0x30000||c.zbuf.zbp||unsigned(c.zbuf.psm)!=0x3a||!c.zbuf.zmask||a.z!=0||z.z!=0||
    waterPackedPrim(b.state.prim)!=(textured?0x156u:6u))return false;
 const uint32_t left=textured?0:(n-3)*1024, right=textured?4096:(n-2)*1024;
 if(!waterQ4(a.x,left)||!waterQ4(a.y,0)||!waterQ4(z.x,right)||!waterQ4(z.y,4096)||
    waterRgba(a)!=(textured?0x80808080u:0x30000000u)||waterRgba(a)!=waterRgba(z))return false;
 if(!textured)return true; // inherited TEX0/ALPHA/UV irrelevant for alpha-only fill
 const uint64_t tex=n==0?0x20057c859930aba0ull:0x20057c059930ab60ull;
 const auto uv=animation.uv[n];const unsigned delta=1024u<<n;
 return waterPackedTex0(c.tex0)==tex&&c.clamp==0&&c.alpha==(n==0?0x88u:0x41u)&&b.state.textureWidth==64&&b.state.textureHeight==64&&
    a.u==uv[0]&&a.v==uv[1]&&z.u==unsigned(uv[0])+delta&&z.v==unsigned(uv[1])+delta;
}
// All eight restore writes must be observed in order from actual copied CNT
// payload at +0x230, not synthesized from the expected next terrain state.
inline constexpr std::array<std::array<uint64_t,2>,8> WaterRestoreAd{{
    {{0xa0050,0x4c}},{{0x3a0000e6,0x4e}},{{0x1df0000027f0000ull,0x40}},{{0x710000006c00ull,0x18}},
    {{0x50000,0x47}},{{0x44,0x42}},{{0,8}},{{0,0x4a}}}};
inline bool waterRestoreWriteExact(unsigned n,uint32_t portOffset,uint64_t address,uint64_t value)noexcept{
 return n<8&&portOffset==0x240u+16*n&&address==WaterRestoreAd[n][1]&&value==WaterRestoreAd[n][0];
}
inline bool waterWorldConsumerState(const GSPrimitiveBatch& b)noexcept {
 const auto& c=b.state.context;const auto& t=c.tex0;const auto p=waterPackedPrim(b.state.prim);
 if(!b.vertexCount||b.vertexCount>3||c.frame.fbp!=80||c.frame.fbw!=10||unsigned(c.frame.psm)!=0||c.frame.fbmsk||
    waterPackedTex0(t)!=0x7c80620012760ull||b.state.textureWidth!=256||b.state.textureHeight!=256||c.test!=0x517ad||
    c.alpha!=0x8000000044ull||c.clamp!=0||c.zbuf.zbp!=230||unsigned(c.zbuf.psm)!=0x3a||c.zbuf.zmask||(p!=0x7c&&p!=0x7d))return false;
 for(unsigned i=0;i<b.vertexCount;++i)if(waterRgba(b.vertices[i])!=0x80191919)return false;
 return b.state.fogR==126&&b.state.fogG==120&&b.state.fogB==106;
}
// Passive backend receipt. Separate source token only after exact physical
// copied-span match (not a latest frame pointer). Upload provenance must be
// same generation and physical raw image bytes; sprite offsets actual. The
// consumer index is from verified per-descriptor OTâ†’VIF1â†’VU/XGKICK token,
// never inferred from callback count or same framebuffer. Caller must mark
// any direct sample without same key/descriptor ownership as rejection.
struct WaterBackendEvidence {
    WaterPhysicalKey key{};::native_terrain::WaterAnimation animation{};uint32_t expectedConsumers{};
    unsigned uploads{},sprites{},restores{};bool failed{},finished{};uint64_t copiedQwords{};
    std::array<WaterInheritedState,7> producerState{};
    std::array<WaterInheritedState,8> consumerStates{};size_t consumerStateCount{};
    std::array<uint32_t,16> consumerBatches{};std::array<bool,16> completedDescriptors{};
    bool fail()noexcept{failed=true;return false;}
    bool begin(WaterPhysicalKey k,const NativeWaterClosureReceipt& r)noexcept{
        if(key||!k||r.status!=NativeWaterClosure::Closed||r.frame!=k.frame||r.root.generation!=k.generation||r.root.root!=k.root||
           r.assetDigest!=nativeWaterZimDigest||!r.consumers||r.consumers>16)return fail();
        key=k;animation=r.animation;expectedConsumers=r.consumers;return true;
    }
    bool upload(WaterPhysicalKey k,const GSTransferCommand& c,std::span<const uint8_t> bytes,const NativeWaterAsset& source,
                uint32_t liveBase,uint32_t physicalPayload,bool scratch)noexcept{
        if(failed||k!=key||sprites||restores||!waterUploadExact(uploads,c,bytes,source,liveBase,physicalPayload,scratch))return fail();++uploads;return true;
    }
    // Called on actual immutable copied payload spans, verified against the
    // sealed source copy before parsing. Can be split 560+144; no gaps/repeats.
    bool copiedRange(WaterPhysicalKey k,uint32_t offset,size_t bytes,bool exactCopied)noexcept{
        if(failed||k!=key||!exactCopied||!bytes||(offset&15)||(bytes&15)||offset>WaterCntBytes+WaterRestoreBytes||bytes>WaterCntBytes+WaterRestoreBytes-offset)return fail();
        const uint64_t mask=((uint64_t(1)<<(bytes/16))-1)<<(offset/16);
        if(copiedQwords&mask)return fail();copiedQwords|=mask;return true;
    }
    bool sprite(WaterPhysicalKey k,const GSPrimitiveBatch& b,uint32_t offset)noexcept{
        if(failed||k!=key||uploads!=4||restores||offset>=WaterCntBytes||((copiedQwords>> (offset/16))&1u)==0||!waterSpriteExact(b,animation,sprites,offset))return fail();
        producerState[sprites++]=waterInherited(b.state);return true;
    }
    bool restore(WaterPhysicalKey k,uint32_t offset,uint64_t address,uint64_t value)noexcept{
        if(failed||k!=key||sprites!=7||offset>=WaterCntBytes+WaterRestoreBytes||((copiedQwords>>(offset/16))&1u)==0||!waterRestoreWriteExact(restores,offset,address,value))return fail();++restores;return true;
    }
    bool consumer(WaterPhysicalKey k,unsigned descriptorIndex,const GSPrimitiveBatch& b)noexcept{
        if(failed||k!=key||restores!=8||descriptorIndex>=expectedConsumers||completedDescriptors[descriptorIndex]||!waterWorldConsumerState(b))return fail();
        ++consumerBatches[descriptorIndex];const auto state=waterInherited(b.state);
        for(size_t i=0;i<consumerStateCount;++i)if(consumerStates[i]==state)return true;
        if(consumerStateCount>=consumerStates.size())return fail();consumerStates[consumerStateCount++]=state;return true;
    }
    // Only after verified descriptor's VIF/VU path has retired all kicks and
    // every direct sample has been observed; a culled descriptor may be zero.
    bool descriptorRetired(WaterPhysicalKey k,unsigned index,bool exhaustive)noexcept{
        if(failed||k!=key||restores!=8||index>=expectedConsumers||completedDescriptors[index]||!exhaustive)return fail();completedDescriptors[index]=true;return true;
    }
    bool end(WaterPhysicalKey k,bool noUnownedDirectRead)noexcept{
        if(failed||k!=key||uploads!=4||sprites!=7||restores!=8||copiedQwords!=((uint64_t(1)<<WaterCombinedQwc)-1)||!noUnownedDirectRead)return fail();
        for(unsigned i=0;i<expectedConsumers;++i)if(!completedDescriptors[i])return fail();
        finished=true;return true; // diagnostic evidence only; NOT safe-omit authorization
    }
};
} // namespace drakengard

