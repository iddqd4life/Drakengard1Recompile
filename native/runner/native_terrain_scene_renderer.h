#pragma once
// GL-context-bound native terrain consumer. It submits only the immutable
// selected descriptors from NativeTerrainSceneBridge, preserves draw order
// and never clears/composites the caller's framebuffer.
#include "native_terrain_scene_bridge.h"
#include "native_terrain_slot_selection.h"
#include "native_terrain_ordinary_alpha_grid.h"
#include "native_terrain_dual_renderer.h"
#include "native_water_renderer.h"
#include "../tools/native_terrain/native_terrain_renderer.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

namespace drakengard {
enum class NativeTerrainSceneMode : uint32_t {
    GeometryDiagnostic, TextureApproxNearestRepeat,
    PlainModulateFogApproxNearestRepeat, PlainModulateFogApproxLinearRepeat,
    DualShadedFogApproxNearestRepeat, DualShadedFogApproxLinearRepeat,
    DualShadedFogApproxLinearRepeatNativeClip
};
struct NativeTerrainSceneDrawResult {
    size_t drawn{}, diagnostic{}, unsupported{}, dualUnsupported{}, materialUnsupported{}, failed{};
    size_t rgbOnlyBlendDrawn{}, baseAlphaDiagnostic{},ordinaryAlphaDrawn{},ordinaryAlphaSplitStrips{};
    size_t dualDrawn{},dualPrimarySplitDiagnostic{},dualSecondaryBatches{};
    size_t nativeClipDrawn{}, waterDrawn{},waterUnsupported{},facingTested{},facingCulled{},facingFullyCulled{};
    NativeWaterSubmitTrace waterReadyTrace{};
    // No complete claim until all material, fog, alpha and exceptional
    // depth branches have a verified native implementation.
    bool complete{};
};
struct NativeTerrainSceneRendererStats {
    uint64_t resourceUploads{},cacheHits{},gpuSubmissions{},evictions{},stateScopes{};
};

class NativeTerrainSceneRenderer {
    using Resource=std::shared_ptr<const NativeTerrainSceneResource>;
    using Renderer=native_terrain::Renderer;
    using Binding=native_terrain::MaterialBinding;
    using Key=std::tuple<uint32_t,uint32_t,uint32_t>;
    struct OrdinaryStep {uint32_t id{};::native_terrain::OrdinaryPaletteAlpha alpha{};NativeTerrainFacingPlane facing{};};
    struct Alias { uint32_t id{}; bool textureReady{},water{},opaque128{};std::vector<OrdinaryStep> steps; };
    struct Entry {
        Resource resource;
        std::unique_ptr<Renderer> renderer;
        std::map<Key,Alias> aliases;
        std::map<Key,std::vector<NativeTerrainDualAliasStep>> dualSequences;
        uint64_t used{};
    };
    std::vector<Entry> cache_;
    size_t capacity_;
    uint64_t sequence_{};
    NativeTerrainSceneRendererStats stats_{};
    NativeWaterRenderer water_;
    bool waterSourceReady_{},scopedBatching_{};

    static bool validDraw(const NativeTerrainSceneDraw& d,size_t ordinal) noexcept {
        if(d.ordinal!=ordinal || !d.resource || d.pass>=3 || d.lod>=4) return false;
        const auto& m=d.resource->mesh;
        if(d.descriptor>=m.descriptors.size() || d.cluster>=m.clusters.size())return false;
        const auto& cluster=m.clusters[d.cluster];const auto& descriptor=m.descriptors[d.descriptor];
        const size_t slot=3*(d.pass*4+d.lod);
        if(descriptor.clusterIndex!=d.cluster || d.packedOrigin!=cluster.packedOrigin ||
           cluster.referenceWords[slot]!=m.sections[3]+d.descriptor*32 ||
           cluster.referenceWords[slot+1]!=d.materialListOffset ||
           cluster.referenceWords[slot+2]!=d.materialListBOffset)return false;
        bool nonzeroW=false;
        for(size_t i=0;i<16;++i){
            const auto v=std::bit_cast<float>(d.projection[i]);
            if(!std::isfinite(v))return false;
            if(i%4==3 && v!=0)nonzeroW=true;
        }
        return nonzeroW && ::native_terrain::validFog(d.fog);
    }

    static Entry import(Resource resource){
        Entry entry;entry.resource=std::move(resource);
        const auto& source=*entry.resource;const auto& mesh=source.mesh;
        const auto ordinary=::native_terrain::ordinaryStrips(mesh,source.variants);
        std::map<uint32_t,NativeTerrainFacingPlane> facingByTag;if(nativeTerrainFacingDynamicEnabled())for(size_t i=0;i<source.variants.strips.size();++i){const auto& v=source.variants.strips[i];if(v.type==2)facingByTag.emplace(v.tagOffset,nativeTerrainFacingVariant(source.variants,source.bytes,i));}
        using Format=::native_terrain::TextureFormat;
        std::vector<::native_terrain::Strip> aliases;
        std::vector<std::array<int32_t,3>> origins;
        std::vector<Binding> bindings;
        std::vector<::native_terrain::OrdinaryAlphaGrid> alphaGrids;
        std::vector<uint32_t> ids;
        std::vector<uint8_t> colorStrides;
        std::map<std::pair<uint32_t,uint32_t>,uint32_t> texturePairs;
        const auto materialId=[&](uint32_t a,uint32_t b,uint32_t ordinal){
            if(!::native_terrain::fits(a,2,source.bytes.size()) ||
               !::native_terrain::fits(b,2,source.bytes.size()) ||
               ordinal>=uint32_t(source.bytes[a])+source.bytes[a+1] ||
               ordinal>=uint32_t(source.bytes[b])+source.bytes[b+1] ||
               !::native_terrain::fits(a+2+ordinal*2,2,source.bytes.size()) ||
               !::native_terrain::fits(b+2+ordinal*2,2,source.bytes.size()))return UINT32_MAX;
            auto pair=std::pair{uint32_t(::native_terrain::read16(source.bytes,a+2+ordinal*2)),
                                uint32_t(::native_terrain::read16(source.bytes,b+2+ordinal*2))};
            if(const auto found=texturePairs.find(pair);found!=texturePairs.end())return found->second;
            Binding binding;uint32_t id=UINT32_MAX;
            if(::native_terrain::parseTextureResource(source.bytes,mesh,pair.first,false,binding.texture) &&
               ::native_terrain::parseTextureResource(source.bytes,mesh,pair.second,true,binding.palette)){
                const auto& t=binding.texture;const auto& p=binding.palette;
                bool small=t.format==Format::Index4;
                auto alpha=::native_terrain::ordinaryAlphaGrid(source.bytes,t,p);
                if((small || t.format==Format::Index8) && p.format==Format::Rgba32Palette && alpha &&
                   uint64_t(p.width)*p.height==(small?16u:256u)){
                    // Caller explicitly requests texture approximation. No
                    // sampler/alpha/light state is invented as exact gameplay.
                    id=static_cast<uint32_t>(bindings.size());
                    bindings.push_back(std::move(binding));alphaGrids.push_back(std::move(*alpha));
                }
            }
            texturePairs.emplace(pair,id);return id;
        };
        uint32_t waterMaterial=UINT32_MAX,nextAlias=0;
        // Build every verified referenced ordinary descriptor alias once,
        // never just the current frame subset. Subsequent camera/LOD/list
        // changes therefore do not trigger geometry or material reuploads.
        for(const auto& cluster:mesh.clusters)for(size_t slot=0;slot<12;++slot){
            const auto rel=cluster.referenceWords[slot*3];
            if(!rel)continue;
            const auto id=(rel-mesh.sections[3])/32;
            const auto& descriptor=mesh.descriptors[id];
            if(descriptor.type!=2 && descriptor.type!=0x400)continue;
            const auto a=cluster.referenceWords[slot*3+1],b=cluster.referenceWords[slot*3+2];
            const Key key{id,a,b};
            if(entry.aliases.contains(key))continue;
            auto first=std::lower_bound(ordinary.begin(),ordinary.end(),id,
                [](const ::native_terrain::Strip& s,uint32_t v){return s.descriptor<v;});
            auto last=std::upper_bound(first,ordinary.end(),id,
                [](uint32_t v,const ::native_terrain::Strip& s){return v<s.descriptor;});
            if(first==last)continue;
            const uint32_t virtualId=nextAlias++;
            using WaterPair=native_terrain_scene_detail::WaterPair;
            const bool water=native_terrain_scene_detail::selectedWaterPair(source,a,b,descriptor.type,1)==WaterPair::Original;
            if(water&&waterMaterial==UINT32_MAX){waterMaterial=uint32_t(bindings.size());Binding binding;binding.dynamicWater=true;bindings.push_back(std::move(binding));::native_terrain::OrdinaryAlphaGrid grid;grid.all={48,48};alphaGrids.push_back(std::move(grid));}
            bool ready=true,opaque128=true;
            std::vector<uint32_t> materialIds;materialIds.reserve(size_t(last-first));
            std::vector<::native_terrain::OrdinaryPaletteAlpha> stripAlphas;stripAlphas.reserve(size_t(last-first));
            for(auto strip=first;strip!=last;++strip){
                const auto material=water&&strip->materialOrdinal==0?waterMaterial:materialId(a,b,strip->materialOrdinal);
                materialIds.push_back(material);ready&=material!=UINT32_MAX;
                const auto alpha=material==UINT32_MAX?::native_terrain::OrdinaryPaletteAlpha{0,255}: ::native_terrain::ordinaryStripAlpha(source.bytes,*strip,alphaGrids[material]);stripAlphas.push_back(alpha);opaque128&=material!=UINT32_MAX&&alpha.opaque128();
            }
            // Preserve original inter-strip order for variable-alpha FB_ONLY.
            // Only grouped opaque128 (or unchanged special water) can share one
            // draw-range ID. Geometry bytes are not duplicated on the GPU.
            Alias out{virtualId,ready,water,opaque128,{}};
            const bool partition=(!opaque128&&!water)||nativeTerrainFacingDynamicEnabled();
            size_t index=0;
            for(auto strip=first;strip!=last;++strip,++index){
                const auto material=materialIds[index];const auto range=stripAlphas[index];
                const auto drawId=partition&&index?nextAlias++:virtualId;
                auto alias=*strip;alias.descriptor=drawId;aliases.push_back(alias);
                origins.push_back(cluster.packedOrigin);ids.push_back(material);colorStrides.push_back(3);
                if(partition||!index){NativeTerrainFacingPlane facing{};if(nativeTerrainFacingDynamicEnabled()){if(descriptor.type==2){const auto found=facingByTag.find(strip->tagOffset);if(found!=facingByTag.end())facing=found->second;}else facing=nativeTerrainFacingOrdinary(*strip,source.bytes);}out.steps.push_back({drawId,range,facing});}
            }
            entry.aliases.emplace(key,std::move(out));
        }
        NativeTerrainDualAliasPlan dual;
        if(buildNativeTerrainDualAliasPlan(source,dual)){
            const uint32_t aliasBase=nextAlias;
            const uint32_t materialBase=static_cast<uint32_t>(bindings.size());
            for(auto& material:dual.materialBindings)
                bindings.push_back({std::move(material.texture),std::move(material.palette)});
            for(size_t j=0;j<dual.strips.size();++j){
                auto strip=dual.strips[j];strip.descriptor+=aliasBase;aliases.push_back(strip);
                origins.push_back(dual.origins[j]);colorStrides.push_back(dual.colorStrides[j]);
                ids.push_back(materialBase+dual.materialIds[j]);
            }
            for(auto& [key,sequence]:dual.sequences){
                for(auto& step:sequence){step.id+=aliasBase;for(auto& face:step.facing)face.id+=aliasBase;}
                entry.dualSequences.emplace(key,std::move(sequence));
            }
        }
        // If a dual import is rejected, ordinary aliases still draw and the
        // corresponding dual scene records are explicitly unsupported.
        if(!aliases.empty()){
            entry.renderer=std::make_unique<Renderer>();
            entry.renderer->setResource(source.bytes,aliases,origins,bindings,ids,colorStrides);
        }
        return entry;
    }
    Entry& rendererFor(const Resource& resource) {
        for(auto& cache:cache_)if(cache.resource==resource || cache.resource->bytes==resource->bytes){
            cache.used=++sequence_;++stats_.cacheHits;return cache;
        }
        Entry entry=import(resource);entry.used=++sequence_;
        if(entry.renderer)++stats_.resourceUploads;
        if(cache_.size()==capacity_){
            auto oldest=std::min_element(cache_.begin(),cache_.end(),[](const auto& a,const auto& b){return a.used<b.used;});
            cache_.erase(oldest);++stats_.evictions;
        }
        cache_.push_back(std::move(entry));return cache_.back();
    }

public:
    explicit NativeTerrainSceneRenderer(size_t capacity=8):capacity_(std::clamp<size_t>(capacity,1,16)) {
        const auto* enabled=std::getenv("DRAKENGARD_NATIVE_TERRAIN_SCOPED");
        scopedBatching_=enabled&&enabled[0]=='1'&&enabled[1]=='\0';
    }
    NativeTerrainSceneRenderer(const NativeTerrainSceneRenderer&)=delete;
    NativeTerrainSceneRenderer& operator=(const NativeTerrainSceneRenderer&)=delete;
    NativeTerrainSceneRendererStats resourceStats() const noexcept {return stats_;}
    size_t residentCount() const noexcept {return cache_.size();}
    // Opt-in until byte-for-byte real-frame A/B and GL state tests pass.
    void setScopedBatching(bool enabled) noexcept {scopedBatching_=enabled;}
    bool scopedBatching() const noexcept {return scopedBatching_;}
    bool setWaterSource(std::span<const uint8_t> bytes,std::string* error=nullptr){
        waterSourceReady_=water_.setSource(bytes,error);return waterSourceReady_;
    }
    NativeWaterStats waterStats() const noexcept{return water_.stats();}
    // The caller clears the shared FBO once. SharedOrdinary16 depth skips
    // exceptional high-Z fragments; depth writes, fog, alpha/lighting and
    // actual sampler state remain diagnostic. Shut down on the owning GL context.
    NativeTerrainSceneDrawResult draw(const NativeTerrainSceneFrame& frame,uint32_t framebuffer,
        int32_t width,int32_t height,NativeTerrainSceneMode mode=NativeTerrainSceneMode::GeometryDiagnostic,
        std::string* error=nullptr,std::optional<NativeTerrainSlotRange> selection=std::nullopt){
        NativeTerrainSceneDrawResult result;
        if(error)error->clear();
        const auto report=[&](size_t ordinal,const std::string& reason){
            if(error && error->empty())*error="Terrain draw "+std::to_string(ordinal)+": "+reason;
        };
        auto viewport=frame.viewport;
        if(!frame.frameId || frame.draws.empty() || width<=0 || height<=0 ||
           !std::isfinite(viewport.x) || !std::isfinite(viewport.y) ||
           !std::isfinite(viewport.width) || !std::isfinite(viewport.height) ||
           viewport.width<=0 || viewport.height<=0 || static_cast<uint32_t>(mode)>6){
            result.failed=frame.draws.size();report(0,"invalid viewport/frame/mode");return result;
        }
        // Default mode retains legacy callback order, with no index allocation.
        // Explicit slot draws are stable subsequences of the original immutable
        // capture; they never renumber or mutate descriptors/resources.
        std::vector<size_t> selected;
        if(selection && !nativeTerrainSelectSlot(frame.draws,*selection,selected)){
            result.failed=1;report(0,"invalid original terrain OT slot/range");return result;
        }
        const size_t selectedCount=selection?selected.size():frame.draws.size();
        if(!selectedCount){result.complete=true;return result;}
        const auto at=[&](size_t i){return selection?selected[i]:i;};
        const bool texture=mode!=NativeTerrainSceneMode::GeometryDiagnostic;
        const bool nativeClip=mode==NativeTerrainSceneMode::DualShadedFogApproxLinearRepeatNativeClip;
        const bool dual=nativeClip || mode==NativeTerrainSceneMode::DualShadedFogApproxNearestRepeat ||
                        mode==NativeTerrainSceneMode::DualShadedFogApproxLinearRepeat;
        const bool fog=dual || mode==NativeTerrainSceneMode::PlainModulateFogApproxNearestRepeat ||
                       mode==NativeTerrainSceneMode::PlainModulateFogApproxLinearRepeat;
        const bool linear=nativeClip || mode==NativeTerrainSceneMode::DualShadedFogApproxLinearRepeat ||
                          mode==NativeTerrainSceneMode::PlainModulateFogApproxLinearRepeat;
        const auto preview=linear?
            native_terrain::Preview::PlainModulateFogLinearApprox:
            fog?native_terrain::Preview::PlainModulateFog:
            texture?native_terrain::Preview::Texture:native_terrain::Preview::Rgb;
        uint32_t waterTexture=0;bool attemptedWater=false;
        std::string waterError;
        const auto ensureWater=[&]{
            if(!attemptedWater){
                attemptedWater=true;
                if(waterSourceReady_&&frame.waterAnimation&&frame.waterDraws&&
                   water_.update(*frame.waterAnimation,linear?NativeWaterFilter::LinearRepeatApprox:NativeWaterFilter::NearestRepeat,&waterError))
                    waterTexture=water_.texture();
            }
            return waterTexture;
        };
        // The water producer has its own GL compute state. Finish its update
        // before any fixed terrain draw sequence scope begins.
        if(scopedBatching_ && texture && frame.waterDraws && (!selection||selection->slot==5))ensureWater();
        const auto sameFog=[](const ::native_terrain::Fog& a,const ::native_terrain::Fog& b) {
            return a.nearDistance==b.nearDistance && a.farDistance==b.farDistance && a.color==b.color;
        };
        // Batch consecutive exact resource+camera records; never reorder
        // passes, LODs, camera transitions or instance/world submissions.
        for(size_t i=0;i<selectedCount;){
            const size_t begin=i;const auto& first=frame.draws[at(begin)];
            size_t end=begin+1;
            while(end<selectedCount && frame.draws[at(end)].resource==first.resource &&
                  frame.draws[at(end)].projection==first.projection &&
                  ((!fog && !scopedBatching_) || (sameFog(frame.draws[at(end)].fog,first.fog) &&
                           frame.draws[at(end)].pass==first.pass &&
                           frame.draws[at(end)].alphaReference==first.alphaReference)))++end;
            i=end;
            std::vector<uint32_t> valid;
            for(size_t k=begin;k<end;++k){
                const size_t j=at(k);
                const auto& d=frame.draws[j];
                if(!validDraw(d,j)){++result.failed;report(j,"invalid immutable capture record");continue;}
                const auto type=d.resource->mesh.descriptors[d.descriptor].type;
                if(type==0x100 || type==0x20000){
                    if(!dual){++result.unsupported;++result.dualUnsupported;report(j,"dual material mode not enabled");continue;}
                }else if(type!=2 && type!=0x400){++result.unsupported;report(j,"terrain variant unsupported");continue;}
                valid.push_back(static_cast<uint32_t>(j));
            }
            if(valid.empty())continue;
            Entry* resident=nullptr;
            try {resident=&rendererFor(frame.draws[valid.front()].resource);}
            catch(const std::exception& e){result.failed+=valid.size();report(at(begin),e.what());continue;}
            catch(...){result.failed+=valid.size();report(at(begin),"unknown native terrain resource import failure");continue;}
            native_terrain::Perspective view{};
            for(size_t j=0;j<16;++j)view.projection[j]=std::bit_cast<float>(first.projection[j]);
            view.mapScale={1,1,1};view.viewportOrigin={viewport.x,viewport.y};
            view.viewportSize={viewport.width,viewport.height};
            view.fog=first.fog;view.alphaReference=first.alphaReference;
            const bool pass2=fog && first.pass==2;
            std::vector<uint32_t> ordinaryIds;size_t ordinaryDrawCount=0;
            std::optional<Renderer::ProjectedSequence> scope;
            const auto clipMode=nativeClip?native_terrain::ClipMode::HomogeneousGpuDiagnostic:native_terrain::ClipMode::ExistingDiagnostic;
            const auto render=[&](std::span<const uint32_t> ids,native_terrain::AlphaMode alpha,uint32_t dynamicTexture=0){
                if(scopedBatching_){
                    // Fixed resource/camera/pass/fog/reference/preview group.
                    // After an exceptional draw restore the whole saved state
                    // before any later group/operation is attempted.
                    try {
                        if(!scope){scope.emplace(*resident->renderer,framebuffer,width,height,view,preview,native_terrain::DepthMode::SharedOrdinary16,clipMode);++stats_.stateScopes;}
                        scope->draw(ids,alpha,dynamicTexture);
                    }catch(...){scope.reset();throw;}
                }else{
                    ++stats_.stateScopes;
                    resident->renderer->drawDescriptorsProjected(framebuffer,width,height,view,ids,
                        preview,native_terrain::DepthMode::SharedOrdinary16,alpha,clipMode,dynamicTexture);
                }
                ++stats_.gpuSubmissions;
            };
            const auto flush=[&]{
                if(ordinaryIds.empty())return;
                try{
                    render(ordinaryIds,pass2?native_terrain::AlphaMode::RgbOnlyBlend:native_terrain::AlphaMode::OpaqueDiagnostic);
                    result.drawn+=ordinaryDrawCount;result.diagnostic+=ordinaryDrawCount;
                    if(pass2)result.rgbOnlyBlendDrawn+=ordinaryDrawCount;
                    if(fog && first.pass==0)result.baseAlphaDiagnostic+=ordinaryDrawCount;
                }catch(const std::exception& e){result.failed+=ordinaryDrawCount;report(at(begin),e.what());}
                catch(...){result.failed+=ordinaryDrawCount;report(at(begin),"unknown ordinary terrain draw failure");}
                ordinaryIds.clear();ordinaryDrawCount=0;
            };
            for(auto j:valid){
                const auto& d=frame.draws[j];
                const bool facingMode=nativeTerrainFacingDynamicEnabled();
                const auto visible=[&](const NativeTerrainFacingPlane& plane)->std::optional<bool>{if(!facingMode)return true;if(!d.facingCamera)return {};auto v=nativeTerrainFacingVisible(plane,*d.facingCamera);if(v){++result.facingTested;if(!*v)++result.facingCulled;}return v;};
                const auto type=d.resource->mesh.descriptors[d.descriptor].type;
                const Key key{d.descriptor,d.materialListOffset,d.materialListBOffset};
                if(type==0x100 || type==0x20000){
                    flush(); // preserve exact interleaving with ordinary draws
                    const auto sequence=resident->dualSequences.find(key);
                    if(sequence==resident->dualSequences.end() || !resident->renderer){
                        ++result.unsupported;++result.dualUnsupported;report(j,"dual alias sequence unavailable");continue;
                    }
                    try{
                        bool anyVisible=false;
                        const auto idsFor=[&](const NativeTerrainDualAliasStep& s){std::vector<uint32_t> ids;if(!facingMode){ids.push_back(s.id);return ids;}if(s.facing.empty())throw std::runtime_error("missing dual source facing aliases");for(const auto& q:s.facing){auto v=visible(q.plane);if(!v)throw std::runtime_error("missing authored dual facing plane");if(*v)ids.push_back(q.id);}return ids;};
                        for(size_t k=0;k<sequence->second.size();){
                            const auto& step=sequence->second[k++];
                            const auto id=idsFor(step);anyVisible|=!id.empty();
                            if(step.secondary || pass2){
                                if(scopedBatching_){
                                    // Merge contiguous equal state only. The
                                    // original strip/primitive order remains
                                    // exactly the supplied multidraw order;
                                    // no cross-partition or camera regroup.
                                    std::vector<uint32_t> ids=id;
                                    if(step.secondary)++result.dualSecondaryBatches;
                                    while(k<sequence->second.size()&&(sequence->second[k].secondary||pass2)){
                                        const auto& next=sequence->second[k++];
                                        auto more=idsFor(next);anyVisible|=!more.empty();ids.insert(ids.end(),more.begin(),more.end());if(next.secondary)++result.dualSecondaryBatches;
                                    }
                                    if(!ids.empty())render(ids,native_terrain::AlphaMode::RgbOnlyBlend);
                                }else{
                                    if(!id.empty())render(id,native_terrain::AlphaMode::RgbOnlyBlend);
                                    if(step.secondary)++result.dualSecondaryBatches;
                                }
                            }else{
                                // Retain original FB_ONLY per-batch low then
                                // high partition; never merge across a depth
                                // write or reorder depth-tied primitives.
                                if(!id.empty()){render(id,native_terrain::AlphaMode::BlendDepthFailColor);
                                render(id,native_terrain::AlphaMode::BlendDepthPass);}
                                ++result.dualPrimarySplitDiagnostic;
                            }
                        }
                        if(!anyVisible)++result.facingFullyCulled;++result.dualDrawn;++result.drawn;++result.diagnostic;
                        if(pass2)++result.rgbOnlyBlendDrawn;
                    }catch(const std::exception& e){++result.failed;report(j,e.what());}
                    catch(...){++result.failed;report(j,"unknown dual terrain draw failure");}
                    continue;
                }
                const auto alias=resident->aliases.find(key);
                if(alias==resident->aliases.end() || !resident->renderer){
                    ++result.failed;report(j,"verified mesh alias not imported");continue;
                }
                using WaterPair=native_terrain_scene_detail::WaterPair;
                const auto waterPair=native_terrain_scene_detail::selectedWaterPair(*d.resource,d.materialListOffset,d.materialListBOffset,type,d.pass);
                std::vector<const OrdinaryStep*> visibleSteps;visibleSteps.reserve(alias->second.steps.size());bool facingBad=false;
                for(const auto& step:alias->second.steps){auto v=visible(step.facing);if(!v){facingBad=true;break;}if(*v)visibleSteps.push_back(&step);}
                if(facingBad){++result.failed;report(j,"missing authored ordinary facing plane");continue;}
                if(visibleSteps.empty()&&facingMode){++result.facingFullyCulled;++result.drawn;++result.diagnostic;if(waterPair==WaterPair::Original)++result.waterDrawn;continue;}
                if(texture && (alias->second.water||waterPair!=WaterPair::None)){
                    flush();
                    if(!alias->second.water||waterPair!=WaterPair::Original||!alias->second.textureReady||!ensureWater()){
                        ++result.unsupported;++result.materialUnsupported;++result.waterUnsupported;
                        report(j,waterError.empty()?"native water source/animation unavailable (no fallback)":waterError);continue;
                    }
                    try{
                        std::vector<uint32_t> id;for(const auto* step:visibleSteps)id.push_back(step->id);
                        // Original water target alpha=48, ordinary vertex alpha=128. TEST GREAT/FB_ONLY: failed alpha writes color+alpha but not depth.
                        render(id,d.alphaReference<48?native_terrain::AlphaMode::BlendDepthPass:native_terrain::AlphaMode::BlendDepthFailColor,waterTexture);
                        ++result.drawn;++result.diagnostic;++result.waterDrawn;
                        if(gsWaterReadyTraceEnabled())result.waterReadyTrace.append(&frame,water_.readyTrace(),{d.resource->id,d.cluster,d.descriptor,d.pass,d.lod,d.ordinal});
                    }catch(const std::exception& e){++result.failed;report(j,e.what());}
                    continue;
                }
                if(texture && !alias->second.textureReady){
                    ++result.unsupported;++result.materialUnsupported;report(j,"material pair unavailable (no fallback)");continue;
                }
                if(fog&&!pass2&&(!alias->second.opaque128||d.alphaReference>=128)){
                    flush();
                    try{
                        size_t split=0;
                        // Only contiguous equivalent single-mode draws may
                        // share a native multidraw. Mixed low/high is closed
                        // at each original strip before the next strip starts.
                        std::vector<uint32_t> sameMode;std::optional<native_terrain::AlphaMode> pendingMode;
                        const auto emitPending=[&]{if(pendingMode&&!sameMode.empty())render(sameMode,*pendingMode);sameMode.clear();pendingMode.reset();};
                        for(const auto* visibleStep:visibleSteps){const auto& step=*visibleStep;
                            const auto plan=::native_terrain::ordinaryAlphaPlan(d.pass,d.alphaReference,step.alpha);
                            if(plan.lowColorOnly&&plan.highColorDepth){
                                emitPending();const std::array<uint32_t,1> id{step.id};
                                render(id,native_terrain::AlphaMode::BlendDepthFailColor);render(id,native_terrain::AlphaMode::BlendDepthPass);++split;
                            }else{
                                const auto mode=plan.opaqueFast?native_terrain::AlphaMode::OpaqueDiagnostic:plan.lowColorOnly?native_terrain::AlphaMode::BlendDepthFailColor:native_terrain::AlphaMode::BlendDepthPass;
                                if(pendingMode&&*pendingMode!=mode)emitPending();pendingMode=mode;sameMode.push_back(step.id);
                            }
                        }
                        emitPending();
                        ++result.drawn;++result.diagnostic;++result.ordinaryAlphaDrawn;result.ordinaryAlphaSplitStrips+=split;
                        static unsigned samples{};if(samples<12){++samples;std::fprintf(stderr,"[native-terrain-ordinary-alpha] frame=%llu resource=%llu descriptor=%u pass=%u aref=%u strips=%zu split=%zu test=GREAT_FB_ONLY alpha=src_over\n",(unsigned long long)frame.frameId,(unsigned long long)d.resource->id,d.descriptor,d.pass,unsigned(d.alphaReference),alias->second.steps.size(),split);}
                    }catch(const std::exception& e){++result.failed;report(j,e.what());}
                    continue;
                }
                for(const auto* step:visibleSteps)ordinaryIds.push_back(step->id);
                ++ordinaryDrawCount;
            }
            flush();
        }
        if(result.diagnostic)report(0,"diagnostic terrain lighting/fog/alpha/material/depth path");
        if(nativeClip)result.nativeClipDrawn=result.drawn;
        result.complete=result.drawn==selectedCount && !result.diagnostic && !result.unsupported && !result.failed;
        return result;
    }
    // Slot 3/5/10 corresponds to pass 0/1/2 respectively. Caller orders
    // these against actor/effect/UI slots on their shared FBO. If another
    // semantic producer shares a slot, caller may split this into disjoint
    // original-ordinal ranges after obtaining actual commit provenance.
    NativeTerrainSceneDrawResult drawSlot(const NativeTerrainSceneFrame& frame,uint32_t slot,
        uint32_t framebuffer,int32_t width,int32_t height,NativeTerrainSceneMode mode=NativeTerrainSceneMode::GeometryDiagnostic,
        std::string* error=nullptr,size_t firstOrdinal=0,size_t endOrdinal=std::numeric_limits<size_t>::max()) {
        return draw(frame,framebuffer,width,height,mode,error,NativeTerrainSlotRange{slot,firstOrdinal,endOrdinal});
    }
    void shutdown(){cache_.clear();water_.shutdown();waterSourceReady_=false;stats_={};sequence_=0;}
};
} // namespace drakengard

