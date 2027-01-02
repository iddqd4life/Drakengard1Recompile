#pragma once
// Full native completion is admitted ONLY for the first authored startup
// no-draw display. No guest IRQ, intermediate stage or old range submission.
#include "native_boot_env_mailbox.h"
#include "native_display_transaction_completion.h"
#include <atomic>
#include <cstring>
namespace drakengard {
inline bool nativeBootStartupFullFlag()noexcept{static const bool on=[](){const auto* v=std::getenv("DRAKENGARD_NATIVE_BOOT_FULL_STARTUP_CUT");return v&&v[0]=='1'&&!v[1];}();return on;}
inline bool nativeBootStartupIdentity(const NativeBootEnvCommand& c)noexcept{return c&&c.key.serial==1u&&c.key.generation==1u&&c.key.outerFrame==1u&&c.phase==0u&&c.drawableScope==NativeBootTextScope::Default;}
struct NativeBootStartupClaimProof {bool enabled{},initialNoDrawable{},sourceExact{},physicalExact{},startupNoLoading{},gsIdle{},extraTransportIdle{};};
inline bool nativeBootStartupAdmit(const NativeBootEnvCommand& c,const NativeBootStartupClaimProof& p)noexcept{return nativeBootStartupIdentity(c)&&p.enabled&&p.initialNoDrawable&&p.sourceExact&&p.physicalExact&&p.startupNoLoading&&p.gsIdle&&p.extraTransportIdle;}
// Mode1 2FFC78 additionally samples GIF_STAT bits10..11. Run939 exact
// initial source had DSTAT 0x24 (historical completed GIF2 and SIF5), no
// channel/memory/handler work or unmasked assertion. Admit only that exact
// historical value or zero, never arbitrary masked bits. Prior latch must
// remain bit-for-bit unchanged through terminal; no ack or write is added.
inline bool nativeBootStartupExtraIdle(uint32_t dstat,uint32_t gifStat)noexcept{return (dstat==0u||dstat==0x24u)&&!(gifStat&0xc00u);}
inline bool nativeBootStartupSameDstat(uint32_t claimed,uint32_t terminal,uint32_t gifStat)noexcept{return claimed==terminal&&nativeBootStartupExtraIdle(terminal,gifStat);}
struct NativeBootStartupTerminalProof{bool claimed{},returned{},rotated{},sourceEnd{},physicalSame{},noDrawable{},gsIdle{},transportIdle{};};
inline bool nativeBootStartupExactActive(const NativeBootEnvCommand& c,const NativeDisplayObjectSnapshot& s,uint32_t builderRoot,uint32_t stage,uint32_t done)noexcept{
 if(!nativeBootStartupIdentity(c)||builderRoot<0x10000u||(builderRoot&15u)||builderRoot>0x2000000u-0x230000u||c.key.root>0x2000000u-0x230000u||(builderRoot<c.key.root?c.key.root-builderRoot:builderRoot-c.key.root)<0x230000u||s.root!=builderRoot||s.object!=c.key.object||s.stage!=stage||s.done!=done)return false;
 for(size_t i=0;i<nativeDisplayRanges.size();++i){const auto r=c.key.root+16u*nativeDisplayRanges[i].first;if(s.sourceRoots[i]!=r||s.activeRoots[i]!=r)return false;}return true;
}
inline std::optional<NativeDisplayCompletionStores> nativeBootStartupTerminalStores(const NativeBootEnvCommand& c,const NativeDisplayObjectSnapshot& s,uint32_t builderRoot,const NativeBootEnvTerminal& terminal,const NativeBootStartupTerminalProof& p)noexcept{
 if(!p.claimed||!p.returned||!p.rotated||!p.sourceEnd||!p.physicalSame||!p.noDrawable||!p.gsIdle||!p.transportIdle||terminal.status!=NativeBootEnvRasterStatus::Ready||!terminal.targetEpoch||!nativeBootStartupExactActive(c,s,builderRoot,0u,0u))return {};return NativeDisplayCompletionStores{c.key.object};
}
// Apply the original 127168/12716C TERMINAL values on the original EE owner,
// with no invocation or runtime Store32 (which can drain DMAC callbacks).
// Both stores are ordinary aligned EE RAM source fields; caller validates
// source/fence/IRQ/owner and retires the exact GPU receipt before calling.
inline bool nativeBootStartupApplyTerminal(std::span<uint8_t> ram,const NativeBootEnvCommand& c,uint32_t builderRoot,const NativeDisplayCompletionStores& stores)noexcept{
 const auto prior=readNativeDisplayObjectSnapshot(ram,stores.object);if(stores.object!=c.key.object||!prior||!nativeBootStartupExactActive(c,*prior,builderRoot,0u,0u))return false;
 const uint32_t stage=NativeDisplayCompletionStores::stageValue,done=NativeDisplayCompletionStores::doneValue;
 std::memcpy(ram.data()+stores.object+NativeDisplayCompletionStores::stageOffset,&stage,sizeof stage);
 std::atomic_signal_fence(std::memory_order_seq_cst);
 std::memcpy(ram.data()+stores.object+NativeDisplayCompletionStores::doneOffset,&done,sizeof done);
 const auto after=readNativeDisplayObjectSnapshot(ram,stores.object);return after&&nativeBootStartupExactActive(c,*after,builderRoot,stage,done);
}
}
