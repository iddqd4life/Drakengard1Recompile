#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <tuple>
#include <vector>
namespace drakengard {
// Private proposal: semantic event ordering only. No GIF/DMA/GS packets.
enum class NativeHudOtKind : uint8_t { Sprite, Glyph, EnemyBar, HealthSolid, Gradient, Blur, Particle };
struct NativeHudOtEvent { NativeHudOtKind kind{};uint32_t ordinal{};bool operator==(const NativeHudOtEvent&)const=default; };
struct NativeHudOtItem { NativeHudOtEvent event;uint16_t slot{};uint32_t commit{},within{}; };
struct NativeHudOtPlan { uint64_t frameId{};std::vector<NativeHudOtItem> items; };
struct NativeHudOtSeal { uint32_t pc{},producer{};uint8_t slotAddressReg{};int fixedSlot{-1};int16_t addressOffset{}; };
inline constexpr std::array<NativeHudOtSeal,16> NativeHudOtSeals{{
 {0x2b16bc,0x2b0ce8,6,143},{0x2b7968,0x2b7220,6,154},
 {0x2bb8cc,0x2bab40,6,154},{0x2bd1c4,0x2bbb18,6,154},
 {0x2be9f4,0x2bdec0,6,154},{0x2b9c2c,0x2b95dc,6,153},
 {0x260dec,0x260cc4,4,-1},{0x2bfdf0,0x2bf9c8,4,-1},
 {0x2bfe8c,0x2bf9c8,4,-1},{0x2bff48,0x2bf9c8,6,163},
 {0x269ccc,0x269898,9,152},
 {0x2b6ca0,0x2b60bc,2,154,-0x30},{0x166d90,0x166530,3,-1,-0x298},{0x1cd96c,0x1cbb94,2,143,-0x5c},
 {0x214984,0x2140a0,2,153,-0x34},{0x212fc0,0x212c5c,2,153,-0x34}
}};
inline std::optional<uint16_t> nativeHudOtSlot(uint32_t address) noexcept {
 constexpr uint32_t first=0x4f9258u,last=0x4f94ecu;
 if(address<first||address>last||(address-first)%4)return {};
 return uint16_t((address-first)/4);
}
inline std::optional<uint16_t> nativeHudOtValidateSeal(uint32_t producer,uint32_t pc,const std::array<uint32_t,32>& regs) noexcept {
 for(const auto& seal:NativeHudOtSeals)if(seal.pc==pc&&seal.producer==producer){const int64_t address=int64_t(regs[seal.slotAddressReg])+seal.addressOffset;auto s=address>=0&&address<=UINT32_MAX?nativeHudOtSlot(uint32_t(address)):std::nullopt;if(s&&(seal.fixedSlot<0||*s==seal.fixedSlot))return s;return {};}
 return {};
}
enum class NativeHudOtReject : uint32_t { None, Frame, Enter, RecordNoGroup, RecordLimit, SealGroup, SealSlot, BlurConflict, LeaveGroup, LeavePending, EndUnmatched, EndStack, EndCount, ExpectedLimit, BadOrdinal, Duplicate, Missing, GuestEntry, GuestReturn, GradientConflict, GradientCount };
struct NativeHudOtDiagnostic { NativeHudOtReject reason{};uint32_t producer{},pc{},caller{},ordinal{},kind{},address{},pending{},stackDepth{},collected{},committed{}; };
struct NativeHudOtGuestProducer {uint32_t entry{},leave{},frameSize{};};
inline constexpr std::array<NativeHudOtGuestProducer,14> NativeHudOtGuestProducers{{
 {0x2b0ce8u,0x2b17b0u,0xf0u},
 {0x2b7220u,0x2b7a50u,0x90u},
 {0x2bab40u,0x2bb9c0u,0xb0u},
 {0x2bbb18u,0x2bd2bcu,0xc0u},
 {0x2bdec0u,0x2beae8u,0xb0u},
 {0x2b95dcu,0x2b9d20u,0x90u},
 {0x260cc4u,0x260ef8u,0x30u},
 {0x2bf9c8u,0x2c0170u,0x100u},
 {0x269898u,0x269d94u,0x0u},
 {0x2b60bcu,0x2b6cd8u,0xd0u},{0x166530u,0x166dd0u,0x180u},{0x1cbb94u,0x1cd9a4u,0x170u},
 {0x2140a0u,0x214c00u,0x120u},{0x212c5cu,0x212ff4u,0xd0u},
}};
inline const NativeHudOtGuestProducer* nativeHudOtGuestProducer(uint32_t entry)noexcept{for(const auto& p:NativeHudOtGuestProducers)if(p.entry==entry)return &p;return nullptr;}
class NativeHudOtCollector {
 struct Group {uint32_t producer{};std::vector<NativeHudOtEvent> pending;uint32_t entrySp{},entryRa{};bool guest{},minimapDirect{};uint8_t minimapPhase{};};
 uint64_t active_{};bool failed_{};std::vector<Group> stack_;std::vector<NativeHudOtItem> items_;std::array<uint32_t,166> sequences_{};
 static constexpr size_t Limit=32768;
 NativeHudOtDiagnostic diagnostic_{};
 bool reject(NativeHudOtReject reason,uint32_t producer=0,uint32_t pc=0,uint32_t caller=0,uint32_t ordinal=0,uint32_t kind=0,uint32_t address=0) noexcept {
  failed_=true;if(diagnostic_.reason==NativeHudOtReject::None)diagnostic_={reason,producer,pc,caller,ordinal,kind,address,uint32_t(stack_.empty()?0:stack_.back().pending.size()),uint32_t(stack_.size()),uint32_t(count_),uint32_t(items_.size())};return false;
 }
 bool validEvent(NativeHudOtEvent e)const noexcept {return unsigned(e.kind)<=unsigned(NativeHudOtKind::Particle);}
 size_t count_{};uint32_t gradientSeals_{};bool nativeGradient_{};
 bool sealSlot(uint16_t slot){if(stack_.empty()||slot>=sequences_.size())return reject(NativeHudOtReject::SealSlot,stack_.empty()?0:stack_.back().producer,0,0,0,0,slot);auto& g=stack_.back();if(g.pending.empty())return true;if(slot==152)return reject(NativeHudOtReject::GradientConflict,g.producer,0,0,0,0,slot);const uint32_t seq=sequences_[slot]++;uint32_t intra=0;for(auto e:g.pending)items_.push_back({e,slot,seq,intra++});g.pending.clear();return true;}
public:
 NativeHudOtDiagnostic diagnostic()const noexcept{return diagnostic_;}
 uint32_t activeProducer()const noexcept{return active_&&!failed_&&!stack_.empty()&&stack_.back().guest?stack_.back().producer:0u;}
 bool nativeMinimapActive()const noexcept{return active_&&!failed_&&!stack_.empty()&&stack_.back().minimapDirect;}
 bool beginNativeMinimap(uint64_t frame,uint32_t sp){if(frame!=active_||stack_.empty()||stack_.back().producer!=0x2b7220u||!stack_.back().guest||stack_.back().entryRa!=0x1415f8u||uint64_t(sp)+0x90u!=stack_.back().entrySp||stack_.back().minimapDirect||!stack_.back().pending.empty())return reject(NativeHudOtReject::Enter,0x2b7220u,0x2b72d0u);
  stack_.back().minimapDirect=true;stack_.back().minimapPhase=0;return true;}
 bool sealNativeMinimap(uint64_t frame,uint32_t sp){if(frame!=active_||!nativeMinimapActive()||uint64_t(sp)+0x90u!=stack_.back().entrySp||!stack_.back().minimapPhase||stack_.back().pending.empty())return reject(NativeHudOtReject::SealGroup,0x2b7220u,0x2b7914u);stack_.back().minimapDirect=false;return sealSlot(154);}
 bool begin(uint64_t frame){if(!frame||active_)return false;active_=frame;failed_=false;diagnostic_={};stack_.clear();items_.clear();sequences_={};count_=0;gradientSeals_=0;nativeGradient_=false;return true;}
 bool enter(uint64_t frame,uint32_t producer){if(frame!=active_||!frame||stack_.size()>=16)return reject(NativeHudOtReject::Enter,producer);stack_.push_back({producer,{}});return true;}
 // Genuine guest lifetime: translated dispatchGuestBranch may return false
 // and resume at a label in another C++ invocation. Only exact prologue/return
 // hooks open/close this transaction, never a C++ stack scope.
 bool enterGuest(uint64_t frame,uint32_t producer,uint32_t sp,uint32_t ra){
  const auto* p=nativeHudOtGuestProducer(producer);if(frame!=active_||!frame||!p||stack_.size()>=16||sp<0x10000u+p->frameSize||sp>=0x2000000u||(sp&15u)||!ra||(ra&3u))return reject(NativeHudOtReject::GuestEntry,producer,producer,ra,0,0,sp);
  if(!stack_.empty()&&stack_.back().guest){const auto& parent=stack_.back();const auto* pp=nativeHudOtGuestProducer(parent.producer);if(!pp||sp>parent.entrySp-pp->frameSize)return reject(NativeHudOtReject::GuestEntry,producer,producer,ra,0,0,sp);}
  // 212c5c is the nested original source called by 2140a0 at 214bc8.
  if(producer==0x212c5cu&&(ra!=0x214bd0u||stack_.empty()||stack_.back().producer!=0x2140a0u||!stack_.back().pending.empty()))return reject(NativeHudOtReject::GuestEntry,producer,producer,ra,0,0,sp);
  stack_.push_back({producer,{},sp,ra,true});return true;
 }
 bool leaveGuest(uint64_t frame,uint32_t producer,uint32_t pc,uint32_t sp,uint32_t ra){
  const auto* p=nativeHudOtGuestProducer(producer);if(frame!=active_||!frame||!p||pc!=p->leave||stack_.empty()||!stack_.back().guest||stack_.back().producer!=producer||stack_.back().entryRa!=ra||uint64_t(sp)+p->frameSize!=stack_.back().entrySp)return reject(NativeHudOtReject::GuestReturn,producer,pc,ra,0,0,sp);
  return leave(frame,producer);
 }
 bool record(uint64_t frame,NativeHudOtEvent e,uint32_t pc=0,uint32_t caller=0){if(frame!=active_||!frame||stack_.empty())return reject(NativeHudOtReject::RecordNoGroup,0,pc,caller,e.ordinal,unsigned(e.kind));if(!validEvent(e)||count_>=Limit)return reject(NativeHudOtReject::RecordLimit,stack_.back().producer,pc,caller,e.ordinal,unsigned(e.kind));const auto producer=stack_.back().producer;
  // 2140a0 owns exactly the three potential source sprite calls at 214838;
  // 212c5c owns one at 212ea4. 2a9e8c may cull before leaf 2a9754, so
  // count the actual leaf (0..3 or 0..1), never fabricate a skipped sprite.
  if((producer==0x2140a0u||producer==0x212c5cu)&&(e.kind!=NativeHudOtKind::Sprite||pc!=0x2a9754u||caller!=(producer==0x2140a0u?0x214840u:0x212eacu)||stack_.back().pending.size()>=(producer==0x2140a0u?3u:1u)))return reject(NativeHudOtReject::RecordNoGroup,producer,pc,caller,e.ordinal,unsigned(e.kind));
  if(nativeMinimapActive()){
   uint8_t phase=0;
   if(e.kind==NativeHudOtKind::Sprite&&pc==0x2c04c8u){if(caller==0x2b7488u)phase=1;else if(caller==0x2b78bcu)phase=5;}
   if(e.kind==NativeHudOtKind::Sprite&&pc==0x2a931cu){if(caller==0x2b7598u)phase=2;else if(caller==0x2b76bcu)phase=3;else if(caller==0x2b77c0u)phase=4;else if(caller==0x2b7914u)phase=6;}
   auto& g=stack_.back();if(!phase||(!g.minimapPhase&&phase!=1)||phase<g.minimapPhase||(phase==g.minimapPhase&&(phase==1||phase>=5)))return reject(NativeHudOtReject::RecordNoGroup,producer,pc,caller,e.ordinal,unsigned(e.kind));g.minimapPhase=phase;
  }
  stack_.back().pending.push_back(e);++count_;return true;}
 bool seal(uint64_t frame,uint32_t producer,uint32_t pc,const std::array<uint32_t,32>& regs){if(frame!=active_||!frame||stack_.empty()||stack_.back().producer!=producer)return reject(NativeHudOtReject::SealGroup,producer,pc,regs[31]);auto slot=nativeHudOtValidateSeal(producer,pc,regs);uint32_t address=0;for(auto& x:NativeHudOtSeals)if(x.pc==pc&&x.producer==producer){address=uint32_t(int64_t(regs[x.slotAddressReg])+x.addressOffset);break;}return slot?sealSlot(*slot):reject(NativeHudOtReject::SealSlot,producer,pc,regs[31],0,0,address);}
 // Original fn269608 executes a 10x4 loop, calling leaf269898 and sealing
 // one strip in slot152 each time. The native gradient pass represents all 40
 // strips; retain one semantic event and validate every original seal, rather
 // than inventing 40 independent native gradient passes or ignoring duplicates.
 bool gradientSeal(uint64_t frame,const std::array<uint32_t,32>& regs){
  constexpr uint32_t producer=0x269898u,pc=0x269cccu;const auto slot=nativeHudOtValidateSeal(producer,pc,regs);
  if(frame!=active_||!frame||stack_.empty()||stack_.back().producer!=producer||!stack_.back().guest||!stack_.back().pending.empty()||!slot||*slot!=152||gradientSeals_>=40||sequences_[152]!=gradientSeals_)return reject(NativeHudOtReject::GradientConflict,producer,pc,regs[31],gradientSeals_,unsigned(NativeHudOtKind::Gradient),regs[9]);
  if(!gradientSeals_){if(count_>=Limit)return reject(NativeHudOtReject::RecordLimit,producer,pc,regs[31]);items_.push_back({{NativeHudOtKind::Gradient,0},152,sequences_[152],0});++count_;}
  ++gradientSeals_;++sequences_[152];return true;
 }
 // The native producer replaces all original 40 physical submissions.
 bool appendNativeGradient(uint64_t frame,uint32_t pc,uint32_t caller){
  if(frame!=active_||!frame||pc!=0x269608u||caller!=0x19ffe4u||!stack_.empty()||nativeGradient_||gradientSeals_||sequences_[152]||count_>=Limit)return reject(NativeHudOtReject::GradientConflict,pc,pc,caller);
  items_.push_back({{NativeHudOtKind::Gradient,0},152,sequences_[152]++,0});++count_;nativeGradient_=true;return true;
 }
 // The source CSpEffectParticle directly commits into slot143 at 21D3CC.
 bool appendParticle(uint64_t frame,uint32_t ordinal,uint32_t pc){
  if(frame!=active_||!frame||pc!=0x21d3ccu||count_>=Limit)return reject(NativeHudOtReject::SealSlot,pc,pc,0,ordinal,unsigned(NativeHudOtKind::Particle),143);
  items_.push_back({{NativeHudOtKind::Particle,ordinal},143,sequences_[143]++,0});++count_;return true;
 }
 // The complete typed source cut owns original slot143 without generating
 // the old physical seal; exactly one admitted sprite from fn1CBB94.
 bool sealNativeAerial(uint64_t frame,uint32_t pc){if(frame!=active_||pc!=0x1cbe40u||stack_.empty()||stack_.back().producer!=0x1cbb94u||!stack_.back().guest||stack_.back().pending.size()!=1||stack_.back().pending[0].kind!=NativeHudOtKind::Sprite)return reject(NativeHudOtReject::SealGroup,0x1cbb94u,pc);return sealSlot(143);}
 // Blur collector already validates exact semantic wrapper+seal and slot151; call only from its matched successful seal, never an arbitrary caller.
 bool sealVerifiedBlur(uint64_t frame,uint32_t producer){if(frame!=active_||stack_.empty()||stack_.back().producer!=producer||stack_.back().pending.size()!=1||stack_.back().pending[0].kind!=NativeHudOtKind::Blur)return reject(NativeHudOtReject::BlurConflict,producer);return sealSlot(151);}
 // Blur's unique verified slot151 is emitted only after its existing collector
 // publishes enabled=true. Reject competing slot151 rather than guess order.
 bool appendUniqueBlur(uint64_t frame){if(frame!=active_||!frame||!stack_.empty()||sequences_[151]||count_>=Limit)return reject(NativeHudOtReject::BlurConflict);items_.push_back({{NativeHudOtKind::Blur,0},151,sequences_[151]++,0});++count_;return true;}
 bool leave(uint64_t frame,uint32_t producer){if(frame!=active_||!frame||stack_.empty()||stack_.back().producer!=producer)return reject(NativeHudOtReject::LeaveGroup,producer);if(stack_.back().minimapDirect)return reject(NativeHudOtReject::LeavePending,producer,0x2b7914u);if(!stack_.back().pending.empty()){const auto e=stack_.back().pending.front();return reject(NativeHudOtReject::LeavePending,producer,0,0,e.ordinal,unsigned(e.kind));}stack_.pop_back();return true;}
 std::optional<NativeHudOtPlan> end(uint64_t frame,bool matched,const std::array<uint32_t,6>& expected,uint32_t particleCount=0){
  if(!frame||frame!=active_){reject(NativeHudOtReject::Frame);return {};}active_=0;if(failed_)return {};if(!matched){reject(NativeHudOtReject::EndUnmatched);return {};}if(!stack_.empty()){reject(NativeHudOtReject::EndStack,stack_.back().producer);return {};}if(items_.size()!=count_){reject(NativeHudOtReject::EndCount);return {};}if(expected[4]>1||(nativeGradient_?(expected[4]!=1||gradientSeals_!=0||sequences_[152]!=1):(gradientSeals_!=expected[4]*40u||sequences_[152]!=gradientSeals_))){reject(NativeHudOtReject::GradientCount,0x269898u,0x269cccu,0,gradientSeals_,unsigned(NativeHudOtKind::Gradient),expected[4]*40u);return {};}
  std::array<std::vector<bool>,7> seen;for(size_t i=0;i<seen.size();++i){const auto n=i<expected.size()?expected[i]:particleCount;if(n>Limit){reject(NativeHudOtReject::ExpectedLimit,0,0,0,n,uint32_t(i));return {};}seen[i].resize(n);}
  for(const auto& item:items_){const auto k=unsigned(item.event.kind);if(k>=seen.size()||item.event.ordinal>=seen[k].size()){reject(NativeHudOtReject::BadOrdinal,0,0,0,item.event.ordinal,k,item.slot);return {};}if(seen[k][item.event.ordinal]){reject(NativeHudOtReject::Duplicate,0,0,0,item.event.ordinal,k,item.slot);return {};}seen[k][item.event.ordinal]=true;}
  for(size_t k=0;k<seen.size();++k){const auto& row=seen[k];auto it=std::find(row.begin(),row.end(),false);if(it!=row.end()){reject(NativeHudOtReject::Missing,0,0,0,uint32_t(it-row.begin()),uint32_t(k));return {};}}
  std::sort(items_.begin(),items_.end(),[](const auto& a,const auto& b){return std::tie(a.slot,a.commit,a.within)<std::tie(b.slot,b.commit,b.within);});
  return NativeHudOtPlan{frame,std::move(items_)};
 }
};
}