#pragma once
// Diagnostic-only backend execution receipt. Never decides raster omission.
#include "native_field_blur_scene.h"
#include "native_gs_suppression_dryrun.h"
#include "native_prepared_receipt_trace.h"
#include "native_blur_skip_permit.h"
#include <cmath>
#include <mutex>
#include <atomic>
namespace drakengard {
struct NativeBlurSpriteQ4 {
    uint32_t fbp{},tbp{},x0{},y0{},x1{},y1{},u0{},v0{},u1{},v1{},rgba{};
    uint64_t frame{},scissor{},alpha{};
    bool abe{};
};
inline uint32_t nativeBlurSpritePortOffset(unsigned ordinal)noexcept {
    if(ordinal<20)return 0x128+32*ordinal;
    if(ordinal<40)return 0x3d8+32*(ordinal-20);
    if(ordinal<50)return 0x6e8+32*(ordinal-40);
    if(ordinal<60)return 0x858+32*(ordinal-50);
    return UINT32_MAX;
}
inline NativeBlurSpriteQ4 nativeBlurSpriteExpected(const NativeFieldBlurInput& in,unsigned n)noexcept {
    NativeBlurSpriteQ4 s{};if(n>=60)return s;
    if(n<40){const unsigned p=n/20,j=n%20,shift=16*p;
        s={320+32*p,0xa00,j*4096/20,0,(j+1)*4096/20,4096,j*512+shift,shift,(j+1)*512+shift,7680+shift,0x80808080,
           0xff00000000040140ull+32*p,0x00ff000000ff0000ull,0,false}; // inherited ALPHA unneeded with ABE=false
    }else{const unsigned p=(n-40)/10,j=(n-40)%10,shift=12-8*p;
        s={80,0x2800+0x400*p,j*1024,0,(j+1)*1024,7680,j*4096/10+shift,shift,(j+1)*4096/10+shift,4096+shift,p?in.rgbaSecond:in.rgbaFirst,
           in.frameWord,in.scissorWord,0x44,true};}
    return s;
}
inline bool nativeBlurSpriteMatches(const NativeBlurSpriteQ4& actual,const NativeBlurSpriteQ4& s)noexcept {
    return actual.fbp==s.fbp&&actual.tbp==s.tbp&&actual.x0==s.x0&&actual.y0==s.y0&&actual.x1==s.x1&&actual.y1==s.y1&&
        actual.u0==s.u0&&actual.v0==s.v0&&actual.u1==s.u1&&actual.v1==s.v1&&actual.rgba==s.rgba&&actual.frame==s.frame&&actual.scissor==s.scissor&&actual.abe==s.abe&&(!s.abe||actual.alpha==s.alpha);
}
struct BlurExactState {
    uint64_t tex0{},tex1{},clamp{},test{},zbuf{},xyoffset{},alpha{},texa{};
    uint32_t prim{},scanmsk{},colclamp{},pabe{},fba{},dthe{},vertexCount{},z0{},z1{};
};
inline bool blurExactState(const BlurExactState& a,unsigned n)noexcept{
    if(n>=60)return false;
    const uint64_t tex=n<40?0x2a8028a00ull:(n<50?0x220112800ull:0x220112c00ull);
    return a.tex0==tex&&a.tex1==0x60&&a.clamp==5&&a.test==0x30000&&a.zbuf==0x13a000000ull&&
        a.xyoffset==0&&(n<40?(a.alpha==0x8000000064ull||a.alpha==0x44ull):a.alpha==0x44ull)&&a.texa==0x80&&a.prim==(n<40?0x316u:0x356u)&&
        !a.scanmsk&&a.colclamp==1&&!a.pabe&&!a.fba&&!a.dthe&&a.vertexCount==2&&!a.z0&&!a.z1;
}
// Diagnostic only. Do not use the success value to skip raster.
inline uint64_t blurPackedTex0(const GSTex0Reg& t) noexcept {
 return uint64_t(t.tbp0)|(uint64_t(t.tbw)<<14)|(uint64_t(t.psm)<<20)|(uint64_t(t.tw)<<26)|(uint64_t(t.th)<<30)|
 (uint64_t(t.tcc)<<34)|(uint64_t(t.tfx)<<35)|(uint64_t(t.cbp)<<37)|(uint64_t(t.cpsm)<<51)|(uint64_t(t.csm)<<55)|(uint64_t(t.csa)<<56)|(uint64_t(t.cld)<<61);
}
inline uint32_t blurPackedPrim(const GSPrimReg& p) noexcept {
 return unsigned(p.type)|(unsigned(p.iip)<<3)|(unsigned(p.tme)<<4)|(unsigned(p.fge)<<5)|(unsigned(p.abe)<<6)|
 (unsigned(p.aa1)<<7)|(unsigned(p.fst)<<8)|(unsigned(p.ctxt)<<9)|(unsigned(p.fix)<<10);
}
inline uint32_t blurRgba(const GSVertex& v)noexcept{return v.r|(uint32_t(v.g)<<8)|(uint32_t(v.b)<<16)|(uint32_t(v.a)<<24);}
inline bool blurQ4(float v,uint32_t& o)noexcept {
 const float q=v*16.0f;if(!std::isfinite(q)||q<0||q>65535||q!=std::floor(q))return false;o=uint32_t(q);return true;
}
inline bool blurBatchExact(const GSPrimitiveBatch& b,const NativeFieldBlurInput& in,unsigned n) noexcept {
 if(n>=60||b.vertexCount!=2)return false;
 const auto& c=b.state.context;const auto& a=b.vertices[0];const auto& z=b.vertices[1];const auto& t=b.state.texa;
 if(a.z!=0||z.z!=0||blurRgba(a)!=blurRgba(z)||!b.state.linearFilter)return false;
 BlurExactState es{blurPackedTex0(c.tex0),c.tex1,c.clamp,c.test,uint64_t(c.zbuf.zbp)|(uint64_t(c.zbuf.psm)<<24)|(uint64_t(c.zbuf.zmask)<<32),
 uint64_t(c.xyoffset.ofx)|(uint64_t(c.xyoffset.ofy)<<32),c.alpha,uint64_t(t.ta0)|(uint64_t(t.aem)<<15)|(uint64_t(t.ta1)<<32),
 blurPackedPrim(b.state.prim),uint32_t(b.state.scanmsk),uint32_t(b.state.colclamp),uint32_t(b.state.pabe),uint32_t(c.fba),uint32_t(b.state.dthe),b.vertexCount,0,0};
 if(!blurExactState(es,n))return false;
 NativeBlurSpriteQ4 actual{};
 actual.fbp=c.frame.fbp;actual.tbp=c.tex0.tbp0;
 if(!blurQ4(a.x,actual.x0)||!blurQ4(a.y,actual.y0)||!blurQ4(z.x,actual.x1)||!blurQ4(z.y,actual.y1))return false;
 actual.u0=a.u;actual.v0=a.v;actual.u1=z.u;actual.v1=z.v;actual.rgba=blurRgba(a);
 actual.frame=uint64_t(c.frame.fbp)|(uint64_t(c.frame.fbw)<<16)|(uint64_t(c.frame.psm)<<24)|(uint64_t(c.frame.fbmsk)<<32);
 actual.scissor=uint64_t(c.scissor.x0)|(uint64_t(c.scissor.x1)<<16)|(uint64_t(c.scissor.y0)<<32)|(uint64_t(c.scissor.y1)<<48);
 actual.alpha=c.alpha;actual.abe=b.state.prim.abe;
 return nativeBlurSpriteMatches(actual,nativeBlurSpriteExpected(in,n));
}
// Receipt binds exact published semantic frame to current parser source
// record. It records source-authenticated execution; it does not pretend
// that parser source trace alone proves generation or same-field parity.
struct BlurBackendReceipt {
 uint64_t frame{},hash{},issue{},epoch{};uint32_t root{},tag{},tadr{},offset{},bytes{},draws{};bool complete{},failed{};
};
// Both copy ALPHA words were observed in real field captures (6040,
// ordered33); ABE is strictly false via exact PRIM316 and sprite state.
// No other inherited state or arbitrary ALPHA is accepted.
inline void logBlurBackendMismatch(const BlurBackendReceipt& r,const GSPrimitiveBatch& b,const NativeFieldBlurInput& in,uint64_t epoch,uint32_t offset)noexcept{
 static std::atomic<uint64_t> count{};const auto n=++count;if(n>8&&n%60!=0)return;
 const auto& c=b.state.context;const auto& a=b.vertices[0];const auto& z=b.vertices[1];const auto& t=b.state.texa;
 const auto e=nativeBlurSpriteExpected(in,r.draws);const unsigned copy=r.draws<40;
 const uint64_t expectedTex=copy?0x2a8028a00ull:(r.draws<50?0x220112800ull:0x220112c00ull);
 const uint64_t actualFrame=uint64_t(c.frame.fbp)|(uint64_t(c.frame.fbw)<<16)|(uint64_t(c.frame.psm)<<24)|(uint64_t(c.frame.fbmsk)<<32);
 const uint64_t actualScissor=uint64_t(c.scissor.x0)|(uint64_t(c.scissor.x1)<<16)|(uint64_t(c.scissor.y0)<<32)|(uint64_t(c.scissor.y1)<<48);
 const uint64_t actualZ=uint64_t(c.zbuf.zbp)|(uint64_t(c.zbuf.psm)<<24)|(uint64_t(c.zbuf.zmask)<<32);
 const uint64_t actualXY=uint64_t(c.xyoffset.ofx)|(uint64_t(c.xyoffset.ofy)<<32);
 const uint64_t actualTexa=uint64_t(t.ta0)|(uint64_t(t.aem)<<15)|(uint64_t(t.ta1)<<32);
 std::fprintf(stderr,"[native-blur-backend-mismatch] frame=%llu hash=0x%llx issue=%llu epoch=%llu prior_epoch=%llu ordinal=%u offset=%u expected_offset=%llu prim=0x%x/0x%x frame_reg=0x%llx/0x%llx scissor=0x%llx/0x%llx tex0=0x%llx/0x%llx tex1=0x%llx/0x60 clamp=0x%llx/0x5 test=0x%llx/0x30000 zbuf=0x%llx/0x13a000000 xyoffset=0x%llx/0 alpha=0x%llx expected_alpha=%s texa=0x%llx/0x80 scanmsk=%llu colclamp=%llu pabe=%u fba=%llu dthe=%llu linear=%u vertices=%u occurrence=%llu\n",
   (unsigned long long)r.frame,(unsigned long long)r.hash,(unsigned long long)r.issue,(unsigned long long)epoch,(unsigned long long)r.epoch,r.draws,offset,(unsigned long long)r.offset+nativeBlurSpritePortOffset(r.draws),
   blurPackedPrim(b.state.prim),copy?0x316:0x356,(unsigned long long)actualFrame,(unsigned long long)e.frame,(unsigned long long)actualScissor,(unsigned long long)e.scissor,(unsigned long long)blurPackedTex0(c.tex0),(unsigned long long)expectedTex,
   (unsigned long long)c.tex1,(unsigned long long)c.clamp,(unsigned long long)c.test,(unsigned long long)actualZ,(unsigned long long)actualXY,(unsigned long long)c.alpha,copy?"44|8000000064":"44",(unsigned long long)actualTexa,
   (unsigned long long)b.state.scanmsk,(unsigned long long)b.state.colclamp,unsigned(b.state.pabe),(unsigned long long)c.fba,(unsigned long long)b.state.dthe,unsigned(b.state.linearFilter),unsigned(b.vertexCount),(unsigned long long)n);
 std::fprintf(stderr,"[native-blur-backend-mismatch-vertices] frame=%llu ordinal=%u observed_xy_q4=%g,%g:%g,%g expected_xy_q4=%u,%u:%u,%u observed_uv=%u,%u:%u,%u expected_uv=%u,%u:%u,%u observed_rgba=%08x,%08x expected_rgba=%08x z=%g,%g expected_z=0,0\n",
   (unsigned long long)r.frame,r.draws,double(a.x)*16,double(a.y)*16,double(z.x)*16,double(z.y)*16,e.x0,e.y0,e.x1,e.y1,unsigned(a.u),unsigned(a.v),unsigned(z.u),unsigned(z.v),e.u0,e.v0,e.u1,e.v1,blurRgba(a),blurRgba(z),e.rgba,double(a.z),double(z.z));
}
class BlurBackendReceiptObserver {
 BlurBackendReceipt r_{};NativeFieldBlurInput input_{};
public:
 bool start(const NativeFieldBlurSceneFrame& f,const GsBlurTraceMatch& m,uint64_t issue,uint32_t path,uint32_t tadr,uint32_t bytes,bool coherentImmutablePublication)noexcept{
  if(r_.issue&&!r_.complete&&!r_.failed)return false;
  r_={};input_={};
  if(!coherentImmutablePublication||!validNativeFieldBlurSceneFrame(f)||f.following||!f.enabled||!issue||path!=3||m.candidates!=1||!m.addressExact||!m.known||
   m.frame!=f.frameId||m.hash!=f.provenance.packetHash||m.tag!=f.provenance.packetStart||m.source!=m.tag+16||
   tadr!=f.provenance.otRoot+0xd0||m.offset%16||m.offset>bytes||154*16>bytes-m.offset)return false;
  r_={f.frameId,m.hash,issue,0,f.provenance.otRoot,m.tag,tadr,m.offset,bytes,0,false,false};input_=f.input;return true;
 }
 // Only call for ordered actual backend execution. If any raster command
 // occurs inside this exact command range, it must be the next sprite.
 bool draw(const GSPrimitiveBatch& b,uint64_t epoch,uint64_t issue,uint32_t offset)noexcept{
  if(!r_.issue||r_.complete||r_.failed||issue!=r_.issue||offset<r_.offset||offset>=r_.offset+154*16)return false;
  if(!epoch||(r_.epoch&&r_.epoch!=epoch)||r_.draws>=60||offset!=r_.offset+nativeBlurSpritePortOffset(r_.draws)||!blurBatchExact(b,input_,r_.draws)){logBlurBackendMismatch(r_,b,input_,epoch,offset);r_.failed=true;return false;}
  r_.epoch=epoch;++r_.draws;return true;
 }
 bool finish(uint64_t issue,bool parserConsumedEntireSpan)noexcept{
  if(!r_.issue||r_.complete||r_.failed||issue!=r_.issue||!parserConsumedEntireSpan||r_.draws!=60){r_.failed=true;return false;}
  r_.complete=true;return true;
 }
 const BlurBackendReceipt& receipt()const noexcept{return r_;}
};

// Actual backend clear-to-clear generation. This does not imply full-field
// native parity. Lock only on real clears/matched draw, not all other draws.
struct BlurBackendEpoch {
    std::mutex mutex;
    const void* owner{};
    uint64_t epoch{};
};
inline BlurBackendEpoch blurBackendEpoch;
inline thread_local BlurBackendReceiptObserver* blurBackendActive{};
struct PreparedTraceAtDraw {
 NativePreparedTraceKey key{};
 std::shared_ptr<const NativeFieldScenePublished> exact;
 uint64_t issue{},frame{};
 uint32_t firstOffset{};
 bool generationExact{},queried{},preflightSeen{},preflightOk{};
 bool skipTagAuthorized{},firstDrawGpuReady{};
};
inline thread_local PreparedTraceAtDraw* nativePreparedAtDraw{};
inline bool blurReadyBeforeQuery(const NativePreparedTraceMailbox::Snapshot& q)noexcept{
 return q.status==NativePreparedTraceStatus::GpuReady&&q.preparedOrder&&q.preparedOrder<q.presentedOrder&&q.presentedOrder<q.readyOrder&&q.readyOrder<q.queryOrder;
}

inline void observePreparedTraceFirstDraw(uint64_t issue,uint32_t offset,uint64_t epoch)noexcept{
 auto* p=nativePreparedAtDraw;if(!p||p->queried||issue!=p->issue||offset!=p->firstOffset)return;
 p->queried=true;
 const auto q=p->generationExact?nativePreparedTraceMailbox.query(p->key,p->exact):NativePreparedTraceMailbox::Snapshot{};
 p->firstDrawGpuReady=blurReadyBeforeQuery(q);
 const char* status=p->generationExact?nativePreparedTraceStatusName(q.status):"generation_missing";
 static std::array<std::atomic<uint64_t>,8> counts{};const unsigned idx=p->generationExact?unsigned(q.status):7;
 const auto n=++counts[idx];
 if(n<=8||n%60==0)std::fprintf(stderr,"[native-prepared-trace] stage=first_gs_draw status=%s frame=%llu generation=%llu hash=0x%llx root=0x%x tag=0x%x issue=%llu epoch=%llu offset=%u prepared_order=%llu presented_order=%llu ready_order=%llu query_order=%llu preflight_seen=%u preflight_ok=%u occurrence=%llu\n",
   status,(unsigned long long)p->frame,(unsigned long long)p->key.generation,(unsigned long long)p->key.hash,p->key.root,p->key.tag,(unsigned long long)issue,(unsigned long long)epoch,offset,(unsigned long long)q.preparedOrder,(unsigned long long)q.presentedOrder,(unsigned long long)q.readyOrder,(unsigned long long)q.queryOrder,unsigned(p->preflightSeen),unsigned(p->preflightOk),(unsigned long long)n);
}
inline void blurBackendObserveDraw(const void* backend,const GSPrimitiveBatch& batch) noexcept {
    if(!gsBlurBackendReceiptEnabled()&&!gsNativePreparedTraceEnabled())return;
    if(NativeGsSuppressionDryRun::observedColorClear(batch)){
        std::lock_guard lock(blurBackendEpoch.mutex);
        blurBackendEpoch.owner=backend;++blurBackendEpoch.epoch;
    }
    if(!blurBackendActive)return;
    const auto& c=gsCapturePacketMetadata;
    const auto& r=blurBackendActive->receipt();
    if(c.issue!=r.issue||gsCurrentGifDataOffset<r.offset||gsCurrentGifDataOffset>=r.offset+154*16)return;
    std::lock_guard lock(blurBackendEpoch.mutex);
    const auto epoch=blurBackendEpoch.owner==backend?blurBackendEpoch.epoch:0;
    observePreparedTraceFirstDraw(c.issue,gsCurrentGifDataOffset,epoch);
    const unsigned ordinal=r.draws;const bool exact=blurBackendActive->draw(batch,epoch,c.issue,gsCurrentGifDataOffset);
    if(gsExperimentalBlurSkipEnabled()&&nativeGsExperimentalArmed()){
        const auto* p=nativePreparedAtDraw;
        if(nativeGsExperimentalFatal()||!exact||!p||!p->preflightSeen||!p->preflightOk||!p->skipTagAuthorized||!p->queried||!p->firstDrawGpuReady||
           p->key.frame!=r.frame||p->key.hash!=r.hash||p->issue!=r.issue||nativeBlurSkipPermit.valid()){
            nativeGsExperimentalFail("blur backend exact command/ready proof lost");return;
        }
        nativeBlurSkipPermit={backend,&batch,r.issue,epoch,p->key.generation,r.frame,r.hash,gsCurrentGifDataOffset,ordinal};
    }

}
}
