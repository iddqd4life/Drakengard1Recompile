#pragma once
// Diagnostic only. No omission, new readback, waits or fail-stop authorization.
#include <atomic>
#include <array>
#include <bitset>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
namespace drakengard {
inline bool nativeScratchReadbackAuditEnabled()noexcept{static bool enabled=[] {const auto exact=[](const char* k){const char* v=std::getenv(k);return v&&v[0]=='1'&&!v[1];};return exact("DRAKENGARD_NATIVE_GS_SCRATCH_READBACK_AUDIT")&&exact("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_BLUR_SKIP")&&exact("DRAKENGARD_NATIVE_GS_EXPERIMENTAL_SKIP")&&!exact("DRAKENGARD_NATIVE_GS_ORDERED_CAPTURE");}();return enabled;}
enum class ScratchReadbackReason:uint8_t{Unknown,HostUpload,Clut,FullPublish,ColorPublish,ScratchRestore,ShortPalette};
inline const char* scratchReadbackReasonName(ScratchReadbackReason r)noexcept {switch(r){case ScratchReadbackReason::HostUpload:return "host_upload";case ScratchReadbackReason::Clut:return "clut";case ScratchReadbackReason::FullPublish:return "full_publish";case ScratchReadbackReason::ColorPublish:return "color_publish";case ScratchReadbackReason::ScratchRestore:return "scratch_restore";case ScratchReadbackReason::ShortPalette:return "short_palette";default:return "unknown";}}
inline thread_local ScratchReadbackReason nativeScratchReadbackReason{};
struct ScratchReadbackReasonScope{ScratchReadbackReason previous;explicit ScratchReadbackReasonScope(ScratchReadbackReason r)noexcept:previous(nativeScratchReadbackReason){nativeScratchReadbackReason=r;}~ScratchReadbackReasonScope(){nativeScratchReadbackReason=previous;}};
// All 512 physical pages, never silently truncate a future scratch range.
// Word w contains pages 64*w..64*w+63, bit p%64; log low word first.
struct ScratchPageMask {
 std::array<uint64_t,8> words{};
 bool any()const noexcept{for(auto v:words)if(v)return true;return false;}
 unsigned count()const noexcept{unsigned n=0;for(auto v:words)n+=std::popcount(v);return n;}
 bool test(unsigned p)const noexcept{return p<512&&((words[p/64]>>(p%64))&1u);}
 void set(unsigned p)noexcept{if(p<512)words[p/64]|=uint64_t(1)<<(p%64);}
 ScratchPageMask operator&(const ScratchPageMask& rhs)const noexcept{ScratchPageMask x{};for(unsigned i=0;i<8;++i)x.words[i]=words[i]&rhs.words[i];return x;}
 bool operator==(const ScratchPageMask&)const=default;
 std::array<char,136> hex()const noexcept {std::array<char,136> out{};for(unsigned i=0;i<8;++i)std::snprintf(out.data()+17*i,out.size()-17*i,"%016llx%s",(unsigned long long)words[i],i==7?"":",");return out;}
};
inline ScratchPageMask nativeScratchStalePages(const std::bitset<16384>& blocks)noexcept {
 // Actual water/blur union315..383; fast scan this only if every other
 // block is provably clear. Exact fall back across all512 if ever extended.
 static const std::bitset<16384> known=[] {std::bitset<16384> b;for(unsigned i=315*32;i<384*32;++i)b.set(i);return b;}();
 const bool bounded=(blocks&~known).none();ScratchPageMask pages{};
 for(unsigned p=bounded?315u:0u;p<(bounded?384u:512u);++p)for(unsigned b=0;b<32;++b)if(blocks[p*32+b]){pages.set(p);break;}return pages;
}
inline ScratchPageMask nativeScratchReadbackPageMask(const std::bitset<512>& pages)noexcept{ScratchPageMask out{};for(unsigned p=0;p<512;++p)if(pages[p])out.set(p);return out;}
struct ScratchReadbackMask {uint64_t revision{};ScratchPageMask stale{};bool coherent{};};
struct ScratchReadbackTicket {ScratchReadbackMask before;uint64_t serial{};ScratchPageMask requested{},intersect{};unsigned totalPages{};ScratchReadbackReason reason{};bool active{},detail{};};
struct ScratchReadbackAudit {
 static_assert(std::atomic<uint64_t>::is_always_lock_free);
 // One writer: actual GS suppression observer, under existing owner mutex.
 // Reader: GPU raster owner; never acquires suppression observer mutex.
 std::array<std::atomic<uint64_t>,8> mask{};
 std::atomic<uint64_t> revision{},attempts{},completions{},intersections{},intersectionCompletions{},raceCount{},pages{},stalePages{};
 void update(const ScratchPageMask& fresh)noexcept{revision.fetch_add(1,std::memory_order_acq_rel);for(unsigned i=0;i<8;++i)mask[i].store(fresh.words[i],std::memory_order_release);revision.fetch_add(1,std::memory_order_release);}
 ScratchReadbackMask snapshot()const noexcept{const auto a=revision.load(std::memory_order_acquire);ScratchPageMask m{};for(unsigned i=0;i<8;++i)m.words[i]=mask[i].load(std::memory_order_acquire);const auto b=revision.load(std::memory_order_acquire);return {b,m,a==b&&!(b&1)};}
 ScratchReadbackTicket begin(const std::bitset<512>& download,ScratchReadbackReason why,bool log=false)noexcept {
  const auto current=snapshot();if(!current.revision||download.none())return {};const auto id=attempts.fetch_add(1,std::memory_order_relaxed)+1;
  ScratchReadbackTicket t{current,id,nativeScratchReadbackPageMask(download),{},unsigned(download.count()),why,true};t.intersect=t.requested&current.stale;
  pages.fetch_add(t.totalPages,std::memory_order_relaxed);const auto hit=t.intersect.any()?intersections.fetch_add(1,std::memory_order_relaxed)+1:0;stalePages.fetch_add(t.intersect.count(),std::memory_order_relaxed);
  t.detail=id<=16||id%256==0||(hit&&hit<=1024)||!current.coherent;
  if(log&&t.detail){
   // Exact all512 masks, comma-separated low-to-high words. No asset bytes.
   std::fprintf(stderr,"[native-scratch-readback] stage=before serial=%llu revision=%llu coherent=%u reason=%s pages=%u requested=%s stale=%s intersect=%s intersects=%llu attempted_pages=%llu stale_pages=%llu\n",(unsigned long long)id,(unsigned long long)current.revision,unsigned(current.coherent),scratchReadbackReasonName(why),t.totalPages,t.requested.hex().data(),current.stale.hex().data(),t.intersect.hex().data(),(unsigned long long)intersections.load(std::memory_order_relaxed),(unsigned long long)pages.load(std::memory_order_relaxed),(unsigned long long)stalePages.load(std::memory_order_relaxed));
  }return t;
 }
 bool finish(const ScratchReadbackTicket& t,bool log=false)noexcept {
  if(!t.active)return true;const auto after=snapshot();const bool coherent=t.before.coherent&&after.coherent&&t.before.revision==after.revision;
  if(!coherent)raceCount.fetch_add(1,std::memory_order_relaxed);const auto completed=completions.fetch_add(1,std::memory_order_relaxed)+1;
  if(t.intersect.any()&&coherent)intersectionCompletions.fetch_add(1,std::memory_order_relaxed);
  if(log&&(t.detail||!coherent))std::fprintf(stderr,"[native-scratch-readback] stage=completed serial=%llu revision_before=%llu revision_after=%llu coherent=%u reason=%s pages=%u intersect=%s completed=%llu coherent_intersect_completed=%llu races=%llu\n",(unsigned long long)t.serial,(unsigned long long)t.before.revision,(unsigned long long)after.revision,unsigned(coherent),scratchReadbackReasonName(t.reason),t.totalPages,t.intersect.hex().data(),(unsigned long long)completed,(unsigned long long)intersectionCompletions.load(std::memory_order_relaxed),(unsigned long long)raceCount.load(std::memory_order_relaxed));
  return coherent;
 }
};
inline ScratchReadbackAudit nativeScratchReadbackAudit;
inline void nativeScratchReadbackUpdate(const std::bitset<16384>& b)noexcept{if(nativeScratchReadbackAuditEnabled())nativeScratchReadbackAudit.update(nativeScratchStalePages(b));}
}
