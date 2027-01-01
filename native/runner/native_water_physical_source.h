#pragma once
// Opt-in development source receipt. Never authorizes raster omission.
#include "native_water_closure.h"
#include "gs_capture_trace_mode.h"
#include <memory>
#include <mutex>
#include <array>
#include <atomic>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <span>
#include <optional>
namespace drakengard {
constexpr size_t WaterCntQwc=35, WaterCntBytes=WaterCntQwc*16;
constexpr size_t WaterRestoreQwc=9,WaterRestoreBytes=WaterRestoreQwc*16,WaterCombinedQwc=WaterCntQwc+WaterRestoreQwc;
constexpr uint32_t WaterRestoreTag=0x4f6ae0; // fn22B5A4@22B6E4 CALL target; fn28C0C0@28C260 initializes RET9

struct WaterPhysicalKey {
    uint64_t frame{},generation{},hash{};uint32_t root{},tag{};
    bool operator==(const WaterPhysicalKey&)const=default;
    explicit operator bool()const noexcept{return frame&&generation&&hash&&root&&tag;}
};
// EE owner only. Seal the actual post-2838D0 CNT, bind to coherent source
// receipt, stamp on actual DMA tag fetch before copying bytes. Never infer
// identity from latest scene, timestamps, or pointer reused in a later root.
class WaterCntTraceSeal {
    WaterPhysicalKey key_{};bool sealed_{},restoreSealed_{},bound_{},stamped_{},issued_{};
    uint32_t callTag_{},callDepth_{};uint64_t restoreHash_{};
    enum class Phase:uint8_t{Idle,AwaitCall,AwaitRet,AwaitContinuation,Done,Rejected};Phase phase_{};
    std::array<uint8_t,WaterRestoreBytes> restore_{};
    std::array<uint8_t,WaterCntBytes> bytes_{};
    static bool in(std::span<const uint8_t> ram,uint32_t at,size_t n){return at<=ram.size()&&n<=ram.size()-at;}
public:
    bool seal(std::span<const uint8_t> ram,uint64_t frame,NativeWaterRoot root,uint32_t tag,uint32_t cursor){
        if(sealed_||!frame||!root.generation||!root.root||!tag||(tag&15)||!in(ram,tag,16+WaterCntBytes)||cursor!=tag+16+WaterCntBytes)return false;
        // Static fn2838D0 short CNT ID1/QWC and VIF DIRECT count. +8
        // must be NOP as an explicit strict check, actual live still pending.
        if(native_terrain::read32(ram,tag)!=0x10000023||native_terrain::read32(ram,tag+4)!=0||
           native_terrain::read32(ram,tag+8)!=0||native_terrain::read32(ram,tag+12)!=0x50000023)return false;
        auto payload=ram.subspan(tag+16,WaterCntBytes);std::copy(payload.begin(),payload.end(),bytes_.begin());
        key_={frame,root.generation,nativeWaterDigest(payload),root.root,tag};sealed_=true;return bool(key_);
    }
    // Called after fn22B5A4 writes CALL ID5 QWC0 at the CNT cursor and
    // returns cursor+16. The target is a shared RET9, NOT contiguous data.
    bool sealRestore(std::span<const uint8_t> ram,uint32_t returnCursor){
        if(!sealed_||restoreSealed_||returnCursor!=key_.tag+16+WaterCntBytes+16)return false;
        callTag_=returnCursor-16;
        if(!in(ram,callTag_,16)||!in(ram,WaterRestoreTag,16+WaterRestoreBytes)||
           native_terrain::read32(ram,callTag_)!=0x50000000||native_terrain::read32(ram,callTag_+4)!=WaterRestoreTag||
           native_terrain::read32(ram,callTag_+8)||native_terrain::read32(ram,callTag_+12)||
           native_terrain::read32(ram,WaterRestoreTag)!=0x60000009||native_terrain::read32(ram,WaterRestoreTag+4)||
           native_terrain::read32(ram,WaterRestoreTag+8)||native_terrain::read32(ram,WaterRestoreTag+12)!=0x50000009)return false;
        const auto b=ram.subspan(WaterRestoreTag+16,WaterRestoreBytes);std::copy(b.begin(),b.end(),restore_.begin());restoreHash_=nativeWaterDigest(b);restoreSealed_=true;return restoreHash_!=0;
    }
    bool bind(const NativeWaterClosureReceipt& r){
        if(!sealed_||!restoreSealed_||bound_||r.status!=NativeWaterClosure::Closed||r.frame!=key_.frame||r.root.generation!=key_.generation||r.root.root!=key_.root||
           r.assetDigest!=nativeWaterZimDigest||!r.consumers||r.packetBegin>key_.tag||callTag_+16!=r.packetEnd||
           r.slotBegin>r.packetBegin||r.slotTail<r.packetEnd)return false;
        bound_=true;return true;
    }
    std::span<const uint8_t> sealedPayload()const noexcept{return bytes_;}
    WaterPhysicalKey committedIdentity()const noexcept{return bound_?key_:WaterPhysicalKey{};}
    WaterPhysicalKey stamp(std::span<const uint8_t> ram,NativeWaterRoot current,uint32_t tag,uint32_t id,uint32_t qwc,bool scratch){
        if(!bound_||tag!=key_.tag)return {};if(stamped_){phase_=Phase::Rejected;return {};}stamped_=true; // first actual read consumes this key even when rejected
        if(current.generation!=key_.generation||current.root!=key_.root||!in(ram,0x4f9250,4)||native_terrain::read32(ram,0x4f9250)!=key_.root||
           scratch||id!=1||qwc!=WaterCntQwc||!in(ram,tag,16+WaterCntBytes)||native_terrain::read32(ram,tag)!=0x10000023||
           native_terrain::read32(ram,tag+4)!=0||native_terrain::read32(ram,tag+8)!=0||native_terrain::read32(ram,tag+12)!=0x50000023||
           !std::equal(bytes_.begin(),bytes_.end(),ram.begin()+tag+16))return {};
        issued_=true;phase_=Phase::AwaitCall;return key_;
    }
    enum class Control:uint8_t{Ignored,Call,Restore,Returned,Rejected};
    // Actual sequential DMA fetches, before decoder switch updates stack.
    // The static restore address is shared by other callers: never stamp
    // it unless this exact CNT was issued then exact CALL was observed and
    // RET top-of-stack proves the continuation of that CALL.
    Control control(std::span<const uint8_t> ram,NativeWaterRoot current,uint32_t tag,uint32_t id,uint32_t qwc,bool scratch,
        uint32_t addr,uint32_t asp,uint32_t asr0,uint32_t asr1) noexcept {
        if(phase_==Phase::Idle||phase_==Phase::Done||phase_==Phase::Rejected)return Control::Ignored;
        const auto reject=[&]{phase_=Phase::Rejected;return Control::Rejected;};
        if(current.generation!=key_.generation||current.root!=key_.root||scratch||!in(ram,0x4f9250,4)||native_terrain::read32(ram,0x4f9250)!=key_.root)return reject();
        if(phase_==Phase::AwaitCall){
            if(tag!=callTag_||id!=5||qwc||addr!=WaterRestoreTag||asp>1||!in(ram,tag,16)||native_terrain::read32(ram,tag)!=0x50000000||
               native_terrain::read32(ram,tag+4)!=WaterRestoreTag||native_terrain::read32(ram,tag+8)||native_terrain::read32(ram,tag+12))return reject();
            callDepth_=asp;phase_=Phase::AwaitRet;return Control::Call;
        }
        if(phase_==Phase::AwaitRet){
            if(tag!=WaterRestoreTag||id!=6||qwc!=WaterRestoreQwc||addr||asp!=callDepth_+1||
               (asp==1?asr0:asr1)!=callTag_+16||!in(ram,tag,16+WaterRestoreBytes)||native_terrain::read32(ram,tag)!=0x60000009||
               native_terrain::read32(ram,tag+4)||native_terrain::read32(ram,tag+8)||native_terrain::read32(ram,tag+12)!=0x50000009||
               !std::equal(restore_.begin(),restore_.end(),ram.begin()+tag+16))return reject();
            phase_=Phase::AwaitContinuation;return Control::Restore;
        }
        if(tag!=callTag_+16||asp!=callDepth_)return reject();
        phase_=Phase::Done;return Control::Returned;
    }
    uint32_t callTag()const noexcept{return callTag_;}uint64_t restoreHash()const noexcept{return restoreHash_;}
    std::span<const uint8_t> sealedRestore()const noexcept{return restore_;}
    // The frame/root/key remain immutable; actual GS copied span must prove
    // exact source and payload at observation, not merely an address match.
    bool copiedRange(WaterPhysicalKey k,uint32_t offset,std::span<const uint8_t> payload)const noexcept {
        return issued_&&k==key_&&!(offset&15)&&!payload.empty()&&!(payload.size()&15)&&offset<=bytes_.size()&&payload.size()<=bytes_.size()-offset&&
            std::equal(payload.begin(),payload.end(),bytes_.begin()+offset);
    }
    bool copied(WaterPhysicalKey k,std::span<const uint8_t> payload)const noexcept {
        return payload.size()==bytes_.size()&&nativeWaterDigest(payload)==key_.hash&&copiedRange(k,0,payload);
    }
};

struct WaterDmaStamp {WaterPhysicalKey key{};uint8_t kind{};uint32_t payloadTag{};uint64_t payloadHash{};}; // 1 upload,2 CNT35,3 proven RET9
struct WaterPhysicalRecord {
    WaterPhysicalKey key{};NativeWaterClosureReceipt receipt{};
    std::array<uint8_t,WaterCntBytes> bytes{};const NativeWaterAsset* asset{};
    std::array<uint8_t,WaterRestoreBytes> restore{};uint64_t restoreHash{};uint32_t callTag{};mutable std::atomic<bool> returnVerified{},uploadChainVerified{};
};
class WaterUploadChainSeal {
    enum Phase:uint8_t{AwaitPrefix,AwaitCall,AwaitCnt,AwaitRet,Done,Rejected};
    Phase phase_{AwaitPrefix};uint32_t index_{},depth_{};
    static constexpr std::array<uint32_t,4> block{0x140,0x22c0,0x1200,0x2780};
    static constexpr std::array<uint32_t,4> qwc{0x101,0x41,0x101,0x41};
public:
    enum class Event:uint8_t{Ignored,Prefix,Call,Cnt,Ret,Complete,Reject};
    struct Result{Event event{};WaterDmaStamp stamp{};uint32_t index{},expectedTag{};const char* reason{};};
    Result visit(const WaterPhysicalRecord& e,std::span<const uint8_t> ram,NativeWaterRoot root,
        uint32_t tag,uint32_t id,uint32_t n,bool scratch,uint32_t addr,uint32_t asp,uint32_t asr0,uint32_t asr1) noexcept {
        if(phase_==Done||phase_==Rejected)return {};
        const auto begin=e.receipt.packetBegin,base=e.receipt.entry.data;
        if(phase_==AwaitPrefix&&index_==0&&tag!=begin)return {};
        const auto prefix=begin+index_*0x40,call=prefix+0x30,cnt=base+block[index_]+0x30,ret=base+block[index_]+0x80;
        const uint32_t expected=phase_==AwaitPrefix?prefix:phase_==AwaitCall?call:phase_==AwaitCnt?cnt:ret;
        const auto reject=[&](const char* reason){phase_=Rejected;return Result{Event::Reject,{},index_,expected,reason};};
        if(root!=e.receipt.root||e.key.generation!=root.generation||e.key.root!=root.root||scratch||tag!=expected||e.key.tag!=begin+0x100||
            !e.asset||e.asset->zim.size()!=nativeWaterZimSize||tag>ram.size()||16>ram.size()-tag||base>ram.size()||nativeWaterZimSize>ram.size()-base||
            native_terrain::read32(ram,0x4f9250)!=root.root)return reject("root_or_tag_or_asset_bounds");
        const auto at=[&](uint32_t offset){return native_terrain::read32(ram,tag+offset);};
        const auto fixed=[&](uint32_t first,uint32_t address,uint32_t direct){return at(0)==first&&at(4)==address&&at(8)==0&&at(12)==direct;};
        // Dynamic builder fn2A8228 @2A8390..83C4, 2A8428..845C (and CLUT
        // equivalents) stores QWC as 16 bits and masks tag word with
        // 0x03ffffff before ORing ID<<28. Bits16..25 are preserved old
        // reserved bits, not read as QWC/ID/PCE/IRQ. The CNT case uses
        // tagAddr+16, not the unused address word; CALL sets exact target
        // @2A84D4. TTE NOP/DIRECT must still be exact. Static asset tags
        // below are still full byte-identical to the original local WZIM.
        const auto dynamic=[&](uint32_t first,uint32_t direct){return (at(0)&0xfc00ffffu)==first&&at(8)==0&&at(12)==direct;};
        if(phase_==AwaitPrefix){
            if(id!=1||n!=2||(!index_?asp>1:asp!=depth_)||!dynamic(0x10000002,0x50000002))return reject("prefix_cnt2");
            // Actual original first GIF packet from all eleven field captures:
            // PACKED AD BITBLTBUF, one register, no EOP, source fields exact.
            // The producer only relocates the destination DBP. Reject any
            // different register content even if the CNT itself is valid.
            constexpr std::array<uint32_t,4> destination{0x13022b60u,0x00012be0u,0x13022ba0u,0x00012be4u};
            if(48>ram.size()-tag||at(16)!=1||at(20)!=0x10000000u||at(24)!=0xe||at(28)||
                at(32)!=0xccccccccu||at(36)!=destination[index_]||at(40)!=0x50||at(44))return reject("prefix_bitbltbuf");
            depth_=asp;phase_=AwaitCall;return {Event::Prefix,{},index_,expected};
        }
        if(phase_==AwaitCall){
            if(id!=5||n||addr!=cnt||asp!=depth_||at(4)!=cnt||!dynamic(0x50000000,0))return reject("dynamic_call");
            phase_=AwaitCnt;return {Event::Call,{},index_,expected};
        }
        const auto top=asp==1?asr0:asr1;
        if(asp!=depth_+1||top!=call+16||addr)return reject("asr_or_address");
        const auto original=[&](size_t bytes){const size_t offset=tag-base;return offset<=e.asset->zim.size()&&bytes<=e.asset->zim.size()-offset&&bytes<=ram.size()-tag&&
            std::equal(ram.begin()+tag,ram.begin()+tag+bytes,e.asset->zim.begin()+offset);};
        if(phase_==AwaitCnt){
            if(id!=1||n!=4||!fixed(0x10000004,0,0x50000004)||!original(80))return reject("asset_cnt4");
            phase_=AwaitRet;return {Event::Cnt,{},index_,expected};
        }
        if(id!=6||n!=qwc[index_]||!fixed(0x60000000|n,0,0x50000000|n)||!original(16+n*16))return reject("asset_ret_payload");
        const auto i=index_++;phase_=index_==4?Done:AwaitPrefix;
        // Next actual tag must be prefix+0x40 (or producer CNT35). Caller
        // must independently verify fourth restore continuation at CNT35;
        // do not treat this RET alone as a complete chain receipt.
        return {Event::Ret,{e.key,1,tag,nativeWaterDigest(ram.subspan(tag+16,n*16))},i,expected};
    }
    bool completeAtProducer(const WaterPhysicalRecord& e,uint32_t tag,uint32_t asp)const noexcept{return phase_==Done&&tag==e.key.tag&&asp==depth_;}
};
namespace water_physical_source_detail {
struct State {NativeWaterRoot root{};WaterCntTraceSeal seal;std::shared_ptr<const WaterPhysicalRecord> committed;WaterUploadChainSeal uploadChain;};
inline thread_local State state;
inline std::mutex registryMutex;
inline std::array<std::shared_ptr<const WaterPhysicalRecord>,32> registry;
inline std::atomic<uint32_t> logs{},uploadLogs{};
inline void note(const char* stage,WaterPhysicalKey k,const char* result,uint32_t tag=0) noexcept {
    const auto n=logs.fetch_add(1,std::memory_order_relaxed);if(n<256)std::fprintf(stderr,"[native-water-physical-source] stage=%s status=%s frame=%llu root_gen=%llu root=%x tag=%x hash=%016llx\n",stage,result,(unsigned long long)k.frame,(unsigned long long)k.generation,k.root,tag?tag:k.tag,(unsigned long long)k.hash);
}
}
inline void waterPhysicalRoot(NativeWaterRoot root)noexcept {
    if(gsWaterPhysicalTraceEnabled())water_physical_source_detail::state={root,{},{}};
}
inline void waterPhysicalSeal(const uint8_t* ram,uint64_t frame,NativeWaterRoot root,uint32_t tag,uint32_t end)noexcept {
    if(!gsWaterPhysicalTraceEnabled()||!ram||!frame)return;using namespace water_physical_source_detail;auto& s=state;
    if(s.root!=root||!s.seal.seal({ram,0x2000000},frame,root,tag,end)){
        note("seal",{frame,root.generation,0,root.root,tag},"rejected");
        if(tag<=0x2000000u-16u&&logs.load(std::memory_order_relaxed)<256){const auto b=std::span<const uint8_t>(ram,0x2000000);
            std::fprintf(stderr,"[native-water-physical-source] stage=seal_detail frame=%llu tag=%x cursor=%x words=%08x,%08x,%08x,%08x\n",(unsigned long long)frame,tag,end,native_terrain::read32(b,tag),native_terrain::read32(b,tag+4),native_terrain::read32(b,tag+8),native_terrain::read32(b,tag+12));}
    }
}
inline void waterPhysicalSealRestore(const uint8_t* ram,uint64_t frame,NativeWaterRoot root,uint32_t returnCursor)noexcept {
    if(!gsWaterPhysicalTraceEnabled()||!ram||!frame)return;using namespace water_physical_source_detail;auto& s=state;
    if(s.root!=root||!s.seal.sealRestore({ram,0x2000000},returnCursor))note("seal_restore",{frame,root.generation,0,root.root,WaterRestoreTag},"rejected");
}
inline void waterPhysicalBind(const NativeWaterClosureReceipt& r,const NativeWaterAsset* asset)noexcept {
    if(!gsWaterPhysicalTraceEnabled()||r.status!=NativeWaterClosure::Closed)return;using namespace water_physical_source_detail;auto& s=state;
    try{if(!asset||!s.seal.bind(r)){note("bind",{r.frame,r.root.generation,0,r.root.root,0},"rejected");return;}
        auto e=std::make_shared<WaterPhysicalRecord>();e->key=s.seal.committedIdentity();e->receipt=r;e->asset=asset;
        auto bytes=s.seal.sealedPayload();std::copy(bytes.begin(),bytes.end(),e->bytes.begin());
        auto restore=s.seal.sealedRestore();std::copy(restore.begin(),restore.end(),e->restore.begin());e->restoreHash=s.seal.restoreHash();e->callTag=s.seal.callTag();
        {std::lock_guard lock(registryMutex);registry[e->key.generation%registry.size()]=e;}
        s.committed=e;note("bind",e->key,"exact");
        if(logs.load(std::memory_order_relaxed)<256)std::fprintf(stderr,"[native-water-physical-source] stage=bind_chain frame=%llu cnt_tag=%x cnt_qwc=35 cnt_direct=50000023 call_tag=%x restore_tag=%x restore_qwc=9 restore_direct=50000009 restore_hash=%016llx\n",(unsigned long long)e->key.frame,e->key.tag,e->callTag,WaterRestoreTag,(unsigned long long)e->restoreHash);
    }catch(...){note("bind",{r.frame,r.root.generation,0,r.root.root,0},"exception");}
}
inline std::shared_ptr<const WaterPhysicalRecord> waterPhysicalLookup(WaterPhysicalKey k)noexcept {
    if(!k)return {};try{using namespace water_physical_source_detail;std::lock_guard lock(registryMutex);auto r=registry[k.generation%registry.size()];return r&&r->key==k?r:nullptr;}catch(...){return {};}
}
inline WaterDmaStamp traceNativeWaterDmaTag(const uint8_t* ram,uint32_t tag,uint32_t id,uint32_t qwc,bool scratch,uint32_t addr,uint32_t asp,uint32_t asr0,uint32_t asr1,bool vif1=false)noexcept {
    if(!gsWaterPhysicalTraceEnabled()||!ram)return {};using namespace water_physical_source_detail;auto& s=state;auto e=s.committed;
    if(!e||s.root!=e->receipt.root)return {};
    if(vif1){
        const auto result=s.uploadChain.visit(*e,{ram,0x2000000},s.root,tag,id,qwc,scratch,addr,asp,asr0,asr1);
        using Event=WaterUploadChainSeal::Event;
        if(result.event==Event::Ret||result.event==Event::Reject){
            const auto count=uploadLogs.fetch_add(1,std::memory_order_relaxed);
            if(count<256)std::fprintf(stderr,"[native-water-upload-chain] frame=%llu root_gen=%llu index=%u status=%s reason=%s tag=%x expected=%x id=%u qwc=%u addr=%x asp=%u asr0=%x asr1=%x words=%08x,%08x,%08x,%08x\n",(unsigned long long)e->key.frame,(unsigned long long)e->key.generation,result.index,result.event==Event::Ret?"exact_ret":"rejected",result.reason?result.reason:"none",tag,result.expectedTag,id,qwc,addr,asp,asr0,asr1,!scratch&&tag<=0x2000000u-16?native_terrain::read32({ram,0x2000000},tag):0,!scratch&&tag<=0x2000000u-16?native_terrain::read32({ram,0x2000000},tag+4):0,!scratch&&tag<=0x2000000u-16?native_terrain::read32({ram,0x2000000},tag+8):0,!scratch&&tag<=0x2000000u-16?native_terrain::read32({ram,0x2000000},tag+12):0);
        }
        if(result.stamp.key)return result.stamp;
        if(tag==e->key.tag){
            const bool exact=s.uploadChain.completeAtProducer(*e,tag,asp);
            e->uploadChainVerified.store(exact,std::memory_order_release);
            if(uploadLogs.fetch_add(1,std::memory_order_relaxed)<256)std::fprintf(stderr,"[native-water-upload-chain] frame=%llu root_gen=%llu stage=producer_continuation status=%s tag=%x asp=%u\n",(unsigned long long)e->key.frame,(unsigned long long)e->key.generation,exact?"exact":"rejected",tag,asp);
        }
    }
    if(tag==e->key.tag){const auto k=s.seal.stamp({ram,0x2000000},s.root,tag,id,qwc,scratch);note("cnt_fetch",e->key,k?"exact":"rejected");return {k,uint8_t(k?2:0),tag,k.hash};}
    const auto control=s.seal.control({ram,0x2000000},s.root,tag,id,qwc,scratch,addr,asp,asr0,asr1);
    using Control=WaterCntTraceSeal::Control;
    if(control==Control::Call)note("call_fetch",e->key,"exact",tag);
    else if(control==Control::Restore){note("ret_fetch",e->key,"exact",tag);return {e->key,3,tag,e->restoreHash};}
    else if(control==Control::Returned){e->returnVerified.store(true,std::memory_order_release);note("continuation_fetch",e->key,"exact",tag);}
    else if(control==Control::Rejected)note("call_ret_chain",e->key,"rejected",tag);
    return {};
}
} // namespace drakengard
