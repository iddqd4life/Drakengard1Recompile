#pragma once
// Paired terrain source ownership. No VIF/VU interpreter or hardware replay.
// Included inside drakengard namespace after range10 source primitives.
inline bool nativeTerrainPairedDirectEnabled()noexcept{static const bool e=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_TERRAIN_PAIRED_DIRECT");const auto* q=std::getenv("DRAKENGARD_NATIVE_TERRAIN_SOURCE_TASK");return v&&v[0]=='1'&&!v[1]&&q&&q[0]=='1'&&!q[1];}();return e&&nativeTerrainRange10DirectEnabled();}
struct NativePairMaterial {uint32_t cursor{},row{},ra{};uint64_t bitblt{},ref{};};
struct NativePairDraw {NativeTerrainRange10Raw raw{};uint32_t selectedStart{},geom{},pass{};std::vector<NativePairMaterial> transfers;};
struct NativePairGroup {std::vector<NativePairDraw> draws;std::vector<NativeTerrainRange10Refresh> refresh;NativeTerrainRange10Link flush;uint32_t finalTail{};};
struct NativePairSource {NativeDisplayKey key;NativeTerrainEndSource firstEnd;NativeEmptySlot12Proof empty12;NativeEmptyRange02Proof empty02;NativeActorSlot79Proof slot79;std::array<NativePairGroup,3> groups;NativePairDraw pending;NativeTerrainRange10Refresh refreshPending;bool bad{},sealed{},firstBuilt{};size_t materials{},materialAttempts{};const char* reason{};uint32_t rejectPass{},rejectOrdinal{};};
inline thread_local NativePairSource nativePairSource;
inline std::atomic<uint64_t> nativeTerrainDynamicAttempt{},nativeTerrainDynamicAccept{},nativeTerrainDynamicFirst{},nativeTerrainDynamicComplete{},nativeTerrainDynamicTaskBusy{},nativeTerrainDynamicTaskReady{},nativeTerrainDynamicTaskReject{};
inline void nativeTerrainDynamicReport(uint64_t f)noexcept{if(!nativeTerrainFacingDynamicEnabled())return;const auto n=++nativeTerrainDynamicAttempt;if(n<=8||n%120==0)std::fprintf(stderr,"[native-terrain-dynamic-coverage] frame=%llu attempts=%llu accepted=%llu first=%llu complete=%llu task_busy=%llu task_ready=%llu task_reject=%llu\n",(unsigned long long)f,(unsigned long long)n,(unsigned long long)nativeTerrainDynamicAccept.load(),(unsigned long long)nativeTerrainDynamicFirst.load(),(unsigned long long)nativeTerrainDynamicComplete.load(),(unsigned long long)nativeTerrainDynamicTaskBusy.load(),(unsigned long long)nativeTerrainDynamicTaskReady.load(),(unsigned long long)nativeTerrainDynamicTaskReject.load());}
// Separate monotonic counts per exact failing transition; loading is not a terrain opportunity.
inline void nativeTerrainDynamicReject(uint64_t f,const char* why,const NativePairSource& s)noexcept{
 if(!nativeTerrainFacingDynamicEnabled())return;
 struct Counter{const char* reason{};uint64_t count{};};static thread_local std::array<Counter,48> counters{};
 for(auto& c:counters){if(c.reason&&std::strcmp(c.reason,why))continue;if(!c.reason)c.reason=why;const auto n=++c.count;
  if(n<=3||n%30==0)std::fprintf(stderr,"[native-terrain-dynamic-stage-reject] frame=%llu root_gen=%llu reason=%s occurrence=%llu draws=%zu,%zu,%zu uploads=%zu water=%u bad=%u pass=%u ordinal=%u\n",(unsigned long long)f,(unsigned long long)s.key.generation,why,(unsigned long long)n,s.groups[0].draws.size(),s.groups[1].draws.size(),s.groups[2].draws.size(),s.materials,unsigned(native_water_trace_detail::state.lastReceipt.status),unsigned(s.bad),s.rejectPass,s.rejectOrdinal);return;}
}
inline constexpr std::array<uint32_t,3> nativePairSlots{3,5,10},nativePairCounts{49,6,4};
inline int nativePairPass(uint32_t address,unsigned plus=0)noexcept{for(int i=0;i<3;++i)if(address==0x4f9258u+(nativePairSlots[i]+plus)*4u)return i;return -1;}
inline void nativePairRoot(NativeDisplayKey key)noexcept{if(!nativeTerrainPairedDirectEnabled())return;nativePairSource={};nativePairSource.key=key;if(nativeSlot8WriterAuditEnabled())nativeSlot8WriterAudit.root(key);if(nativeActorSlot8ClosureAuditEnabled())nativeActorSlot8ClosureAudit.root(key);}
inline void nativePairBegin(uint64_t f)noexcept{if(!nativeTerrainPairedDirectEnabled())return;auto& s=nativePairSource;if(s.key.frame||!f)s.bad=true;s.key.frame=f;if(!s.key)s.bad=true;}
inline void nativePairPrelude(uint32_t start,uint32_t owner,uint32_t cluster,uint32_t pass,uint32_t lod)noexcept{
 if(!nativeTerrainPairedDirectEnabled())return;auto& s=nativePairSource;if(!s.key||s.pending.raw.link.start||pass>=3||lod>=4||!start||!owner||s.groups[pass].draws.size()>=(nativeTerrainFacingDynamicEnabled()?8192u:nativePairCounts[pass])){s.bad=true;return;}s.pending={};auto& d=s.pending;d.pass=pass;d.raw.link.start=start;d.raw.owner=owner;d.raw.cluster=cluster;d.raw.lod=lod;
}
inline void nativePairMaterial(const uint8_t* mem,uint32_t ra,uint32_t cursor,uint32_t row,uint64_t bitblt,uint64_t ref)noexcept{
 if(!nativeTerrainPairedDirectEnabled())return;auto& s=nativePairSource;auto& d=s.pending;if(!d.raw.link.start)return; // same helper is shared, only this source owner is in scope
 auto b=nativeRange10Ram(mem);using namespace ::native_terrain;const bool texture=ra==0x250758u||ra==0x250f34u;const bool palette=ra==0x2507c4u||ra==0x250f80u;++s.materialAttempts;
 const auto reject=[&](const char* reason){if(!s.bad){s.reason=reason;s.rejectPass=d.pass;s.rejectOrdinal=uint32_t(s.groups[d.pass].draws.size());static unsigned n{};if(++n<=8||n%120==0)std::fprintf(stderr,"[native-terrain-paired-material-reject] frame=%llu pass=%u ra=%x cursor=%x row=%x dbp=%x ref=%016llx selected=%u geom=%x why=%s\n",(unsigned long long)s.key.frame,d.pass,ra,cursor,row,uint32_t(bitblt>>32)&0x3fffu,(unsigned long long)ref,unsigned(d.raw.selected),d.geom,reason);}s.bad=true;};
 if(!d.raw.selected||!d.selectedStart||d.geom||(!texture&&!palette)||!fits(row,32,b.size())||!fits(cursor,0x50,b.size())||cursor<d.selectedStart||(!d.transfers.empty()&&cursor<d.transfers.back().cursor+0x50)||d.transfers.size()>=256u||uint32_t(ref)!=read32(b,row+16)||uint32_t(ref>>32)!=read32(b,row+20)){reject("material-abi-or-source-row");return;}
 const uint32_t dbp=uint32_t(bitblt>>32)&0x3fffu;
 if(texture?(dbp<0x2760u||dbp>=0x3e40u):(dbp<0x3e40u||dbp>=0x4000u)){reject("material-destination-bank");return;}
 try{d.transfers.push_back({cursor,row,ra,bitblt,ref});}catch(...){s.bad=true;}
}
inline void nativePairSelected(const uint8_t* mem,uint32_t geom,uint32_t owner,uint32_t cluster,uint32_t pass,uint32_t lod)noexcept{
 if(!nativeTerrainPairedDirectEnabled())return;auto& s=nativePairSource;auto& d=s.pending;auto& r=d.raw;auto b=nativeRange10Ram(mem);using namespace ::native_terrain;
 if(!r.link.start||r.selected||d.pass!=pass||pass>=3||r.owner!=owner||r.cluster!=cluster||r.lod!=lod||geom<r.link.start||!fits(owner,4,b.size())||!fits(cluster,240,b.size())||!fits(0x484dc0,64,b.size())){s.bad=true;return;}
 d.selectedStart=geom;r.base=read32(b,owner);const auto a=cluster+0x30+(pass*4+lod)*12;r.desc=read32(b,a);r.listA=read32(b,a+4);r.listB=read32(b,a+8);for(unsigned i=0;i<16;++i)r.matrix[i]=read32(b,0x484dc0+i*4);r.selected=true;
}
// Original fn251454 entry selects source data. Its tail jump at251558 is
// after material/cache source24ff58/25080c/250fb8 and before geometry251028.
inline void nativePairGeometryBoundary(uint32_t ra,uint32_t cursor,uint32_t owner,uint32_t pass,uint32_t descriptor)noexcept{
 if(!nativeTerrainPairedDirectEnabled())return;auto& s=nativePairSource;auto& d=s.pending;auto& r=d.raw;
 if(!r.link.start||!r.selected||!d.selectedStart||d.geom||ra!=0x251968u||owner!=r.owner||pass!=d.pass||descriptor!=r.desc||cursor<d.selectedStart||(cursor&15u)||(!d.transfers.empty()&&cursor<d.transfers.back().cursor+0x50u)){if(!s.bad){s.reason="geometry-boundary-abi";s.rejectPass=pass;s.rejectOrdinal=pass<3?uint32_t(s.groups[pass].draws.size()):UINT32_MAX;}s.bad=true;return;}
 d.geom=cursor;
}
inline void nativePairLink(uint32_t oldTail,uint32_t address,uint32_t tail)noexcept{
 if(!nativeTerrainPairedDirectEnabled())return;auto& s=nativePairSource;auto& d=s.pending;auto& r=d.raw;const int pass=nativePairPass(address);if(pass<0||!r.selected||!d.geom||d.pass!=uint32_t(pass)||r.link.oldTail||tail<=d.geom){s.bad=true;return;}r.link.oldTail=oldTail;r.link.tail=tail;
}
inline void nativePairCommit(const uint8_t* mem)noexcept{
 if(!nativeTerrainPairedDirectEnabled())return;auto& s=nativePairSource;auto& d=s.pending;auto& r=d.raw;if(!r.link.start)return;auto b=nativeRange10Ram(mem);using namespace ::native_terrain;
 if(d.pass>=3||!r.selected||!nativeTerrainRange10Next(b,r.link.oldTail,r.link.start)||!fits(r.link.tail,16,b.size())||read32(b,0x4f9258u+4*nativePairSlots[d.pass])!=r.link.tail||read32(b,0x4f9254u)!=r.link.tail+16u){s.bad=true;d={};return;}
 try{s.materials+=d.transfers.size();s.groups[d.pass].draws.push_back(std::move(d));d={};}catch(...){s.bad=true;}
}
inline void nativePairFlush(const uint8_t* mem,uint32_t address,uint32_t oldTail,uint32_t tail)noexcept{
 if(!nativeTerrainPairedDirectEnabled())return;auto& s=nativePairSource;auto b=nativeRange10Ram(mem);using namespace ::native_terrain;const int pass=nativePairPass(address,1);if(pass<0||!s.key||b.empty()){s.bad=true;return;}auto& f=s.groups[pass].flush;const auto start=read32(b,0x4f9254u);
 if(f.start||oldTail!=s.key.root+(nativePairSlots[pass]+1)*16u||tail!=start+0x20u||read32(b,address)!=tail||!nativeTerrainRange10Next(b,oldTail,start)){s.bad=true;return;}f={oldTail,start,tail};
}
inline void nativePairRefreshMatrix(const uint8_t* mem,uint32_t object,uint32_t result,uint32_t packet)noexcept{
 if(!nativeTerrainPairedDirectEnabled())return;auto& s=nativePairSource;auto& r=s.refreshPending;auto b=nativeRange10Ram(mem);if(!s.key||r.matrixSeen||object!=0x484cc0u||result!=object+0x200u||!::native_terrain::fits(packet,0x210,b.size())||!nativeTerrainSetupRead(b,result,r.matrix)){s.bad=true;return;}r.link.start=packet;r.matrixSeen=true;
}
inline void nativePairRefreshLink(const uint8_t* mem,uint32_t address,uint32_t oldTail,uint32_t tail)noexcept{
 if(!nativeTerrainPairedDirectEnabled())return;auto& s=nativePairSource;auto& r=s.refreshPending;auto b=nativeRange10Ram(mem);using namespace ::native_terrain;const int pass=nativePairPass(address);const auto start=r.link.start;
 if(pass<0||!r.matrixSeen||s.groups[pass].refresh.size()>=(nativeTerrainFacingDynamicEnabled()?256u:32u)||b.empty()||read32(b,0x4f9254u)!=start||tail!=start+0x210u||read32(b,address)!=tail||!nativeTerrainRange10Next(b,oldTail,start)||read32(b,start+0x1ac)!=0x6c0403cbu){s.bad=true;r={};return;}
 for(size_t i=0;i<r.matrix.size();++i)if(read32(b,start+0x1b0u+uint32_t(i*4))!=r.matrix[i]){s.bad=true;r={};return;}
 r.link.oldTail=oldTail;r.link.tail=tail;try{s.groups[pass].refresh.push_back(r);}catch(...){s.bad=true;}r={};
}
inline bool nativePairMaterialExact(const NativePairDraw& raw,const NativeTerrainSceneDraw& d,std::span<const uint8_t> ram)noexcept{
 using namespace ::native_terrain;const auto& r=*d.resource;auto b=std::span<const uint8_t>(r.bytes);const auto& m=r.mesh;
 for(const auto& t:raw.transfers){const bool palette=t.ra==0x2507c4u||t.ra==0x250f80u;const auto section=m.sections[palette?7:5],list=palette?d.materialListBOffset:d.materialListOffset;const auto base=raw.raw.base;
  if(t.cursor+0x50u>raw.geom||t.row<uint64_t(base)+section||((t.row-base-section)&31u)||!fits(list,2,b.size()))return false;const uint32_t index=(t.row-base-section)/32u;const auto count=uint32_t(b[list])+b[list+1];if(!fits(list+2,count*2,b.size()))return false;bool selected=false;for(uint32_t i=0;i<count;++i)selected|=read16(b,list+2+i*2)==index;if(!selected||index>=m.headerCounts[palette?4:3])return false;
  const uint32_t record=section+index*32u;if(!fits(record,32,b.size())||!fits(t.row,32,ram.size()))return false;
  const uint32_t ctrl=read32(b,record+16),offset=read32(b,record+20),n=(ctrl&0xffffu)*16u,live=uint32_t(t.ref>>32);if((ctrl>>16)!=0x3000u||!n||uint32_t(t.ref)!=ctrl||uint64_t(base)+offset!=live||!fits(offset,n,b.size())||!fits(live,n,ram.size())||!std::equal(b.begin()+offset,b.begin()+offset+n,ram.begin()+live))return false;
  // Source24fec4 writes its actual transfer record at cursor+40 (not a guessed resource).
  if(!fits(t.cursor,0x50,ram.size())||read64(ram,t.cursor+0x30)!=t.bitblt||read64(ram,t.cursor+0x40)!=t.ref)return false;
 }
 return true;
}
inline bool nativePairGeometryExact(const NativePairDraw& raw,const NativeTerrainSceneDraw& d,std::span<const uint8_t> ram)noexcept{
 using namespace ::native_terrain;const auto& r=*d.resource;const auto& m=r.mesh;const auto& desc=m.descriptors[d.descriptor];auto b=std::span<const uint8_t>(r.bytes);const auto type=desc.type;const auto g=raw.geom,tail=raw.raw.link.tail;const bool ordinary=type==2;
 const bool batchDual=type==0x100u;if(!ordinary&&!batchDual&&type!=0x400u&&type!=0x20000u)return false;if(tail!=g+((ordinary||batchDual)?0xd0u:0xf0u)||!fits(g,tail-g,ram.size())||!fits(desc.payloadOffset,desc.payloadLength,b.size()))return false;
 const uint32_t source=raw.raw.base+desc.payloadOffset,leaf=g+((ordinary||batchDual)?0x40u:0x60u),last=tail-16u;const auto tag=[&](uint32_t at,uint32_t qwc,uint32_t address){return read32(ram,at)==(0x30000000u|qwc)&&read32(ram,at+4)==address&&read32(ram,at+8)==0&&read32(ram,at+12)==0;};
 if(!tag(g,ordinary?0x45u:batchDual?0x22u:0xe4u,ordinary?0x54c310u:batchDual?0x54c810u:0x553410u)||!tag(last,desc.payloadLength/16u,source)||!fits(source,desc.payloadLength,ram.size())||!std::equal(b.begin()+desc.payloadOffset,b.begin()+desc.payloadOffset+desc.payloadLength,ram.begin()+source))return false;
 if(ordinary)return tag(leaf,0x9cu,0x551610u)||tag(leaf,0x91u,0x550c10u)||tag(leaf,0x30u,0x552d10u);
 if(batchDual)return tag(leaf,0x2bu,0x553110u);
 if(type==0x400u)return tag(leaf,0x87u,0x558210u)||tag(leaf,0x77u,0x557a10u)||tag(leaf,0x36u,0x559810u);
 return tag(leaf,0x39u,0x559c10u);
}
inline bool nativePairReject(NativePairSource& s,const char* why,uint32_t pass=3,uint32_t ordinal=UINT32_MAX)noexcept{if(!s.reason){s.reason=why;s.rejectPass=pass;s.rejectOrdinal=ordinal;}return false;}
inline bool nativePairSeal(const uint8_t* mem,uint64_t frame,const std::shared_ptr<const NativeFieldScenePublished>& pub)noexcept{
 if(!nativeTerrainPairedDirectEnabled())return false;auto& s=nativePairSource;auto b=nativeRange10Ram(mem);using namespace ::native_terrain;
 const bool dynamic=nativeTerrainFacingDynamicEnabled();
 if(b.empty())return nativePairReject(s,"ram-unavailable");
 if(s.bad)return nativePairReject(s,"source-bad");
 if(s.pending.raw.link.start||s.refreshPending.matrixSeen)return nativePairReject(s,"source-pending");
 if(s.key.frame!=frame||!s.key||read32(b,0x4f9250u)!=s.key.root)return nativePairReject(s,"source-root-or-frame");
 if(!pub)return nativePairReject(s,"field-publication-absent");
 if(pub->frameId!=frame)return nativePairReject(s,"field-publication-stale");
 if(!pub->coherent())return nativePairReject(s,"field-publication-incoherent");
 if(!(dynamic?nativeTerrainDynamicDomainMatches(*pub->terrain):nativeTerrainDomainMatches(*pub->terrain)))return nativePairReject(s,"terrain-domain");
 if(!dynamic&&(!pub->waterAsset||pub->terrain->waterDraws!=6||!pub->terrain->waterAnimation))return nativePairReject(s,"static-water-domain");
 const auto& setup=nativeTerrainSetupSourceLedger;const auto& water=native_water_trace_detail::state.lastReceipt;
 const auto expectedWater=pub->terrain->waterDraws;const bool waterOwned=water.status==NativeWaterClosure::Closed||water.status==NativeWaterClosure::ProducerOnly;
 if(setup.bad||setup.pending.matrixSeen||setup.root!=s.key.root||setup.sources.size()!=3||water.frame!=frame||water.root.root!=s.key.root||water.consumers!=expectedWater||(!dynamic&&expectedWater!=6)|| (expectedWater?(water.status!=NativeWaterClosure::Closed||!pub->terrain->waterAnimation||water.animation.uv!=pub->terrain->waterAnimation->uv):(water.status!=NativeWaterClosure::Absent&&water.status!=NativeWaterClosure::ProducerOnly))|| (waterOwned&&(!pub->waterAsset||water.assetDigest!=nativeWaterZimDigest||nativeWaterDigest(pub->waterAsset->zim)!=water.assetDigest)))return nativePairReject(s,"setup-water-closure");
 for(unsigned pass=0;pass<3;++pass){auto& group=s.groups[pass];auto slot=nativePairSlots[pass];if((!dynamic&&group.draws.size()!=nativePairCounts[pass])||!group.flush.start||read32(b,0x4f9258u+4*(slot+1))!=group.flush.tail)return nativePairReject(s,"draw-count-flush",pass);
  const NativeTerrainSetupSource* source=nullptr;for(const auto& item:setup.sources)if(item.slot==slot){if(source)return nativePairReject(s,"duplicate-setup",pass);source=&item;}
  if(!source||source->oldTail!=s.key.root+slot*16u||!(dynamic?(source->linked&&nativeTerrainFacingFinite(source->multiplier)&&source->multiplier[3]==0x3f800000u):nativeTerrainSetupNeutral(*source))||!nativeTerrainSetupPayload(*source,b)||!nativeTerrainRange10Next(b,source->oldTail,source->packet))return nativePairReject(s,"initial-setup",pass);
  if(pass==1&&waterOwned){if(water.slotBegin!=source->packet||water.packetBegin!=source->packet+0x450u||water.packetEnd!=source->tail||water.slotTail!=source->tail||water.packetEnd-water.packetBegin!=0x350u)return nativePairReject(s,"water-source-extent",pass);}else if(source->tail!=source->packet+0x450u)return nativePairReject(s,"unexpected-setup-extension",pass);
  uint32_t previous=source->tail;size_t n=0,refresh=0;
  const auto bridge=[&](uint32_t target){while(previous!=target&&refresh<group.refresh.size()){const auto& q=group.refresh[refresh++].link;if(q.oldTail!=previous||!nativeTerrainRange10Next(b,q.oldTail,q.start))return false;previous=q.tail;}return previous==target;};
  for(const auto& d:pub->terrain->draws){if(d.pass!=pass)continue;if(n>=group.draws.size()||!d.resource)return nativePairReject(s,"missing-draw",pass,d.ordinal);const auto& q=group.draws[n++];const auto& r=q.raw;const auto& m=d.resource->mesh;
   if(dynamic&&(!d.facingCamera||*d.facingCamera!=source->multiplier))return nativePairReject(s,"facing-camera-source",pass,d.ordinal);
   if(!bridge(r.link.oldTail)||!nativeTerrainRange10Next(b,r.link.oldTail,r.link.start)||r.lod!=d.lod||r.matrix!=d.projection||uint64_t(r.base)+m.sections[2]+uint64_t(d.cluster)*240!=r.cluster||uint64_t(r.base)+m.sections[3]+uint64_t(d.descriptor)*32!=r.desc||(d.materialListOffset?uint64_t(r.base)+d.materialListOffset:0)!=r.listA||(d.materialListBOffset?uint64_t(r.base)+d.materialListBOffset:0)!=r.listB)return nativePairReject(s,"draw-source-link",pass,d.ordinal);if(!nativePairMaterialExact(q,d,b))return nativePairReject(s,"material-source",pass,d.ordinal);if(!nativePairGeometryExact(q,d,b))return nativePairReject(s,"geometry-source",pass,d.ordinal);previous=r.link.tail;}
  if(n!=group.draws.size()||!bridge(read32(b,0x4f9258u+4*slot))||refresh!=group.refresh.size()||!nativeTerrainRange10Next(b,group.flush.oldTail,group.flush.start))return nativePairReject(s,"refresh-or-final-link",pass);group.finalTail=previous;
 }
 s.sealed=true;return true;
}
inline void nativePairFirstPrepare(const uint8_t* mem,uint32_t object,uint32_t table,uint32_t slot)noexcept{
 if(!nativeTerrainPairedDirectEnabled()||!nativeTerrainFacingDynamicEnabled())return;auto& s=nativePairSource;if(!s.sealed)return;auto b=nativeRange10Ram(mem);using namespace ::native_terrain;
 if(object!=s.key.object||table!=0x4f9250u||slot!=3u||!fits(table,0x24,b.size())||read32(b,table)!=s.key.root||read32(b,0x4f9270u)!=s.groups[1].flush.tail||!nativeTerrainEndPrepare(s.firstEnd,b,s.groups[1].flush.tail,read32(b,table+4))){nativeTerrainDynamicReject(s.key.frame,"first-prepare-source",s);}
}
inline void nativePairFirstBuilt(const uint8_t* mem,uint32_t object,uint32_t root)noexcept{
 if(!nativeTerrainPairedDirectEnabled())return;auto& s=nativePairSource;auto b=nativeRange10Ram(mem);using namespace ::native_terrain;
 if(!s.sealed)return; // source seal already recorded exact failure
 if(s.firstBuilt||object!=s.key.object||root!=s.key.root+0x30u||read32(b,0x4f9250u)!=s.key.root){nativeTerrainDynamicReject(s.key.frame,"first-built-owner",s);return;}
 const auto& a=s.groups[0];const auto& z=s.groups[1];if(!nativeTerrainRange10Next(b,a.finalTail,s.key.root+0x40u)){nativeTerrainDynamicReject(s.key.frame,"first-built-slot3",s);return;}
 if(!nativeTerrainRange10Next(b,a.flush.tail,s.key.root+0x50u)){nativeTerrainDynamicReject(s.key.frame,"first-built-slot4",s);return;}
 if(!nativeTerrainRange10Next(b,z.finalTail,s.key.root+0x60u)){nativeTerrainDynamicReject(s.key.frame,"first-built-slot5",s);return;}
 if(nativeTerrainFacingDynamicEnabled()){
  if(!fits(0x4f9254u,4,b.size())||!nativeTerrainEndConfirm(s.firstEnd,b,z.flush.tail,read32(b,0x4f9254u))){nativeTerrainDynamicReject(s.key.frame,"first-built-slot6-receipt",s);static unsigned n{};if((++n<=3||n%30==0)&&fits(z.flush.tail,16,b.size()))std::fprintf(stderr,"[native-terrain-slot6-end-reject] frame=%llu tail=%x expected=%x cursor=%x prior=%08x final=%08x,%08x,%08x,%08x prepared=%u\n",(unsigned long long)s.key.frame,z.flush.tail,s.firstEnd.tail,s.firstEnd.cursor,s.firstEnd.beforeLo,read32(b,z.flush.tail),read32(b,z.flush.tail+4),read32(b,z.flush.tail+8),read32(b,z.flush.tail+12),unsigned(s.firstEnd.prepared));return;}
  if(s.firstEnd.beforeLo&0x03ff0000u){static unsigned n{};if(++n<=8||n%120==0)std::fprintf(stderr,"[native-terrain-slot6-native-receipt] frame=%llu tail=%x cursor=%x prior=%08x final=%08x preserved=%08x\n",(unsigned long long)s.key.frame,z.flush.tail,s.firstEnd.cursor,s.firstEnd.beforeLo,read32(b,z.flush.tail),s.firstEnd.beforeLo&0x03ff0000u);}
 }else if(!fits(z.flush.tail,16,b.size())||read32(b,z.flush.tail)!=0x70000000u||read32(b,z.flush.tail+8)||read32(b,z.flush.tail+12)){nativeTerrainDynamicReject(s.key.frame,"first-built-slot6-end",s);return;}s.firstBuilt=true;
}
class NativeTerrainPairedQueueTicket {
 std::mutex m_;NativeDisplayKey key_{};std::shared_ptr<const NativeFieldScenePublished> pub_,gpu_;enum Phase{Empty,Pending,FirstIssued,FirstAdvanced,SecondIssued};Phase phase_{Empty};bool ready_{},empty02Retired_{};NativeEmptySlot12Proof empty12_{};NativeEmptyRange02Proof empty02_{};NativeActorSlot79Proof slot79_{};
public:
 void ready(const std::shared_ptr<const NativeFieldScenePublished>& p){std::lock_guard lock(m_);if(!gpu_||p->frameId>=gpu_->frameId)gpu_=p;if(pub_==p)ready_=true;}
 bool source(NativeDisplayKey k,const std::shared_ptr<const NativeFieldScenePublished>& p){std::lock_guard lock(m_);if(phase_>=FirstIssued||empty02Retired_||!k||!p||p->frameId!=k.frame)return false;key_=k;pub_=p;empty12_={};empty02_={};slot79_={};empty02Retired_=false;phase_=Pending;ready_=gpu_==p;return true;}
 bool environmentReady(const NativeDisplayKey& k,const std::shared_ptr<const NativeFieldScenePublished>& pub)noexcept{try{std::lock_guard lock(m_);return phase_==Pending&&ready_&&!empty02Retired_&&key_==k&&pub_==pub;}catch(...){return false;}}
 std::optional<NativeDisplayKey> first(uint32_t object,uint32_t root){std::lock_guard lock(m_);if(phase_!=Pending||key_.object!=object||key_.root!=root)return {};if(!ready_){phase_=Empty;pub_.reset();return {};}phase_=FirstIssued;empty02Retired_=false;++nativeTerrainDynamicFirst;return key_;}
 std::optional<NativeDisplayKey> second(uint32_t object,uint32_t root){std::lock_guard lock(m_);if(phase_!=FirstAdvanced||key_.object!=object||key_.root!=root||!ready_)return {};phase_=SecondIssued;return key_;}
 bool mandatory(){std::lock_guard lock(m_);return phase_>=FirstIssued;}
 bool empty02Source(const NativeEmptyRange02Proof&p){std::lock_guard lock(m_);if(phase_!=Pending||p.key!=key_||!p.closed)return false;empty02_=p;return true;}
 std::optional<NativeDisplayKey> takeEmpty02(const uint8_t* mem,std::span<const uint8_t>b,uint32_t object,uint32_t root){std::lock_guard lock(m_);if(phase_!=Pending||!ready_||empty02Retired_||empty02_.key!=key_||!nativeEmpty02Current(empty02_,b,object,root)||!nativeDisplayEnvStage0Audit.ownsEmptyRange02(mem,key_))return {};empty02Retired_=true;empty02_={};return key_;}
 bool requiresFirstAfterEmpty02(){std::lock_guard lock(m_);return empty02Retired_;}
 bool slot79Source(const NativeActorSlot79Proof&p){std::lock_guard lock(m_);if(phase_!=Pending||p.key!=key_||!p.closed)return false;slot79_=p;return true;}
 std::optional<NativeDisplayKey> takeSlot79(std::span<const uint8_t>b,uint32_t object,uint32_t root,uint32_t& parents,uint32_t& groups){std::lock_guard lock(m_);if(phase_!=FirstIssued||!ready_||slot79_.key!=key_||!nativeActorSlot79Current(slot79_,b,object,root))return {};phase_=FirstAdvanced;parents=slot79_.parents;groups=slot79_.groups;slot79_={};return key_;}
 bool empty12Source(const NativeEmptySlot12Proof& p){std::lock_guard lock(m_);if(phase_!=Pending||p.key!=key_||!p.closed)return false;empty12_=p;return true;}
 std::optional<NativeDisplayKey> takeEmpty12(std::span<const uint8_t> b,uint32_t object,uint32_t root){std::lock_guard lock(m_);if(phase_!=SecondIssued||!ready_||empty12_.key!=key_||!nativeEmpty12Current(empty12_,b,object,root))return {};phase_=Empty;pub_.reset();empty12_={};++nativeTerrainDynamicComplete;if(nativeTerrainDynamicProofEnabled())nativeTerrainDynamicProof.retired(key_);return key_;}
 uint32_t advance(uint32_t object,uint32_t root,uint32_t stage){std::lock_guard lock(m_);if(key_.object!=object||key_.root!=root)return 1;if(stage==1&&phase_==FirstIssued){phase_=FirstAdvanced;return 2;}if(stage==3&&phase_==SecondIssued){phase_=Empty;pub_.reset();++nativeTerrainDynamicComplete;if(nativeTerrainDynamicProofEnabled())nativeTerrainDynamicProof.retired(key_);return 3;}return 1;}
};
inline NativeTerrainPairedQueueTicket nativeTerrainPairedTicket;
inline bool nativeActorSlot79Requested()noexcept{static bool enabled=[](){auto*v=std::getenv("DRAKENGARD_NATIVE_ACTOR_SLOT79_DIRECT");return v&&v[0]=='1'&&!v[1];}();return enabled;}
inline bool nativeActorSlot79Enabled()noexcept{return nativeActorSlot79Requested()&&nativeActorSlot8ClosureAuditEnabled()&&nativeTerrainPairedDirectEnabled()&&nativeFieldEnvNoLegacyStateConsumers();}
inline bool nativePairTrySlot79(const uint8_t* mem,uint32_t object,uint32_t root)noexcept{
 if(!nativeActorSlot79Enabled()||root<0x70u)return false;uint32_t parents=0,groups=0;auto k=nativeTerrainPairedTicket.takeSlot79(nativeRange10Ram(mem),object,root-0x70u,parents,groups);if(!k)return false;
 std::fprintf(stderr,"[native-actor-slot79-retired] frame=%llu root_gen=%llu root=%x object=%x parents=%u groups=%u gif_submit=0 continuation=1270f0 stage=3 same_native_fence=1\n",(unsigned long long)k->frame,(unsigned long long)k->generation,k->root,k->object,parents,groups);return true;
}

inline void nativePairEmpty02Prepare(const uint8_t* mem,uint32_t object,uint32_t table,uint32_t first,uint32_t last)noexcept{if(!nativeEmptyRange02Enabled()||!nativeTerrainPairedDirectEnabled())return;auto& s=nativePairSource;nativeEmpty02Prepare(s.empty02,nativeRange10Ram(mem),s.key,object,table,first,last);}
inline void nativePairEmpty02Close(const uint8_t* mem,uint32_t object,uint32_t root)noexcept{if(!nativeEmptyRange02Enabled()||!nativeTerrainPairedDirectEnabled())return;auto& s=nativePairSource;if(nativeEmpty02Close(s.empty02,nativeRange10Ram(mem),object,root)){static uint64_t n{};if(++n<=8||n%120==0)std::fprintf(stderr,"[native-empty-range02-source] frame=%llu root_gen=%llu root=%x object=%x slots=0-2 source_empty=1 occurrence=%llu\n",(unsigned long long)s.key.frame,(unsigned long long)s.key.generation,s.key.root,s.key.object,(unsigned long long)n);}}
inline bool nativePairTryEmpty02(const uint8_t* mem,uint32_t object,uint32_t root)noexcept{if(!nativeEmptyRange02Enabled()||!nativeTerrainPairedDirectEnabled())return false;auto k=nativeTerrainPairedTicket.takeEmpty02(mem,nativeRange10Ram(mem),object,root);if(!k)return false;nativeDisplayEnvStage0Audit.stageAdvance(mem,object,1);std::fprintf(stderr,"[native-empty-range02-retired] frame=%llu root_gen=%llu root=%x object=%x slots=0-2 source_empty=1 gif_submit=0 continuation=1270c8 environment_callback=1 paired_ready=1\n",(unsigned long long)k->frame,(unsigned long long)k->generation,k->root,k->object);return true;}
inline void nativePairEmpty12Prepare(const uint8_t* mem,uint32_t object,uint32_t table,uint32_t first,uint32_t last)noexcept{
 if(!nativeEmptySlot12Enabled()||!nativeTerrainPairedDirectEnabled())return;auto& s=nativePairSource;if(!s.sealed||!s.firstBuilt)return;auto b=nativeRange10Ram(mem);if(!nativeEmpty12Prepare(s.empty12,b,s.key,object,table,first,last)){static unsigned n{};if(++n<=8||n%120==0)std::fprintf(stderr,"[native-empty-slot12-source-occupied] frame=%llu root_gen=%llu root=%x tail=%x initial=%x occurrence=%u\n",(unsigned long long)s.key.frame,(unsigned long long)s.key.generation,s.key.root,nativeEmpty12Read(b,0x4f9288u),s.key.root+0xc0u,n);}
}
inline void nativePairEmpty12Close(const uint8_t* mem,uint32_t object,uint32_t returnedRoot)noexcept{
 if(!nativeEmptySlot12Enabled()||!nativeTerrainPairedDirectEnabled())return;auto& s=nativePairSource;if(!s.empty12.prepared)return;auto b=nativeRange10Ram(mem);if(nativeEmpty12Close(s.empty12,b,object,returnedRoot)&&nativeTerrainPairedTicket.empty12Source(s.empty12)){static unsigned n{};if(++n<=8||n%120==0)std::fprintf(stderr,"[native-empty-slot12-source] frame=%llu root_gen=%llu root=%x object=%x tail=%x source_empty=1 end=%08x occurrence=%u\n",(unsigned long long)s.key.frame,(unsigned long long)s.key.generation,s.key.root,object,s.empty12.tail,s.empty12.endLo,n);}
}
// Exact stage3, after both terrain source ranges have been retired and the
// preceding real GIF7..9 completion has reached original 127070. No emulated
// IRQ is introduced for a zero-content source slot: continue the original
// stage6 branch/cache flush immediately after applying its existing state.
inline bool nativePairTryEmpty12(const uint8_t* mem,uint32_t object)noexcept{
 if(!nativeEmptySlot12Enabled()||!nativeTerrainPairedDirectEnabled())return false;auto b=nativeRange10Ram(mem);const auto slot=nativeEmpty12Read(b,object+0x178u);if(slot<0xc0u)return false;auto k=nativeTerrainPairedTicket.takeEmpty12(b,object,slot-0xc0u);if(!k)return false;std::fprintf(stderr,"[native-empty-slot12-retired] frame=%llu root_gen=%llu root=%x object=%x slot=12 gif_submit=0 source_empty=1 native_stage=6 next_original_flush=127130\n",(unsigned long long)k->frame,(unsigned long long)k->generation,k->root,k->object);return true;
}

inline bool nativePairTryFirst(const uint8_t* mem,uint32_t object,uint32_t root)noexcept{
 if(!nativeTerrainPairedDirectEnabled()||root<0x30u)return false;auto b=nativeRange10Ram(mem);using namespace ::native_terrain;if(!fits(object,0x1a0,b.size())||read32(b,object+0x120)!=0x53e148u||read32(b,object+0x19c)!=1||read32(b,object+0x124)!=0||read32(b,object+0x174)!=root||read32(b,object+0x17c)!=root+0x70u)return false;
 const auto retired=nativeTerrainPairedTicket.first(object,root-0x30u);if(!retired)return false;std::fprintf(stderr,"[native-terrain-paired-retired] frame=%llu root_gen=%llu slot=3-6 root=%x object=%x vif_submit=0 credits=1\n",(unsigned long long)retired->frame,(unsigned long long)retired->generation,retired->root,object);return true;
}
inline bool nativePairTrySecond(const uint8_t* mem,uint32_t object,uint32_t root)noexcept{
 if(!nativeTerrainPairedDirectEnabled()||root<0xa0u)return false;auto b=nativeRange10Ram(mem);using namespace ::native_terrain;if(!fits(object,0x1a0,b.size())||read32(b,object+0x120)!=0x53e148u||read32(b,object+0x19c)!=3||read32(b,object+0x124)!=0||read32(b,object+0x17c)!=root||read32(b,object+0x174)!=root-0x70u)return false;
 const auto retired=nativeTerrainPairedTicket.second(object,root-0xa0u);if(!retired)return false;std::fprintf(stderr,"[native-terrain-paired-retired] frame=%llu root_gen=%llu slot=10-11 root=%x object=%x vif_submit=0 credits=2\n",(unsigned long long)retired->frame,(unsigned long long)retired->generation,retired->root,object);return true;
}
