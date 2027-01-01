#pragma once
// Private source-exact CDraTaskVSync transaction completion for PAL RU.
// This header alone NEVER authorizes a graphics omission. The source providers
// must close the entire six-range producer ledger before issue(), and a real
// GL completion fence must signal the same immutable field publication.
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <span>
#include <memory>
#include <optional>
#include <utility>

namespace drakengard {
struct NativeDisplayRange {
    uint16_t first,last,sourceField,activeField;
    uint32_t buildPc,submitPc;
};
// 1271d4 -> 2a7634 source authored order, 127428 active copy, then 127070
// dispatch order. Last source slot includes its structural endpoint. Legacy
// packet contents are not consumed by this native contract.
inline constexpr std::array<NativeDisplayRange,6> nativeDisplayRanges{{
    {0,2,0x184,0x16c,0x1271f8,0x1270b8},
    {3,6,0x18c,0x174,0x12720c,0x1270d4},
    {7,9,0x188,0x170,0x127220,0x1270e0},
    {10,11,0x194,0x17c,0x1273e0,0x12710c},
    {12,12,0x190,0x178,0x1273f4,0x127140}, // stage3 shares 127140 submit through 127118 branch
    {13,163,0x198,0x180,0x127408,0x127140}
}};
struct NativeDisplayKey {
    uint64_t generation{},frame{};
    uint32_t root{},object{};
    bool operator==(const NativeDisplayKey&)const=default;
    explicit operator bool()const noexcept {
        return generation&&frame&&root>=0x10000u&&!(root&15u)&&root<=0x2000000u-164u*16u&&
               object>=0x10000u&&!(object&3u)&&object<=0x2000000u-0x1a0u;
    }
};
// Receipt issued only by an exact source-domain ledger, whose complete ordered
// producer set matches the range. Nonzero ledger identity must bind immutable
// source records, including proven empty ranges, rather than a packet digest.
struct NativeDisplayRangeReceipt {
    NativeDisplayKey owner;
    uint32_t sourceRoot{};
    uint16_t first{},last{};
    uint32_t expected{},owned{},legacy{},unclassified{};
    uint64_t ledgerIdentity{};
    bool sourceClosed{},emptyProven{};
};
struct NativeDisplayObjectSnapshot {
    uint32_t object{},root{},stage{},done{};
    std::array<uint32_t,6> sourceRoots{},activeRoots{};
};
// Read source object fields written by 1271d4/127428, not any transport register
// or packet. Run on original EE owner at issue and again at callback completion.
inline std::optional<NativeDisplayObjectSnapshot> readNativeDisplayObjectSnapshot(
        std::span<const uint8_t> ram,uint32_t object)noexcept {
    if(ram.size()!=0x2000000u||object<0x10000u||(object&3u)||object>ram.size()-0x1a0u)return {};
    auto read=[&](uint32_t a){uint32_t value{};std::memcpy(&value,ram.data()+a,4);return value;};
    // Exact class vtable ptr as assigned by 126f4c; no different display class.
    if(read(object+0x120u)!=0x53e148u)return {};
    NativeDisplayObjectSnapshot out{object,read(0x4f9250u),read(object+0x19cu),read(object+0x124u)};
    for(size_t i=0;i<nativeDisplayRanges.size();++i){out.sourceRoots[i]=read(object+nativeDisplayRanges[i].sourceField);out.activeRoots[i]=read(object+nativeDisplayRanges[i].activeField);}
    return out;
}
// Return only the two actual source completion stores, to be applied on the
// original EE owning thread in exactly this order, independent of graphics.
struct NativeDisplayCompletionStores {
    uint32_t object{};
    static constexpr uint32_t stageOffset=0x19cu,doneOffset=0x124u;
    static constexpr uint32_t stageValue=8u,doneValue=1u;
};
enum class NativeDisplayTerminal:uint8_t { Pending, Complete, Failed };
enum class NativeDisplayWaitState:uint8_t { Foreign, Pending, Complete, Failed };
template<class Publication> class NativeDisplayTicket final {
    NativeDisplayKey key_;
    std::shared_ptr<const Publication> publication_;
    std::array<NativeDisplayRangeReceipt,6> ranges_;
    std::atomic<NativeDisplayTerminal> terminal_{NativeDisplayTerminal::Pending};
    bool committed_{}; // single original EE owner only
    NativeDisplayTicket(NativeDisplayKey k,std::shared_ptr<const Publication> p,
        std::array<NativeDisplayRangeReceipt,6> r):key_(k),publication_(std::move(p)),ranges_(std::move(r)){}
    static bool matchesActive(const NativeDisplayKey& k,const NativeDisplayObjectSnapshot& s)noexcept {
        if(!k||s.object!=k.object||s.stage!=0||s.done!=0)return false;
        for(size_t i=0;i<nativeDisplayRanges.size();++i){const auto r=k.root+uint32_t(nativeDisplayRanges[i].first)*16u;
            if(s.activeRoots[i]!=r)return false;}
        return true;
    }
public:
    static std::shared_ptr<NativeDisplayTicket> issue(const NativeDisplayKey& k,
         std::shared_ptr<const Publication> p,const NativeDisplayObjectSnapshot& s,
         const std::array<NativeDisplayRangeReceipt,6>& source) {
        if(!p||p->frameId!=k.frame||!p->coherent()||s.root!=k.root||!matchesActive(k,s))return {};
        for(size_t i=0;i<source.size();++i){const auto& proof=source[i];const auto& spec=nativeDisplayRanges[i];
            if(proof.owner!=k||proof.first!=spec.first||proof.last!=spec.last||proof.sourceRoot!=s.sourceRoots[i]||s.sourceRoots[i]!=s.activeRoots[i]||
               !proof.sourceClosed||!proof.ledgerIdentity||proof.legacy||proof.unclassified||proof.expected!=proof.owned||
               (proof.expected==0)!=proof.emptyProven)return {};
            for(size_t j=0;j<i;++j)if(source[j].ledgerIdentity==proof.ledgerIdentity)return {};
        }
        return std::shared_ptr<NativeDisplayTicket>(new NativeDisplayTicket(k,std::move(p),source));
    }
    const NativeDisplayKey& key()const noexcept{return key_;}
    const std::shared_ptr<const Publication>& publication()const noexcept{return publication_;}
    // GL command issuer supplies the terminal result of the exact full
    // transaction fence, not a title/water/swapchain readiness receipt.
    bool signal(const NativeDisplayKey& k,const Publication* p,NativeDisplayTerminal result)noexcept {
        if(k!=key_||p!=publication_.get()||result==NativeDisplayTerminal::Pending)return false;
        auto expected=NativeDisplayTerminal::Pending;
        return terminal_.compare_exchange_strong(expected,result,std::memory_order_release,std::memory_order_relaxed);
    }
    NativeDisplayTerminal terminal()const noexcept{return terminal_.load(std::memory_order_acquire);}
    // Atomic source-owner application (no guest callback/IRQ/old DMA writes
    // can race the owned frame). The caller must apply both stores immediately
    // after receiving them. The 27f288 switch may already have selected the next root; active roots bind the previous submitted ticket. On stale active source state, no fake completion.
    std::optional<NativeDisplayCompletionStores> complete(const NativeDisplayKey& k,const NativeDisplayObjectSnapshot& s)noexcept {
        if(k!=key_||committed_||terminal()!=NativeDisplayTerminal::Complete||!matchesActive(k,s))return {};
        committed_=true;return NativeDisplayCompletionStores{k.object};
    }
    NativeDisplayWaitState probe(const NativeDisplayKey& prior)const noexcept { if(prior!=key_)return NativeDisplayWaitState::Foreign; switch(terminal()){case NativeDisplayTerminal::Pending:return NativeDisplayWaitState::Pending;case NativeDisplayTerminal::Complete:return NativeDisplayWaitState::Complete;case NativeDisplayTerminal::Failed:return NativeDisplayWaitState::Failed;}return NativeDisplayWaitState::Foreign; }
    // 2ffc78 blocking source result; pending means scheduler must yield. An
    // exact no-work owner is still a valid ticket; failure never looks idle.
    std::optional<int32_t> wait(const NativeDisplayKey& prior)const noexcept {
        if(prior!=key_)return {};
        switch(terminal()) {case NativeDisplayTerminal::Pending:return {};case NativeDisplayTerminal::Failed:return -1;
            case NativeDisplayTerminal::Complete:return 0;}
        return {};
    }
};
}



