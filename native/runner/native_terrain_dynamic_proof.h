#pragma once
// Optional bounded observation only. Shared by source/GL/UI; neither grants
// source admission nor waits for presentation. Pointer identity is compared,
// never dereferenced or retained beyond the existing publication lifetimes.
inline bool nativeTerrainDynamicProofEnabled()noexcept{static const bool e=[](){auto* q=std::getenv("DRAKENGARD_NATIVE_TERRAIN_DYNAMIC_PROOF");return q&&q[0]=='1'&&!q[1];}();return e&&nativeTerrainFacingDynamicEnabled();}
struct NativeTerrainProofFacing {uint64_t frame{};size_t draws{},a{},b{},c{},water{},tested{},culled{},fullyCulled{};};
class NativeTerrainDynamicProofLedger {
 struct Row{NativeDisplayKey key{};const NativeFieldScenePublished* pub{};size_t draws{},water{};unsigned stages{};};
 std::mutex mutex_;std::array<Row,256> rows_{};size_t count_{},joined_{};
 enum:unsigned {Gpu=1,Retired=2,Post=4,Complete=7};
 Row* findFrame(uint64_t f)noexcept{for(size_t i=0;i<count_;++i)if(rows_[i].key.frame==f)return &rows_[i];return nullptr;}
 Row* find(const NativeFieldScenePublished* p)noexcept{if(!p)return nullptr;auto* r=findFrame(p->frameId);return r&&r->pub==p?r:nullptr;}
 void mark(Row& r,unsigned stage)noexcept{if(r.stages&stage)return;r.stages|=stage;if(r.stages==Complete)++joined_;}
public:
 bool select(NativeDisplayKey key,const NativeFieldScenePublished* p,size_t draws,size_t water)noexcept{
  if(!key||!p||p->frameId!=key.frame||draws<=59||water>draws)return false;std::lock_guard lock(mutex_);if(count_>=rows_.size()||joined_>=8||findFrame(key.frame))return false;rows_[count_++]={key,p,draws,water,0};return true;
 }
 bool gpu(const NativeFieldScenePublished* p,const NativeTerrainProofFacing& f)noexcept{
  std::lock_guard lock(mutex_);auto* r=find(p);if(!r||(r->stages&Gpu)||f.frame!=r->key.frame||f.draws!=r->draws||f.water!=r->water||f.a+f.b+f.c!=f.draws||!f.tested||!f.culled||f.culled>f.tested||f.fullyCulled>f.draws||f.fullyCulled>f.culled)return false;mark(*r,Gpu);return true;
 }
 void retired(NativeDisplayKey key)noexcept{std::lock_guard lock(mutex_);auto* r=findFrame(key.frame);if(r&&r->key==key)mark(*r,Retired);}
 std::optional<NativeDisplayKey> post(const NativeFieldScenePublished* p)noexcept{std::lock_guard lock(mutex_);auto* r=find(p);if(!r||(r->stages&Post))return {};mark(*r,Post);return r->key;}
};
inline NativeTerrainDynamicProofLedger nativeTerrainDynamicProof;
