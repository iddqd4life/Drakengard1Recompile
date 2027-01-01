#pragma once
// Native title-only DMA retirement preflight. This is NOT a generic GS decoder:
// the admitted title packet is consumed by the native UI/texture source instead.
// A complete original wire-boundary census merely excludes nonvisual effects.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
namespace drakengard {
struct NativeTitleWireContract {
    uint32_t tags{},draws{},vertices{},images{},imageQw{},primWrites{},texWrites{},flushes{},reason{};
    explicit operator bool() const noexcept {return !reason&&tags&&draws&&images;}
};
inline uint64_t nativeTitleCutoverU64(const uint8_t* p) noexcept {uint64_t x;std::memcpy(&x,p,8);return x;}
inline NativeTitleWireContract nativeTitleVisualWireContract(std::span<const uint8_t> b,unsigned expectedDraws,unsigned expectedVertices,unsigned expectedImages) noexcept {
    NativeTitleWireContract c{};
    auto fail=[&](uint32_t why){c.reason=why;return c;};
    if(b.empty()||b.size()>2u*1024u*1024u||(b.size()&15)||!expectedDraws||!expectedImages)return fail(1);
    uint32_t transferStage=0,expectedQw=0,width=0,height=0,depth=0,drawVertices=0;
    bool lastEop=false;unsigned drawState=0;
    for(size_t p=0;p<b.size();){
        if(b.size()-p<16||++c.tags>4096)return fail(2);
        uint64_t lo=nativeTitleCutoverU64(b.data()+p),hi=nativeTitleCutoverU64(b.data()+p+8);p+=16;
        const uint32_t n=uint32_t(lo&0x7fffu),fmt=uint32_t((lo>>58)&3),regCount=uint32_t(lo>>60)?uint32_t(lo>>60):16u;
        lastEop=bool(lo&0x8000u);
        if(!n||(lo&(1ull<<46))||fmt==3)return fail(3); // no PRE, IMAGE2 or empty tags in this family
        size_t bytes=fmt==0?size_t(n)*regCount*16u:fmt==1?((size_t(n)*regCount*8u+15u)&~size_t(15u)):size_t(n)*16u;
        if(bytes>b.size()-p)return fail(4);
        if(fmt==2){
            // Exactly one complete host-to-local transfer, not split, not inherited.
            if(transferStage!=4||n!=expectedQw)return fail(5);
            ++c.images;c.imageQw+=n;transferStage=expectedQw=0;
        }else if(fmt==1){
            // Actual title draws are one sprite (RGBA,UV,XYZ,UV,XYZ), or
            // four alternate-quad vertices (RGBA,UV,XYZ) in a strip.
            const bool sprite=n==1&&regCount==5&&hi==0x43431u;
            const bool quad=n==4&&regCount==3&&hi==0x431u;
            if(transferStage||drawState!=1||(!sprite&&!quad)||drawVertices!=(sprite?2u:4u))return fail(6);
            drawState=0;++c.draws;c.vertices+=drawVertices;
        }else{
            // Reviewed title packet is PACKED A+D for visual state only.
            // SIGNAL / FINISH / LABEL / HWREG / IRQ-producing and readback
            // commands are not admitted. No unsupported descriptor means no
            // silent dropping of an unknown guest side effect.
            if(regCount!=1||hi!=0xeu)return fail(7);
            for(unsigned i=0;i<n;++i){
                const uint64_t value=nativeTitleCutoverU64(b.data()+p+size_t(i)*16),addr=nativeTitleCutoverU64(b.data()+p+size_t(i)*16+8);
                switch(addr){
                case 0x00: // PRIM: title sprites/alternate quads only
                    if(drawState||(value!=0x356u&&value!=0x35cu))return fail(8);
                    drawState=1;drawVertices=value==0x356u?2u:4u;++c.primWrites;break;
                case 0x07: ++c.texWrites;break; // TEX0_2
                case 0x15: break; // TEX1_2
                case 0x3f: ++c.flushes;break; // TEXFLUSH
                case 0x43: if(value!=0x8000000044ull)return fail(9);break; // ALPHA_2
                case 0x48: if(value!=0x30000u&&value!=0x53001u)return fail(9);break; // TEST_2
                case 0x50: { // BITBLTBUF
                    if(transferStage)return fail(10);
                    const unsigned psm=unsigned((value>>56)&63u);
                    if(!((value>>48)&63u)||(psm!=0u&&psm!=19u&&psm!=20u))return fail(11);
                    depth=psm==0u?32u:psm==19u?8u:4u;transferStage=1;break;
                }
                case 0x51: // TRXPOS: both destination offsets and direction zero
                    if(transferStage!=1||(value>>32)!=0)return fail(10);
                    transferStage=2;break;
                case 0x52: // TRXREG
                    if(transferStage!=2)return fail(10);
                    width=unsigned(value&0xfffu);height=unsigned((value>>32)&0xfffu);
                    if(!width||!height||width>2048||height>2048)return fail(11);
                    expectedQw=uint32_t((uint64_t(width)*height*depth+127u)/128u);
                    if(!expectedQw||expectedQw>0x7fffu)return fail(11);
                    transferStage=3;break;
                case 0x53: // TRXDIR: no local->host, no local->local, no deactivate.
                    if(transferStage!=3||value!=0)return fail(10);
                    transferStage=4;break;
                default:return fail(12);
                }
            }
        }
        p+=bytes;
    }
    if(!lastEop||transferStage||drawState||c.draws!=expectedDraws||c.vertices!=expectedVertices||c.images!=expectedImages||c.primWrites!=expectedDraws||c.texWrites!=expectedDraws||c.flushes!=expectedDraws)return fail(13);
    return c;
}
} // namespace drakengard
