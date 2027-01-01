#pragma once
// First source-authored native terrain domain: typed immutable draw groups,
// no guest DMA/GIF/VIF/VU packet execution. Explicitly not a retire permission.
#include "native_terrain_scene_bridge.h"
#include "native_terrain_slot_selection.h"
#include "native_terrain_dual_renderer.h"
#include "native_terrain_ordinary_alpha_grid.h"
#include "native_terrain_domain_expected.h"
#include <map>
#include <memory>
#include <set>
namespace drakengard {
struct NativeTerrainSetupControl {uint32_t cycle{0x404},base{},offset{0x1c2},tops{},code{0x020001c2};bool dbf{};uint32_t top{},itop{};};
// Both original setup producers finish MSCAL2 then STCYCL/BASE/OFFSET.
// TOP/ITOP are the previous pending values latched at that source boundary;
// other state fields intentionally absent (not known/forced by this source).
inline std::optional<NativeTerrainSetupControl> nativeTerrainSetupControl(uint32_t source,uint32_t pendingTops,uint32_t pendingItops)noexcept{
 if((source!=0x25279cu&&source!=0x252dc4u)||pendingTops>=1024||pendingItops>=1024)return {};NativeTerrainSetupControl c;c.top=pendingTops;c.itop=pendingItops;return c;
}
struct NativeTerrainDomainMaterial {uint32_t texture{},palette{};bool water{};bool operator<(const NativeTerrainDomainMaterial& b)const noexcept{return std::tie(water,texture,palette)<std::tie(b.water,b.texture,b.palette);}};
struct NativeTerrainDomainDraw {uint32_t ordinal{},slot{},type{},strips{};std::vector<NativeTerrainDomainMaterial> materials;};
// Exact original ordinary strip list is already stable-sorted by descriptor.
// Index it once per immutable resource; neither strip order nor material list
// interpretation changes when source LOD selection/camera changes.
struct NativeTerrainDomainResourceIndex {
 std::shared_ptr<const NativeTerrainSceneResource> resource;
 std::vector<::native_terrain::Strip> ordinary;
 struct Range{size_t first{},count{};};std::vector<Range> descriptors;
 std::map<std::tuple<uint32_t,uint32_t,bool>,bool> materials;
 explicit NativeTerrainDomainResourceIndex(std::shared_ptr<const NativeTerrainSceneResource> r):resource(std::move(r)){
  if(!resource)throw std::invalid_argument("missing immutable terrain resource");
  ordinary=::native_terrain::ordinaryStrips(resource->mesh,resource->variants);descriptors.resize(resource->mesh.descriptors.size());
  for(size_t i=0;i<ordinary.size();++i){const auto d=ordinary[i].descriptor;if(d>=descriptors.size())throw std::runtime_error("ordinary source descriptor out of range");auto& q=descriptors[d];if(!q.count)q.first=i;else if(q.first+q.count!=i)throw std::runtime_error("ordinary source descriptor not contiguous");++q.count;}
 }
 std::span<const ::native_terrain::Strip> strips(uint32_t d)const noexcept{if(d>=descriptors.size())return {};const auto q=descriptors[d];return std::span<const ::native_terrain::Strip>(ordinary).subspan(q.first,q.count);}
};
struct NativeTerrainDomainPlan {
 uint64_t frame{};std::shared_ptr<const NativeTerrainSceneFrame> scene;std::vector<NativeTerrainDomainDraw> draws;std::array<std::vector<uint32_t>,3> groups;std::array<uint32_t,3> slots{3,5,10};size_t waterDraws{};uint64_t waterHash{};
 std::map<const NativeTerrainSceneResource*,std::shared_ptr<NativeTerrainDomainResourceIndex>> resourceIndex;
};
inline uint64_t nativeTerrainDomainHash(std::span<const uint8_t> b)noexcept{uint64_t h=14695981039346656037ull;for(uint8_t v:b){h^=v;h*=1099511628211ull;}return h;}
inline bool nativeTerrainDomainPair(const NativeTerrainSceneResource& r,uint32_t texture,uint32_t palette,bool ordinary) {
 using namespace ::native_terrain;TextureResource t,p;auto b=std::span<const uint8_t>(r.bytes);if(!parseTextureResource(b,r.mesh,texture,false,t)||!parseTextureResource(b,r.mesh,palette,true,p))return false;
 const bool small=t.format==TextureFormat::Index4;if((!small&&t.format!=TextureFormat::Index8)||p.format!=TextureFormat::Rgba32Palette||uint64_t(p.width)*p.height!=(small?16u:256u))return false;
 return !ordinary||bool(ordinaryAlphaGrid(b,t,p));
}
inline bool nativeTerrainDomainMatches(const NativeTerrainSceneFrame& f)noexcept{
 if(!f.frameId||f.draws.size()!=nativeTerrainDomainExpected.size())return false;
 for(size_t n=0;n<f.draws.size();++n){const auto& d=f.draws[n];const auto& e=nativeTerrainDomainExpected[n];if(!d.resource||d.ordinal!=e.ordinal||d.resource->id!=e.resource||d.cluster!=e.cluster||d.descriptor!=e.descriptor||d.pass!=e.pass||d.lod!=e.lod||d.materialListOffset!=e.listA||d.materialListBOffset!=e.listB)return false;}return true;
}
inline bool nativeTerrainDynamicDomainMatches(const NativeTerrainSceneFrame& f)noexcept{
 if(!f.frameId||f.draws.empty()||f.draws.size()>8192u)return false;
 for(size_t n=0;n<f.draws.size();++n){const auto& d=f.draws[n];if(!d.resource||d.ordinal!=n||d.pass>=3||d.lod>=4||!d.facingCamera||!nativeTerrainFacingFinite(*d.facingCamera)||(*d.facingCamera)[3]!=0x3f800000u)return false;const auto& m=d.resource->mesh;if(d.cluster>=m.clusters.size()||d.descriptor>=m.descriptors.size())return false;const auto& desc=m.descriptors[d.descriptor];const auto& c=m.clusters[d.cluster];const auto k=3u*(d.pass*4+d.lod);if((desc.type!=2&&desc.type!=0x100&&desc.type!=0x400&&desc.type!=0x20000)||desc.clusterIndex!=d.cluster||c.referenceWords[k]!=m.sections[3]+d.descriptor*32u||c.referenceWords[k+1]!=d.materialListOffset||c.referenceWords[k+2]!=d.materialListBOffset)return false;}
 return !f.waterDraws||bool(f.waterAnimation);
}
inline bool rebindNativeTerrainDomainPlan(NativeTerrainDomainPlan& p,std::shared_ptr<const NativeTerrainSceneFrame> f,std::span<const uint8_t> water)noexcept{
 const bool dynamic=nativeTerrainFacingDynamicEnabled();if(!p.scene||!f||!(dynamic?nativeTerrainDynamicDomainMatches(*f):nativeTerrainDomainMatches(*f))||(!dynamic&&!f->waterAnimation)||f->waterDraws!=p.waterDraws||p.waterHash!=nativeTerrainDomainHash(water)||p.scene->draws.size()!=f->draws.size())return false;
 for(size_t i=0;i<f->draws.size();++i){const auto& a=p.scene->draws[i];const auto& b=f->draws[i];if(a.resource!=b.resource||a.cluster!=b.cluster||a.descriptor!=b.descriptor||a.pass!=b.pass||a.lod!=b.lod||a.materialListOffset!=b.materialListOffset||a.materialListBOffset!=b.materialListBOffset)return false;}
 p.frame=f->frameId;p.scene=std::move(f);return true;
}
inline bool buildNativeTerrainDomainPlan(std::shared_ptr<const NativeTerrainSceneFrame> f,std::span<const uint8_t> waterBytes,NativeTerrainDomainPlan& out){
 using namespace ::native_terrain;try{NativeTerrainDomainPlan p;const bool dynamic=nativeTerrainFacingDynamicEnabled();if(!f||!(dynamic?nativeTerrainDynamicDomainMatches(*f):nativeTerrainDomainMatches(*f)))return false;p.frame=f->frameId;p.scene=f;
 // Cache ownership follows only resources actually selected by this scene;
 // no static/global lifetime or hash-only aliasing between level loads.
 const auto cacheFor=[&](const std::shared_ptr<const NativeTerrainSceneResource>& r)->NativeTerrainDomainResourceIndex&{
  auto at=p.resourceIndex.find(r.get());if(at!=p.resourceIndex.end())return *at->second;
  std::shared_ptr<NativeTerrainDomainResourceIndex> entry;auto previous=out.resourceIndex.find(r.get());if(previous!=out.resourceIndex.end()&&previous->second&&previous->second->resource==r)entry=previous->second;else entry=std::make_shared<NativeTerrainDomainResourceIndex>(r);
  return *p.resourceIndex.emplace(r.get(),std::move(entry)).first->second;
 };
 const auto material=[&](NativeTerrainDomainResourceIndex& index,uint32_t texture,uint32_t palette,bool ord){auto key=std::tuple{texture,palette,ord};auto at=index.materials.find(key);if(at!=index.materials.end())return at->second;const bool ok=nativeTerrainDomainPair(*index.resource,texture,palette,ord);index.materials.emplace(key,ok);return ok;};
 for(size_t n=0;n<f->draws.size();++n){const auto& d=f->draws[n];const auto* e=dynamic?nullptr:&nativeTerrainDomainExpected[n];if(!d.resource||d.ordinal!=n||(!dynamic&&(d.ordinal!=e->ordinal||d.resource->id!=e->resource||d.cluster!=e->cluster||d.descriptor!=e->descriptor||d.pass!=e->pass||d.lod!=e->lod||d.materialListOffset!=e->listA||d.materialListBOffset!=e->listB)))return false;
  const auto& r=*d.resource;const auto& m=r.mesh;auto b=std::span<const uint8_t>(r.bytes);if(d.cluster>=m.clusters.size()||d.descriptor>=m.descriptors.size()||d.pass>=3||d.lod>=4)return false;const auto& desc=m.descriptors[d.descriptor];const auto& c=m.clusters[d.cluster];const size_t index=3*(d.pass*4+d.lod);
  if((!dynamic&&(desc.type!=e->type||desc.vertexCount!=e->vertices||desc.payloadLength!=e->payloadBytes))||!fits(desc.payloadOffset,desc.payloadLength,b.size())||(!dynamic&&nativeTerrainDomainHash(b.subspan(desc.payloadOffset,desc.payloadLength))!=e->payloadHash)||desc.clusterIndex!=d.cluster||c.referenceWords[index]!=m.sections[3]+d.descriptor*32||c.referenceWords[index+1]!=d.materialListOffset||c.referenceWords[index+2]!=d.materialListBOffset)return false;
  const auto water=native_terrain_scene_detail::selectedWaterPair(r,d.materialListOffset,d.materialListBOffset,desc.type,d.pass);const bool isWater=water==native_terrain_scene_detail::WaterPair::Original;if(water==native_terrain_scene_detail::WaterPair::Unsupported||(!dynamic&&isWater!=e->water))return false;
  NativeTerrainDomainDraw draw{uint32_t(n),nativeTerrainOtSlot(d.pass),desc.type,0,{}};std::set<NativeTerrainDomainMaterial> used;auto& resourceIndex=cacheFor(d.resource);
  if(desc.type==2||desc.type==0x400){for(const auto& s:resourceIndex.strips(d.descriptor)){++draw.strips;if(isWater&&s.materialOrdinal==0){used.insert({0,0,true});continue;}const auto a=d.materialListOffset,z=d.materialListBOffset,o=s.materialOrdinal;if(!fits(a,2,b.size())||!fits(z,2,b.size())||o>=uint32_t(b[a])+b[a+1]||o>=uint32_t(b[z])+b[z+1]||!fits(a+2+2*o,2,b.size())||!fits(z+2+2*o,2,b.size()))return false;const auto t=read16(b,a+2+2*o),q=read16(b,z+2+2*o);if(!material(resourceIndex,t,q,true))return false;used.insert({t,q,false});}}
  else if(desc.type==0x100||desc.type==0x20000){std::vector<NativeTerrainDualIssue> order;if(!nativeTerrainDualIssueOrder(r,d.descriptor,order))return false;for(const auto& issue:order){const auto& batch=r.variants.batches[issue.batchIndex];for(uint32_t j=0;j<batch.stripCount;++j){const auto& s=r.variants.strips[batch.firstStrip+j];DualMaterialBinding pair;if(!resolveDualMaterial(b,m,s,d.materialListOffset,d.materialListBOffset,pair))return false;const auto t=issue.secondary?pair.secondary:pair.primary;if(!material(resourceIndex,t.textureIndex,t.paletteIndex,false))return false;used.insert({t.textureIndex,t.paletteIndex,false});++draw.strips;}}}else return false;
  if(!draw.strips||used.empty())return false;draw.materials.assign(used.begin(),used.end());p.waterDraws+=isWater;p.groups[d.pass].push_back(uint32_t(n));p.draws.push_back(std::move(draw));
 }
 WaterSource water;if(p.waterDraws!=f->waterDraws||(p.waterDraws&&(!f->waterAnimation||!parseWaterSource(waterBytes,water)))||(!dynamic&&(p.waterDraws!=6||!f->waterAnimation||p.groups[0].size()!=49||p.groups[1].size()!=6||p.groups[2].size()!=4)))return false;
 p.waterHash=nativeTerrainDomainHash(waterBytes);out=std::move(p);return true;}catch(...){return false;}
}
// Caller supplies the existing native GL drawSlot function at the correct game
// order boundaries (3,5,8 actor,10,14 actor). No guest packets submitted here.
class NativeTerrainDomainProducer {
 const NativeTerrainDomainPlan& plan_;size_t next_{};bool bad_{};
public:
 // The render pass keeps this exact immutable plan alive throughout all three
 // synchronous slot submissions; do not copy all materials every frame.
 explicit NativeTerrainDomainProducer(const NativeTerrainDomainPlan& p):plan_(p){}
 NativeTerrainDomainProducer(NativeTerrainDomainPlan&&)=delete;
 template<class RenderSlot> bool submit(uint32_t slot,RenderSlot render){if(bad_||!plan_.scene||next_>=plan_.slots.size()||slot!=plan_.slots[next_])return bad_=true,false;
   const auto& result=render(*plan_.scene,slot);if(result.failed||result.unsupported||result.drawn!=plan_.groups[next_].size())return bad_=true,false;++next_;return true;}
 bool complete()const noexcept{return !bad_&&plan_.scene&&plan_.frame==plan_.scene->frameId&&next_==plan_.slots.size();}
 // Intentionally no skip/retire API: producer completion alone cannot prove
 // retained guest control, physical ownership or external texture users.
};
}
