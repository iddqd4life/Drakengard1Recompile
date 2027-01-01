#pragma once
#include "native_sp_particle_source.h"
#include "native_billboard_particle_source.h"
#include "native_ground_blood_source.h"
#include "native_ground_blood_direct.h"
#include "native_environment_fire_source.h"
#include "native_scene_mode.h"
#include <array>
#include <stdexcept>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <thread>
#include <vector>
namespace drakengard {
// Original authored line emitter fn23E4C4, not a graphics packet decoder.
// Retain per-emitter transformed source axes and signed 15-bit particle inputs.
// Queue ordinal metadata is from 235C6C/235D28; no DMA or raster bytes read.
struct NativeParticleLines {
    uint32_t queue{},queueOrdinal{},slot{},sourceCount{},acceptedCount{},rgba{};
    uint64_t alpha{};bool direct{};float sortKey{};
    std::array<float,32> matrix{};
    std::vector<std::array<int16_t,4>> points;
};
// Only non-degenerate source lines wholly inside the original representable domain.
// This is an authored float matrix projection, not replay of VU scratch or packets.
inline bool nativeBillboardDirectEnabled(){static const bool on=[](){auto* q=std::getenv("DRAKENGARD_NATIVE_BILLBOARD_DIRECT");return q&&q[0]=='1'&&!q[1];}();return on&&nativeRenderMode()==NativeRenderMode::Exclusive;}
inline bool nativeBillboardDirectProofEnabled(){static const bool on=[](){auto* q=std::getenv("DRAKENGARD_NATIVE_BILLBOARD_DIRECT_PROOF");return q&&q[0]=='1'&&!q[1];}();return (on||nativeBillboardDirectEnabled())&&nativeRenderMode()==NativeRenderMode::Exclusive;}
inline bool nativeLineDirectEnabled(){static const bool on=[](){auto* q=std::getenv("DRAKENGARD_NATIVE_LINE_DIRECT");return q&&q[0]=='1'&&!q[1];}();return on&&nativeRenderMode()==NativeRenderMode::Exclusive;}
inline bool nativeLineProofEnabled(){static const bool on=[](){auto* q=std::getenv("DRAKENGARD_NATIVE_LINE_DIRECT_PROOF");return q&&q[0]=='1'&&!q[1];}();return (on||nativeLineDirectEnabled())&&nativeRenderMode()==NativeRenderMode::Exclusive;}
inline bool nativeLineDirectInterior(const NativeParticleLines& q){
 for(const auto& pt:q.points)for(unsigned m=0;m<2;m++){
  const float x=float(pt[0])/32768.f,y=float(pt[1])/32768.f,z=float(pt[2])/32768.f;
  std::array<float,4> v{};for(unsigned i=0;i<4;i++){const float* a=q.matrix.data()+16*m;v[i]=((a[i]*x+a[4+i]*y)+a[8+i]*z)+a[12+i];}
  if(!std::isfinite(v[3])||v[3]<=0.f)return false;const float inv=1.f/v[3];
  for(unsigned i=0;i<4;i++){const float f=(i==3?v[i]:v[i]*inv)*16.f;const float hi=i<2?65536.f:2147483648.f;if(!std::isfinite(f)||f<2.f||f>=hi-128.f)return false;}
 }return !q.points.empty();
}
inline uint64_t nativeLineDirectDigest(const NativeParticleLines& q){uint64_t h=14695981039346656037ull;auto mix=[&](uint64_t v){for(int i=0;i<8;i++){h=(h^(v&255))*1099511628211ull;v>>=8;}};mix(q.queue);mix(q.queueOrdinal);mix(q.sourceCount);mix(q.rgba);mix(q.alpha);mix(std::bit_cast<uint32_t>(q.sortKey));for(float f:q.matrix)mix(std::bit_cast<uint32_t>(f));for(const auto& pt:q.points)for(auto x:pt)mix(uint16_t(x));return h;}
struct NativeLinePresentReceipt{uint64_t frame{},digest{};uint32_t slot{},queue{},ordinal{},points{},atlas{UINT32_MAX};};
struct NativeLinePresentLedger{std::array<NativeLinePresentReceipt,2048> rows{};uint32_t count{};bool overflow{};};
inline constinit thread_local NativeLinePresentLedger nativeLinePresentLedger{};
inline void nativeLineBeginDraw(){nativeLinePresentLedger.count=0;nativeLinePresentLedger.overflow=false;}
inline void nativeLineRememberDraw(uint64_t f,const NativeParticleLines& q){if(!q.direct)return;auto& p=nativeLinePresentLedger;if(p.count>=p.rows.size()){p.overflow=true;return;}p.rows[p.count++]={f,nativeLineDirectDigest(q),q.slot,q.queue,q.queueOrdinal,q.sourceCount};std::fprintf(stderr,"[native-line-direct-draw] frame=%llu slot=%u queue=%x ordinal=%u points=%u digest=%llx\n",(unsigned long long)f,q.slot,q.queue,q.queueOrdinal,q.sourceCount,(unsigned long long)nativeLineDirectDigest(q));}
inline void nativeBillboardRememberDraw(uint64_t f,const NativeBillboardParticleBatch& b){if(!b.direct)return;auto& p=nativeLinePresentLedger;if(p.count>=p.rows.size()){p.overflow=true;return;}p.rows[p.count++]={f,nativeBillboardDirectDigest(b),b.slot,b.queue,b.queueOrdinal,b.acceptedCount,b.asset->id};std::fprintf(stderr,b.environmentFire?"[native-env-fire-direct-draw] frame=%llu slot=%u queue=%x ordinal=%u points=%u atlas=%u digest=%llx\n":"[native-billboard-direct-draw] frame=%llu slot=%u queue=%x ordinal=%u points=%u atlas=%u digest=%llx\n",(unsigned long long)f,b.slot,b.queue,b.queueOrdinal,b.acceptedCount,b.asset->id,(unsigned long long)nativeBillboardDirectDigest(b));}
inline std::vector<NativeLinePresentReceipt> nativeLinePrepareProof(uint64_t f){std::vector<NativeLinePresentReceipt> out;const auto& p=nativeLinePresentLedger;if(p.overflow||!f)return out;for(unsigned i=0;i<p.count;i++)if(p.rows[i].frame==f)out.push_back(p.rows[i]);return out;}
inline void nativeLinePresent(uint64_t f,std::span<const NativeLinePresentReceipt> rows){if(!f||rows.empty())return;static thread_local uint64_t last{};if(f==last)return;for(const auto& q:rows)if(q.frame!=f||!q.points||(q.atlas==0x110?q.slot!=144:q.slot!=150))return;last=f;for(const auto& q:rows)if(q.atlas==0x110)std::fprintf(stderr,"[native-env-fire-direct-present] frame=%llu slot=%u queue=%x ordinal=%u points=%u atlas=%u digest=%llx\n",(unsigned long long)f,q.slot,q.queue,q.ordinal,q.points,q.atlas,(unsigned long long)q.digest);else if(q.atlas!=UINT32_MAX)std::fprintf(stderr,"[native-billboard-direct-present] frame=%llu slot=%u queue=%x ordinal=%u points=%u atlas=%u digest=%llx\n",(unsigned long long)f,q.slot,q.queue,q.ordinal,q.points,q.atlas,(unsigned long long)q.digest);else std::fprintf(stderr,"[native-line-direct-present] frame=%llu slot=%u queue=%x ordinal=%u points=%u digest=%llx\n",(unsigned long long)f,q.slot,q.queue,q.ordinal,q.points,(unsigned long long)q.digest);}
struct NativeParticleQueueDraw{uint32_t slot{},ordinal{};bool oriented{},ground{};};
struct NativeParticleLineFrame {uint64_t frameId{};std::vector<NativeParticleLines> lines;uint32_t unsupported{},texturedCalls{};std::vector<NativeSpParticleBatch> sprites;std::vector<NativeBillboardParticleBatch> billboards;std::vector<NativeParticleQueueDraw> queueDraws;std::vector<NativeGroundBloodBatch> ground;};
inline bool nativeParticleLinesEnabled(){static const bool x=[](){auto* q=std::getenv("DRAKENGARD_NATIVE_PARTICLES");return q&&q[0]=='1'&&!q[1];}();return x;}
inline bool nativeBillboardParticlesEnabled(){static const bool requested=[](){auto* q=std::getenv("DRAKENGARD_NATIVE_BILLBOARD_PARTICLES");return q&&q[0]==49&&!q[1];}();return requested&&nativeParticleLinesEnabled()&&nativeRenderMode()==NativeRenderMode::Exclusive;}
class NativeParticleLineCollector {
    struct BillboardProofKey{uint64_t assetHash{},last{};uint32_t frames{};};std::array<BillboardProofKey,768> billboardProof_{};std::optional<NativeBillboardParticleBatch> billboardCandidate_;
    static uint32_t billboardProofIndex(const NativeBillboardParticleBatch& b){return b.asset->id*3u+(b.blend==0x42?0u:b.blend==0x44?1u:2u);}
    uint32_t envFireQueue_{},envFireCamera_{};std::array<uint8_t,2048> envFireOrdinals_{};std::array<uint32_t,2> envFireProof_{};std::array<uint64_t,2> envFireLast_{};std::optional<NativeEnvironmentFireCandidate> envFireCandidate_;std::optional<NativeBillboardParticleBatch> envFireReference_;
    uint64_t active_{};std::array<uint8_t,2048> directLineOrdinals_{};uint32_t lineQueue_{};uint32_t lineProofMatches_{};uint64_t lineProofLast_{};std::optional<NativeParticleLines> lineCandidate_;std::optional<NativeParticleLines> pending_;std::vector<NativeParticleLines> staged_,ordered_;uint32_t unsupported_{},textured_{};std::optional<NativeSpParticleBatch> spritePending_;std::vector<NativeSpParticleBatch> sprites_;std::optional<NativeBillboardParticleBatch> billboardPending_;std::vector<NativeBillboardParticleBatch> billboardStaged_,billboards_;std::vector<NativeParticleQueueDraw> queueDraws_;
    std::optional<NativeGroundBloodBatch> groundPending_;std::vector<NativeGroundBloodBatch> groundStaged_,ground_;std::array<float,16> groundCamera_{};uint32_t groundObserved_{},groundUnknown_{};bool groundPreflight_{};std::optional<NativeGroundBloodBatch> groundDirectCandidate_;uint32_t groundDirectMatches_{},groundDirectProofTypes_{};uint64_t groundDirectLastProof_{};
public:
    void begin(uint64_t f){active_=f;envFireQueue_=envFireCamera_=0;envFireOrdinals_.fill(0);envFireCandidate_.reset();envFireReference_.reset();billboardCandidate_.reset();directLineOrdinals_.fill(0);lineQueue_=0;lineCandidate_.reset();pending_.reset();staged_.clear();ordered_.clear();unsupported_=textured_=0;spritePending_.reset();sprites_.clear();billboardPending_.reset();billboardStaged_.clear();billboards_.clear();queueDraws_.clear();groundPending_.reset();groundStaged_.clear();ground_.clear();groundObserved_=groundUnknown_=0;groundPreflight_=false;groundDirectCandidate_.reset();}
    void environmentFireQueueBegin(uint64_t f,uint32_t queue,uint32_t camera){if(f==active_&&f){envFireQueue_=queue;envFireCamera_=camera;envFireOrdinals_.fill(0);}}
    std::optional<std::pair<uint32_t,float>> environmentFirePrepare(uint64_t f,std::span<const uint8_t> ram,uint32_t queue,uint32_t record,uint64_t blend){
      envFireCandidate_.reset();envFireReference_.reset();if(!nativeEnvironmentFireProofEnabled()||!f||f!=active_||queue!=envFireQueue_||!particleAtlasRange(ram,queue,16))return {};
      const uint32_t ordinal=particleAtlasRead16(ram,queue+8),capacity=particleAtlasRead16(ram,queue+10),backing=particleAtlasRead32(ram,queue+12);if(capacity!=0x800||ordinal>=capacity||backing!=0x5fed90||!particleAtlasRange(ram,backing+ordinal*16,16))return {};
      static unsigned envReports{};if(envReports<32||envReports%120==0)std::fprintf(stderr,"[native-env-fire-active-source] frame=%llu queue=%x ordinal=%u record=%x blend=%llx\n",(unsigned long long)f,queue,ordinal,record,(unsigned long long)blend);++envReports;auto b=nativeEnvironmentFireCandidate(ram,envFireCamera_,record,queue,ordinal,blend);if(!b)return {};const unsigned type=blend==0x48?0u:1u;
      if(!nativeEnvironmentFireDirectEnabled()||envFireProof_[type]<8){envFireCandidate_=std::move(b);return {};}
      if(envFireOrdinals_[ordinal])throw std::runtime_error("duplicate direct env fire ordinal");envFireOrdinals_[ordinal]=1;b->batch.direct=true;std::fprintf(stderr,"[native-env-fire-direct-source] frame=%llu slot=144 queue=%x ordinal=%u record=%x points=1 atlas=%u blend=%llx digest=%llx reference_frames=%u old_producer_calls=0\n",(unsigned long long)f,queue,ordinal,record,b->batch.asset->id,(unsigned long long)blend,(unsigned long long)nativeBillboardDirectDigest(b->batch),envFireProof_[type]);const float key=b->distance;billboardStaged_.push_back(std::move(b->batch));return std::pair{ordinal,key};
    }
    void environmentFireReference(uint64_t f,uint32_t queue,uint32_t ordinal,uint32_t record,uint64_t blend,uint32_t rgba,float distance,uint64_t uv0,uint64_t uv1,const std::array<uint64_t,4>& xyz){
      if(!f||f!=active_||queue!=envFireQueue_||!nativeEnvironmentFireProofEnabled()||(blend!=0x42&&blend!=0x48)||!std::isfinite(distance)||(rgba>>24)<12)return;auto atlas=nativeEnvironmentFireAtlas.resolve();if(!atlas)return;
      const uint32_t u0=uint16_t(uv0),v0=uint16_t(uv0>>16),u1=uint16_t(uv1),v1=uint16_t(uv1>>16);if(u0%1024!=8||u1!=u0+1008||v0!=8||v1!=1016||u1>=16384)return;
      NativeBillboardParticleBatch b;b.environmentFire=true;b.asset=std::move(atlas);b.queue=queue;b.queueOrdinal=ordinal;b.slot=144;b.sourceCount=b.acceptedCount=1;b.rgba=rgba;b.blend=blend;b.sortKey=distance;b.uv={uint16_t(u0-8),0,uint16_t(u1-8),1008};NativeBillboardAcceptedQuad a;a.depth=uint32_t(xyz[0]>>32);if(a.depth>65535)return;
      for(unsigned i=0;i<4;i++){if((xyz[i]>>32)!=a.depth)return;a.corners[4*i]=float(uint16_t(xyz[i]));a.corners[4*i+1]=float(uint16_t(xyz[i]>>16));a.corners[4*i+2]=float(a.depth);a.corners[4*i+3]=1.f;}b.acceptedQuads.push_back(a);envFireReference_=std::move(b);
      if(envFireCandidate_&&envFireCandidate_->record!=record)envFireCandidate_.reset();
    }
    void environmentFireCommit(uint64_t f,uint32_t queue,uint32_t count){if(f!=active_||!envFireReference_)return;auto& b=*envFireReference_;if(queue==b.queue&&count==b.queueOrdinal+1){const unsigned t=b.blend==0x48?0u:1u;const uint64_t orig=nativeBillboardDirectDigest(b),direct=envFireCandidate_?nativeBillboardDirectDigest(envFireCandidate_->batch):0;const bool match=direct==orig&&envFireCandidate_.has_value();if(match&&f!=envFireLast_[t]){envFireLast_[t]=f;++envFireProof_[t];}else if(!match)envFireProof_[t]=0;std::fprintf(stderr,"[native-env-fire-reference] frame=%llu blend=%llx match=%u native_digest=%llx original_digest=%llx verified_frames=%u\n",(unsigned long long)f,(unsigned long long)b.blend,unsigned(match),(unsigned long long)direct,(unsigned long long)orig,envFireProof_[t]);billboardStaged_.push_back(std::move(b));}envFireReference_.reset();envFireCandidate_.reset();}
    void environmentFireLeave(uint64_t f){if(f!=active_)return;if(envFireCandidate_){const auto& b=envFireCandidate_->batch;const unsigned t=b.blend==0x48?0u:1u;envFireProof_[t]=0;std::fprintf(stderr,"[native-env-fire-reference-rejected] frame=%llu blend=%llx native_digest=%llx reason=original-no-accepted-group\n",(unsigned long long)f,(unsigned long long)b.blend,(unsigned long long)nativeBillboardDirectDigest(b));}envFireCandidate_.reset();envFireReference_.reset();}
    void lineQueueBegin(uint64_t f,uint32_t queue,uint32_t slot){if(active_!=f||slot!=150)return;for(auto v:directLineOrdinals_)if(v==1)throw std::runtime_error("pending direct lines at queue reinitialization");directLineOrdinals_.fill(0);lineQueue_=queue;}
    std::optional<uint32_t> lineDirectPrepare(uint64_t f,std::span<const uint8_t> ram,uint32_t emitter,uint32_t points,uint32_t queue,uint32_t count,float sortKey,const float* axes){
      lineCandidate_.reset();if(!nativeLineProofEnabled()||!active_||f!=active_||queue!=lineQueue_||!emitter||!points||!count||count>256||!axes||!std::isfinite(sortKey)||!particleAtlasRange(ram,emitter,0x50)||!particleAtlasRange(ram,points,count*8)||!particleAtlasRange(ram,queue,16))return {};
      const uint32_t ordinal=particleAtlasRead16(ram,queue+8),capacity=particleAtlasRead16(ram,queue+10),backing=particleAtlasRead32(ram,queue+12),mat=particleAtlasRead32(ram,emitter+0x28);if(capacity!=0x800||ordinal>=capacity||backing!=0x63d2c0||!particleAtlasRange(ram,backing+ordinal*16,16)||mat>=256||!particleAtlasRange(ram,0x46a3a0+mat*8,8)||particleAtlasRead64(ram,0x46a3a0+mat*8)!=0x44)return {};
      NativeParticleLines q;q.queue=queue;q.queueOrdinal=ordinal;q.slot=150;q.sourceCount=count;q.acceptedCount=count;q.rgba=particleAtlasRead32(ram,emitter+0x1c);q.alpha=0x44;q.sortKey=sortKey;std::copy_n(axes,32,q.matrix.begin());if(!std::all_of(q.matrix.begin(),q.matrix.end(),[](float v){return std::isfinite(v);}))return {};
      q.points.resize(count);for(uint32_t i=0;i<count;i++)std::memcpy(q.points[i].data(),ram.data()+points+i*8,8);if(!nativeLineDirectInterior(q))return {};
      if(!nativeLineDirectEnabled()||lineProofMatches_<8){lineCandidate_=std::move(q);return {};}
      if(directLineOrdinals_[ordinal])throw std::runtime_error("duplicate direct line ordinal");directLineOrdinals_[ordinal]=1;q.direct=true;std::fprintf(stderr,"[native-line-direct-source] frame=%llu slot=150 queue=%x ordinal=%u points=%u digest=%llx reference_frames=%u old_producer_calls=0\n",(unsigned long long)f,queue,ordinal,count,(unsigned long long)nativeLineDirectDigest(q),lineProofMatches_);staged_.push_back(std::move(q));return ordinal;
    }
    template<class Read64>
    void input(uint64_t f,uint32_t emitter,uint32_t points,uint32_t queue,uint32_t count,uint32_t rgba,uint64_t alpha,const float* matrix,Read64 read64){
        if(!active_||f!=active_)return;
        if(pending_||!emitter||!queue||!points||!count||count>256||!matrix||alpha!=0x44u){++unsupported_;pending_.reset();return;}
        NativeParticleLines p;p.queue=queue;p.sourceCount=count;p.rgba=rgba;p.alpha=alpha;
        std::copy_n(matrix,32,p.matrix.begin());
        if(!std::all_of(p.matrix.begin(),p.matrix.end(),[](float x){return std::isfinite(x);})){++unsupported_;return;}
        p.points.reserve(count);for(uint32_t i=0;i<count;++i){auto word=read64(points+8*i);std::array<int16_t,4> v{};for(unsigned j=0;j<4;++j)v[j]=int16_t(word>>(16*j));p.points.push_back(v);}
        pending_=std::move(p);
    }
    void commit(uint64_t f,uint32_t queue,uint32_t ordinal,uint32_t accepted,bool willEnqueue){
        if(!active_||f!=active_)return;
        if(!pending_||pending_->queue!=queue||!accepted||accepted>pending_->sourceCount){++unsupported_;pending_.reset();return;}
        if(lineCandidate_){auto& c=*lineCandidate_;pending_->sortKey=c.sortKey;pending_->queueOrdinal=ordinal;const bool match=willEnqueue&&accepted==c.sourceCount&&nativeLineDirectDigest(*pending_)==nativeLineDirectDigest(c);if(match&&lineProofLast_!=f){lineProofLast_=f;++lineProofMatches_;}else if(!match)lineProofMatches_=0;std::fprintf(stderr,"[native-line-direct-reference] frame=%llu match=%u accepted=%u points=%u verified_frames=%u\n",(unsigned long long)f,unsigned(match),accepted,c.sourceCount,lineProofMatches_);lineCandidate_.reset();}
        if(willEnqueue){pending_->queueOrdinal=ordinal;pending_->acceptedCount=accepted;staged_.push_back(std::move(*pending_));}
        pending_.reset();
    }
    void leafEnd(uint64_t f){if(f==active_){pending_.reset();if(lineCandidate_){lineProofMatches_=0;lineCandidate_.reset();}}} // all particles clipped or queue rejected.
    void spriteInput(uint64_t f,std::span<const uint8_t> ram,uint32_t object,uint32_t gp){if(!active_||f!=active_)return;spritePending_.reset();NativeSpParticleBatch b;if(nativeSpParticleInputs(ram,object,gp,b)){if(!b.points.empty())spritePending_=std::move(b);}else ++unsupported_;}
    std::optional<uint32_t> spriteSeal(uint64_t f,uint32_t object){if(f!=active_||!spritePending_)return {};if(spritePending_->object!=object){++unsupported_;spritePending_.reset();return {};}const uint32_t ordinal=uint32_t(sprites_.size());sprites_.push_back(std::move(*spritePending_));spritePending_.reset();return ordinal;}
    void spriteLeave(uint64_t f){if(f==active_)spritePending_.reset();}
    std::optional<uint32_t> billboardDirectPrepare(uint64_t f,std::span<const uint8_t> ram,uint32_t emitter,uint32_t points,uint32_t queue,uint32_t count,float sortKey,const float* axes,float cameraScale,float c,float sn){
      billboardCandidate_.reset();if(!nativeBillboardDirectProofEnabled()||!active_||active_!=f||queue!=lineQueue_||!std::isfinite(sortKey)||!particleAtlasRange(ram,queue,16))return {};
      const uint32_t ordinal=particleAtlasRead16(ram,queue+8),capacity=particleAtlasRead16(ram,queue+10),backing=particleAtlasRead32(ram,queue+12);if(capacity!=0x800||ordinal>=capacity||backing!=0x63d2c0||!particleAtlasRange(ram,backing+ordinal*16,16))return {};
      NativeBillboardParticleBatch b;if(!nativeBillboardInputs(ram,emitter,cameraScale,queue,count,axes,b)||!nativeBillboardDirectProject(b,ram,points,c,sn))return {};
      b.queueOrdinal=ordinal;b.slot=150;b.sortKey=sortKey;auto& proof=billboardProof_[billboardProofIndex(b)];if(proof.assetHash!=b.asset->hash)proof={b.asset->hash,0,0};
      if(!nativeBillboardDirectEnabled()||proof.frames<8){billboardCandidate_=std::move(b);return {};}
      if(directLineOrdinals_[ordinal])throw std::runtime_error("duplicate direct billboard ordinal");directLineOrdinals_[ordinal]=1;b.direct=true;std::fprintf(stderr,"[native-billboard-direct-source] frame=%llu slot=150 queue=%x ordinal=%u points=%u atlas=%u blend=%llx asset_hash=%llx digest=%llx reference_frames=%u old_producer_calls=0\n",(unsigned long long)f,queue,ordinal,b.acceptedCount,b.asset->id,(unsigned long long)b.blend,(unsigned long long)b.asset->hash,(unsigned long long)nativeBillboardDirectDigest(b),proof.frames);++textured_;billboardStaged_.push_back(std::move(b));return ordinal;
    }
    template<class Read64>
    void billboardInput(uint64_t f,std::span<const uint8_t> ram,uint32_t emitter,float cameraScale,uint32_t queue,uint32_t points,uint32_t count,const float* matrix,Read64 read64){
        if(!active_||f!=active_)return;billboardPending_.reset();NativeBillboardParticleBatch b;if(!nativeBillboardInputs(ram,emitter,cameraScale,queue,count,matrix,b)||!points){++unsupported_;return;}
        b.inputPoints=points;b.acceptedQuads.reserve(count);billboardPending_=std::move(b);
    }
    // Source 23ECA4 is reached only after all four authored corner checks pass.
    void billboardAccept(uint64_t f,uint32_t currentPoint,const std::array<std::array<int32_t,4>,4>& corners){
        if(f!=active_||!billboardPending_)return;auto& b=*billboardPending_;
        if(currentPoint<b.inputPoints||(currentPoint-b.inputPoints)%8)return;
        const uint32_t index=(currentPoint-b.inputPoints)/8;if(index>=b.sourceCount||(!b.acceptedQuads.empty()&&index<=b.acceptedQuads.back().sourceIndex))return;
        NativeBillboardAcceptedQuad q;q.sourceIndex=index;q.depth=(uint32_t(corners[0][2])>>4)&0xffffffu;
        for(unsigned j=0;j<4;++j){const auto& c=corners[j];if(c[0]<0||c[0]>65535||c[1]<0||c[1]>65535||((uint32_t(c[2])>>4)&0xffffffu)!=q.depth)return;
            q.corners[4*j]=float(c[0]);q.corners[4*j+1]=float(c[1]);q.corners[4*j+2]=float(q.depth);q.corners[4*j+3]=1.f;}
        b.acceptedQuads.push_back(q);
    }
    void billboardCommit(uint64_t f,uint32_t queue,uint32_t ordinal,uint32_t accepted,bool willEnqueue){
        if(!active_||active_!=f)return;++textured_;if(!billboardPending_||billboardPending_->queue!=queue||!accepted||accepted>billboardPending_->sourceCount){nativeBillboardReceipt("commit-missing",0,queue,ordinal,accepted,billboardPending_?billboardPending_->sourceCount:0);billboardPending_.reset();return;}
        if(billboardPending_->acceptedQuads.size()!=accepted){nativeBillboardReceipt("source-accepted-mismatch",billboardPending_->asset->id,queue,ordinal,accepted,billboardPending_->acceptedQuads.size());++unsupported_;billboardPending_.reset();return;}if(billboardCandidate_){auto& c=*billboardCandidate_;auto& proof=billboardProof_[billboardProofIndex(c)];billboardPending_->sortKey=c.sortKey;billboardPending_->queueOrdinal=ordinal;billboardPending_->acceptedCount=accepted;const bool match=willEnqueue&&nativeBillboardDirectDigest(*billboardPending_)==nativeBillboardDirectDigest(c);if(match&&f!=proof.last){proof.last=f;++proof.frames;}else if(!match)proof.frames=0;std::fprintf(stderr,"[native-billboard-direct-reference] frame=%llu atlas=%u blend=%llx asset_hash=%llx match=%u native_digest=%llx original_digest=%llx verified_frames=%u\n",(unsigned long long)f,c.asset->id,(unsigned long long)c.blend,(unsigned long long)c.asset->hash,unsigned(match),(unsigned long long)nativeBillboardDirectDigest(c),(unsigned long long)nativeBillboardDirectDigest(*billboardPending_),proof.frames);billboardCandidate_.reset();}nativeBillboardReceipt(willEnqueue?"commit-ok":"commit-rejected",billboardPending_->asset->id,queue,ordinal,accepted);if(willEnqueue){billboardPending_->queueOrdinal=ordinal;billboardPending_->acceptedCount=accepted;billboardStaged_.push_back(std::move(*billboardPending_));}billboardPending_.reset();
    }
    void billboardLeave(uint64_t f){if(f==active_){billboardPending_.reset();if(billboardCandidate_){billboardProof_[billboardProofIndex(*billboardCandidate_)].frames=0;billboardCandidate_.reset();}}}
    bool groundDirectPrepare(uint64_t f,std::span<const uint8_t> ram,uint32_t queue,uint32_t camera,uint32_t manager,float sortKey){
        if(!active_||f!=active_)return false;groundDirectCandidate_=nativeGroundBloodDirectCandidate(ram,queue,camera,manager,sortKey);if(!groundDirectCandidate_)return false;
        uint32_t typeMask=0;for(const auto& b:groundDirectCandidate_->quads)typeMask|=1u<<(b.asset->id-0x100u);if(!nativeGroundBloodDirectRequested()||groundDirectMatches_<8||(typeMask&~groundDirectProofTypes_))return false;
        // Single native group; original queue was empty. No old packet allocation,
        // DMAC completion or synthetic queue entry. Actual native slot144 owner.
        auto& g=*groundDirectCandidate_;std::fprintf(stderr,"[native-ground-blood-direct-source] frame=%llu slot=%u queue=%x ordinal=0 quads=%zu digest=%llx reference_frames=%u old_producer_calls=0\n",(unsigned long long)f,g.slot,g.queue,g.quads.size(),(unsigned long long)nativeGroundBloodGroupDigest(g),groundDirectMatches_);
        queueDraws_.push_back({g.slot,uint32_t(ground_.size()),false,true});ground_.push_back(std::move(g));groundDirectCandidate_.reset();return true;
    }
    void groundDirectCompare(uint64_t f,const NativeGroundBloodBatch& original){if(!groundDirectCandidate_)return;const auto& candidate=*groundDirectCandidate_;const bool match=original.referenceQuads==original.quads.size()&&candidate.quads.size()==original.quads.size()&&nativeGroundBloodGroupDigest(candidate)==nativeGroundBloodGroupDigest(original);
        if(match&&f!=groundDirectLastProof_){groundDirectLastProof_=f;++groundDirectMatches_;for(const auto& b:original.quads)groundDirectProofTypes_|=1u<<(b.asset->id-0x100u);}else if(!match){groundDirectMatches_=groundDirectProofTypes_=0;}
        std::fprintf(stderr,"[native-ground-blood-direct-reference] frame=%llu match=%u native_quads=%zu original_quads=%zu native_digest=%llx original_digest=%llx verified_frames=%u\n",(unsigned long long)f,unsigned(match),candidate.quads.size(),original.quads.size(),(unsigned long long)nativeGroundBloodGroupDigest(candidate),(unsigned long long)nativeGroundBloodGroupDigest(original),groundDirectMatches_);groundDirectCandidate_.reset();}
    void groundBegin(uint64_t f,uint32_t queue,const std::array<float,16>& camera){if(f!=active_||!f)return;groundPending_.emplace();groundPending_->queue=queue;groundCamera_=camera;groundObserved_=groundUnknown_=0;groundPreflight_=false;}
    void groundAccept(uint64_t f,std::span<const uint8_t> ram,uint32_t record,uint32_t rgba,uint64_t tex0,const NativeGroundBloodReference* reference=nullptr){if(f!=active_||!groundPending_)return;++groundObserved_;NativeBillboardParticleBatch b;if(!nativeGroundBloodRead(ram,record,rgba,tex0,groundCamera_,b)){++groundUnknown_;return;}if(reference){if(!nativeGroundBloodReferenceMatches(b,*reference)){++groundUnknown_;return;}++groundPending_->referenceQuads;}if(groundPending_->quads.size()>=192){++groundUnknown_;return;}groundPending_->quads.push_back(std::move(b));}
    void groundType2(uint64_t f,bool emitted){if(f==active_&&groundPending_&&emitted)++groundUnknown_;}
    void groundPreflight(uint64_t f,uint32_t queue,uint32_t ordinal,uint32_t qwc,bool willEnqueue){
        if(f!=active_||!groundPending_)return;groundPending_->queueOrdinal=ordinal;
        groundPreflight_=willEnqueue&&queue==groundPending_->queue&&qwc==groundObserved_*10u&&!groundUnknown_&&groundObserved_==groundPending_->quads.size()&&groundObserved_>0;
        if(groundObserved_&&!groundPreflight_){static unsigned reports{};if(reports++<32)std::fprintf(stderr,"[native-ground-blood-rejected] frame=%llu source=%u unknown=%u accepted=%zu qwc=%u queue=%x ordinal=%u enqueue=%u\n",(unsigned long long)f,groundObserved_,groundUnknown_,groundPending_->quads.size(),qwc,queue,ordinal,willEnqueue);++unsupported_;}
    }
    void groundCommit(uint64_t f,uint32_t queue,uint32_t ordinal,bool accepted){if(f!=active_||!groundPending_)return;if(groundPreflight_&&accepted&&queue==groundPending_->queue&&ordinal==groundPending_->queueOrdinal+1){groundStaged_.push_back(std::move(*groundPending_));}else if(groundPreflight_)++unsupported_;groundPending_.reset();groundPreflight_=false;}
    void groundLeave(uint64_t f){if(f==active_){groundPending_.reset();groundPreflight_=false;}}
    void textured(uint64_t f){if(f==active_)++textured_;}
    bool sorted(uint64_t f,uint32_t queue,uint32_t ordinal,uint32_t slot){
        if(f!=active_||!active_)return false;
        auto it=std::find_if(staged_.begin(),staged_.end(),[&](const auto& p){return p.queue==queue&&p.queueOrdinal==ordinal;});
        if(it!=staged_.end()){const bool direct=it->direct;if(direct){if(slot!=150||queue!=lineQueue_||ordinal>=directLineOrdinals_.size()||directLineOrdinals_[ordinal]!=1)throw std::runtime_error("direct line slot mismatch");directLineOrdinals_[ordinal]=2;}it->slot=slot;queueDraws_.push_back({slot,uint32_t(ordered_.size()),false});ordered_.push_back(std::move(*it));staged_.erase(it);return direct;}
        auto j=std::find_if(billboardStaged_.begin(),billboardStaged_.end(),[&](const auto& p){return p.queue==queue&&p.queueOrdinal==ordinal;});if(j!=billboardStaged_.end()){const bool direct=j->direct;if(direct){if(j->environmentFire){if(slot!=144||queue!=envFireQueue_||ordinal>=envFireOrdinals_.size()||envFireOrdinals_[ordinal]!=1)throw std::runtime_error("direct env fire slot mismatch");envFireOrdinals_[ordinal]=2;}else{if(slot!=150||queue!=lineQueue_||ordinal>=directLineOrdinals_.size()||directLineOrdinals_[ordinal]!=1)throw std::runtime_error("direct billboard slot mismatch");directLineOrdinals_[ordinal]=2;}}j->slot=slot;queueDraws_.push_back({slot,uint32_t(billboards_.size()),true});billboards_.push_back(std::move(*j));billboardStaged_.erase(j);return direct;}
        if(slot==144&&queue==envFireQueue_&&ordinal<envFireOrdinals_.size()&&envFireOrdinals_[ordinal])throw std::runtime_error("native direct env fire missing or duplicate sort");
        if(slot==150&&queue==lineQueue_&&ordinal<directLineOrdinals_.size()&&directLineOrdinals_[ordinal])throw std::runtime_error("native direct particle missing or duplicate sort");
        auto g=std::find_if(groundStaged_.begin(),groundStaged_.end(),[&](const auto& p){return p.queue==queue&&p.queueOrdinal==ordinal;});if(g!=groundStaged_.end()){g->slot=slot;groundDirectCompare(f,*g);if(nativeGroundBloodProofEnabled())std::fprintf(stderr,"[native-ground-blood-source] frame=%llu slot=%u queue=%x ordinal=%u quads=%zu reference=%u digest=%llx\n",(unsigned long long)f,slot,queue,ordinal,g->quads.size(),g->referenceQuads,(unsigned long long)nativeGroundBloodGroupDigest(*g));queueDraws_.push_back({slot,uint32_t(ground_.size()),false,true});ground_.push_back(std::move(*g));groundStaged_.erase(g);}
        return false;
    }
    std::shared_ptr<const NativeParticleLineFrame> end(uint64_t f,bool okay){
        if(!active_||active_!=f)return {};active_=0;if(!okay)return {};
        for(const auto& l:staged_)if(l.direct)throw std::runtime_error("unconsumed native direct line queue metadata");for(const auto& b:billboardStaged_){if(b.direct)throw std::runtime_error("unconsumed native direct billboard queue metadata");nativeBillboardReceipt("sort-missing",b.asset->id,b.queue,b.queueOrdinal,b.acceptedCount);}unsupported_+=uint32_t(staged_.size()+billboardStaged_.size()+groundStaged_.size());pending_.reset();staged_.clear();billboardPending_.reset();billboardStaged_.clear();groundPending_.reset();groundStaged_.clear();if(groundDirectCandidate_){groundDirectMatches_=groundDirectProofTypes_=0;groundDirectCandidate_.reset();}
        // Queue groups on separate OT slots are traversed in slot order.
        std::stable_sort(queueDraws_.begin(),queueDraws_.end(),[](const auto& a,const auto& b){return a.slot<b.slot;});
        if(!ordered_.empty()||unsupported_||textured_||!sprites_.empty()){static unsigned samples{};if(samples<8||samples%60==0)std::fprintf(stderr,"[native-particle-source] frame=%llu line_groups=%zu textured_calls=%u unadmitted=%u first_slot=%u sp_particle_groups=%zu billboard_groups=%zu\n",(unsigned long long)f,ordered_.size(),textured_,unsupported_,ordered_.empty()?0:ordered_.front().slot,sprites_.size(),billboards_.size());++samples;}
        return std::make_shared<const NativeParticleLineFrame>(NativeParticleLineFrame{f,std::move(ordered_),unsupported_,textured_,std::move(sprites_),std::move(billboards_),std::move(queueDraws_),std::move(ground_)});
    }
};
inline thread_local NativeParticleLineCollector nativeParticleLineCollector;
}
