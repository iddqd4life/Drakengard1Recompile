#pragma once
#include "native_actor_cinematic_visibility.h"

#include "native_actor_scene.h"
#include "native_actor_pass_plan.h"
#include "native_model_renderer.h"
#include "native_actor_special_lighting.h"
#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <vector>

namespace drakengard {

struct NativeActorSceneDrawResult {
    size_t drawn{}, diagnostic{}, unsupported{}, failed{}, offscreen{}, expected{};
    size_t specialStrips{}, specialVertices{};
    // Shared depth mode discards exceptional out-of-range pixels rather than
    // emulating asymmetric full-Z comparison/low16 writes.
    bool depthDiagnostic{};
    // complete means every record was submitted and no known diagnostic
    // path was used. It is not a claim of full scene or pixel equivalence.
    bool complete{};
};

// GL-context-bound consumer. Caller clears once before terrain/actors/HUD.
// Call shutdown() on the same live GL context before destroying/moving it.
class NativeActorSceneRenderer {
    struct Entry {
        std::shared_ptr<const NativeActorSceneMesh> mesh;
        std::shared_ptr<const NativeActorSceneMaterial> material;
        std::unique_ptr<native_model::Renderer> renderer;
        uint64_t used{};
    };
    using Stats=native_model::Renderer::ResourceStats;
    size_t capacity_;
    uint64_t sequence_{}, evictions_{};
    std::vector<Entry> pool_;
    Stats totals_{};
    NativeActorOverlayColorCopy overlayScratch_;

    static bool equalMesh(const Entry& e,const NativeActorSceneSubmission& draw) {
        return e.mesh==draw.mesh ||
            (e.mesh->parsed.key==draw.mesh->parsed.key && e.mesh->bytes==draw.mesh->bytes);
    }
    static bool equalMaterial(const Entry& e,const NativeActorSceneSubmission& draw) {
        return e.material==draw.material ||
            (e.material->hash==draw.material->hash && e.material->bytes==draw.material->bytes);
    }
    native_model::Renderer& rendererFor(const NativeActorSceneSubmission& draw) {
        for(auto& e:pool_) if(equalMesh(e,draw) && equalMaterial(e,draw)) {
            e.used=++sequence_;
            return *e.renderer;
        }
        if(pool_.size()==capacity_) {
            auto oldest=std::min_element(pool_.begin(),pool_.end(),
                [](const auto& a,const auto& b){return a.used<b.used;});
            oldest->renderer->shutdown();
            pool_.erase(oldest);
            ++evictions_;
        }
        pool_.push_back({draw.mesh,draw.material,std::make_unique<native_model::Renderer>(),++sequence_});
        return *pool_.back().renderer;
    }
    static std::span<const uint8_t,64> bytes(const NativeActorSceneMatrix& m) noexcept {
        static_assert(sizeof(NativeActorSceneMatrix)==64);
        return std::span<const uint8_t,64>(reinterpret_cast<const uint8_t*>(m.words.data()),64);
    }
    static bool knownDiagnostic(const NativeActorSceneSubmission& draw) noexcept {
        if(!draw.ordinaryLighting) return true;
        const auto& materials=draw.material->parsed.textures;
        for(const auto& part:draw.mesh->parsed.mesh.parts) {
            if(part.modelFlags!=0u && part.modelFlags!=1u) return true;
            for(const auto& group:part.drawGroups) {
                // Type 1 blending/alpha fail and other branches are not yet
                // pixel-matched by Renderer. Missing texture and non-pot
                // sampling paths must also be surfaced as diagnostic.
                if(group.flags!=0 || group.material>=materials.size()) return true;
                const auto& t=materials[group.material];
                if((t.width&(t.width-1u)) || (t.height&(t.height-1u))) return true;
            }
        }
        return false;
    }
    void accumulate(const Stats& before,const Stats& after) noexcept {
        const auto delta=[](uint64_t a,uint64_t b){return b>=a?b-a:0;};
        totals_.geometryUploads+=delta(before.geometryUploads,after.geometryUploads);
        totals_.materialUploads+=delta(before.materialUploads,after.materialUploads);
        totals_.poseUploads+=delta(before.poseUploads,after.poseUploads);
        totals_.boundsComputes+=delta(before.boundsComputes,after.boundsComputes);
        totals_.fastDirectStrips+=delta(before.fastDirectStrips,after.fastDirectStrips);
        totals_.barrierTriangles+=delta(before.barrierTriangles,after.barrierTriangles);
        totals_.colorCopyTriangles+=delta(before.colorCopyTriangles,after.colorCopyTriangles);
        totals_.setupBatches+=delta(before.setupBatches,after.setupBatches);
        totals_.mergedStrips+=delta(before.mergedStrips,after.mergedStrips);
    }

public:
    explicit NativeActorSceneRenderer(size_t capacity=32):capacity_(std::clamp<size_t>(capacity,1,64)) {}
    NativeActorSceneRenderer(const NativeActorSceneRenderer&)=delete;
    NativeActorSceneRenderer& operator=(const NativeActorSceneRenderer&)=delete;
    Stats resourceStats() const noexcept {return totals_;}
    size_t residentCount() const noexcept {return pool_.size();}
    uint64_t evictions() const noexcept {return evictions_;}

    NativeActorSceneDrawResult draw(const NativeActorSceneFrame& frame,uint32_t framebuffer,
        int32_t width,int32_t height,std::array<float,2> origin,std::array<float,2> size,
        std::string* error=nullptr,
        native_model::DepthMode depthMode=native_model::DepthMode::LegacyDiagnostic) {
        NativeActorSceneDrawResult result;
        result.expected=nativeActorWorldDrawCount(frame);result.offscreen=frame.draws.size()-result.expected;
        result.depthDiagnostic=depthMode==native_model::DepthMode::Shared16Diagnostic;
        if(error) error->clear();
        const auto report=[&](size_t ordinal,const std::string& reason) {
            if(error && error->empty()) *error="Actor draw "+std::to_string(ordinal)+": "+reason;
        };
        if(width<=0 || height<=0) {
            result.failed=result.expected; report(0,"invalid viewport"); return result;
        }
        // Submission order is preserved even if materials/geometry differ.
        for(size_t i=0;i<frame.draws.size();++i) {
            const auto& draw=frame.draws[i];
            if(draw.ordinal!=i || !draw.mesh || !draw.material || draw.mesh->parsed.mesh.parts.empty()) {
                ++result.unsupported; report(i,"missing or invalid immutable resource"); continue;
            }
            if(nativeActorIsOffscreen(draw))continue;
            try {
                auto& renderer=rendererFor(draw);
                std::string localError;
                const auto pose=std::span<const uint8_t>(
                    reinterpret_cast<const uint8_t*>(draw.pose.data()),draw.pose.size()*sizeof(NativeActorSceneMatrix));
                if(!renderer.setPose(pose,&localError) ||
                   !renderer.setProjection(bytes(draw.camera),bytes(draw.scale),origin,size) ||
                   (draw.ordinaryLighting && !renderer.setLighting(bytes(draw.light),bytes(draw.color)))) {
                    ++result.failed; report(i,localError.empty()?"invalid pose/projection/light":localError); continue;
                }
                if(!draw.ordinaryLighting) renderer.clearLighting();
                const bool diagnostic=knownDiagnostic(draw);
                const auto before=renderer.resourceStats();
                const bool success=renderer.draw(draw.mesh->bytes,draw.mesh->parsed.mesh,framebuffer,
                    width,height,draw.material->bytes,&localError,depthMode);
                accumulate(before,renderer.resourceStats());
                if(!success) { ++result.failed; report(i,localError); continue; }
                ++result.drawn;
                if(diagnostic || result.depthDiagnostic) {
                    ++result.diagnostic;
                    report(i,diagnostic?"diagnostic material/lighting branch":"diagnostic shared depth/clip branch");
                }
            } catch(const std::exception& e) {++result.failed; report(i,e.what());}
            catch(...) {++result.failed; report(i,"unknown renderer failure");}
        }
        result.complete=result.drawn==result.expected && !result.offscreen && !result.depthDiagnostic &&
            !result.diagnostic && !result.unsupported && !result.failed;
        return result;
    }

    // Diagnostic opt-in: run Base before the intervening scene categories,
    // Deferred after them. All is useful for isolated actor-only A/B. The
    // external scene must supply its real RGBA8 color texture, never a guess.
    enum class PassPhase { Base, Deferred, All };
    NativeActorSceneDrawResult drawVerifiedPassPlan(const NativeActorSceneFrame& frame,uint32_t framebuffer,
        uint32_t colorTexture,int32_t width,int32_t height,std::array<float,2> origin,std::array<float,2> size,
        PassPhase phase=PassPhase::All,std::span<const NativeActorPassInputs> inputs={},std::string* error=nullptr,
        bool fastBlend=false,bool allowTextureBarrier=false,bool batchAdjacent=false,bool visibilityProbe=false,bool cinematicExtendedDepth16=false) {
        NativeActorSceneDrawResult result;
        result.depthDiagnostic=true;
        if(cinematicExtendedDepth16&&!batchAdjacent){if(error)*error="Extended PSMZ16S requires ordered native actor batches";result.failed=1;return result;}
        if(error)error->clear();
        const auto report=[&](size_t ordinal,const std::string& reason){
            if(error&&error->empty())*error="Actor pass "+std::to_string(ordinal)+": "+reason;
        };
        NativeActorPassPlan plan;
        if(!colorTexture||width<=0||height<=0||!buildNativeActorPassPlan(frame,plan,inputs)){
            result.failed=frame.draws.size();report(0,"invalid pass plan or color target");return result;
        }
        result.offscreen=plan.offscreenDraws;
        result.expected=(phase!=PassPhase::Deferred?plan.base.size():0)+(phase!=PassPhase::Base?plan.deferred.size():0);
        std::vector<std::vector<bool>> specialParts;
        if(nativeActorSpecialLightingEnabled()){
            specialParts.resize(frame.draws.size());
            for(size_t i=0;i<frame.draws.size();++i){const auto& d=frame.draws[i];if(!d.mesh)continue;const auto& parts=d.mesh->parsed.mesh.parts;
                specialParts[i].resize(parts.size());for(size_t j=0;j<parts.size();++j)specialParts[i][j]=nativeActorSpecialPartEligible(d,j);}
        }
        const auto special=[&](const NativeActorPassOperation& op){return op.drawOrdinal<specialParts.size()&&op.partIndex<specialParts[op.drawOrdinal].size()&&specialParts[op.drawOrdinal][op.partIndex]&&nativeActorSpecialGroupEligible(frame.draws[op.drawOrdinal],op);};
        // Preserve the exact source-family reason rather than the generic
        // selected-batch message. Bounded by immutable resource/part/group.
        const auto reportUnsupported=[&](const NativeActorPassOperation& op){
            const auto& d=frame.draws[op.drawOrdinal];const auto& p=d.mesh->parsed.mesh.parts[op.partIndex];const auto& g=p.drawGroups[op.groupIndex];const auto& m=*d.material;const auto& extra=plan.inputs[op.drawOrdinal];
            using Key=std::array<uint64_t,5>;static std::array<Key,96> keys{};static size_t used{};const Key key{d.mesh->parsed.key.hash,m.hash,op.partIndex,op.groupIndex,op.diagnostic};
            if(std::find(keys.begin(),keys.begin()+used,key)!=keys.begin()+used||used==keys.size())return;keys[used++]=key;
            std::fprintf(stderr,"[native-actor-pass-source-reject] frame=%llu ordinal=%u caller=%x mesh=%016llx group_index=%u material=%016llx root_flags=%x part=%u model_flags=%x group=%u group_flags=%x strip=%u strips=%zu op_kind=%u mask=%x base_material=%u source_overlay=%u palette_keys=%u,%u selected_material=%u alltx_rows=%zu ordinary=%u flag8=%u alpha=%u slots=%u,%u\n",(unsigned long long)frame.frameId,op.drawOrdinal,d.sourceCaller,(unsigned long long)d.mesh->parsed.key.hash,d.mesh->parsed.key.groupIndex,(unsigned long long)m.hash,d.mesh->parsed.groupFlags,op.partIndex,p.modelFlags,op.groupIndex,g.flags,op.stripIndex,g.strips.size(),unsigned(op.kind),op.diagnostic,g.material,g.overlayMaterial,g.basePaletteKey,g.overlayPaletteKey,op.materialIndex,m.parsed.textures.size(),unsigned(d.ordinaryLighting),unsigned(extra.hasFlag8),extra.alphaByte,extra.primarySlot,extra.secondarySlot);
            const auto bytes=std::span<const uint8_t>(m.bytes);
            for(size_t i=0;i<m.parsed.textures.size()&&i<64;++i){const auto& t=m.parsed.textures[i];if(i!=g.material&&i!=g.overlayMaterial&&i!=op.materialIndex&&!(t.width==64&&t.height==64))continue;
                uint64_t tex{},pal{};if(nativeMaterialRangeFits(t.texelOffset,t.texelSize,bytes.size()))tex=nativeActorMeshKey(bytes.subspan(t.texelOffset,t.texelSize),0).hash;if(nativeMaterialRangeFits(t.paletteOffset,t.paletteSize,bytes.size()))pal=nativeActorMeshKey(bytes.subspan(t.paletteOffset,t.paletteSize),0).hash;
                std::fprintf(stderr,"[native-actor-pass-source-material] frame=%llu ordinal=%u row=%zu size=%u,%u bits=%u tex_bytes=%u palette_bytes=%u tex=%016llx palette=%016llx\n",(unsigned long long)frame.frameId,op.drawOrdinal,i,unsigned(t.width),unsigned(t.height),unsigned(t.bitsPerTexel),t.texelSize,t.paletteSize,(unsigned long long)tex,(unsigned long long)pal);
            }
        };
        // Result counters in this entry point represent individual operations
        // (selected strips), not actors, and are deliberately diagnostic.
        auto renderOps=[&](const std::vector<NativeActorPassOperation>& ops){
            const NativeActorPassOperation* priorSuccessful=nullptr;
            for(const auto& op:ops){
                const auto* immediatelyPrior=priorSuccessful;priorSuccessful=nullptr;
                const auto& d=frame.draws[op.drawOrdinal];
                const auto& extra=plan.inputs[op.drawOrdinal];
                const auto& parts=d.mesh->parsed.mesh.parts;
                const auto& part=parts[op.partIndex];
                const bool flag8=op.kind==NativeActorPassKind::Flag8Base||op.kind==NativeActorPassKind::Flag8Overlay;const bool specialLit=special(op);
                if((op.diagnostic && op.kind!=NativeActorPassKind::Diagnostic)||
                     (op.kind==NativeActorPassKind::SpecialOpaque&&!specialLit)||(flag8&&!extra.hasFlag8)) {
                    ++result.unsupported;reportUnsupported(op);report(op.drawOrdinal,"unverified selected pass inputs/material");continue;
                }
                size_t index=op.stripIndex;
                for(size_t p=0;p<op.partIndex;++p)
                    for(const auto& g:parts[p].drawGroups)index+=g.strips.size();
                for(size_t g=0;g<op.groupIndex;++g)index+=part.drawGroups[g].strips.size();
                using K=native_model::StripPassKind;
                K k=K::Diagnostic;
                switch(op.kind) {
                    case NativeActorPassKind::Opaque:k=K::Opaque;break;
                    case NativeActorPassKind::Flag8Base:k=K::Flag8Base;break;
                    case NativeActorPassKind::Flag8Overlay:k=K::Flag8Overlay;break;
                    case NativeActorPassKind::DeferredType1:k=K::DeferredType1;break;
                    default:break;
                }
                if(specialLit)k=op.kind==NativeActorPassKind::SpecialOpaque?K::SpecialOpaque:K::SpecialDiagnostic;
                native_model::StripPass pass{k,uint32_t(index),op.materialIndex,specialLit?0x5006bu:op.test,specialLit?uint8_t(128):extra.alphaByte,
                                             extra.overlayColorAdd,colorTexture,&overlayScratch_};
                if(fastBlend)pass.fastBlend=classifyNativeActorFastBlend(frame,plan,op,immediatelyPrior,allowTextureBarrier?NativeActorTextureBarrier::CoreOrArb:NativeActorTextureBarrier::None);
                try {
                    auto& renderer=rendererFor(d);
                    std::string localError;
                    auto pose=std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(d.pose.data()),
                                                     d.pose.size()*sizeof(NativeActorSceneMatrix));
                    if(!renderer.setPose(pose,&localError)||
                       !renderer.setProjection(bytes(d.camera),bytes(d.scale),origin,size)||
                       ((d.ordinaryLighting||flag8||specialLit)&&!renderer.setLighting(bytes(d.light),bytes(d.color)))) {
                        ++result.failed;report(op.drawOrdinal,localError.empty()?"invalid matrices":localError);continue;
                    }
                    if(!d.ordinaryLighting&&!flag8&&!specialLit)renderer.clearLighting();
                    const auto before=renderer.resourceStats();
                    NativeActorCinematicSampleProbe visibility(visibilityProbe);
                    const bool success=renderer.draw(d.mesh->bytes,d.mesh->parsed.mesh,framebuffer,width,height,
                        d.material->bytes,&localError,native_model::DepthMode::Shared16Diagnostic,&pass);
                    visibility.finish(frame.frameId,op.drawOrdinal,unsigned(phase),1,success);
                    accumulate(before,renderer.resourceStats());
                    if(!success){++result.failed;report(op.drawOrdinal,localError);continue;}
                    priorSuccessful=&op;++result.drawn;++result.diagnostic;
                    if(specialLit){++result.specialStrips;result.specialVertices+=op.vertexCount;}
                }catch(const std::exception& e){++result.failed;report(op.drawOrdinal,e.what());}
                catch(...){++result.failed;report(op.drawOrdinal,"unknown pass renderer failure");}
            }
        };
        auto renderBatches=[&](const std::vector<NativeActorPassOperation>& ops){
            // Only contiguous runs of the same captured submission. Never
            // regroup another actor or combine base/deferred phases.
            for(size_t start=0;start<ops.size();){
                size_t end=start+1;const uint32_t ordinal=ops[start].drawOrdinal;
                const auto& d=frame.draws[ordinal];const auto& extra=plan.inputs[ordinal];const auto& parts=d.mesh->parsed.mesh.parts;
                const auto lit=[&](const NativeActorPassOperation& op){return d.ordinaryLighting||op.kind==NativeActorPassKind::Flag8Base||op.kind==NativeActorPassKind::Flag8Overlay||special(op);};
                // Preserve fallback shading on an adjacent diagnostic strip,
                // which historically clears lighting unless ordinary.
                while(end<ops.size()&&ops[end].drawOrdinal==ordinal&&lit(ops[end])==lit(ops[start]))++end;
                std::vector<native_model::StripPass> selected;selected.reserve(end-start);bool flag8=false,specialLit=false;size_t specialStrips=0,specialVertices=0;
                const NativeActorPassOperation* priorAccepted=nullptr;
                for(size_t k=start;k<end;++k){const auto& op=ops[k];const auto* prior=priorAccepted;priorAccepted=nullptr;
                    const bool reflection=op.kind==NativeActorPassKind::Flag8Base||op.kind==NativeActorPassKind::Flag8Overlay;
                    if((op.diagnostic&&op.kind!=NativeActorPassKind::Diagnostic)||(op.kind==NativeActorPassKind::SpecialOpaque&&!special(op))||(reflection&&!extra.hasFlag8)){
                        ++result.unsupported;reportUnsupported(op);report(ordinal,"unverified selected batch inputs/material");continue;
                    }
                    flag8|=reflection;const bool specialOp=special(op);specialLit|=specialOp;
                    size_t index=op.stripIndex;for(size_t p=0;p<op.partIndex;++p)for(const auto& g:parts[p].drawGroups)index+=g.strips.size();
                    for(size_t g=0;g<op.groupIndex;++g)index+=parts[op.partIndex].drawGroups[g].strips.size();
                    using K=native_model::StripPassKind;K kind=K::Diagnostic;
                    switch(op.kind){case NativeActorPassKind::Opaque:kind=K::Opaque;break;case NativeActorPassKind::Flag8Base:kind=K::Flag8Base;break;case NativeActorPassKind::Flag8Overlay:kind=K::Flag8Overlay;break;case NativeActorPassKind::DeferredType1:kind=K::DeferredType1;break;default:break;}
                    if(specialOp){kind=op.kind==NativeActorPassKind::SpecialOpaque?K::SpecialOpaque:K::SpecialDiagnostic;++specialStrips;specialVertices+=op.vertexCount;}
                    native_model::StripPass pass{kind,uint32_t(index),op.materialIndex,specialOp?0x5006bu:op.test,specialOp?uint8_t(128):extra.alphaByte,extra.overlayColorAdd,colorTexture,&overlayScratch_};
                    if(fastBlend)pass.fastBlend=classifyNativeActorFastBlend(frame,plan,op,prior,allowTextureBarrier?NativeActorTextureBarrier::CoreOrArb:NativeActorTextureBarrier::None);
                    selected.push_back(pass);priorAccepted=&op;
                    // A failed GPU op aborts the whole batch; a later paired
                    // reflection cannot run if its prepared base did not draw.
                }
                start=end;if(selected.empty())continue;
                try{
                    auto& renderer=rendererFor(d);std::string localError;auto pose=std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(d.pose.data()),d.pose.size()*sizeof(NativeActorSceneMatrix));
                    if(!renderer.setPose(pose,&localError)||!renderer.setProjection(bytes(d.camera),bytes(d.scale),origin,size)||
                       ((d.ordinaryLighting||flag8||specialLit)&&!renderer.setLighting(bytes(d.light),bytes(d.color)))){
                        result.failed+=selected.size();report(ordinal,localError.empty()?"invalid batch actor matrices":localError);continue;
                    }
                    if(!d.ordinaryLighting&&!flag8&&!specialLit)renderer.clearLighting();const auto before=renderer.resourceStats();
                    NativeActorCinematicSampleProbe visibility(visibilityProbe);
                    const bool extended=cinematicExtendedDepth16&&d.ordinaryLighting&&!flag8&&!specialLit;
                    const bool success=renderer.drawStripBatch(d.mesh->bytes,d.mesh->parsed.mesh,framebuffer,width,height,d.material->bytes,selected,&localError,0u,extended,d.mesh,d.material);
                    if(extended&&success&&visibilityProbe)std::fprintf(stderr,"[native-cinematic-depth16] frame=%llu ordinal=%u phase=%u strips=%zu source_gequal_full=1 stored_low16=1\n",(unsigned long long)frame.frameId,ordinal,unsigned(phase),selected.size());
                    visibility.finish(frame.frameId,ordinal,unsigned(phase),selected.size(),success);
                    accumulate(before,renderer.resourceStats());
                    if(!success){result.failed+=selected.size();report(ordinal,localError);continue;}
                    result.drawn+=selected.size();result.diagnostic+=selected.size();result.specialStrips+=specialStrips;result.specialVertices+=specialVertices;
                }catch(const std::exception& e){result.failed+=selected.size();report(ordinal,e.what());}
                 catch(...){result.failed+=selected.size();report(ordinal,"unknown batch actor failure");}
            }
        };
        if(batchAdjacent){if(phase!=PassPhase::Deferred)renderBatches(plan.base);if(phase!=PassPhase::Base)renderBatches(plan.deferred);}
        else{if(phase!=PassPhase::Deferred)renderOps(plan.base);if(phase!=PassPhase::Base)renderOps(plan.deferred);}
        return result;
    }

    void shutdown() {
        overlayScratch_.release();
        for(auto& e:pool_) e.renderer->shutdown();
        pool_.clear(); totals_={}; sequence_=evictions_=0;
    }
};

} // namespace drakengard


