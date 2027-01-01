#pragma once
// PRIVATE PROPOSAL: one-shot title source -> actual DMA -> progressive latch
// receipt. Independent from field skip/blur/water metadata. No GS suppression.
#include "native_title_dma_ownership.h"
#include "native_title_dma_ticket.h"
#include <array>
#include <mutex>
namespace drakengard {
// Expected original source chain, finalized before display callback. Copy
// arena from EE RDRAM, never from parser packet. One outstanding assignment
// per renderer object; root reuse invalidates unconsumed source. Once copied
// into a DMA token, immutable bytes survive producer/physical-root reuse.
class NativeTitleDmaSourceLifecycle {
 mutable std::mutex mutex_;NativeTitleDmaKey key_{};std::shared_ptr<const std::vector<uint8_t>> arena_;std::shared_ptr<const NativeTitleLiveFrame> frame_;bool assigned_{},preceding_{},irqArmed_{},consumed_{};
 void reset()noexcept{key_={};arena_.reset();frame_.reset();assigned_=preceding_=irqArmed_=consumed_=false;}
public:
 void rootWrite(uint32_t root)noexcept{std::lock_guard l(mutex_);if(key_.root==root&&!consumed_)reset();}
 // From exact 127428 entry, after 1271D4 returned TADR; clear proof pending.
 bool prepare(NativeTitleDmaKey k,uint32_t source198,uint32_t entryRa,std::span<const uint8_t> sourceArena)noexcept{try{std::lock_guard l(mutex_);reset();if(!k||entryRa!=0x27f288u||source198!=k.tadr||k.root<0x10000u||k.root>0x2000000u-0x23000u||k.arenaEnd>k.root+0x23000u||(k.arenaEnd&15u)||sourceArena.size()!=k.arenaEnd-k.root-0xa40u)return false;arena_=std::make_shared<const std::vector<uint8_t>>(sourceArena.begin(),sourceArena.end());key_=k;return true;}catch(...){return false;}}
 // Immediately after actual `12745c sw t0,180(s0)`; next display copy of
 // object+180 invalidates old assignment, including non-title states.
 bool assigned(uint32_t pc,uint32_t object,uint32_t stage,uint32_t actual180)noexcept{std::lock_guard l(mutex_);if(!key_||pc!=0x127460u||object!=key_.object||stage!=0||actual180!=key_.tadr||assigned_){reset();return false;}assigned_=true;return true;}
 // Matched actual display return proves immutable source and clear attachment.
 bool commit(std::shared_ptr<const NativeTitleLiveFrame> frame)noexcept{std::lock_guard l(mutex_);if(!assigned_||!key_||!frame||!frame->ui||frame->source.outer!=key_.outer||frame->source.generation!=key_.generation||frame->source.root!=key_.root||frame->source.cycle!=key_.cycle||frame->ui->frameId!=key_.outer||!coherentNativeTitleUiFrame(*frame->ui)){reset();return false;}frame_=std::move(frame);return true;}
 // IRQ 127070 stage6 title only, actual 127140 JAL before 2FDCB0. Source proof
 // must already have committed; if ordering differs, reject and instrument.
 bool arm(uint32_t pc,uint32_t object,uint32_t stage,uint32_t a0,uint32_t a1,uint32_t actual180,bool* preceding=nullptr)noexcept{std::lock_guard l(mutex_);if(preceding)*preceding=false;
  if(!frame_||!assigned_||irqArmed_||consumed_||pc!=0x127140u||object!=key_.object||a0!=0x1000a000u||actual180!=key_.tadr){reset();return false;}
  // 1271D4@1273F4 seals OT slot12 to object+190; 127428@127458
  // copies it to +178. IRQ phase3 loads +178 at 12711C and uses the
  // same JAL127140 to start the distinct root+c0 chain. Phase6 loads
  // +180 for OT13..163 (root+d0). Never attach a title token to phase3.
  if(stage==3&&!preceding_&&a1==key_.root+0xc0u){preceding_=true;if(preceding)*preceding=true;return false;}
  if(stage!=6||a1!=key_.tadr){reset();return false;}irqArmed_=true;return true;}
 // At actual GIF DMA CHCR write2FDD08 RA127148, before copied chain;
 // compare same RDRAM arena bytes to prevent root/address reuse or mutation.
 std::optional<NativeTitleDmaTicket> consume(uint32_t pc,uint32_t ra,uint32_t channel,uint32_t tadr,uint32_t chcr,std::span<const uint8_t> sourceArena)noexcept{std::lock_guard l(mutex_);if(!irqArmed_||!frame_||!arena_||consumed_||pc!=0x2fdd08u||ra!=0x127148u||channel!=0x1000a000u||tadr!=key_.tadr||chcr!=0x70000105u||sourceArena.size()!=arena_->size()||std::memcmp(sourceArena.data(),arena_->data(),sourceArena.size())!=0){reset();return {};}consumed_=true;irqArmed_=false;return NativeTitleDmaTicket{key_,frame_,arena_};}
};
struct NativeTitleProgressiveReceipt {uint64_t tick{},backendEpoch{},packetIssue{};uint32_t sourceFbp{},destFbp{},width{},height{};NativeTitleDmaKey key{};std::shared_ptr<const NativeTitleLiveFrame> frame;};
// Only GS parser owner invokes this on real ordered events. Main clear and
// all title draws must be confined to that epoch; existing exact progressive
// 20-strip recognizer supplies completion, no copy timing guessed.
class NativeTitleGsEpochReceipt {
 uint64_t epoch_{},issue_{};NativeTitleClearDescriptor clear_{};bool clean_{},owned_{},copiesStarted_{};uint32_t rawSpriteVerts_{},rawGlyphVerts_{};NativeTitleDmaTicket ticket_{};
public:
 void beginClear(uint64_t epoch,const NativeTitleClearDescriptor& descriptor,bool exactMainClearShape)noexcept{epoch_=epoch;clear_=descriptor;clean_=epoch&&exactMainClearShape&&nativeTitleClearDescriptorValid(descriptor);owned_=copiesStarted_=false;rawSpriteVerts_=rawGlyphVerts_=0;issue_=0;ticket_={};}
 bool admit(uint64_t epoch,uint64_t issue,NativeTitleDmaTicket ticket,const NativeTitleDmaOwnershipResult& ownership)noexcept{if(!clean_||owned_||copiesStarted_||!ownership||!ticket.key||!ticket.frame||!ticket.arena||epoch_!=epoch||!issue||ticket.frame->source.descriptor!=clear_){clean_=false;return false;}issue_=issue;ticket_=std::move(ticket);owned_=true;return true;}
 // raw original vertex counts, not backend triangle count; scope issue and
 // verified state-family checker required. Unknown primitive/extra draw fail.
 void rawDraw(uint64_t issue,bool glyph,uint32_t actualVerts,bool exactFamily)noexcept{if(!clean_||!owned_||copiesStarted_||issue!=issue_||!exactFamily||!actualVerts||(actualVerts!=1&&actualVerts!=2&&actualVerts!=4)){clean_=false;return;}auto& n=glyph?rawGlyphVerts_:rawSpriteVerts_;n+=actualVerts;}
 void unexpectedSourceWrite()noexcept{clean_=false;}
 void finalCopyStart()noexcept{if(!clean_||!owned_||copiesStarted_||!ticket_.frame||rawSpriteVerts_!=2*ticket_.frame->ui->sprites+2||rawGlyphVerts_!=2*(ticket_.frame->ui->glyphAttempts-ticket_.frame->ui->sentinels)){clean_=false;return;}copiesStarted_=true;}
 std::optional<NativeTitleProgressiveReceipt> completed(uint64_t tick,uint32_t source,uint32_t dest,uint32_t width,uint32_t height,bool queueSucceeded)noexcept{if(!clean_||!owned_||!copiesStarted_||!queueSucceeded||!tick||source!=80||dest!=0||width!=640||height!=480){clean_=false;return {};}clean_=false;return NativeTitleProgressiveReceipt{tick,epoch_,issue_,source,dest,width,height,ticket_.key,ticket_.frame};}
};
// Host key is actual successful progressive snapshot queue tick, not latest EE
// outer ID. Duplicate tick (title or non-title) tombstones that tick; old
// source receipt never matches a foreign snapshot. Bounded history, no waits.
class NativeTitleProgressiveMailbox {
 struct Slot {uint64_t tick{};bool ambiguous{};std::optional<NativeTitleProgressiveReceipt> title;};mutable std::mutex mutex_;std::array<Slot,16> slots_{};uint64_t maxTick_{};
public:
 void queued(uint64_t tick,std::optional<NativeTitleProgressiveReceipt> title)noexcept{std::lock_guard l(mutex_);if(!tick||(maxTick_&&tick<=maxTick_&&maxTick_-tick>=16))return;maxTick_=std::max(maxTick_,tick);auto& slot=slots_[tick%slots_.size()];if(slot.tick==tick){slot.ambiguous=true;slot.title.reset();return;}if(slot.tick>tick)return;slot={tick,false,{}};if(title&&title->tick==tick&&title->sourceFbp==80&&title->destFbp==0&&title->width==640&&title->height==480&&title->frame&&title->key&&title->frame->ui->frameId==title->key.outer)slot.title=std::move(title);}
 std::optional<NativeTitleProgressiveReceipt> resolve(uint64_t tick,bool progressive,bool uploadSucceeded,uint32_t width,uint32_t height)const noexcept{std::lock_guard l(mutex_);if(!progressive||!uploadSucceeded||!tick||width!=640||height!=480)return {};const auto& s=slots_[tick%slots_.size()];if(s.tick!=tick||s.ambiguous)return {};return s.title;}
};
} // namespace drakengard
