#pragma once
#include "native_hud_rect.h"
#include <array>
#include <cmath>

namespace drakengard {
// PAL pre-GIF alternate sprite routines reached by battlefield widgets.
// Game coordinates are anchor-relative; no framebuffer/GS packet input.
struct NativeHudAlternateArgs {
    NativeHudRectArgs rect;
    uint32_t pc{}, alignment{}, scaleMode{};
    float angle{}, scale{1};
};
// CPU adapter captures original metadata only. GPU computes the independent
// axis scale and rotation around anchor, including original truncation stages.
struct NativeHudAlternateQuad {
    NativeHudRect rect;
    std::array<float,2> anchorOffset{}, scaleXY{};
    float angle{};
    bool rotate{};
};
template<class ReadWord>
inline bool captureNativeHudAlternateArgs(uint32_t pc,std::span<const uint32_t,32> gpr,ReadWord&& readWord,
                                           float f12,float f13,NativeHudAlternateArgs& out) {
    NativeHudAlternateArgs a{};a.pc=pc;auto& r=a.rect;
    if(!gpr[4]||!readWord(gpr[4],r.zimAddress)||!r.zimAddress)return false;
    r.x=int32_t(gpr[6]);r.y=int32_t(gpr[7]);r.depth=gpr[8];
    if(pc==0x2c04c8){
        // 0x2c09f8..0x2c0a18 packs transmitted RGB + t3 alpha; alignment
        // table @0x566040 and independent scale overrides @0x2c0538..0x2c0558.
        if(gpr[29]>UINT32_MAX-72)return false;
        std::array<uint32_t,10> s{};for(uint32_t i=0;i<s.size();++i)if(!readWord(gpr[29]+i*8,s[i]))return false;
        a.alignment=gpr[9];a.scaleMode=gpr[10];r.alpha=gpr[11];r.red=s[0];r.green=s[1];r.blue=s[2];
        r.w=int32_t(s[3]);r.h=int32_t(s[4]);r.sx=int32_t(s[5]);r.sy=int32_t(s[6]);r.sw=int32_t(s[7]);r.sh=int32_t(s[8]);r.bindingHint=int32_t(s[9]);
        a.angle=f12;a.scale=f13;
    }else if(pc==0x2c0c28){
        // Same RGBA/depth as simple 0x2a931c; but center anchor and f12
        // uniform scale with no rotation (verified @0x2c0e40..0x2c1124).
        if(gpr[29]>UINT32_MAX-56)return false;
        std::array<uint32_t,8> s{};for(uint32_t i=0;i<s.size();++i)if(!readWord(gpr[29]+i*8,s[i]))return false;
        r.alpha=gpr[9];r.red=gpr[10];r.green=gpr[11];r.blue=s[0];r.w=int32_t(s[1]);r.h=int32_t(s[2]);
        r.sx=int32_t(s[3]);r.sy=int32_t(s[4]);r.sw=int32_t(s[5]);r.sh=int32_t(s[6]);r.bindingHint=int32_t(s[7]);
        a.alignment=0;a.scaleMode=0;a.angle=0;a.scale=f12;
    }else return false;
    r.updateBinding=1; // both original routines bind original texture at every invocation
    out=a;return true;
}
// Caller return captured through two wrappers (same original SP preserved
// at callee entry); exact RA store offsets from their original prologues.
template<class ReadWord>
inline uint32_t nativeHudAlternateOuterCaller(std::span<const uint32_t,32> gpr,ReadWord&& readWord) noexcept {
    const uint32_t caller=gpr[31];const uint32_t offset=caller==0x2c1218?0xa8:caller==0x2c131c?0x98:0;
    uint32_t outer{};if(offset&&gpr[29]<=UINT32_MAX-offset&&readWord(gpr[29]+offset,outer))return outer;return caller;
}
inline bool decodeNativeHudAlternateQuad(const NativeHudAlternateArgs& a,const NativeHudTexture& t,NativeHudAlternateQuad& out){
    NativeHudAlternateQuad q{};
    if((a.pc!=0x2c04c8&&a.pc!=0x2c0c28)||!std::isfinite(a.angle)||!std::isfinite(a.scale)||!decodeNativeHudRect(a.rect,t,q.rect))return false;
    // Both draw functions use integer dimensions then convert to float.
    if(q.rect.destination[2]>65535||q.rect.destination[3]>65535||q.rect.source[2]>65535||q.rect.source[3]>65535)return false;
    const int32_t w=int32_t(q.rect.destination[2]),h=int32_t(q.rect.destination[3]);
    const float halfW=float(w/2),halfH=float(h/2),fw=float(w),fh=float(h);
    q.anchorOffset={-halfW,-halfH};q.rotate=a.pc==0x2c04c8;q.angle=q.rotate?a.angle:0;
    q.scaleXY={a.scale,a.scale};
    if(q.rotate){
        switch(a.alignment){
        case 1:q.anchorOffset={0,0};break;
        case 2:q.anchorOffset={-halfW,0};break;
        case 3:q.anchorOffset={-fw,0};break;
        case 4:q.anchorOffset={0,-halfH};break;
        case 5:q.anchorOffset={-fw,-halfH};break;
        case 6:q.anchorOffset={0,-fh};break;
        case 7:q.anchorOffset={-halfW,-fh};break;
        case 8:q.anchorOffset={-fw,-fh};break;
        case 9:q.anchorOffset={-172,-260};break;
        default:break; // jump-table default and mode 0 center.
        }
        if(a.scaleMode==1)q.scaleXY[1]=1;
        if(a.scaleMode==2)q.scaleXY[0]=1;
    }
    out=q;return true;
}
// Native GPU corner generation. The game performs multiply/add then truncate
// for independently scaled left/right/top/bottom. 2C04C8 subsequently calls
// 2C03E8 (same cos/sin rotation as 2A77A0) and truncates again.
// Preserve separate arithmetic stages; native trig may differ at rare integer
// boundaries. A normal native triangle strip consumes the four corners.
inline constexpr std::string_view nativeHudAlternatePositionGlsl=R"GLSL(
vec2 nativeHudAlternatePosition(vec4 rect,vec2 offset,vec2 scaleXY,float theta,bool rotate,vec2 corner) {
    precise vec2 delta=offset+corner*rect.zw;
    precise vec2 scaled=delta*scaleXY;
    precise vec2 pos=trunc(rect.xy+scaled);
    if(rotate){
        vec2 d=pos-rect.xy;
        float c=cos(theta),s=sin(theta);
        precise vec2 r=vec2(c*d.x+s*d.y,-s*d.x+c*d.y)+rect.xy;
        pos=trunc(r);
    }
    return pos;
}
)GLSL";
} // namespace drakengard
