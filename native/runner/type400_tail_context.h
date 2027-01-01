#pragma once
// Focused original type400 tail capture; no changes to guest state or timing
// other than diagnostic logging. One actual selected copied queue only.
#include <cstdint>
#include <cstdlib>
namespace drakengard {
inline constexpr bool type400TailResource(uint64_t resource) noexcept {return resource==1||resource==0x5a405189a91b671dull;}
inline bool type400TailEnabled() noexcept {static const bool e=[] {const char* p=std::getenv("DRAKENGARD_VU1_LIVENESS_DIRECT400_TAIL");return p&&p[0]=='1'&&!p[1];}();return e;}
struct Type400TailContext {
    uint64_t frame{},generation{},queue{},resource{},bank{};
    uint32_t ordinal=0xffffffffu,cluster=0xffffffffu,descriptor=0xffffffffu,pass=0xffffffffu,lod=0xffffffffu,command=0xffffffffu,entry=0xffffffffu,stripCount{};
    bool known{},arm{};
    bool target()const noexcept{return known&&frame&&generation&&queue&&type400TailResource(resource)&&cluster==53&&descriptor==207&&pass==0&&lod==0&&bank==0xdff4ff522ac7bcd1ull&&entry==0x1000u;}
};
inline thread_local Type400TailContext type400TailContext;
inline bool type400TailArm() noexcept {return type400TailContext.target()&&type400TailContext.arm&&type400TailContext.stripCount==668;}
} // namespace drakengard
