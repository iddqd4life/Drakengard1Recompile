#pragma once

#include "native_actor_scene.h"
#include "native_actor_slot8_source.h"
#include "native_actor_parent_preflight.h"
#include "native_actor_slot8_material.h"
#include <cmath>
#include "native_actor_impostor_trace.h"
#include "native_actor_pass_plan.h"
#include "native_scene_mode.h"
#include <cstdlib>
#include <cstdio>
#include "native_field_scene_publication.h"
#include <cstddef>
#include <cstdint>

namespace drakengard {

enum class NativeActorSceneReject : uint32_t {
    Descriptor, Bank, Mesh, Materials, Skeleton, Pose, Matrices, Collector, Exception, Count
};
// Verified PAL ELF .reginfo GP=0x572c70; slots GP-0x1808 and
// GP-0x1804 are initialized to 8,14 but are mutable at runtime.
// A missing/mismatched live GP deliberately leaves slots unavailable.
inline bool captureNativeActorPassInputs(std::span<const uint8_t> ram,uint32_t resource,
                                         uint32_t runtimeGp,NativeActorPassInputs& out) noexcept {
    using namespace native_actor_mesh_detail;
    if(!range(ram,uint64_t(resource)+0x78,4) || !range(ram,uint64_t(resource)+0x180,16))return false;
    NativeActorPassInputs data;
    data.hasFlag8=true;
    data.alphaByte=ram[size_t(resource)+0x78];
    for(size_t i=0;i<4;++i)data.overlayColorAdd[i]=std::bit_cast<int32_t>(word(ram,size_t(resource)+0x180+4*i));
    if(runtimeGp==0x572c70u && range(ram,0x571468u,8)) {
        const auto primary=word(ram,0x571468u),secondary=word(ram,0x57146cu);
        if(primary<=0xa3u && secondary<=0xa3u) {
            data.hasSlots=true;data.primarySlot=primary;data.secondarySlot=secondary;
        }
    }
    out=data;return true;
}
struct NativeActorSceneCaptureStats {
    uint64_t frameId{};
    size_t attempted{}, captured{}, diagnostic{};
    std::array<size_t,static_cast<size_t>(NativeActorSceneReject::Count)> rejected{};
    size_t rejectedCount() const noexcept { size_t n=0; for(auto x:rejected) n+=x; return n; }
};

// Pilot: remove the complete legacy main-world ordinary draw subroutine at
// its semantic callsite, never reinterpret its generated VIF/GIF data.
// This switch is separate from native-only presentation. Unknown families
// remain outside this initial ownership boundary.
inline bool nativeActorDirectEnabled() noexcept {
    static const bool enabled=[] {
        const auto on=[](const char* n){const auto* v=std::getenv(n);return v&&v[0]=='1'&&v[1]=='\0';};
        return on("DRAKENGARD_NATIVE_ACTOR_DIRECT")&&on("DRAKENGARD_NATIVE_WORLD_OT")&&on("DRAKENGARD_NATIVE_ACTOR_FAST_PLAN");
    }();
    return enabled&&nativeRenderExclusive()&&nativeSceneContinuousEnabled();
}
// Exact additional PAL source path: modelFlags==8 enters fn297878 at
// 2984ac and tail fn295784 at 2985b0. It is not model flag0/1 lighting.
// This scope remains independent until live omission and native presentation.
inline bool nativeActorDirectFlag8Enabled() noexcept {
    static const bool enabled=[] {const auto* v=std::getenv("DRAKENGARD_NATIVE_ACTOR_DIRECT_FLAG8");return v&&v[0]=='1'&&v[1]=='\0';}();
    return enabled;
}
// The original H1 upload is 384x256 within logical 512x256 repeat.
// Admit only the already implemented native rectangular source sampler, and
// prove every source strip UV point in one contiguous bilinear-safe interval.
// Triangle interpolation then cannot sample the unknown 128-column padding.
inline bool nativeActorDirectRectEnabled() noexcept {
    static const bool enabled=[] {const auto* v=std::getenv("DRAKENGARD_NATIVE_ACTOR_DIRECT_RECT");return v&&v[0]=='1'&&v[1]=='\0';}();return enabled;
}
// Exact additional ordinary model1/group1 rectangle family: the original
// 2983e8 model masks select the same 297e44/298664 path as model0; group1
// already has native ordered DeferredType1 semantics. Other NPOT cases stay out.
inline bool nativeActorDirectRectType1Enabled()noexcept{static const bool on=[](){const char* v=std::getenv("DRAKENGARD_NATIVE_ACTOR_DIRECT_RECT_TYPE1");return v&&v[0]=='1'&&!v[1];}();return on&&nativeActorDirectRectEnabled();}
inline bool nativeActorDirectRectGroup(const NativeActorSceneSubmission& d,const NativeMesh::Part& p,const NativeMesh::DrawGroup& g,const NativeMaterialTexture& t,bool allowType1=false) noexcept {
    const bool type1=allowType1&&p.modelFlags==1u&&g.flags==1u;
    if(!d.mesh||!d.material||(!type1&&(g.flags!=0u||p.modelFlags!=0u))||t.width!=384||t.height!=256||t.bitsPerTexel!=8||!t.csm1||t.texelSize!=384u*256u||t.paletteSize!=1024||g.strips.empty())return false;
    const auto material=std::span<const uint8_t>(d.material->bytes);if(type1&&!nativeActorSlot8TextureExact(material,t,true))return false;const auto mesh=std::span<const uint8_t>(d.mesh->bytes);
    if(t.texelOffset<NativeMaterialTexelOffset||!nativeMaterialRangeFits(t.texelOffset,t.texelSize,material.size())||!nativeMaterialRangeFits(t.paletteOffset,t.paletteSize,material.size()))return false;
    const size_t tex0At=size_t(t.texelOffset)-NativeMaterialTexelOffset+0x38u;
    if(!nativeMaterialRangeFits(tex0At,8,material.size()))return false;
    const auto tex0=nativeMaterialU64(material,tex0At);
    if(((tex0>>14)&63u)!=6u||((tex0>>20)&63u)!=NativeMaterialPsmT8||((tex0>>26)&15u)!=9u||((tex0>>30)&15u)!=8u||((tex0>>34)&7u)!=1u||((tex0>>55)&1u))return false;
    if(p.uvCount>SIZE_MAX/4u||!nativeMaterialRangeFits(p.uvDataOffset,p.uvCount*4u,mesh.size()))return false;
    for(const auto& strip:g.strips){
        if(strip.count<3||!nativeMaterialRangeFits(strip.indicesOffset,size_t(strip.count)*4u,mesh.size()))return false;
        uint32_t interval=UINT32_MAX;
        for(size_t i=0;i<strip.count;++i){
            const size_t uv=nativeMaterialU16(mesh,strip.indicesOffset+i*4u+2u);
            if(uv%4u||uv>p.uvCount*4u||p.uvCount*4u-uv<4u)return false;
            const uint32_t u=nativeMaterialU16(mesh,p.uvDataOffset+uv),repeat=u/8192u,local=u%8192u;
            // Fixed 1/16 authored UV: centers from 0.5 to 383.5 inclusive.
            if(local<8u||local>6136u||(interval!=UINT32_MAX&&interval!=repeat))return false;
            interval=repeat;
        }
    }
    return true;
}
// Closure audit only: every selected source material (including secondary
// reflection rows) and the authored lighting mode must be supported. Does
// not change existing model direct eligibility or rendering decisions.
inline bool nativeActorSlot8SelectedMaterialExact(const NativeActorDrawDescriptor& d,const NativeActorSceneSubmission& draw)noexcept {
 if(!draw.mesh||!draw.material||draw.pose.empty()||d.caller!=0x19de5cu||draw.sourceCaller!=d.caller||d.bankOffset!=0x88u||draw.bankOffset!=d.bankOffset||!draw.passInputs.hasSlots||draw.passInputs.primarySlot!=8u||draw.passInputs.secondarySlot!=14u)return false;
 const bool ordinary=d.meshFlags<=1u,flag8=d.meshFlags==8u,special=d.meshFlags==0x1800u;
 if((!ordinary&&!flag8&&!special)||ordinary!=draw.ordinaryLighting||(flag8&&(!draw.passInputs.hasFlag8||draw.passInputs.alphaByte!=128u))||(special&&(!nativeActorSpecialDirectRequested()||!nativeActorSpecialSourceEligible(draw))))return false;
 const auto finite=[](const NativeActorSceneMatrix& m){for(uint32_t w:m.words)if(!std::isfinite(std::bit_cast<float>(w)))return false;return true;};
 if(!finite(draw.camera)||!finite(draw.scale)||!finite(draw.light)||!finite(draw.color))return false;for(const auto& m:draw.pose)if(!finite(m))return false;
 const auto& m=*draw.material;const auto& parts=draw.mesh->parsed.mesh.parts;if(parts.empty())return false;
 for(const auto& part:parts){if(part.drawGroups.empty()||(ordinary?part.modelFlags>1u:part.modelFlags!=d.meshFlags))return false;
  for(const auto& group:part.drawGroups){if(group.material>=m.parsed.textures.size()||group.strips.empty())return false;
   if(ordinary?group.flags>1u:flag8?(group.flags!=0u&&group.flags!=8u):(group.flags!=0x800u&&group.flags!=0x1000u))return false;
   for(const auto& strip:group.strips)if(strip.count<3u)return false;
   const auto& t=m.parsed.textures[group.material];const bool rect=ordinary&&nativeActorDirectRectEnabled()&&nativeActorDirectRectGroup(draw,part,group,t,nativeActorDirectRectType1Enabled());
   if(!nativeActorSlot8TextureExact(m.bytes,t,rect))return false;
   if(flag8&&group.flags==8u){const auto index=nativeActorOverlaySourceMaterial(m,group);if(index==UINT32_MAX||!nativeActorSlot8TextureExact(m.bytes,m.parsed.textures[index]))return false;}
  }
 }return true;
}
inline bool nativeActorDirectSemanticEligible(const NativeActorDrawDescriptor& d,const NativeActorSceneSubmission& draw,bool allowFlag8=false,bool allowRect=false,bool* usesRect=nullptr,bool allowSpecial=false,bool allowRectType1=false) noexcept {
    if(usesRect)*usesRect=false;bool rect=false;
    if(d.meshFlags==0x1800u&&allowSpecial)return d.caller==draw.sourceCaller&&d.bankOffset==draw.bankOffset&&nativeActorSpecialSourceEligible(draw);
    const bool flag8=d.meshFlags==8u&&allowFlag8;
    if(d.caller!=0x19de5cu||d.bankOffset!=0x88u||(!flag8&&d.meshFlags>1u)||
       draw.targetRole()!=NativeActorRenderTargetRole::MainWorld||(!flag8&&!draw.ordinaryLighting)||
       (flag8&&(draw.ordinaryLighting||!draw.passInputs.hasFlag8||draw.passInputs.alphaByte!=128u||
                draw.passInputs.primarySlot!=8u||draw.passInputs.secondarySlot!=14u))||
       !draw.passInputs.hasSlots||!draw.mesh||!draw.material||draw.pose.empty())return false;
    const auto& parts=draw.mesh->parsed.mesh.parts;
    const auto& textures=draw.material->parsed.textures;
    if(parts.empty()||textures.empty())return false;
    for(const auto& part:parts) {
        if((flag8?part.modelFlags!=8u:part.modelFlags>1u)||part.drawGroups.empty())return false;
        for(const auto& group:part.drawGroups) {
            if((flag8?(group.flags!=0u&&group.flags!=8u):group.flags>1u)||group.material>=textures.size())return false;
            if(flag8&&(group.strips.empty()||
                (group.flags==8u&&nativeActorOverlaySourceMaterial(*draw.material,group)==UINT32_MAX)))return false;
            const auto& tex=textures[group.material];
            // Same supported POT indexed material path as the native plan.
            if(!tex.width||!tex.height)return false;
            if((tex.width&(tex.width-1u))||(tex.height&(tex.height-1u))){
                if(flag8||!allowRect||(d.meshFlags!=0u&&!(allowRectType1&&d.meshFlags==1u))||draw.passInputs.primarySlot!=8u||draw.passInputs.secondarySlot!=14u||!nativeActorDirectRectGroup(draw,part,group,tex,allowRectType1))return false;
                rect=true;
            }
            if(flag8&&(!tex.csm1||tex.bitsPerTexel!=8||tex.paletteSize!=1024||
                tex.texelSize!=uint64_t(tex.width)*tex.height||
                !nativeMaterialRangeFits(tex.texelOffset,tex.texelSize,draw.material->bytes.size())||
                !nativeMaterialRangeFits(tex.paletteOffset,tex.paletteSize,draw.material->bytes.size())))return false;
        }
    }
    if(usesRect)*usesRect=rect;
    return true;
}
struct NativeActorOffscreenOmission {uint32_t slot{UINT32_MAX},size{};explicit operator bool()const noexcept{return size!=0;}};
inline bool nativeActorOffscreenDirectEnabled()noexcept {
#if defined(DRAKENGARD_HARD_NATIVE_GRAPHICS) && DRAKENGARD_HARD_NATIVE_GRAPHICS
    static const bool e=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_ACTOR_OFFSCREEN_DIRECT");return v&&v[0]=='1'&&!v[1];}();return e&&nativeActorDirectEnabled()&&nativeActorImpostorEnabled();
#else
    return false;
#endif
}
// Original 29DC28 loads resource+314 as head (29e06c), and 3424b8
// selects node[0] then stores node[4] into stack+0. 29e090/29e09c
// partition selector indices into bank88 (<128), bank90 and bank98.
// Admit omission only when the whole actual source list is bank88 and the
// current selected index plus successor matches the original stack cursor.
inline bool nativeActorOffscreenBank88List(std::span<const uint8_t> ram,const NativeActorDrawHook& state,const NativeActorDrawDescriptor& d)noexcept {
    using namespace native_actor_mesh_detail;
    if(d.caller!=0x28f948u||d.bankOffset!=0x88u||d.selectedIndex>=128u||!range(ram,d.resource,0x318u)||!range(ram,state.stack,0x200u)||word(ram,state.stack+0x1a0u)!=d.resource+0x194u)return false;
    uint32_t node=word(ram,d.resource+0x314u);const uint32_t next=word(ram,state.stack);bool current=false;
    if(!node||!word(ram,d.resource+0x68u))return false;
    // Bounded list walk; not graphics command traversal or VU emulation.
    for(unsigned n=0;n<128u;++n){if(!node)return current;if(node<0x10000u||(node&3u)||!range(ram,node,8u))return false;
        const uint32_t selector=word(ram,node),following=word(ram,node+4u);if(selector>=128u||following==node)return false;
        if(selector==d.selectedIndex&&following==next)current=true;node=following;}
    return !node&&current;
}
inline bool nativeActorOffscreenOrdinaryEligible(const NativeActorDrawDescriptor& d,const NativeActorSceneSubmission& draw,bool allowRect=false)noexcept {
    if(d.caller!=0x28f948u||d.bankOffset!=0x88u||d.meshFlags>1u||draw.targetRole()!=NativeActorRenderTargetRole::OffscreenTexture||!draw.ordinaryLighting||!draw.passInputs.hasSlots||!draw.mesh||!draw.material||draw.pose.empty())return false;
    const auto primary=draw.passInputs.primarySlot;if(primary<16u||primary>=142u||(primary&1u)||draw.passInputs.secondarySlot!=primary+1u)return false;
    const auto& parts=draw.mesh->parsed.mesh.parts;const auto& textures=draw.material->parsed.textures;
    if(parts.empty()||textures.empty())return false;
    for(const auto& part:parts){if(part.modelFlags>1u||part.drawGroups.empty())return false;
        for(const auto& g:part.drawGroups){if(g.flags>1u||g.material>=textures.size()||g.strips.empty())return false;const auto& t=textures[g.material];
            // Exactly the immutable POT indexed source, or the already
            // proven same H1 rectangle interval in native texture sampling.
            if(!t.width||!t.height||!t.csm1||(t.bitsPerTexel!=4&&t.bitsPerTexel!=8)||!nativeMaterialRangeFits(t.texelOffset,t.texelSize,draw.material->bytes.size())||!nativeMaterialRangeFits(t.paletteOffset,t.paletteSize,draw.material->bytes.size()))return false;
            if(((t.width&(t.width-1u))||(t.height&(t.height-1u)))&&(!allowRect||!nativeActorDirectRectGroup(draw,part,g,t)))return false;
            for(const auto& strip:g.strips)if(strip.count<3)return false;
        }
    }return true;
}
inline void noteNativeActorOffscreenDirect(uint64_t frame,NativeActorOffscreenOmission source)noexcept {
    if(!frame||!source)return;std::fprintf(stderr,"[native-actor-offscreen-direct] frame=%llu source_slot=%u consumer_slot=%u size=%u caller=28f948 bank=88 source=29e214 omitted=2983e8 legacy_model_packets=0\n",(unsigned long long)frame,source.slot,source.slot+1u,source.size);
}
inline bool nativeActorOmissionProofEnabled() noexcept {
    static const bool enabled=[] {const auto* v=std::getenv("DRAKENGARD_NATIVE_ACTOR_OMISSION_PROOF");return v&&v[0]=='1'&&v[1]=='\0';}();return enabled&&nativeRenderExclusive();
}
inline void noteNativeActorDirect(uint64_t frame,uint32_t modelFlags=0,bool rect=false) noexcept {
    // Test-only per-family receipt at the actual omitted call, independently
    // of sparse aggregate logs. No new dispatch or altered source behavior.
    if(nativeActorOmissionProofEnabled()){
        const unsigned family=modelFlags==0x1800u?3u:modelFlags==8u?1u:rect?2u:0u;
        static thread_local std::array<uint64_t,4> reported{};
        if(frame&&reported[family]!=frame){reported[family]=frame;
            constexpr const char* names[]={"ordinary","flag8","rect","special"};
            std::fprintf(stderr,"[native-actor-omission-source] frame=%llu family=%s model=%x rect=%u source=29e214 omitted=2983e8\n",(unsigned long long)frame,names[family],modelFlags,unsigned(rect));
        }
    }
    if(modelFlags==0x1800u){
        static thread_local uint64_t previousSpecial{},specialTotal{},distinctSpecialFrames{};
        ++specialTotal;if(previousSpecial!=frame){previousSpecial=frame;++distinctSpecialFrames;
            if(distinctSpecialFrames<=8u||distinctSpecialFrames%60u==0u)
                std::fprintf(stderr,"[native-actor-direct-special] frame=%llu source=29e214 omitted=2983e8 leaves=2a0ac0,29322c,298664 model=1800 bias=3 count=%llu\n",(unsigned long long)frame,(unsigned long long)specialTotal);
        }
    }
    if(rect&&modelFlags==1u)std::fprintf(stderr,"[native-actor-direct-rect-type1] frame=%llu source=29e214 omitted=2983e8 model=1 group=1 slot=14 upload=384x256 logical=512x256 legacy_model_packets=0\n",(unsigned long long)frame);
    if(rect){
        static thread_local uint64_t previousRect{},rectTotal{},distinctRectFrames{};
        ++rectTotal;
        if(previousRect!=frame){previousRect=frame;++distinctRectFrames;
            if(distinctRectFrames<=8u||distinctRectFrames%60u==0u)
                std::fprintf(stderr,"[native-actor-direct-rect] frame=%llu source=29e214 omitted=2983e8 leaves=297e44,298664 upload=384x256 logical=512x256 count=%llu\n",(unsigned long long)frame,(unsigned long long)rectTotal);
        }
    }
    if(modelFlags==8u){
        static thread_local uint64_t previousFlag8{},flag8Total{},distinctFlag8Frames{};
        ++flag8Total;
        if(previousFlag8!=frame){previousFlag8=frame;++distinctFlag8Frames;
            if(distinctFlag8Frames<=8u||distinctFlag8Frames%60u==0u)
                std::fprintf(stderr,"[native-actor-direct-flag8] frame=%llu source=29e214 omitted=2983e8 leaves=297878,295784 model=8 count=%llu\n",(unsigned long long)frame,(unsigned long long)flag8Total);
        }
    }
    static thread_local uint64_t previous{},total{},inFrame{},distinctFrames{};
    if(previous!=frame){previous=frame;inFrame=0;++distinctFrames;}
    ++total;++inFrame;
    if(total<=4||(total&4095u)==0u||
       (inFrame==1u&&(distinctFrames<=8u||distinctFrames%60u==0u)))
        std::fprintf(stderr,"[native-actor-direct] frame=%llu source=29e214 omitted=2983e8 count=%llu in_frame=%llu\n",
          (unsigned long long)frame,(unsigned long long)total,(unsigned long long)inFrame);
}

// PAL player-dragon draw chain: CGPlayerDragonObj::180fe4 -> 19f27c ->
// 1ca178 -> 29dc28. The latter is shared with other actor wrappers; all
// three saved return addresses must match, not only the first caller.
inline bool nativeActorFlightDragonSource(std::span<const uint8_t> ram,
    const NativeActorDrawHook& state,const NativeActorDrawDescriptor& d) noexcept {
    using namespace native_actor_mesh_detail;
    if(state.pc!=0x29e214u || d.caller!=0x1ca1bcu || d.resource!=state.resource ||
       !state.stack || !range(ram,state.stack,0x324u)) return false;
    return word(ram,size_t(state.stack)+0x1f8)==0x1ca1bcu &&
           word(ram,size_t(state.stack)+0x210)==0x19f5ccu &&
           word(ram,size_t(state.stack)+0x320)==0x180ff4u;
}
inline bool nativeActorFlightProofEnabled() noexcept {
    static const bool enabled=[] {
        const auto* v=std::getenv("DRAKENGARD_NATIVE_FLIGHT_PROOF");
        return v&&v[0]=='1'&&v[1]=='\0';
    }();
    return enabled&&nativeRenderExclusive()&&nativeSceneContinuousEnabled();
}

// Explicitly armed, game-thread-only producer. The caller must choose a
// verified game-frame boundary; this adapter neither infers one nor records
// continuously. latest() is safe for the separate render consumer.
class NativeActorSceneBridge {
    NativeActorSceneCollector collector_;
    NativeActorSceneCaptureCache cache_;
    uint64_t active_{};
    NativeActorSceneCaptureStats stats_{};
    bool flightDragonCaptured_{};
    struct ParentPreflightGroup {NativeActorParentSourceRow source;NativeActorSceneSubmission draw;};
    struct ParentPreflightAudit {uint64_t frame{};uint32_t sp{},resource{},root{},cursor{},tail{};bool admitted{},bad{},retired{};size_t planned{},seen{},matched{},direct{};const char* reason{};std::vector<ParentPreflightGroup> groups;};
    ParentPreflightAudit parentAudit_{};
    static bool parentPreludeDirectEnabled()noexcept{
#if defined(DRAKENGARD_HARD_NATIVE_GRAPHICS) && DRAKENGARD_HARD_NATIVE_GRAPHICS
        static const bool e=[](){const char* v=std::getenv("DRAKENGARD_NATIVE_ACTOR_PARENT_PRELUDE_DIRECT");return v&&v[0]=='1'&&!v[1];}();return e&&nativeActorDirectEnabled();
#else
        return false;
#endif
    }
    [[noreturn]] void parentPreludeFatal(const char* reason)const noexcept{
        const auto& a=parentAudit_;std::fprintf(stderr,"[native-actor-parent-prelude-fatal] frame=%llu resource=%x sp=%x root=%x reason=%s expected=%zu seen=%zu matched=%zu direct=%zu\n",(unsigned long long)a.frame,a.resource,a.sp,a.root,reason,a.groups.size(),a.seen,a.matched,a.direct);std::fflush(stderr);std::abort();
    }
    static bool parentPreflightEnabled()noexcept{static bool enabled=[](){const char* v=std::getenv("DRAKENGARD_NATIVE_ACTOR_PARENT_PREFLIGHT_AUDIT");return v&&v[0]=='1'&&!v[1];}();return (enabled||parentPreludeDirectEnabled())&&nativeActorDirectEnabled();}
    void finishParentAudit(uint64_t frame,uint32_t sp,uint32_t caller)noexcept {
        if(!parentAudit_.frame)return;auto& a=parentAudit_;
        if(frame!=a.frame||sp!=a.sp||caller!=0x19de5cu)a.bad=true;
        const bool ok=a.admitted&&!a.bad&&a.seen==a.groups.size()&&a.matched==a.groups.size()&&a.direct==a.groups.size();
        if(a.retired){if(!ok)parentPreludeFatal(a.reason?a.reason:"late_parent_mismatch");std::fprintf(stderr,"[native-actor-parent-prelude-direct] frame=%llu source=29dd4c resume=29e05c resource=%x sp=%x root=%x cursor=%x tail=%x groups=%zu matched=%zu direct=%zu legacy_prelude_packets=0 allocator_advance=0\n",(unsigned long long)a.frame,a.resource,a.sp,a.root,a.cursor,a.tail,a.groups.size(),a.matched,a.direct);}
        std::fprintf(stderr,"[native-actor-parent-preflight] frame=%llu resource=%x sp=%x root=%x cursor=%x tail=%x expected=%zu prepared=%zu seen=%zu matched=%zu direct=%zu admitted=%u complete=%u reason=%s legacy_prelude_retained=%u\n",(unsigned long long)a.frame,a.resource,a.sp,a.root,a.cursor,a.tail,a.planned,a.groups.size(),a.seen,a.matched,a.direct,unsigned(a.admitted),unsigned(ok),a.reason?a.reason:a.bad?"late_mismatch":ok?"none":"incomplete",unsigned(!a.retired));
        a={};
    }
    void observeParentAudit(std::span<const uint8_t> ram,const NativeActorDrawHook& state,const NativeActorDrawDescriptor& d,const NativeActorSceneSubmission& draw,bool direct)noexcept {
        auto& a=parentAudit_;if(!a.frame||!a.admitted)return;
        if(a.frame!=active_||a.sp!=state.stack||a.resource!=d.resource||a.seen>=a.groups.size()){a.bad=true;if(a.retired)parentPreludeFatal("unexpected_group");return;}
        const auto& expected=a.groups[a.seen++];if(direct)++a.direct;
        const bool match=nativeActorParentSameDescriptor(expected.source.descriptor,d)&&native_actor_mesh_detail::range(ram,state.stack,4u)&&native_actor_mesh_detail::word(ram,state.stack)==expected.source.successor&&nativeActorParentSamePrepared(expected.draw,draw)&&nativeActorSlot8SelectedMaterialExact(d,draw);
        if(match)++a.matched;else{a.bad=true;std::fprintf(stderr,"[native-actor-parent-preflight-group-reject] frame=%llu resource=%x sp=%x index=%zu expected_selector=%u expected_group=%u actual_selector=%u actual_group=%u expected_mesh=%016llx actual_mesh=%016llx direct=%u\n",(unsigned long long)active_,d.resource,state.stack,a.seen-1,expected.source.descriptor.selectedIndex,expected.source.descriptor.groupIndex,d.selectedIndex,d.groupIndex,(unsigned long long)expected.draw.mesh->parsed.key.hash,(unsigned long long)draw.mesh->parsed.key.hash,unsigned(direct));}
        if(a.retired&&(!match||!direct))parentPreludeFatal("source_group_mismatch");
    }

    bool reject(NativeActorSceneReject reason) noexcept {
        ++stats_.rejected[static_cast<size_t>(reason)]; if(parentAudit_.frame&&parentAudit_.admitted){parentAudit_.bad=true;if(parentAudit_.retired)parentPreludeFatal("capture_rejected");} return false;
    }
    void noteMaterialReject(std::span<const uint8_t> ram,const NativeActorDrawDescriptor& d) noexcept {
        // Log only distinct failing material sources; no dump of guest packets.
        static std::array<std::array<uint32_t,3>,64> reported{};static size_t used=0;const std::array<uint32_t,3> key{d.caller,d.textureArchive,d.mesh};
        if(used>=reported.size()||std::find(reported.begin(),reported.begin()+used,key)!=reported.begin()+used)return;reported[used++]=key;
        NativeActorMaterialFailure info{};bool parsed=false;try{NativeActorMaterialArchive a;if(d.textureArchive>=0x10000u&&d.textureArchive<ram.size())parsed=parseNativeActorMaterials(ram.subspan(d.textureArchive),d.textureArchive,a,&info);}catch(...){}
        std::fprintf(stderr,"[native-actor-material-reject] frame=%llu caller=%x mesh=%x bank=%x archive=%x parsed=%u code=%u row=%u psm=%u width=%u height=%u texels=%u palette=%u\n",(unsigned long long)active_,d.caller,d.mesh,d.bankOffset,d.textureArchive,unsigned(parsed),info.code,info.row,info.psm,info.width,info.height,info.texelSize,info.paletteSize);
    }
    static bool matrix(std::span<const uint8_t> ram,uint64_t addr,NativeActorSceneMatrix& out) noexcept {
        using namespace native_actor_mesh_detail;
        if(!range(ram,addr,64)) return false;
        for(size_t i=0;i<16;++i) out.words[i]=word(ram,size_t(addr)+i*4);
        return true;
    }
    static bool isDiagnostic(const NativeActorSceneSubmission& draw) noexcept {
        if(!draw.ordinaryLighting) return true;
        const auto& materials=draw.material->parsed.textures;
        for(const auto& part:draw.mesh->parsed.mesh.parts) for(const auto& group:part.drawGroups) {
            if(group.flags!=0 || group.material>=materials.size()) return true;
            const auto& t=materials[group.material];
            if((t.width&(t.width-1u)) || (t.height&(t.height-1u))) return true;
        }
        return false;
    }
    NativeActorSceneReject prepareDraw(std::span<const uint8_t> ram,const NativeActorDrawDescriptor& d,uint32_t runtimeGp,NativeActorSceneSubmission& draw,bool logReject) {
        using namespace native_actor_mesh_detail;
        // 0x90 calls fn29D81C (different state), 0x98 uses an alternate
        // projection matrix at 0x4f6f00. Neither path is verified yet.
        if(d.bankOffset!=0x88u) return NativeActorSceneReject::Bank;
        const auto meshBytes=nativeActorMeshBytes(ram,d);
        auto mesh=cache_.mesh(collector_,d.mesh,meshBytes,d.groupIndex);
        if(!mesh || mesh->parsed.groupCount!=d.groupCount ||
           mesh->parsed.descriptorOffset!=d.group-d.mesh)
            return NativeActorSceneReject::Mesh;
        if(!d.textureArchive || !range(ram,d.textureArchive,0x49)){if(logReject)noteMaterialReject(ram,d);return NativeActorSceneReject::Materials;}
        auto material=cache_.material(collector_,d.textureArchive,ram.subspan(d.textureArchive));
        if(!material){if(logReject)noteMaterialReject(ram,d);return NativeActorSceneReject::Materials;}

        // fn29be90 passes &resource+0xc8 and generated pose to fn2a46e0.
        // 0x2a470c loads the CJFg pointer, 0x2a4710 loads count at +0x24.
        // Actual non-Caim 28f940 sets a2=0 so this path generates the shared
        // scratch pose. Do not retain that pointer across a single draw.
        const uint32_t skeleton=word(ram,d.resource+0xc8);
        if(skeleton<0x10000u || !range(ram,skeleton,0x34) ||
           word(ram,skeleton)!=0x67464a43u) return NativeActorSceneReject::Skeleton;
        const uint32_t count=word(ram,skeleton+0x24), rel=word(ram,skeleton+0x2c),
                       next=word(ram,skeleton+0x30);
        if(!count || count>128u || rel<0x34u || uint64_t(rel)+uint64_t(count)*8u>next ||
           !range(ram,uint64_t(skeleton)+rel,uint64_t(count)*8u))
            return NativeActorSceneReject::Skeleton;
        if(d.pose<0x10000u || !range(ram,d.pose,uint64_t(count)*64u))
            return NativeActorSceneReject::Pose;
        // The shader consumes four bone IDs and one packed weight per influence.
        // Reject nonzero weights referring outside the captured skeleton.
        for(const auto& part:mesh->parsed.mesh.parts) for(const auto& block:part.positionBlocks)
            for(size_t v=0;v<block.vertexCount;++v) for(size_t j=0;j<4;++j)
                if(meshBytes[block.weightsOffset+v*4+j] && meshBytes[block.boneIdsOffset+j]>=count)
                    return NativeActorSceneReject::Pose;

        draw.ordinal=uint32_t(stats_.captured);draw.bankOffset=d.bankOffset;draw.selectedIndex=d.selectedIndex;draw.sourceCaller=d.caller;
        draw.mesh=std::move(mesh);draw.material=std::move(material);
        draw.pose.resize(count);
        for(size_t i=0;i<count;++i)
            if(!matrix(ram,uint64_t(d.pose)+i*64,draw.pose[i])) return NativeActorSceneReject::Pose;
        if(!matrix(ram,0x4f6ec0,draw.camera) || !matrix(ram,d.resource,draw.scale) ||
           !matrix(ram,d.lightMatrix,draw.light) || !matrix(ram,d.colorMatrix,draw.color))
            return NativeActorSceneReject::Matrices;
        if(!captureNativeActorPassInputs(ram,d.resource,runtimeGp,draw.passInputs))
            return NativeActorSceneReject::Matrices;
        // Flag 0 uses the same ordinary VU path as flag 1 (verified dispatch).
        // Other parsed flags remain explicit diagnostic data.
        draw.ordinaryLighting=d.meshFlags==0u || d.meshFlags==1u;
        return NativeActorSceneReject::Count;
    }
    bool captureChecked(std::span<const uint8_t> ram,const NativeActorDrawHook& state,uint32_t runtimeGp,bool* direct,uint32_t* directModelFlags,bool* directRect,NativeActorOffscreenOmission* directOffscreen) {
        using namespace native_actor_mesh_detail;
        NativeActorDrawDescriptor d{};
        if(!decodeNativeActorDraw(ram,state,d)) return reject(NativeActorSceneReject::Descriptor);
        NativeActorSceneSubmission draw;
        const auto prepared=prepareDraw(ram,d,runtimeGp,draw,true);if(prepared!=NativeActorSceneReject::Count)return reject(prepared);
        const bool diagnostic=isDiagnostic(draw);
        bool rect=false;bool eligible=direct&&nativeActorDirectEnabled()&&nativeActorDirectSemanticEligible(d,draw,nativeActorDirectFlag8Enabled(),nativeActorDirectRectEnabled(),&rect,nativeActorSpecialDirectRequested(),nativeActorDirectRectType1Enabled());
        NativeActorOffscreenOmission offscreen{};if(!eligible&&direct&&directOffscreen&&nativeActorOffscreenDirectEnabled()&&nativeActorOffscreenBank88List(ram,state,d)&&nativeActorOffscreenOrdinaryEligible(d,draw,nativeActorDirectRectEnabled())){
            const auto size=nativeActorImpostorCollector.directOrdinarySourceSize(active_,draw.passInputs.primarySlot,draw.passInputs.secondarySlot);
            if(size){eligible=true;offscreen={draw.passInputs.primarySlot,*size};}
        }
        if(nativeActorSlot8ClosureAuditEnabled()&&nativeActorSlot8ClosureAudit.wantsMaterial(state.stack))nativeActorSlot8ClosureAudit.material(active_,state.stack,d.resource,eligible&&nativeActorSlot8SelectedMaterialExact(d,draw));
        observeParentAudit(ram,state,d,draw,eligible);
        const auto rectType1Mesh=eligible&&rect&&d.meshFlags==1u?draw.mesh->parsed.key.hash:0ull;const auto rectType1Material=rectType1Mesh?draw.material->hash:0ull;
        if(!collector_.add(active_,std::move(draw))) return reject(NativeActorSceneReject::Collector);
        if(rectType1Mesh)std::fprintf(stderr,"[native-actor-direct-rect-type1-source] frame=%llu resource=%x caller=%x selector=%u group=%u mesh=%016llx material=%016llx slot=14 captured=1 direct=1\n",(unsigned long long)active_,d.resource,d.caller,d.selectedIndex,d.groupIndex,(unsigned long long)rectType1Mesh,(unsigned long long)rectType1Material);
        ++stats_.captured;
        flightDragonCaptured_ |= nativeActorFlightProofEnabled() && nativeActorFlightDragonSource(ram,state,d);
        if(direct)*direct=eligible;
        if(directModelFlags&&eligible)*directModelFlags=d.meshFlags;
        if(directRect&&eligible)*directRect=rect;
        if(directOffscreen&&eligible)*directOffscreen=offscreen;
        if(diagnostic) ++stats_.diagnostic;
        return true;
    }

public:
    void parentPreflightAuditBegin(const uint8_t* mem,uint64_t frame,uint32_t sp,uint32_t resource,uint32_t gp)noexcept {
        if(!parentPreflightEnabled()||!mem||!frame||frame!=active_)return;
        using namespace native_actor_mesh_detail;const std::span<const uint8_t> ram(mem,0x2000000u);
        if(!range(ram,sp,0x200u)||word(ram,sp+0x1f8u)!=0x19de5cu||word(ram,0x571468u)!=8u)return;
        if(parentAudit_.frame){parentAudit_.bad=true;finishParentAudit(parentAudit_.frame,parentAudit_.sp,0x19de5cu);}
        auto& a=parentAudit_;a.frame=frame;a.sp=sp;a.resource=resource;a.root=word(ram,0x4f9250u);a.cursor=word(ram,0x4f9254u);a.tail=word(ram,0x4f9278u);
        if(a.root<0x10000u||a.root>=0x2000000u||((a.root|a.cursor|a.tail)&15u)||a.cursor<a.root+164*16u||a.cursor>0x2000000u-0x60u||a.tail<a.root+0x80u||a.tail>=a.cursor){a.reason="root_cursor_tail";return;}
        try{std::vector<NativeActorParentSourceRow> rows;if(!nativeActorParentSourceRows(ram,sp,resource,gp,rows)){a.reason="source_rows";return;}a.planned=rows.size();a.groups.reserve(rows.size());
            for(const auto& row:rows){NativeActorSceneSubmission draw;const auto err=prepareDraw(ram,row.descriptor,gp,draw,false);if(err!=NativeActorSceneReject::Count){a.reason="typed_prepare";return;}
                bool rect=false;if(!nativeActorDirectSemanticEligible(row.descriptor,draw,nativeActorDirectFlag8Enabled(),nativeActorDirectRectEnabled(),&rect,nativeActorSpecialDirectRequested(),nativeActorDirectRectType1Enabled())||!nativeActorSlot8SelectedMaterialExact(row.descriptor,draw)){a.reason="direct_material";return;}a.groups.push_back({row,std::move(draw)});}
            a.admitted=true;
        }catch(...){a.reason="exception";}
    }
    // Current parent has been fully prepared at the original call boundary.
    // No guest state writes: original CPU setup/selector traversal remains.
    bool parentPreflightTryRetire(uint64_t frame,uint32_t sp,uint32_t resource)noexcept{
        auto& a=parentAudit_;if(!parentPreludeDirectEnabled()||!a.frame||a.frame!=frame||a.sp!=sp||a.resource!=resource||!a.admitted||a.bad||a.retired||a.groups.empty()||a.planned!=a.groups.size())return false;
        a.retired=true;return true;
    }
    void parentPreludeRequireGroup(uint64_t frame,uint32_t sp,uint32_t resource,bool direct)const noexcept{
        const auto& a=parentAudit_;if(a.retired&&(!direct||frame!=a.frame||sp!=a.sp||resource!=a.resource||!a.seen||a.seen!=a.matched||a.seen!=a.direct))parentPreludeFatal("unverified_dispatch");
    }
    void parentPreludeVerifyTail(uint32_t sp,uint32_t arg3)const noexcept{
        if(parentAudit_.retired&&(sp!=parentAudit_.sp||arg3))parentPreludeFatal("optional_tail");
    }
    void parentPreflightAuditEnd(const uint8_t* mem,uint64_t frame,uint32_t sp,uint32_t caller)noexcept {if(parentAudit_.retired&&parentAudit_.sp!=sp)parentPreludeFatal("return_stack");if(parentAudit_.frame&&parentAudit_.sp==sp){auto& a=parentAudit_;if(a.admitted){using namespace native_actor_mesh_detail;const auto ram=mem?std::span<const uint8_t>(mem,0x2000000u):std::span<const uint8_t>{};if(!range(ram,0x4f9250u,0x2cu)||word(ram,0x4f9250u)!=a.root||word(ram,0x4f9254u)!=(a.retired?a.cursor:a.cursor+0x60u)||word(ram,0x4f9278u)!=(a.retired?a.tail:a.cursor+0x50u)){a.bad=true;a.reason=a.retired?"retired_prelude_extent":"legacy_prelude_extent";}}finishParentAudit(frame,sp,caller);}}
    bool begin(uint64_t frameId) noexcept {
        if(active_ || !frameId) return false;
        try {
            if(!collector_.begin(frameId)) return false;
            if(parentAudit_.frame){parentAudit_.bad=true;finishParentAudit(parentAudit_.frame,parentAudit_.sp,0x19de5cu);}
            active_=frameId;stats_={};stats_.frameId=frameId;
            flightDragonCaptured_=false;
            return true;
        } catch(...) {return false;}
    }
    bool capture(std::span<const uint8_t> ram,const NativeActorDrawHook& hook,uint32_t runtimeGp=0,bool* direct=nullptr,uint32_t* directModelFlags=nullptr,bool* directRect=nullptr,NativeActorOffscreenOmission* directOffscreen=nullptr) noexcept {
        if(direct)*direct=false;
        if(directModelFlags)*directModelFlags=0;
        if(directRect)*directRect=false;
        if(directOffscreen)*directOffscreen={};
        if(!active_) return false;
        ++stats_.attempted;
        try {return captureChecked(ram,hook,runtimeGp,direct,directModelFlags,directRect,directOffscreen);}
        catch(...) {return reject(NativeActorSceneReject::Exception);}
    }
    bool capture(const uint8_t* ram,const NativeActorDrawHook& hook,uint32_t runtimeGp=0,bool* direct=nullptr,uint32_t* directModelFlags=nullptr,bool* directRect=nullptr,NativeActorOffscreenOmission* directOffscreen=nullptr) noexcept {
        if(direct)*direct=false;
        if(directModelFlags)*directModelFlags=0;
        if(directRect)*directRect=false;
        if(directOffscreen)*directOffscreen={};
        if(!ram) {
            if(!active_) return false;
            ++stats_.attempted; return reject(NativeActorSceneReject::Descriptor);
        }
        return capture(std::span<const uint8_t>(ram,0x2000000),hook,runtimeGp,direct,directModelFlags,directRect,directOffscreen);
    }
    bool end(uint64_t frameId,size_t expectedAttempts) noexcept {
        if(parentAudit_.retired)parentPreludeFatal("parent_not_closed");
        if(!active_ || active_!=frameId) return false;
        active_=0;
        try {
            if(stats_.rejectedCount() || stats_.attempted!=expectedAttempts ||
               stats_.captured!=stats_.attempted) {
                collector_.abort(frameId);nativeFieldScenePublication.discard(frameId);return false;
            }
            const bool published=collector_.end(frameId,expectedAttempts);
            if(published) {
                const bool coherent=nativeFieldScenePublication.commitActor(collector_.latest());
                // One receipt per coherent accepted field, opt-in. The strict
                // route separately checks the actual native presenter/snapshot.
                if(coherent&&flightDragonCaptured_)
                    std::fprintf(stderr,"[native-flight-dragon-source] frame=%llu caller=1ca1bc parent=19f5cc owner=180ff4 captured=1\n",(unsigned long long)frameId);
            }
            else nativeFieldScenePublication.discard(frameId);
            return published;
        } catch(...) {collector_.abort(frameId);nativeFieldScenePublication.discard(frameId);return false;}
    }
    bool abort(uint64_t frameId) noexcept {
        if(parentAudit_.retired)parentPreludeFatal("parent_aborted");
        if(active_!=frameId || !active_) return false;
        active_=0;
        try {nativeFieldScenePublication.discard(frameId);return collector_.abort(frameId);} catch(...) {return false;}
    }
    uint64_t activeFrame() const noexcept {return active_;}
    NativeActorSceneCaptureStats stats() const noexcept {return stats_;}
    std::shared_ptr<const NativeActorSceneFrame> latest() const {return collector_.latest();}
};

// Disabled unless a caller explicitly arms the adapter for a chosen frame.
inline NativeActorSceneBridge nativeActorSceneBridge;

} // namespace drakengard

