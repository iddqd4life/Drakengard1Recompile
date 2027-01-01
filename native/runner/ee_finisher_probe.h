#pragma once
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <cstdio>
#include <chrono>

namespace drakengard {

inline const char* eeFinisherTracePath() {
    static const char* path = std::getenv("DRAKENGARD_EE_FINISHER_TRACE");
    return path && *path ? path : nullptr;
}

// PAL Caim's ranged finishing move allocates a collision object separate from
// both sword blades. These observations run on the original EE thread.
class EeFinisherProbe {
    static constexpr uint32_t caim = 0x3b05f0, pool = 0x3fc100, first = pool + 0x60;
    struct Birth { uint32_t id{}, generation{}, code{}, type{}; };
    struct Dispatch { Birth birth; uint32_t sp{}, slots{}; };
    std::array<Birth,64> slots{};
    Dispatch pending{};
    uint32_t generation{}, serial{}, total{};

    static bool valid(uint32_t address, uint32_t size) {
        return address <= 0x2000000 && size <= 0x2000000 - address;
    }
    template<class T> static T get(const uint8_t* ram, uint32_t address) {
        T value{};
        if (ram && valid(address,sizeof(T))) std::memcpy(&value,ram+address,sizeof(value));
        return value;
    }
    static bool member(uint32_t p) {
        return p >= first && p < first + 64 * 0x1b0 && (p - first) % 0x1b0 == 0;
    }
    static bool field(const uint8_t* ram) {
        return get<uint32_t>(ram,caim+0x90)==0x540dc0 && get<uint32_t>(ram,0x4fbd30)==4 &&
               get<uint32_t>(ram,0x3b4f34)==0 && get<uint32_t>(ram,0x3b4f44)==2 &&
               !(get<uint32_t>(ram,0x48a42c)|get<uint32_t>(ram,0x48a430)|get<uint32_t>(ram,0x48a434));
    }
    static bool live(const uint8_t* ram, uint32_t p, uint32_t type) {
        if (!member(p) || get<uint32_t>(ram,p)!=pool+0x28 || get<uint32_t>(ram,p+0xa0)!=pool ||
            get<uint32_t>(ram,p+0x90)!=0x5414d8 || !(get<uint16_t>(ram,p+0x20)&2) ||
            get<uint16_t>(ram,p+0x24)!=type) return false;
        const auto prev=get<uint32_t>(ram,p+4), next=get<uint32_t>(ram,p+8);
        // The active list has separate embedded head and tail nodes.
        return (prev==pool+0x28 || member(prev)) && (next==pool+0x38 || member(next)) &&
               get<uint32_t>(ram,prev+8)==p && get<uint32_t>(ram,next+4)==p;
    }
    void event(const char* path, const char* kind, const Birth& b, uint32_t point, uint32_t p,
               uint32_t target=0, uint64_t collision=0) {
        if (total >= 256) return;
        ++total;
        std::ofstream f(path,std::ios::app);
        if (f) f<<"{\"event\":\""<<kind<<"\",\"point\":"<<point<<",\"dispatch\":"<<b.id
                <<",\"generation\":"<<b.generation<<",\"move_code\":"<<b.code<<",\"type\":"<<b.type
                <<",\"source\":"<<p<<",\"target\":"<<target<<",\"collision\":"<<collision<<"}\n";
    }
public:
    void primary(const uint8_t* ram, uint32_t actor) {
        if (actor!=caim || !field(ram)) return;
        ++generation;
        pending={};
        slots={};
    }
    void begin(const uint8_t* ram, uint32_t ra, uint32_t sp, uint32_t a3, uint32_t code, uint32_t mode,
               const char* path) {
        pending={};
        if (total>=256 || !generation || ra!=0x17ce88 || a3!=caim+0x30 || mode || !code || code>255 ||
            !field(ram) || get<uint32_t>(ram,caim+0x6d8)!=code || get<uint32_t>(ram,caim+0x2dc)!=4 ||
            get<uint32_t>(ram,caim+0x2ec)!=2 || get<uint32_t>(ram,caim+0x2f8)!=2 ||
            !(get<uint16_t>(ram,caim+0x110)&0x100) || sp<0x1f0 || !valid(sp,8)) return;
        pending={{++serial,generation,code,0x23c+(code>11 ? 10u : code-1)},sp,0};
        event(path,"dispatch",pending.birth,0x1710a4,0);
    }
    void registered(const uint8_t* ram, uint32_t ra, uint32_t sp, uint32_t p, const char* path) {
        if (!member(p)) return;
        auto& slot=slots[(p-first)/0x1b0];
        slot={}; // Any invocation of this initializer supersedes the old registration.
        if (!pending.birth.id || (ra!=0x1713f8 && ra!=0x171594) || sp!=pending.sp-0x1f0 ||
            get<uint32_t>(ram,pending.sp-0x28)!=0x17ce88 || !live(ram,p,pending.birth.type)) return;
        slot=pending.birth;
        ++pending.slots;
        event(path,"allocated",slot,ra,p);
    }
    void end(const uint8_t* ram,uint32_t sp,const char* path) {
        if (!pending.birth.id || sp!=pending.sp-0x1b0 || get<uint32_t>(ram,sp+0x188)!=0x17ce88) return;
        if (!pending.slots) event(path,"no_allocation",pending.birth,0x1715dc,0);
        pending={};
    }
    void release(uint32_t p) {
        if (member(p)) slots[(p-first)/0x1b0]={};
    }
    void resetPool(uint32_t p) {
        if (p==pool) { pending={}; slots={}; }
    }
    void receiver(const uint8_t* ram,uint32_t ra,uint32_t p,uint32_t target,uint64_t collision,const char* path) {
        if (total>=256 || ra!=0x18c5c8 || !member(p)) return;
        auto& slot=slots[(p-first)/0x1b0];
        if (!slot.id || slot.generation!=generation || !live(ram,p,slot.type)) return;
        event(path,"receiver",slot,0x184ec0,p,target,collision);
    }
};
inline EeFinisherProbe eeFinisherProbe;
// Read-only source trace for the player's original sword/finisher state machine.
// Host input acknowledgments alone cannot prove the guest consumed Triangle
// inside the original buffered-finisher window.
inline void observeEeComboWindow(const uint8_t* ram,uint32_t point,uint32_t actor,uint32_t candidate,uint32_t magic,uint32_t timing)noexcept{
 static const bool enabled=[] {const char* q=std::getenv("DRAKENGARD_EE_COMBO_WINDOW_TRACE");return q&&q[0]=='1'&&q[1]=='\0';}();
 constexpr uint32_t caim=0x3b05f0u;if(!enabled||!ram||actor!=caim)return;
 auto word=[&](uint32_t a){uint32_t v{};if(a<=0x1fffffcu)std::memcpy(&v,ram+a,4);return v;};
 auto half=[&](uint32_t a){uint16_t v{};if(a<=0x1fffffeu)std::memcpy(&v,ram+a,2);return v;};
 if(word(caim+0x90)!=0x540dc0u||word(0x4fbd30u)!=4u||word(0x3b4f34u)!=0u||word(0x3b4f44u)!=2u)return;
 const uint32_t state=word(caim+0x2f8),step=word(caim+0x6d0),input=word(caim+0x670),queue=word(caim+0x6dc),code=word(caim+0x6d8),latch=word(caim+0x6e0),chain=word(caim+0x6c8),flags=point==0x17ce24?half(candidate):0u;
 unsigned slot=0;switch(point){case 0x17c5f4:slot=0;break;case 0x17c9c8:slot=1;break;case 0x17ced8:slot=2;break;case 0x17cf48:slot=3;break;case 0x17ce24:slot=4;break;case 0x17ce90:slot=5;break;case 0x17cf24:slot=6;break;default:return;}
 // Buffer samples must remain fresh for the host probe; other points only
 // emit changing authored state. Hard bounds prevent runaway diagnostics.
 static std::array<std::array<uint32_t,10>,7> previous{};static std::array<unsigned,7> calls{},reports{};
 const std::array<uint32_t,10> key{state,step,input,queue,code,latch,chain,point==0x17ce24?flags:candidate,magic,word(caim+0x2ec)};
 const bool changed=key!=previous[slot];previous[slot]=key;const auto n=++calls[slot];if(reports[slot]>=2048||(!changed&&(slot!=2||n%4)))return;++reports[slot];
 std::fprintf(stderr,"[native-combo-window] pc=%x state=%u step=%u input=%x queue=%u code=%u latch=%u chain=%u candidate=%u magic=%u flags=%x timing=%u us=%llu\n",point,state,step,input,queue,code,latch,chain,point==0x17ce24?0u:candidate,magic,flags,timing,(unsigned long long)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

}
