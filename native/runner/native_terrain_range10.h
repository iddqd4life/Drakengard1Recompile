#pragma once
// Private source-owned range10–11 retirement. No VIF register/scratch replay.
#include "native_display_transaction_completion.h"
#include "native_remaining_range_audit.h"
#include "native_slot8_writer_audit.h"
#include "native_empty_slot12.h"
#include "native_empty_range02.h"
#include "native_display_env_stage0_audit.h"
#include "native_terrain_setup_source.h"
#include "native_terrain_domain_producer.h"
#include "native_field_scene_publication.h"
#include <mutex>
namespace drakengard {
inline bool nativeTerrainRange10DirectEnabled()noexcept{
#if defined(DRAKENGARD_HARD_NATIVE_GRAPHICS) && DRAKENGARD_HARD_NATIVE_GRAPHICS
 static const bool e=[](){auto* q=std::getenv("DRAKENGARD_NATIVE_TERRAIN_RANGE10_DIRECT");auto* d=std::getenv("DRAKENGARD_NATIVE_TERRAIN_DOMAIN_59");return q&&q[0]=='1'&&!q[1]&&d&&d[0]=='1'&&!d[1];}();return e&&nativeRenderExclusive()&&nativeTerrainSetupSourceEnabled();
#else
 return false;
#endif
}
struct NativeTerrainRange10Link {uint32_t oldTail{},start{},tail{};};
inline bool nativeTerrainRange10Next(std::span<const uint8_t> ram,uint32_t old,uint32_t next)noexcept{
 using namespace ::native_terrain;return old>=0x10000u&&next>=0x10000u&&!(old&15u)&&!(next&15u)&&fits(old,16,ram.size())&&fits(next,16,ram.size())&&read32(ram,old)==0x20000000u&&read32(ram,old+4)==next&&read32(ram,old+8)==0&&read32(ram,old+12)==0;
}
struct NativeTerrainRange10Raw {NativeTerrainRange10Link link;uint32_t owner{},cluster{},lod{},base{},desc{},listA{},listB{};std::array<uint32_t,16> matrix{};bool selected{};};
struct NativeTerrainRange10Refresh {NativeTerrainRange10Link link;std::array<uint32_t,16> matrix{};bool matrixSeen{};};
#include "native_terrain_finish_source.h"
struct NativeTerrainRange10Source {NativeDisplayKey key;std::array<NativeTerrainRange10Raw,4> draws{};NativeTerrainRange10Raw pending{};size_t count{};std::array<NativeTerrainRange10Refresh,32> refreshes{};NativeTerrainRange10Refresh refreshPending{};size_t refreshCount{};NativeTerrainRange10Link flush{};bool bad{},flushSeen{},finishSeen{};uint32_t setupStart{},setupTail{},finishStart{},finalTail{};NativeTerrainFinishSource finish;std::shared_ptr<const NativeFieldScenePublished> publication;};
inline thread_local NativeTerrainRange10Source nativeTerrainRange10Source;
inline std::span<const uint8_t> nativeRange10Ram(const uint8_t* mem)noexcept{return mem?std::span<const uint8_t>(mem,0x2000000u):std::span<const uint8_t>{};}
#include "native_terrain_dynamic_proof.h"
#include "native_terrain_paired.h"
inline void nativeRemainingRangeBefore(const uint8_t* mem,uint32_t object,uint32_t table,uint32_t first,uint32_t last,uint32_t pc)noexcept{if(nativeActorSlot79Requested()&&pc==0x127220u){const bool enabled=nativeActorSlot79Enabled();const auto& pub=nativeTerrainRange10Source.publication;if(enabled&&nativePairSource.sealed&&nativePairSource.firstBuilt&&pub&&pub->actors)nativeActorSlot8ClosureAudit.prepare(nativePairSource.slot79,nativeRange10Ram(mem),nativePairSource.key,object,table,first,last,*pub->actors);else{static uint64_t n{};if(++n<=8||n%120==0)std::fprintf(stderr,"[native-actor-slot79-guard-reject] frame=%llu root_gen=%llu enabled=%u audit=%u paired=%u no_legacy_consumers=%u sealed=%u first_built=%u pub=%u actors=%u\n",(unsigned long long)nativePairSource.key.frame,(unsigned long long)nativePairSource.key.generation,unsigned(enabled),unsigned(nativeActorSlot8ClosureAuditEnabled()),unsigned(nativeTerrainPairedDirectEnabled()),unsigned(nativeFieldEnvNoLegacyStateConsumers()),unsigned(nativePairSource.sealed),unsigned(nativePairSource.firstBuilt),unsigned(bool(pub)),unsigned(pub&&pub->actors));}}if(nativeActorSlot8ClosureAuditEnabled()&&nativeTerrainPairedDirectEnabled()&&pc==0x127220u)nativeActorSlot8ClosureAudit.report(nativeRange10Ram(mem),nativePairSource.key,object,table,first,last);if(nativeSlot8WriterAuditEnabled()&&nativeTerrainPairedDirectEnabled()&&pc==0x127220u)nativeSlot8WriterAudit.report(nativeRange10Ram(mem),nativePairSource.key,object,table,first,last);if(!nativeRemainingRangeAuditEnabled()||!nativeTerrainPairedDirectEnabled()||!nativePairSource.key)return;nativeRemainingRangeAudit.before(nativeRange10Ram(mem),nativePairSource.key,object,table,first,last,pc);}
inline void nativeSlot8WriterEnter(const uint8_t* mem,uint32_t pc,uint32_t object,uint32_t sp,uint32_t ra)noexcept{if(nativeSlot8WriterAuditEnabled()&&nativeTerrainPairedDirectEnabled())nativeSlot8WriterAudit.enter(nativeRange10Ram(mem),pc,object,sp,ra);}
inline void nativeSlot8WriterLink(const uint8_t* mem,uint32_t pc,uint32_t builder,uint32_t tail,uint32_t sp,uint32_t ra)noexcept{if(nativeSlot8WriterAuditEnabled()&&nativeTerrainPairedDirectEnabled())nativeSlot8WriterAudit.link(nativeRange10Ram(mem),pc,builder,tail,sp,ra);}
inline void nativeRemainingRangeAfter(const uint8_t* mem,uint32_t object,uint32_t returned,uint32_t pc)noexcept{if(nativeActorSlot79Enabled()&&pc==0x127220u&&nativePairSource.slot79.prepared&&!nativeActorSlot79Close(nativePairSource.slot79,nativeRange10Ram(mem),object,returned)){const auto& p=nativePairSource.slot79;auto b=nativeRange10Ram(mem);static uint64_t n{};if(++n<=8||n%120==0)std::fprintf(stderr,"[native-actor-slot79-close-reject] frame=%llu root_gen=%llu root=%x returned=%x cursor=%x/%x tail7=%x tail8=%x tail9=%x tag7=%08x,%08x last8=%08x,%08x end9=%08x,%08x\n",(unsigned long long)p.key.frame,(unsigned long long)p.key.generation,p.key.root,returned,p.cursor,nativeEmpty12Read(b,0x4f9254u),nativeEmpty12Read(b,0x4f9274u),nativeEmpty12Read(b,0x4f9278u),nativeEmpty12Read(b,0x4f927cu),nativeEmpty12Read(b,p.key.root+0x70u),nativeEmpty12Read(b,p.key.root+0x74u),nativeEmpty12Read(b,nativeActorSlot79FinalTail(p)),nativeEmpty12Read(b,nativeActorSlot79FinalTail(p)+4u),nativeEmpty12Read(b,p.key.root+0x90u),nativeEmpty12Read(b,p.key.root+0x94u));}else if(nativeActorSlot79Enabled()&&pc==0x127220u&&nativePairSource.slot79.closed){const auto& p=nativePairSource.slot79;static uint64_t n{};if(++n<=8||n%120==0){std::fprintf(stderr,"[native-actor-slot79-source] frame=%llu root_gen=%llu root=%x object=%x parents=%u groups=%u state_only=1 source_chain_closed=1\n",(unsigned long long)p.key.frame,(unsigned long long)p.key.generation,p.key.root,p.key.object,p.parents,p.groups);if(p.retained!=p.parents)std::fprintf(stderr,"[native-slot79-source-mode] frame=%llu root_gen=%llu root=%x object=%x parents=%u retained=%u prelude_retired=%u groups=%u final_tail=%x zero_legacy=%u\n",(unsigned long long)p.key.frame,(unsigned long long)p.key.generation,p.key.root,p.key.object,p.parents,p.retained,p.parents-p.retained,p.groups,nativeActorSlot79FinalTail(p),unsigned(!p.retained));}}if(!nativeRemainingRangeAuditEnabled()||!nativeTerrainPairedDirectEnabled())return;nativeRemainingRangeAudit.after(nativeRange10Ram(mem),nativePairSource.key,object,returned,pc);}
inline void nativeRange10Root(const uint8_t* mem,uint32_t pc,uint32_t object)noexcept{
 if(!nativeTerrainRange10DirectEnabled())return;auto& s=nativeTerrainRange10Source;const uint64_t gen=s.key.generation+1;s={};s.key.generation=gen;
 auto b=nativeRange10Ram(mem);if(pc!=0x27f4f8u||!::native_terrain::fits(object,0x1a0u,b.size())||object<0x10000u||::native_terrain::read32(b,object+0x120u)!=0x53e148u){nativePairRoot(s.key);return;}
 s.key.object=object;s.key.root=::native_terrain::read32(b,0x4f9250u);nativePairRoot(s.key);
}
inline void nativeRange10Begin(uint64_t f)noexcept{nativePairBegin(f);if(!nativeTerrainRange10DirectEnabled())return;auto& s=nativeTerrainRange10Source;if(s.key.frame||!f){s.bad=true;return;}s.key.frame=f;if(!s.key)s.bad=true;}
inline void nativeRange10Prelude(uint32_t start,uint32_t owner,uint32_t cluster,uint32_t pass,uint32_t lod)noexcept{nativePairPrelude(start,owner,cluster,pass,lod);
 if(!nativeTerrainRange10DirectEnabled()||pass!=2)return;auto& s=nativeTerrainRange10Source;if(!s.key||s.pending.link.start||s.count>=4||!start||!owner||lod>=4){s.bad=true;return;}s.pending={};s.pending.link.start=start;s.pending.owner=owner;s.pending.cluster=cluster;s.pending.lod=lod;
}
inline void nativeRange10Selected(const uint8_t* mem,uint32_t geom,uint32_t owner,uint32_t cluster,uint32_t pass,uint32_t lod)noexcept{nativePairSelected(mem,geom,owner,cluster,pass,lod);
 if(!nativeTerrainRange10DirectEnabled()||pass!=2)return;auto& s=nativeTerrainRange10Source;auto& r=s.pending;auto b=nativeRange10Ram(mem);using namespace ::native_terrain;
 if(!r.link.start||r.selected||r.owner!=owner||r.cluster!=cluster||r.lod!=lod||geom<r.link.start||!fits(owner,4,b.size())||!fits(cluster,240,b.size())||!fits(0x484dc0,64,b.size())){s.bad=true;return;}
 r.base=read32(b,owner);const auto a=cluster+0x30+(pass*4+lod)*12;r.desc=read32(b,a);r.listA=read32(b,a+4);r.listB=read32(b,a+8);for(unsigned i=0;i<16;++i)r.matrix[i]=read32(b,0x484dc0+i*4);r.selected=true;
}
inline void nativeRange10Link(uint32_t oldTail,uint32_t slotAddress,uint32_t tail)noexcept{nativePairLink(oldTail,slotAddress,tail);
 if(!nativeTerrainRange10DirectEnabled()||slotAddress!=0x4f9280u)return;auto& s=nativeTerrainRange10Source;auto& r=s.pending;if(!r.selected||r.link.oldTail||tail<=r.link.start){s.bad=true;return;}r.link.oldTail=oldTail;r.link.tail=tail;
}
inline void nativeRange10Commit(const uint8_t* mem)noexcept{nativePairCommit(mem);
 if(!nativeTerrainRange10DirectEnabled())return;auto& s=nativeTerrainRange10Source;auto& r=s.pending;if(!r.link.start)return;auto b=nativeRange10Ram(mem);using namespace ::native_terrain;
 if(s.count>=4||!r.selected||!nativeTerrainRange10Next(b,r.link.oldTail,r.link.start)||!fits(r.link.tail,16,b.size())||read32(b,0x4f9280u)!=r.link.tail||read32(b,0x4f9254u)!=r.link.tail+16u)s.bad=true;
 else s.draws[s.count++]=r;r={};
}
inline void nativeRange10Flush(const uint8_t* mem,uint32_t slotAddress,uint32_t oldTail,uint32_t tail)noexcept{nativePairFlush(mem,slotAddress,oldTail,tail);
 if(!nativeTerrainRange10DirectEnabled()||slotAddress!=0x4f9284u)return;auto& s=nativeTerrainRange10Source;auto b=nativeRange10Ram(mem);using namespace ::native_terrain;
 if(!s.key||s.flushSeen||b.empty()){s.bad=true;return;}const auto start=read32(b,0x4f9254u);
 if(oldTail!=s.key.root+0xb0u||tail!=start+0x20u||read32(b,slotAddress)!=tail||!nativeTerrainRange10Next(b,oldTail,start)){s.bad=true;return;}
 s.flush={oldTail,start,tail};s.flushSeen=true;
}
// Original refresh source252dc4 uses a new camera matrix, but does not
// overwrite the neutral q38b multiplier from initial source25279c.
inline void nativeRange10RefreshMatrix(const uint8_t* mem,uint32_t object,uint32_t result,uint32_t packet)noexcept{nativePairRefreshMatrix(mem,object,result,packet);
 if(!nativeTerrainRange10DirectEnabled())return;auto& s=nativeTerrainRange10Source;auto b=nativeRange10Ram(mem);auto& r=s.refreshPending;
 if(!s.key||r.matrixSeen||object!=0x484cc0u||result!=object+0x200u||!::native_terrain::fits(packet,0x210u,b.size())||!nativeTerrainSetupRead(b,result,r.matrix)){s.bad=true;return;}
 r.link.start=packet;r.matrixSeen=true;
}
inline void nativeRange10RefreshLink(const uint8_t* mem,uint32_t slotAddress,uint32_t oldTail,uint32_t tail)noexcept{nativePairRefreshLink(mem,slotAddress,oldTail,tail);
 if(!nativeTerrainRange10DirectEnabled())return;auto& s=nativeTerrainRange10Source;auto& r=s.refreshPending;auto b=nativeRange10Ram(mem);using namespace ::native_terrain;
 if(slotAddress!=0x4f9280u){r={};return;}const auto start=r.link.start;
 if(!r.matrixSeen||s.refreshCount>=s.refreshes.size()||b.empty()||read32(b,0x4f9254u)!=start||tail!=start+0x210u||read32(b,slotAddress)!=tail||!nativeTerrainRange10Next(b,oldTail,start)||read32(b,start+0x1ac)!=0x6c0403cbu){s.bad=true;r={};return;}
 for(size_t i=0;i<r.matrix.size();++i)if(read32(b,start+0x1b0u+uint32_t(i*4))!=r.matrix[i]){s.bad=true;r={};return;}
 r.link.oldTail=oldTail;r.link.tail=tail;s.refreshes[s.refreshCount++]=r;r={};
}
inline bool nativeRange10SourceSeal(const uint8_t* mem,uint64_t frame,const std::shared_ptr<const NativeFieldScenePublished>& pub)noexcept{
 if(!nativeTerrainRange10DirectEnabled())return false;auto& s=nativeTerrainRange10Source;auto b=nativeRange10Ram(mem);using namespace ::native_terrain;
 if(nativeTerrainFacingDynamicEnabled()){
  nativeTerrainDynamicReport(frame);if(!nativePairSeal(mem,frame,pub)){nativeTerrainDynamicReject(frame,nativePairSource.reason?nativePairSource.reason:"seal-unknown",nativePairSource);static unsigned n{};if(++n<=8||n%120==0)std::fprintf(stderr,"[native-terrain-paired-dynamic-reject] frame=%llu draws=%zu,%zu,%zu uploads=%zu attempts=%zu water=%u bad=%u reason=%s pass=%u ordinal=%u\n",(unsigned long long)frame,nativePairSource.groups[0].draws.size(),nativePairSource.groups[1].draws.size(),nativePairSource.groups[2].draws.size(),nativePairSource.materials,nativePairSource.materialAttempts,unsigned(native_water_trace_detail::state.lastReceipt.status),unsigned(nativePairSource.bad),nativePairSource.reason?nativePairSource.reason:"unknown",nativePairSource.rejectPass,nativePairSource.rejectOrdinal);return false;}
  if(nativePairSource.key!=s.key){nativeTerrainDynamicReject(frame,"pair-range-key",nativePairSource);return false;}s.flush=nativePairSource.groups[2].flush;s.finalTail=nativePairSource.groups[2].finalTail;s.publication=pub;return true;
 }
 if(b.empty()||s.bad||s.pending.link.start||s.refreshPending.matrixSeen||s.key.frame!=frame||!s.key||s.count!=4||!s.flushSeen||!pub||pub->frameId!=frame||!pub->coherent()||!nativeTerrainDomainMatches(*pub->terrain)||read32(b,0x4f9250u)!=s.key.root||read32(b,0x4f9284u)!=s.flush.tail)return false;
 const auto& setup=nativeTerrainSetupSourceLedger;if(setup.bad||setup.pending.matrixSeen||setup.root!=s.key.root||setup.sources.size()!=3)return false;
 const NativeTerrainSetupSource* source=nullptr;for(const auto& item:setup.sources)if(item.slot==10){if(source)return false;source=&item;}
 if(!source||source->oldTail!=s.key.root+0xa0u||!nativeTerrainSetupNeutral(*source)||!nativeTerrainSetupPayload(*source,b)||!nativeTerrainRange10Next(b,source->oldTail,source->packet))return false;
 uint32_t previous=source->tail;size_t n=0,refresh=0;
 const auto bridge=[&](uint32_t target){while(previous!=target&&refresh<s.refreshCount){const auto& r=s.refreshes[refresh++].link;if(r.oldTail!=previous||!nativeTerrainRange10Next(b,r.oldTail,r.start))return false;previous=r.tail;}return previous==target;};
 for(const auto& d:pub->terrain->draws){if(d.pass!=2)continue;if(n>=s.count||!d.resource)return false;const auto& r=s.draws[n++];const auto& m=d.resource->mesh;
  if(!bridge(r.link.oldTail)||!nativeTerrainRange10Next(b,r.link.oldTail,r.link.start)||r.lod!=d.lod||r.matrix!=d.projection||uint64_t(r.base)+m.sections[2]+uint64_t(d.cluster)*240!=r.cluster||uint64_t(r.base)+m.sections[3]+uint64_t(d.descriptor)*32!=r.desc||(d.materialListOffset?uint64_t(r.base)+d.materialListOffset:0)!=r.listA||(d.materialListBOffset?uint64_t(r.base)+d.materialListBOffset:0)!=r.listB)return false;previous=r.link.tail;}
 if(n!=4||!bridge(read32(b,0x4f9280u))||refresh!=s.refreshCount||!nativeTerrainRange10Next(b,s.flush.oldTail,s.flush.start))return false;
 s.setupStart=source->packet;s.setupTail=source->tail;s.finalTail=previous;s.publication=pub;if(nativeTerrainPairedDirectEnabled()){if(!nativePairSeal(mem,frame,pub)){static unsigned n{};if(++n<=8||n%120==0)std::fprintf(stderr,"[native-terrain-paired-reject] frame=%llu source=seal draws=%zu,%zu,%zu uploads=%zu attempts=%zu water=%u bad=%u reason=%s pass=%u ordinal=%u\n",(unsigned long long)frame,nativePairSource.groups[0].draws.size(),nativePairSource.groups[1].draws.size(),nativePairSource.groups[2].draws.size(),nativePairSource.materials,nativePairSource.materialAttempts,unsigned(native_water_trace_detail::state.lastReceipt.status),unsigned(nativePairSource.bad),nativePairSource.reason?nativePairSource.reason:"unknown",nativePairSource.rejectPass,nativePairSource.rejectOrdinal);}}return true;
}
// Producer source 1271d4 and renderer exchange the same immutable field ptr.
// Never await it from the source callback: only a previously signalled real
// fence may authorize omission. A missed/busy scope retains migration source.
class NativeTerrainRange10Mailbox {
 std::mutex mutex_;NativeDisplayKey active_{};std::shared_ptr<const NativeFieldScenePublished> publication_,gpu_;bool credit_{},activeReady_{};
public:
 void ready(std::shared_ptr<const NativeFieldScenePublished> p)noexcept{if(!p)return;try{std::lock_guard lock(mutex_);if(publication_==p)activeReady_=true;if(!gpu_||p->frameId>=gpu_->frameId)gpu_=std::move(p);}catch(...){}}
 bool source(NativeDisplayKey k,std::shared_ptr<const NativeFieldScenePublished> p)noexcept{try{std::lock_guard lock(mutex_);if(!k||!p||p->frameId!=k.frame||credit_)return false;active_=k;activeReady_=gpu_==p;publication_=std::move(p);return true;}catch(...){return false;}}
 std::optional<NativeDisplayKey> omit(uint32_t object,uint32_t root)noexcept{try{std::lock_guard lock(mutex_);if(active_.object!=object||active_.root!=root||!publication_)return {};const bool ok=!credit_&&activeReady_;publication_.reset();activeReady_=false;if(ok){credit_=true;return active_;}active_={};return {};}catch(...){return {};}}
 bool takeCredit(uint32_t object,uint32_t root)noexcept{try{std::lock_guard lock(mutex_);if(!credit_||active_.object!=object||active_.root!=root)return false;credit_=false;active_={};return true;}catch(...){return false;}}
};
inline NativeTerrainRange10Mailbox nativeTerrainRange10Mailbox;
// Separate opt-in source task. UI and source share one texture ownership lease.
inline bool nativeTerrainSourceTaskEnabled()noexcept{static const bool e=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_TERRAIN_SOURCE_TASK");return v&&v[0]=='1'&&!v[1];}();return e&&nativeTerrainRange10DirectEnabled();}
using NativeTerrainSourceGpuTask=bool(*)(const std::shared_ptr<const NativeFieldScenePublished>&)noexcept;
inline std::atomic<NativeTerrainSourceGpuTask> nativeTerrainSourceGpuTask{};
inline void nativeRange10GpuReady(const std::shared_ptr<const NativeFieldScenePublished>& pub,uint32_t status)noexcept{if(!pub||(status!=0x911au&&status!=0x911cu))return;nativeTerrainRange10Mailbox.ready(pub);if(nativeTerrainPairedDirectEnabled())nativeTerrainPairedTicket.ready(pub);static std::atomic<uint64_t> last{},n{};if(last.exchange(pub->frameId)!=pub->frameId){const auto count=++n;if(count<=8||count%120==0)std::fprintf(stderr,"[native-terrain-range10-gpu] frame=%llu fence=signaled\n",(unsigned long long)pub->frameId);}}
inline void nativeRange10FinishBegin(const uint8_t* mem,uint32_t object)noexcept{
 if(!nativeTerrainRange10DirectEnabled())return;auto& s=nativeTerrainRange10Source;auto b=nativeRange10Ram(mem);using namespace ::native_terrain;
 if(!s.publication)return;
 if(b.empty()||s.key.object!=object||s.finishSeen||read32(b,0x4f9250u)!=s.key.root||read32(b,0x4f9284u)!=s.flush.tail){nativeTerrainDynamicReject(s.key.frame,"finish-begin-owner-or-tail",nativePairSource);return;}
 s.finishStart=read32(b,0x4f9254u);s.finishSeen=true;
 if(nativeTerrainFacingDynamicEnabled()&&!nativeTerrainFinishBeginReceipt(s.finish,b,s.finishStart)){nativeTerrainDynamicReject(s.key.frame,"finish-begin-receipt",nativePairSource);s.finishSeen=false;}
}
inline void nativeRange10FinishClose(const uint8_t* mem,uint32_t object,uint32_t tail,uint32_t cursor)noexcept{
 if(!nativeTerrainFacingDynamicEnabled()||!nativeTerrainRange10DirectEnabled())return;auto& s=nativeTerrainRange10Source;if(!s.publication||!s.finishSeen)return;auto b=nativeRange10Ram(mem);
 if(object!=s.key.object||!nativeTerrainFinishCloseReceipt(s.finish,b,tail,cursor)){nativeTerrainDynamicReject(s.key.frame,"finish-close-source",nativePairSource);static unsigned n{};if((++n<=3||n%30==0)&&::native_terrain::fits(s.finishStart,0x30,b.size()))std::fprintf(stderr,"[native-terrain-finish-close-reject] frame=%llu start=%x tail=%x cursor=%x tag=%08x,%08x,%08x,%08x gif=%016llx,%016llx reg=%016llx\n",(unsigned long long)s.key.frame,s.finishStart,tail,cursor,::native_terrain::read32(b,s.finishStart),::native_terrain::read32(b,s.finishStart+4),::native_terrain::read32(b,s.finishStart+8),::native_terrain::read32(b,s.finishStart+12),(unsigned long long)::native_terrain::read64(b,s.finishStart+16),(unsigned long long)::native_terrain::read64(b,s.finishStart+24),(unsigned long long)::native_terrain::read64(b,s.finishStart+40));}

}
inline void nativeRange10FinishEnd(const uint8_t* mem,uint32_t object,uint32_t returnedRoot)noexcept{
 if(!nativeTerrainRange10DirectEnabled())return;auto& s=nativeTerrainRange10Source;auto b=nativeRange10Ram(mem);using namespace ::native_terrain;
 if(!s.publication)return;
 if(!s.finishSeen||b.empty()||s.key.object!=object||returnedRoot!=s.key.root+0xa0u||read32(b,0x4f9250u)!=s.key.root){nativeTerrainDynamicReject(s.key.frame,"finish-end-owner",nativePairSource);return;}
 const auto tail=read32(b,0x4f9284u);if(nativeTerrainFacingDynamicEnabled()){
  if(!nativeTerrainFinishEndReceipt(s.finish,b,tail)){nativeTerrainDynamicReject(s.key.frame,"finish-end-receipt",nativePairSource);static unsigned n{};if((++n<=3||n%30==0)&&fits(0x4f9254u,4,b.size())&&fits(tail,16,b.size()))std::fprintf(stderr,"[native-terrain-finish-end-reject] frame=%llu start=%x tail=%x cursor=%x expected=%x prior=%08x final=%08x,%08x,%08x,%08x close=%u\n",(unsigned long long)s.key.frame,s.finishStart,tail,read32(b,0x4f9254u),s.finish.cursor,s.finish.tailBeforeLo,read32(b,tail),read32(b,tail+4),read32(b,tail+8),read32(b,tail+12),unsigned(s.finish.beforeClose));return;}
  if(s.finish.tailBeforeLo&0x03ff0000u){static unsigned n{};if(++n<=8||n%120==0)std::fprintf(stderr,"[native-terrain-finish-native-receipt] frame=%llu start=%x tail=%x cursor=%x prior=%08x final=%08x preserved=%08x\n",(unsigned long long)s.key.frame,s.finishStart,tail,s.finish.cursor,s.finish.tailBeforeLo,read32(b,tail),s.finish.tailBeforeLo&0x03ff0000u);}
 }else if(tail<=s.finishStart||tail-s.finishStart>0x100u||!fits(tail,16,b.size())||read32(b,tail)!=0x70000000u||read32(b,tail+8)||read32(b,tail+12)){nativeTerrainDynamicReject(s.key.frame,"finish-end-extent",nativePairSource);return;}
 if(!nativeTerrainRange10Next(b,s.flush.tail,s.finishStart)){nativeTerrainDynamicReject(s.key.frame,"finish-end-flush-link",nativePairSource);return;}
 if(!nativeTerrainRange10Next(b,s.finalTail,s.key.root+0xb0u)){nativeTerrainDynamicReject(s.key.frame,"finish-end-slot10-link",nativePairSource);return;}
 const bool pairAuthorized=nativeTerrainPairedDirectEnabled()&&nativePairSource.sealed&&nativePairSource.firstBuilt&&nativePairSource.key==s.key&&nativeTerrainPairedTicket.source(s.key,s.publication);if(!pairAuthorized&&nativeTerrainPairedDirectEnabled()){nativeTerrainDynamicReject(s.key.frame,!nativePairSource.sealed?"finish-unsealed":!nativePairSource.firstBuilt?"finish-first-not-built":nativePairSource.key!=s.key?"finish-pair-key":"finish-ticket-denied",nativePairSource);}if(pairAuthorized){if(nativeActorSlot79Enabled())nativeTerrainPairedTicket.slot79Source(nativePairSource.slot79);if(nativeEmptyRange02Enabled())nativeTerrainPairedTicket.empty02Source(nativePairSource.empty02);++nativeTerrainDynamicAccept;const bool proof=nativeTerrainDynamicProofEnabled()&&nativeTerrainDynamicProof.select(s.key,s.publication.get(),s.publication->terrain->draws.size(),s.publication->terrain->waterDraws);static unsigned n{};if(++n<=8||n%120==0||proof)std::fprintf(stderr,"[native-terrain-paired-source] frame=%llu root_gen=%llu root=%x object=%x draws=%zu uploads=%zu water=%zu source_ranges=2\n",(unsigned long long)s.key.frame,(unsigned long long)s.key.generation,s.key.root,s.key.object,s.publication->terrain->draws.size(),nativePairSource.materials,s.publication->terrain->waterDraws);}
 if(nativeTerrainRange10Mailbox.source(s.key,s.publication)){if(nativeTerrainSourceTaskEnabled()&&(!nativeTerrainPairedDirectEnabled()||pairAuthorized)){if(auto task=nativeTerrainSourceGpuTask.load(std::memory_order_acquire))task(s.publication);}static uint64_t n{};if(++n<=8||n%120==0)std::fprintf(stderr,"[native-terrain-range10-source] frame=%llu root=%x object=%x draws=4 setup=1 refresh=%zu flush=1 finish=1\n",(unsigned long long)s.key.frame,s.key.root,s.key.object,s.refreshCount);}
}
inline bool nativeRange10TryOmit(const uint8_t* mem,uint32_t object,uint32_t dmaRoot)noexcept{
 if(nativeTerrainPairedDirectEnabled())return nativePairTrySecond(mem,object,dmaRoot);if(!nativeTerrainRange10DirectEnabled()||dmaRoot<0xa0u)return false;auto b=nativeRange10Ram(mem);using namespace ::native_terrain;
 if(!fits(object,0x1a0,b.size())||read32(b,object+0x120)!=0x53e148u||read32(b,object+0x19c)!=3||read32(b,object+0x124)!=0||read32(b,object+0x17c)!=dmaRoot)return false;
 const auto retired=nativeTerrainRange10Mailbox.omit(object,dmaRoot-0xa0u);if(!retired){static uint64_t n{};if(++n<=8||n%120==0)std::fprintf(stderr,"[native-terrain-range10-notready] root=%x object=%x occurrence=%llu\n",dmaRoot-0xa0u,object,(unsigned long long)n);return false;}
 std::fprintf(stderr,"[native-terrain-range10-retired] frame=%llu root_gen=%llu root=%x object=%x slot=10-11 vif_submit=0 finish_native=1 credits=2\n",(unsigned long long)retired->frame,(unsigned long long)retired->generation,dmaRoot-0xa0u,object);return true;
}
inline uint32_t nativeRange10StageIncrement(const uint8_t* mem,uint32_t object,uint32_t stage)noexcept{
 if(nativeTerrainPairedDirectEnabled()){if(stage!=1&&stage!=3)return 1;auto b=nativeRange10Ram(mem);if(!::native_terrain::fits(object,0x1a0,b.size()))return 1;const auto offset=stage==1?0x30u:0xa0u;const auto r=::native_terrain::read32(b,object+(stage==1?0x174u:0x17cu));return r>=offset?nativeTerrainPairedTicket.advance(object,r-offset,stage):1;}if(!nativeTerrainRange10DirectEnabled()||stage!=3)return 1;auto b=nativeRange10Ram(mem);if(!::native_terrain::fits(object,0x1a0,b.size()))return 1;const auto r=::native_terrain::read32(b,object+0x17c);return r>=0xa0u&&nativeTerrainRange10Mailbox.takeCredit(object,r-0xa0u)?3u:1u;
}
}




