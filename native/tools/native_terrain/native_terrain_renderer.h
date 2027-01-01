#pragma once

// Standalone native terrain draw probe. Packed resource bytes remain unchanged;
// offsets, strides, and draw ranges are only CPU-side resource administration.
// No VIF/VU/GIF/GS command interpretation or PS2 coordinate assumptions here.

#include "gs_gpu_context.h"
#include "native_terrain_mesh.h"
#include "native_terrain_projection.h"
#include "native_scene_depth.h"
#include "native_terrain_fog.h"
#include "native_terrain_clip_glsl.h"
#include "native_terrain_draw_lookup.h"
#include "native_terrain_texture.h"
#include "native_terrain_vertex_map.h"
#include "native_terrain_rgba_cache.h"
#include <cstdlib>
#include <cstdio>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace drakengard::native_terrain {

// Probe only: visualise whichever packed attribute the GPU fetches. Real
// surface state, lighting, texture and camera matrices must be supplied by a
// verified adapter before any claim of game-render equivalence.
enum class Preview : uint32_t { Rgb = 0, Normal = 1, Uv = 2, Texture = 3, PlainModulate = 4, PlainModulateFog = 5, PlainModulateFogLinearApprox = 6 };
enum class DepthMode : uint32_t { LegacyDiagnostic24, SharedOrdinary16 };
enum class AlphaMode : uint32_t { OpaqueDiagnostic, RgbOnlyBlend, BlendDepthFailColor, BlendDepthPass };
enum class ClipMode : uint32_t { ExistingDiagnostic, HomogeneousGpuDiagnostic };
// Exact caller-selected texture/palette pairs, not guessed from a tag flag.
// This diagnostic samples unlit RGBA, with explicitly supplied filter mode.
struct MaterialBinding {
    ::native_terrain::TextureResource texture, palette;
    bool linearFilter{}, clampU{}, clampV{}, dynamicWater{};
};
// Explicit transition inputs for the verified type 0x400 perspective formula.
// Other mesh variants have not yet been verified against their own camera math.
struct Perspective {
    std::array<float,16> projection{};
    std::array<float,3> mapScale{};
    std::array<float,2> viewportOrigin{}, viewportSize{};
    ::native_terrain::Fog fog{};
    uint8_t alphaReference{};
};

#if defined(_WIN32)
#define TERRAIN_GL_CALL __stdcall
#else
#define TERRAIN_GL_CALL
#endif
class Renderer {
    using U = uint32_t;
    using I = int32_t;
    using F = float;
    using Enum = uint32_t;
    using P = ptrdiff_t;
    using B = uint8_t;
    struct Api {
        template<class T> static T load(const char* name) {
            auto ptr = reinterpret_cast<T>(drakengard::gpuProc(name));
            if (!ptr) throw std::runtime_error(std::string("OpenGL function unavailable: ") + name);
            return ptr;
        }
#define PROC(name, ret, ...) using name##Fn = ret(TERRAIN_GL_CALL*)(__VA_ARGS__); \
        name##Fn name = load<name##Fn>("gl" #name)
        PROC(CreateShader,U,Enum);
        PROC(ShaderSource,void,U,I,const char* const*,const I*);
        PROC(CompileShader,void,U);
        PROC(GetShaderiv,void,U,Enum,I*);
        PROC(GetShaderInfoLog,void,U,I,I*,char*);
        PROC(DeleteShader,void,U);
        PROC(CreateProgram,U);
        PROC(AttachShader,void,U,U);
        PROC(LinkProgram,void,U);
        PROC(GetProgramiv,void,U,Enum,I*);
        PROC(GetProgramInfoLog,void,U,I,I*,char*);
        PROC(DeleteProgram,void,U);
        PROC(UseProgram,void,U);
        PROC(ActiveTexture,void,Enum);
        PROC(BindTexture,void,Enum,U);
        PROC(BindSampler,void,U,U);
        PROC(GetUniformLocation,I,U,const char*);
        PROC(UniformMatrix4fv,void,I,I,B,const F*);
        PROC(Uniform1ui,void,I,U);
        PROC(Uniform3fv,void,I,I,const F*);
        PROC(Uniform2fv,void,I,I,const F*);
        PROC(GenBuffers,void,I,U*);
        PROC(BindBuffer,void,Enum,U);
        PROC(BufferData,void,Enum,P,const void*,Enum);
        PROC(BindBufferBase,void,Enum,U,U);
        PROC(DeleteBuffers,void,I,const U*);
        PROC(GenVertexArrays,void,I,U*);
        PROC(BindVertexArray,void,U);
        PROC(DeleteVertexArrays,void,I,const U*);
        PROC(GetIntegerv,void,Enum,I*);
        PROC(GetIntegeri_v,void,Enum,U,I*);
        PROC(GetBooleanv,void,Enum,B*);
        PROC(GetError,Enum);
        PROC(IsEnabled,B,Enum);
        PROC(Enable,void,Enum);
        PROC(Disable,void,Enum);
        PROC(DepthMask,void,B);
        PROC(DepthFunc,void,Enum);
        PROC(ColorMask,void,B,B,B,B);
        PROC(BlendFuncSeparate,void,Enum,Enum,Enum,Enum);
        PROC(BlendEquationSeparate,void,Enum,Enum);
        PROC(Viewport,void,I,I,I,I);
        PROC(BindFramebuffer,void,Enum,U);
        PROC(MultiDrawArrays,void,Enum,const I*,const I*,I);
#undef PROC
    } gl_;

    static constexpr Enum kSsbo=0x90d2, kSsboBinding=0x90d3, kStaticDraw=0x88e4;
    static constexpr Enum kDepthTest=0x0b71, kDepthFunc=0x0b74, kDepthWriteMask=0x0b72;
    static constexpr Enum kCullFace=0x0b44, kBlend=0x0be2, kDrawFramebuffer=0x8ca9;
    static constexpr Enum kDrawFramebufferBinding=0x8ca6, kViewport=0x0ba2;
    static constexpr Enum kCurrentProgram=0x8b8d, kVertexArrayBinding=0x85b5;
    static constexpr Enum kColorWriteMask=0x0c23, kBlendSrcRgb=0x80c9, kBlendDstRgb=0x80c8;
    static constexpr Enum kBlendSrcAlpha=0x80cb,kBlendDstAlpha=0x80ca,kBlendEquationRgb=0x8009,kBlendEquationAlpha=0x883d;
    // One scope per same-resource/camera projection sequence. The scope
    // owns the caller's GL state; it must not outlive the owning context.
    // Water binding is lazy and restored even if a draw throws.
    struct DrawScope {
        Api& gl;
        I activeTexture{},waterBinding{},waterSampler{};
        bool water{},configured{};
        U currentWater{};
        AlphaMode lastAlpha{};
        I framebuffer{},program{},vao{},generic{},indexed[4]{},viewport[4]{},depthFn{};
        I srcRgb{},dstRgb{},srcAlpha{},dstAlpha{},eqRgb{},eqAlpha{};
        B depth{},writeDepth{},cull{},blend{},colorMask[4]{};
        explicit DrawScope(Api& api):gl(api){
            gl.GetIntegerv(kDrawFramebufferBinding,&framebuffer);
            gl.GetIntegerv(kCurrentProgram,&program);
            gl.GetIntegerv(kVertexArrayBinding,&vao);
            gl.GetIntegerv(kSsboBinding,&generic);
            for(U i=0;i<4;++i)gl.GetIntegeri_v(kSsboBinding,i,&indexed[i]);
            gl.GetIntegerv(kViewport,viewport);
            gl.GetIntegerv(kDepthFunc,&depthFn);
            gl.GetBooleanv(kDepthWriteMask,&writeDepth);
            gl.GetBooleanv(kColorWriteMask,colorMask);
            gl.GetIntegerv(kBlendSrcRgb,&srcRgb);gl.GetIntegerv(kBlendDstRgb,&dstRgb);
            gl.GetIntegerv(kBlendSrcAlpha,&srcAlpha);gl.GetIntegerv(kBlendDstAlpha,&dstAlpha);
            gl.GetIntegerv(kBlendEquationRgb,&eqRgb);gl.GetIntegerv(kBlendEquationAlpha,&eqAlpha);
            depth=gl.IsEnabled(kDepthTest);cull=gl.IsEnabled(kCullFace);blend=gl.IsEnabled(kBlend);
        }
        DrawScope(const DrawScope&)=delete;DrawScope& operator=(const DrawScope&)=delete;
        void bindWater(U texture){
            if(water&&currentWater==texture)return;
            I active{};gl.GetIntegerv(0x84e0,&active);gl.ActiveTexture(0x84c0+7);
            if(!water){activeTexture=active;gl.GetIntegerv(0x8069,&waterBinding);gl.GetIntegerv(0x8919,&waterSampler);water=true;}
            gl.BindTexture(0x0de1,texture);gl.BindSampler(7,0);currentWater=texture;gl.ActiveTexture(U(active));
        }
        ~DrawScope(){
            if(water){gl.ActiveTexture(0x84c0+7);gl.BindTexture(0x0de1,U(waterBinding));gl.BindSampler(7,U(waterSampler));gl.ActiveTexture(U(activeTexture));}
            gl.BindFramebuffer(kDrawFramebuffer,U(framebuffer));
            gl.UseProgram(U(program));gl.BindVertexArray(U(vao));
            for(U i=0;i<4;++i)gl.BindBufferBase(kSsbo,i,U(indexed[i]));
            gl.BindBuffer(kSsbo,U(generic));gl.Viewport(viewport[0],viewport[1],viewport[2],viewport[3]);
            gl.DepthFunc(Enum(depthFn));gl.DepthMask(writeDepth);
            gl.ColorMask(colorMask[0],colorMask[1],colorMask[2],colorMask[3]);
            gl.BlendFuncSeparate(srcRgb,dstRgb,srcAlpha,dstAlpha);gl.BlendEquationSeparate(eqRgb,eqAlpha);
            if(depth)gl.Enable(kDepthTest);else gl.Disable(kDepthTest);
            if(cull)gl.Enable(kCullFace);else gl.Disable(kCullFace);
            if(blend)gl.Enable(kBlend);else gl.Disable(kBlend);
        }
    };
    struct StripMeta {
        std::array<U,4> offsets, strides, range;
        std::array<I,4> origin;
    };
    static_assert(sizeof(StripMeta)==64);
    struct MaterialMeta { std::array<U,4> description, ranges; };
    static_assert(sizeof(MaterialMeta)==32);
    using ChunkMeta=std::array<U,4>; // original byte offset, length, linear start, reserved
    U program_{},clipProgram_{}, vao_{}, buffers_[4]{};
    std::array<I,13> clipUniforms_{};
    I clipLocation_{-1}, countLocation_{-1}, modeLocation_{-1},vertexMapLocation_{-1};
    U vertexMapBase_{nativeTerrainNoVertexMap};
    bool rgbaCacheAllStatic_{};
    I perspectiveLocation_{-1}, scaleLocation_{-1}, viewportOriginLocation_{-1}, viewportSizeLocation_{-1}, depthModeLocation_{-1};
    I fogDistancesLocation_{-1},fogColorLocation_{-1},alphaModeLocation_{-1}, alphaReferenceLocation_{-1};
    using DescriptorRange=NativeTerrainDrawRange;
    std::vector<I> firsts_, counts_;
    std::vector<DescriptorRange> descriptorRanges_;
    std::vector<U> stripMaterials_;
    std::vector<uint8_t> dynamicMaterials_;
    uint64_t uploads_{};
    bool ready_{}, hasOrigins_{};

    static constexpr const char* vertexSource = R"GLSL(#version 430 core
layout(std430,binding=0) readonly buffer Packed { uint words[]; };
struct StripMeta { uvec4 offsets; uvec4 strides; uvec4 range; ivec4 origin; };
layout(std430,binding=1) readonly buffer Geometry { StripMeta strips[]; };
uniform mat4 uClipFromPackedPosition;
uniform uint uPerspective;
uniform uint uPreview;
uniform vec2 uFogDistances;
uniform uint uSharedDepth16;
uniform vec3 uMapScale;
uniform vec2 uViewportOrigin, uViewportSize;
uniform uint uStripCount;
uniform uint uVertexStripMapBase;
out vec3 vNormal;
noperspective out vec3 vRgb;
out vec2 vUv;
flat out uint vMaterial;
noperspective out float vGsZ;
noperspective out float vVertexAlpha;
noperspective out float vFog;
uint b8(uint a) { return (words[a>>2u] >> ((a&3u)*8u)) & 255u; }
uint b16(uint a) { return b8(a) | (b8(a+1u)<<8u); }
int s16(uint a) { uint v=b16(a); return v>=32768u ? int(v)-65536 : int(v); }
vec3 s16x3(uint a) { return vec3(s16(a),s16(a+2u),s16(a+4u)); }
// PROJECTION_HELPER
// DEPTH_HELPER_VERTEX
// FOG_HELPER_VERTEX
void main() {
    // first[] submitted by glMultiDrawArrays defines a flattened, nonoverlapping
    // vertex domain. Locate the strip on GPU; no CPU vertex expansion.
    uint id=uint(gl_VertexID),lo=0u;
    if(uVertexStripMapBase!=0xffffffffu)lo=words[uVertexStripMapBase+id];
    else {
        uint hi=uStripCount;
        while(lo+1u<hi) {
            uint mid=lo+(hi-lo)/2u;
            if(strips[mid].range.x<=id) lo=mid; else hi=mid;
        }
    }
    StripMeta s=strips[lo];
    uint i=id-s.range.x;
    uvec4 a=s.offsets+i*s.strides;
    ivec3 packedPosition=ivec3(s16(a.x),s16(a.x+2u),s16(a.x+4u));
    // origin.w selects verified KVM Q4 world-space decode. Integer add
    // precedes conversion so cluster-local coordinates are exact.
    vec3 position=s.origin.w!=0 ? vec3(packedPosition+s.origin.xyz)/16.0
                                : vec3(packedPosition);
    vMaterial=s.range.w;
    vNormal=a.y==0xffffffffu ? vec3(0.0) : s16x3(a.y);
    vVertexAlpha=s.strides.w==4u ? float(b8(a.w+3u)) : 128.0;
    vUv=vec2(s16(a.z),s16(a.z+2u));
    vRgb=vec3(b8(a.w),b8(a.w+1u),b8(a.w+2u));
    gl_Position=uPerspective!=0u ? nativeTerrainClip(uClipFromPackedPosition,vec3(packedPosition),vec3(s.origin.xyz),uMapScale,uViewportOrigin,uViewportSize)
                                 : uClipFromPackedPosition*vec4(position,1.0);
    vGsZ=0.0;vFog=255.0;
    if(uSharedDepth16!=0u || uPreview>=5u){
        vec3 world=vec3(packedPosition)*(1.0/16.0)*uMapScale+vec3(s.origin.xyz)*(1.0/16.0);
        vec4 h=uClipFromPackedPosition*vec4(world,1.0);
        if(uPreview>=5u)vFog=nativeTerrainFogFactor(uFogDistances.x,uFogDistances.y,h.w);
        if(uSharedDepth16!=0u)vGsZ=nativeSceneVertexGsZ(h);
        // H.z carries the original GS depth, not clip-space near/far. For
        // this in-range diagnostic x/y/W clip on GPU; fragment depth is explicit.
        if(uSharedDepth16!=0u)gl_Position.z=0.0;
    }
}
)GLSL";

    static constexpr const char* fragmentSource = R"GLSL(#version 430 core
uniform uint uPreview;
uniform uint uSharedDepth16;
uniform vec3 uFogColor;
uniform uint uAlphaMode, uAlphaReference;
in vec3 vNormal;
noperspective in vec3 vRgb;
in vec2 vUv;
flat in uint vMaterial;
noperspective in float vGsZ;
noperspective in float vVertexAlpha;
noperspective in float vFog;
layout(std430,binding=0) readonly buffer Packed { uint words[]; };
struct MaterialMeta { uvec4 description; uvec4 ranges; };
layout(std430,binding=2) readonly buffer Materials { MaterialMeta materials[]; };
layout(std430,binding=3) readonly buffer Chunks { uvec4 chunks[]; };
layout(binding=7) uniform usampler2D uNativeWater;
layout(location=0,index=0) out vec4 outColor;
layout(location=0,index=1) out vec4 outBlend;
// DEPTH_HELPER_FRAGMENT
// FOG_HELPER_FRAGMENT
uint b8(uint a) { return (words[a>>2u] >> ((a&3u)*8u)) & 255u; }
uint resourceByte(uint first,uint count,uint address) {
    for(uint i=0u;i<count;++i) {
        uvec4 c=chunks[first+i];
        if(address>=c.z && address-c.z<c.y) return b8(c.x+address-c.z);
    }
    return 0u; // fully validated complete chunk ranges before upload
}
vec4 paletteTexel(MaterialMeta m,ivec2 xy) {
    uvec2 wrapped=uvec2(xy)&(m.description.xy-uvec2(1u));
    if((m.description.w&2u)!=0u)wrapped.x=uint(clamp(xy.x,0,int(m.description.x)-1));
    if((m.description.w&4u)!=0u)wrapped.y=uint(clamp(xy.y,0,int(m.description.y)-1));
    if(m.description.z==32u)return vec4(texelFetch(uNativeWater,ivec2(wrapped),0));
    uint p=wrapped.y*m.description.x+wrapped.x;
    // Exact imported RGBA bytes, with original raw chunk lookup retained
    // for unsupported/unadmitted materials. Water remains the live texture.
    if((m.description.w&8u)!=0u){
        uint c=words[(m.description.w>>4u)+p];
        return vec4(c&255u,(c>>8u)&255u,(c>>16u)&255u,c>>24u);
    }
    uint index;
    if(m.description.z==4u) {
        uint packedByte=resourceByte(m.ranges.x,m.ranges.y,p>>1u);
        index=(packedByte>>((p&1u)*4u))&15u;
    } else {
        index=resourceByte(m.ranges.x,m.ranges.y,p);
        // CSM1 Index8 palette ordering: bit 3/4 address exchange.
        index=(index&0xe7u)|((index&8u)<<1u)|((index&16u)>>1u);
    }
    uint a=index*4u;
    return vec4(resourceByte(m.ranges.z,m.ranges.w,a),
                resourceByte(m.ranges.z,m.ranges.w,a+1u),
                resourceByte(m.ranges.z,m.ranges.w,a+2u),
                resourceByte(m.ranges.z,m.ranges.w,a+3u));
}
vec4 sampleTerrain(MaterialMeta m,vec2 packedUv) {
    // Verified type-0x400 ITOF12; GPU smooth interpolation is perspective correct.
    vec2 uv=packedUv*(1.0/4096.0)*vec2(m.description.xy);
    if((m.description.w&1u)==0u && uPreview!=6u)return paletteTexel(m,ivec2(floor(uv)))/255.0;
    vec2 p=uv-0.5;
    ivec2 i=ivec2(floor(p));vec2 d=fract(p);
    vec4 c=mix(mix(paletteTexel(m,i),paletteTexel(m,i+ivec2(1,0)),d.x),
               mix(paletteTexel(m,i+ivec2(0,1)),paletteTexel(m,i+ivec2(1,1)),d.x),d.y);
    return floor(c+0.5)/255.0;
}
void main() {
    if(uSharedDepth16!=0u){
        uint incoming=nativeSceneIncomingZ(vGsZ);
        // Diagnostic: high-Z writes require exact PSMZ16S compare/wrap,
        // not an ordinary fixed-function depth test. Do not silently fake.
        if(!nativeSceneDepth16InRange(incoming))discard;
        gl_FragDepth=nativeSceneDepth16(incoming);
    }else gl_FragDepth=gl_FragCoord.z;
    if(uPreview>=3u) {
        vec4 texel=sampleTerrain(materials[vMaterial],vUv);
        outBlend=vec4(0.0);
        if(uPreview==4u){
            // Preserve the original standalone plain modulation preview.
            texel.rgb=min(floor(round(texel.rgb*255.0)*round(vRgb)/128.0)/255.0,vec3(1.0));
        }else if(uPreview>=5u){
            // RGB is in original byte units: GS Gouraud interpolates
            // affinely and truncates. This is the plain VU color branch;
            // other terrain lighting variants still need explicit state.
            ivec3 shade=ivec3(clamp(vRgb,0.0,255.0));
            ivec3 color=min((ivec3(round(texel.rgb*255.0))*shade)>>7,ivec3(255));
            color=nativeTerrainApplyFog(color,ivec3(uFogColor),vFog);
            texel.rgb=vec3(color)/255.0;
            // Primary alpha=128; secondary varies in original byte units.
            uint vertexAlpha=uint(clamp(vVertexAlpha,0.0,255.0));
            uint sourceAlpha=min((uint(round(texel.a*255.0))*vertexAlpha)>>7u,255u);
            texel.a=float(sourceAlpha)/255.0;
        }
        uint sourceAlpha=uint(round(texel.a*255.0));
        if(uAlphaMode==2u && sourceAlpha>uAlphaReference)discard;
        if(uAlphaMode==3u && sourceAlpha<=uAlphaReference)discard;
        // Dual-source blending preserves the original 0..255 source alpha
        // in outColor while RGB uses the native factor srcA/128. GL clamps
        // over-range factors and has possible +/-1 integer rounding error.
        if(uAlphaMode!=0u)outBlend.a=min(float(sourceAlpha)/128.0,1.0);
        outColor=texel;return;
    }
    vec3 color=vRgb/255.0;
    if(uPreview==1u) {
        float len=length(vNormal);
        color=len>0.0 ? vNormal/len*0.5+0.5 : vec3(0.5);
    } else if(uPreview==2u) color=vec3(vUv/65536.0+0.5,0.0);
    outBlend=vec4(0.0);outColor=vec4(clamp(color,0.0,1.0),1.0);
}
)GLSL";

    // Optional polygon clip stage. It never interprets original graphics
    // packets or expands vertex data on CPU. The independently tested helper
    // operates in homogeneous source coordinates; emitted GPU triangles
    // are a native fan, not asserted original GIF strip triangulation.
    static constexpr const char* clipGeometrySource=R"GLSL(#version 430 core
layout(triangles) in;
layout(triangle_strip,max_vertices=15) out;
in vec4 clipH[];
in vec2 clipUv[];
in vec4 clipRgba[];
in vec3 clipNormal[];
flat in uint clipMaterial[];
uniform vec2 uViewportOrigin,uViewportSize,uFogDistances;
out vec3 vNormal;
noperspective out vec3 vRgb;
out vec2 vUv;
flat out uint vMaterial;
noperspective out float vGsZ;
noperspective out float vVertexAlpha;
noperspective out float vFog;
// GEOMETRY_CLIP_HELPERS
void main(){
    NativeTerrainClipVertex tri[3],poly[7];uint count;
    for(uint i=0u;i<3u;++i){
        tri[i].h=clipH[i];tri[i].uv=clipUv[i];tri[i].rgba=clipRgba[i];
    }
    // Guardband from actual pair53 capture. Top offset remains diagnostic
    // (not exercised by verified generated vertices); no invented near Z.
    vec4 bounds=vec4(uViewportOrigin.x-1.0,
                      uViewportOrigin.x+uViewportSize.x+1.0,
                      uViewportOrigin.y-1.0,
                      uViewportOrigin.y+uViewportSize.y);
    uint status=nativeTerrainClipHomogeneousTriangle(bounds,tri,poly,count);
    if(status==NATIVE_TERRAIN_CLIP_INVALID||status==NATIVE_TERRAIN_CLIP_OUTSIDE)return;
    NativeTerrainClipFinal finalV[7];
    for(uint i=0u;i<count;++i)
        if(!nativeTerrainClipFinalize(poly[i],uFogDistances,finalV[i]))return;
    // At most five triangles. Quantize at the generated vertices before
    // affine fog/Z interpolation; hardware clips against the final viewport.
    for(uint j=1u;j+1u<count;++j){
        for(uint k=0u;k<3u;++k){
            uint i=k==0u?0u:(k==1u?j:j+1u);
            NativeTerrainClipFinal f=finalV[i];
            float w=f.stqw.w;
            vec2 screen=vec2(f.xyzf.xy)*(1.0/16.0);
            vec2 xy=((screen-uViewportOrigin)*(2.0/uViewportSize)-vec2(1.0))*w;
            gl_Position=vec4(xy.x,-xy.y,0.0,w);
            vGsZ=float(f.xyzf.z);vFog=float(f.xyzf.w);
            vUv=poly[i].uv*4096.0; // GPU smooth UV -> STQ
            vec4 rgba=floor(clamp(f.rgba,vec4(0.0),vec4(255.0)));
            vRgb=rgba.rgb;vVertexAlpha=rgba.a;
            vNormal=status==NATIVE_TERRAIN_CLIP_INSIDE?clipNormal[i]:vec3(0.0);
            vMaterial=clipMaterial[0];EmitVertex();
        }
        EndPrimitive();
    }
}
)GLSL";

    U compile(Enum type, const char* source) {
        U shader=gl_.CreateShader(type);
        gl_.ShaderSource(shader,1,&source,nullptr);
        gl_.CompileShader(shader);
        I ok{}; gl_.GetShaderiv(shader,0x8b81,&ok);
        if (!ok) {
            std::array<char,4096> log{};
            gl_.GetShaderInfoLog(shader,static_cast<I>(log.size()),nullptr,log.data());
            gl_.DeleteShader(shader);
            throw std::runtime_error(std::string("Native terrain shader: ")+log.data());
        }
        return shader;
    }

    void ensureClipProgram(){
        if(clipProgram_)return;
        U vertex{},geometry{},fragment{},program{};
        try{
            // Reuse the same packed vertex source and SSBO lookup. Only
            // replace its output interface and final projection, preserving
            // the existing shader verbatim for the default program.
            std::string vs(vertexSource);
            size_t begin=vs.find("out vec3 vNormal;"),end=vs.find("uint b8",begin);
            if(begin==std::string::npos||end==std::string::npos)throw std::runtime_error("Native clip vertex interface missing");
            vs.replace(begin,end-begin,R"GLSL(out vec4 clipH;
out vec2 clipUv;
out vec4 clipRgba;
out vec3 clipNormal;
flat out uint clipMaterial;
)GLSL");
            begin=vs.find("    vMaterial=s.range.w;");
            if(begin==std::string::npos)throw std::runtime_error("Native clip packed fetch missing");
            vs.replace(begin,std::string::npos,R"GLSL(    clipMaterial=s.range.w;
    clipNormal=a.y==0xffffffffu?vec3(0.0):s16x3(a.y);
    clipUv=vec2(s16(a.z),s16(a.z+2u))*(1.0/4096.0);
    clipRgba=vec4(b8(a.w),b8(a.w+1u),b8(a.w+2u),s.strides.w==4u?float(b8(a.w+3u)):128.0);
    vec3 world=vec3(packedPosition)*(1.0/16.0)*uMapScale+vec3(s.origin.xyz)*(1.0/16.0);
    clipH=uClipFromPackedPosition*vec4(world,1.0);
    gl_Position=clipH;
}
)GLSL");
            std::string gs(clipGeometrySource);
            std::string helpers(nativeSceneDepthGlsl);helpers+=::native_terrain::nativeTerrainFogGlsl;
            helpers+=::native_terrain::nativeTerrainClipGlsl;
            gs.replace(gs.find("// GEOMETRY_CLIP_HELPERS"),sizeof("// GEOMETRY_CLIP_HELPERS")-1,helpers);
            std::string fs(fragmentSource);
            fs.replace(fs.find("// DEPTH_HELPER_FRAGMENT"),sizeof("// DEPTH_HELPER_FRAGMENT")-1,nativeSceneDepthGlsl);
            fs.replace(fs.find("// FOG_HELPER_FRAGMENT"),sizeof("// FOG_HELPER_FRAGMENT")-1,::native_terrain::nativeTerrainFogGlsl);
            vertex=compile(0x8b31,vs.c_str());geometry=compile(0x8dd9,gs.c_str());fragment=compile(0x8b30,fs.c_str());
            program=gl_.CreateProgram();gl_.AttachShader(program,vertex);gl_.AttachShader(program,geometry);gl_.AttachShader(program,fragment);
            gl_.LinkProgram(program);I ok{};gl_.GetProgramiv(program,0x8b82,&ok);
            if(!ok){std::array<char,4096> log{};gl_.GetProgramInfoLog(program,static_cast<I>(log.size()),nullptr,log.data());
                throw std::runtime_error(std::string("Native terrain clip program: ")+log.data());}
            const std::array<const char*,13> names{"uClipFromPackedPosition","uStripCount","uPreview","uPerspective",
                "uMapScale","uViewportOrigin","uViewportSize","uSharedDepth16","uFogDistances","uFogColor","uAlphaMode","uAlphaReference","uVertexStripMapBase"};
            for(size_t i=0;i<names.size();++i){
                clipUniforms_[i]=gl_.GetUniformLocation(program,names[i]);
                // uPerspective only belongs to the old raw-coordinate
                // preview; the clip program always uses captured projection.
                if(i!=3 && clipUniforms_[i]<0)throw std::runtime_error(std::string("Native clip uniform missing: ")+names[i]);
            }
            clipProgram_=program;
        }catch(...){
            if(program)gl_.DeleteProgram(program);
            if(vertex)gl_.DeleteShader(vertex);if(geometry)gl_.DeleteShader(geometry);if(fragment)gl_.DeleteShader(fragment);
            throw;
        }
        gl_.DeleteShader(vertex);gl_.DeleteShader(geometry);gl_.DeleteShader(fragment);
    }

    static void validateAttribute(size_t offset, size_t stride, U count, size_t bytes) {
        if (offset>bytes || stride>bytes-offset ||
            size_t(count-1)>(bytes-offset-stride)/stride ||
            offset>(std::numeric_limits<U>::max)())
            throw std::runtime_error("Native terrain strip attribute outside resource");
    }

    void release() noexcept {
        gl_.DeleteBuffers(4,buffers_);
        if (vao_) gl_.DeleteVertexArrays(1,&vao_);
        if (program_) gl_.DeleteProgram(program_);
        if (clipProgram_) gl_.DeleteProgram(clipProgram_);
        for(auto& b:buffers_)b=0;
        vao_=program_=clipProgram_=0;
        ready_=false;
    }

public:
    // The owning GL context must be current for construction, upload, draw,
    // and destruction. Retain one instance for each immutable map resource.
    Renderer() {
        U vertex{}, fragment{};
        try {
            std::string vertexText(vertexSource);
            const size_t marker=vertexText.find("// PROJECTION_HELPER");
            vertexText.replace(marker,sizeof("// PROJECTION_HELPER")-1,nativeTerrainProjectionGlsl);
            vertexText.replace(vertexText.find("// DEPTH_HELPER_VERTEX"),sizeof("// DEPTH_HELPER_VERTEX")-1,nativeSceneDepthGlsl);
            vertexText.replace(vertexText.find("// FOG_HELPER_VERTEX"),sizeof("// FOG_HELPER_VERTEX")-1,::native_terrain::nativeTerrainFogGlsl);
            vertex=compile(0x8b31,vertexText.c_str());
            std::string fragmentText(fragmentSource);
            fragmentText.replace(fragmentText.find("// DEPTH_HELPER_FRAGMENT"),sizeof("// DEPTH_HELPER_FRAGMENT")-1,nativeSceneDepthGlsl);
            fragmentText.replace(fragmentText.find("// FOG_HELPER_FRAGMENT"),sizeof("// FOG_HELPER_FRAGMENT")-1,::native_terrain::nativeTerrainFogGlsl);
            fragment=compile(0x8b30,fragmentText.c_str());
            program_=gl_.CreateProgram();
            gl_.AttachShader(program_,vertex); gl_.AttachShader(program_,fragment);
            gl_.LinkProgram(program_);
            I ok{}; gl_.GetProgramiv(program_,0x8b82,&ok);
            if (!ok) {
                std::array<char,4096> log{};
                gl_.GetProgramInfoLog(program_,static_cast<I>(log.size()),nullptr,log.data());
                throw std::runtime_error(std::string("Native terrain program: ")+log.data());
            }
            clipLocation_=gl_.GetUniformLocation(program_,"uClipFromPackedPosition");
            countLocation_=gl_.GetUniformLocation(program_,"uStripCount");
            vertexMapLocation_=gl_.GetUniformLocation(program_,"uVertexStripMapBase");
            modeLocation_=gl_.GetUniformLocation(program_,"uPreview");
            perspectiveLocation_=gl_.GetUniformLocation(program_,"uPerspective");
            scaleLocation_=gl_.GetUniformLocation(program_,"uMapScale");
            viewportOriginLocation_=gl_.GetUniformLocation(program_,"uViewportOrigin");
            viewportSizeLocation_=gl_.GetUniformLocation(program_,"uViewportSize");
            depthModeLocation_=gl_.GetUniformLocation(program_,"uSharedDepth16");
            fogDistancesLocation_=gl_.GetUniformLocation(program_,"uFogDistances");
            fogColorLocation_=gl_.GetUniformLocation(program_,"uFogColor");
            alphaModeLocation_=gl_.GetUniformLocation(program_,"uAlphaMode");
            alphaReferenceLocation_=gl_.GetUniformLocation(program_,"uAlphaReference");
            if (clipLocation_<0 || countLocation_<0 || modeLocation_<0 || vertexMapLocation_<0 ||
                perspectiveLocation_<0 || scaleLocation_<0 || viewportOriginLocation_<0 || viewportSizeLocation_<0 || depthModeLocation_<0 || fogDistancesLocation_<0 || fogColorLocation_<0 || alphaModeLocation_<0 || alphaReferenceLocation_<0)
                throw std::runtime_error("Native terrain uniforms missing");
            gl_.GenBuffers(4,buffers_);
            gl_.GenVertexArrays(1,&vao_);
            if (!buffers_[0] || !buffers_[1] || !buffers_[2] || !buffers_[3] || !vao_) throw std::runtime_error("Native terrain GL allocation failed");
        } catch (...) {
            if (vertex) gl_.DeleteShader(vertex);
            if (fragment) gl_.DeleteShader(fragment);
            release();
            throw;
        }
        gl_.DeleteShader(vertex); gl_.DeleteShader(fragment);
    }
    ~Renderer() { release(); }
    Renderer(const Renderer&)=delete;
    Renderer& operator=(const Renderer&)=delete;

    uint64_t uploads() const noexcept { return uploads_; }

    // Optional origins are verified signed Q4 per-strip cluster origins.
    // No origin guess is made; absent origins mean raw-coordinate diagnostic.
    void setResource(std::span<const uint8_t> bytes, std::span<const ::native_terrain::Strip> strips,
                     std::span<const std::array<I,3>> packedOrigins={},
                     std::span<const MaterialBinding> materials={},
                     std::span<const U> materialIds={},
                     std::span<const uint8_t> colorStrides={}) {
        if (!packedOrigins.empty() && packedOrigins.size()!=strips.size())
            throw std::runtime_error("Missing native terrain cluster origin");
        if (bytes.empty() || bytes.size()>(std::numeric_limits<U>::max)()-3 ||
            strips.empty() || strips.size()>static_cast<size_t>((std::numeric_limits<I>::max)()))
            throw std::runtime_error("Invalid native terrain resource size");
        if(!colorStrides.empty() && colorStrides.size()!=strips.size())
            throw std::runtime_error("Missing native terrain packed color stride");
        if(!materialIds.empty() && materialIds.size()!=strips.size())
            throw std::runtime_error("Missing native terrain strip material selection");
        std::vector<MaterialMeta> materialMetadata;
        std::vector<ChunkMeta> chunkMetadata;
        auto appendChunks=[&](const ::native_terrain::TextureResource& r,uint64_t expected) {
            if(r.chunks.empty() || r.chunks.size()>UINT32_MAX-chunkMetadata.size())
                throw std::runtime_error("Invalid native terrain texture chunk array");
            U first=static_cast<U>(chunkMetadata.size());uint64_t total=0;
            for(const auto& c:r.chunks) {
                if(!c.size || !::native_terrain::fits(c.offset,c.size,bytes.size()) ||
                   total+c.size>expected || total+c.size>UINT32_MAX)
                    throw std::runtime_error("Invalid native terrain texture byte range");
                chunkMetadata.push_back({c.offset,c.size,static_cast<U>(total),0});
                total+=c.size;
            }
            if(total!=expected)throw std::runtime_error("Incomplete native terrain texture bytes");
            return std::array<U,2>{first,static_cast<U>(r.chunks.size())};
        };
        for(const auto& m:materials) {
            using Format=::native_terrain::TextureFormat;
            if(m.dynamicWater){
                materialMetadata.push_back({{256,256,32,(m.linearFilter?1u:0u)|(m.clampU?2u:0u)|(m.clampV?4u:0u)}, {0,0,0,0}});
                continue;
            }
            const auto& t=m.texture;const auto& pal=m.palette;
            bool small=t.format==Format::Index4;
            if((!small && t.format!=Format::Index8) || pal.format!=Format::Rgba32Palette ||
               !t.width || !t.height || t.width>32768 || t.height>32768 || (t.width&(t.width-1)) || (t.height&(t.height-1)) ||
               uint64_t(t.width)*t.height>UINT32_MAX ||
               uint64_t(pal.width)*pal.height!=(small?16u:256u))
                throw std::runtime_error("Invalid native terrain indexed material");
            auto texture=appendChunks(t,small?(uint64_t(t.width)*t.height+1)/2:uint64_t(t.width)*t.height);
            auto palette=appendChunks(pal,small?64:1024);
            materialMetadata.push_back({{t.width,t.height,small?4u:8u,(m.linearFilter?1u:0u)|(m.clampU?2u:0u)|(m.clampV?4u:0u)},
                                        {texture[0],texture[1],palette[0],palette[1]}});
        }
        // Keep valid nonzero buffer allocations even for geometry-only resources.
        if(materialMetadata.empty())materialMetadata.emplace_back();
        if(chunkMetadata.empty())chunkMetadata.emplace_back();
        for(U id:materialIds)if(id!=UINT32_MAX && id>=materials.size())
            throw std::runtime_error("Unknown native terrain material index");
        std::vector<StripMeta> metadata;
        std::vector<I> firsts, counts;
        std::vector<DescriptorRange> descriptorRanges;
        metadata.reserve(strips.size()); firsts.reserve(strips.size()); counts.reserve(strips.size());
        U first{};
        for (const auto& strip: strips) {
            const U count=strip.vertexCount;
            if (count<3 || count>45 || count>static_cast<U>((std::numeric_limits<I>::max)())-first)
                throw std::runtime_error("Invalid native terrain draw count");
            validateAttribute(strip.positionOffset,6,count,bytes.size());
            if(strip.vectorOffset!=UINT32_MAX)validateAttribute(strip.vectorOffset,6,count,bytes.size());
            validateAttribute(strip.uvOffset,4,count,bytes.size());
            const U colorStride=colorStrides.empty()?3u:colorStrides[metadata.size()];
            if(colorStride!=3 && colorStride!=4)throw std::runtime_error("Invalid native terrain color stride");
            validateAttribute(strip.rgbOffset,colorStride,count,bytes.size());
            std::array<I,4> origin{};
            if (!packedOrigins.empty()) {
                const auto& xyz=packedOrigins[metadata.size()];
                for (I v: xyz)
                    if (v<(std::numeric_limits<I>::min)()+32768 ||
                        v>(std::numeric_limits<I>::max)()-32767)
                        throw std::runtime_error("Native terrain packed origin overflow");
                origin={xyz[0],xyz[1],xyz[2],1};
            }
            // The verified parser emits strips in descriptor order. Store
            // the draw-command range, not a second copy of vertex data.
            if (descriptorRanges.empty() || descriptorRanges.back().descriptor!=strip.descriptor) {
                if (!descriptorRanges.empty() && descriptorRanges.back().descriptor>strip.descriptor)
                    throw std::runtime_error("Native terrain descriptors not in source order");
                descriptorRanges.push_back({strip.descriptor,static_cast<U>(metadata.size()),0});
            }
            ++descriptorRanges.back().stripCount;
            const U sourceMaterial=materialIds.empty()?UINT32_MAX:materialIds[metadata.size()];
            const bool materialValid=sourceMaterial!=UINT32_MAX;
            descriptorRanges.back().materials.include(materialValid,materialValid&&materials[sourceMaterial].dynamicWater);
            metadata.push_back({
                {strip.positionOffset,strip.vectorOffset,strip.uvOffset,strip.rgbOffset},
                {6,strip.vectorOffset==UINT32_MAX?0u:6u,4,colorStride},
                {first,count,strip.tagFlags,materialIds.empty()?UINT32_MAX:materialIds[metadata.size()]},
                origin});
            firsts.push_back(static_cast<I>(first));
            counts.push_back(static_cast<I>(count));
            first+=count;
        }
        std::vector<U> words((bytes.size()+3)/4);
        std::memcpy(words.data(),bytes.data(),bytes.size());
        static const bool vertexMapEnabled=[](){auto* q=std::getenv("DRAKENGARD_NATIVE_TERRAIN_VERTEX_MAP");return q&&q[0]=='1'&&!q[1];}();
        const U mapBase=vertexMapEnabled?appendNativeTerrainVertexMap(words,firsts,counts):nativeTerrainNoVertexMap;
        const size_t mapEnd=words.size(); // exact raw + vertex lookup extent
        static const bool rgbaCacheEnabled=[](){auto* q=std::getenv("DRAKENGARD_NATIVE_TERRAIN_RGBA_CACHE");return q&&q[0]=='1'&&!q[1];}();
        size_t rgbaStatic=0,rgbaCached=0,rgbaTexels=0;
        if(rgbaCacheEnabled){
            // Reserve at most the guaranteed SSBO budget once; failed reserve
            // merely leaves per-material append/fallback unchanged.
            size_t reserveWords=mapEnd;
            if(mapEnd<=nativeTerrainRgbaMaxWords){
                for(const auto& m:materials)if(!m.dynamicWater){const uint64_t n=uint64_t(m.texture.width)*m.texture.height;if(n<=nativeTerrainRgbaMaxWords-reserveWords)reserveWords+=size_t(n);}
                if(reserveWords>mapEnd)try{words.reserve(reserveWords);}catch(...){}
            }
            for(size_t j=0;j<materials.size();++j){const auto& m=materials[j];if(m.dynamicWater)continue;++rgbaStatic;
                const U cache=appendNativeTerrainRgbaCache(words,bytes,m.texture,m.palette);
                if(cache==nativeTerrainNoRgbaCache)continue;
                // Low 3 bits are existing filter/clamp flags; bit3 marks
                // the direct packed address above bit3. Raw ranges unchanged.
                materialMetadata[j].description[3]|=8u|(cache<<4u);
                ++rgbaCached;rgbaTexels+=size_t(m.texture.width)*m.texture.height;
            }
        }
        I previous{}; gl_.GetIntegerv(kSsboBinding,&previous);
        ready_=false;
        gl_.BindBuffer(kSsbo,buffers_[0]); gl_.BufferData(kSsbo,words.size()*sizeof(U),words.data(),kStaticDraw);
        gl_.BindBuffer(kSsbo,buffers_[1]); gl_.BufferData(kSsbo,metadata.size()*sizeof(StripMeta),metadata.data(),kStaticDraw);
        gl_.BindBuffer(kSsbo,buffers_[2]); gl_.BufferData(kSsbo,materialMetadata.size()*sizeof(MaterialMeta),materialMetadata.data(),kStaticDraw);
        gl_.BindBuffer(kSsbo,buffers_[3]); gl_.BufferData(kSsbo,chunkMetadata.size()*sizeof(ChunkMeta),chunkMetadata.data(),kStaticDraw);
        gl_.BindBuffer(kSsbo,static_cast<U>(previous));
        if (const Enum error=gl_.GetError(); error!=0)
            throw std::runtime_error("Native terrain buffer upload GL error "+std::to_string(error));
        firsts_=std::move(firsts); counts_=std::move(counts);vertexMapBase_=mapBase;rgbaCacheAllStatic_=rgbaCached>0&&rgbaCached==rgbaStatic;
        descriptorRanges_=std::move(descriptorRanges);
        stripMaterials_.assign(strips.size(),UINT32_MAX);
        if(!materialIds.empty())std::copy(materialIds.begin(),materialIds.end(),stripMaterials_.begin());
        dynamicMaterials_.clear();for(const auto& m:materials)dynamicMaterials_.push_back(m.dynamicWater);
        hasOrigins_=!packedOrigins.empty();
        ready_=true;
        ++uploads_;
        if(vertexMapBase_!=nativeTerrainNoVertexMap){std::fprintf(stderr,"[native-terrain-vertex-map-upload] strips=%zu vertices=%u packed_words=%u ssbo_words=%zu exact=1 actual_ssbo_words=%zu\n",firsts_.size(),first,vertexMapBase_,mapEnd,words.size());}
        if(rgbaCached)std::fprintf(stderr,"[native-terrain-rgba-cache-upload] cached=%zu static_total=%zu texels=%zu prefix_words=%zu ssbo_words=%zu exact=1\n",rgbaCached,rgbaStatic,rgbaTexels,mapEnd,words.size());
    }

    // Full-map diagnostics only; gameplay should provide exact verified
    // descriptor selections from source pass/LOD state.
    void draw(U framebuffer, I width, I height,
              const std::array<F,16>& clipFromPosition, Preview preview=Preview::Rgb) {
        drawSubmitted(framebuffer,width,height,clipFromPosition,preview,firsts_,counts_);
    }

    // One resident resource can serve distinct pass/LOD/material batches.
    // The adapter provides exact verified descriptor IDs in submission order;
    // no guessing from raw state words, sorting, CPU frustum/LOD calculation,
    // or static resource reupload. An empty selection means draw nothing.
    // Future fully-native culling can generate equivalent indirect commands
    // on GPU rather than obtaining this explicit list from a transition hook.
    void drawDescriptors(U framebuffer, I width, I height,
                         const std::array<F,16>& clipFromPosition,
                         std::span<const U> descriptors, Preview preview=Preview::Rgb) {
        drawSelected(framebuffer,width,height,clipFromPosition,descriptors,preview,nullptr);
    }
    // Caller selects only verified type-0x400 descriptors, and supplies the
    // real camera and scissor/viewport state; this probe does not infer either.
    void drawDescriptorsProjected(U framebuffer,I width,I height,const Perspective& view,
                                  std::span<const U> descriptors,Preview preview=Preview::Rgb,
                                  DepthMode depth=DepthMode::LegacyDiagnostic24, AlphaMode alpha=AlphaMode::OpaqueDiagnostic,
                                  ClipMode clipping=ClipMode::ExistingDiagnostic,U waterTexture=0) {
        drawSelected(framebuffer,width,height,view.projection,descriptors,preview,&view,depth,alpha,clipping,waterTexture);
    }

    // Opt-in ordered sequence. No caller GL draws/state mutations inside this
    // scope; each draw can select only an alpha mode and dynamic water handle.
    // Fixed camera/projection/FBO/filter/depth is intentionally enforced.
    class ProjectedSequence {
        Renderer& renderer_;
        U framebuffer_;I width_,height_;Perspective view_;Preview preview_;DepthMode depth_;ClipMode clip_;
        std::optional<DrawScope> scope_;
    public:
        ProjectedSequence(Renderer& r,U framebuffer,I width,I height,const Perspective& view,Preview preview,DepthMode depth,ClipMode clip)
            :renderer_(r),framebuffer_(framebuffer),width_(width),height_(height),view_(view),preview_(preview),depth_(depth),clip_(clip){}
        ProjectedSequence(const ProjectedSequence&)=delete;ProjectedSequence& operator=(const ProjectedSequence&)=delete;
        void draw(std::span<const U> descriptors,AlphaMode alpha,U water=0){
            if(descriptors.empty())return;
            if(!scope_)scope_.emplace(renderer_.gl_);
            renderer_.drawSelected(framebuffer_,width_,height_,view_.projection,descriptors,preview_,&view_,depth_,alpha,clip_,water,&*scope_);
        }
    };

private:
    void drawSelected(U framebuffer,I width,I height,const std::array<F,16>& clipFromPosition,
                      std::span<const U> descriptors,Preview preview,const Perspective* view,DepthMode depth=DepthMode::LegacyDiagnostic24,AlphaMode alpha=AlphaMode::OpaqueDiagnostic,
                      ClipMode clipping=ClipMode::ExistingDiagnostic,U waterTexture=0,DrawScope* shared=nullptr) {
        std::vector<I> firsts, counts;
        // Each descriptor contributes at least one source strip. Preserve
        // repeated or nonmonotone descriptor requests in caller order.
        if(descriptors.size()<=static_cast<size_t>((std::numeric_limits<I>::max)())){firsts.reserve(descriptors.size());counts.reserve(descriptors.size());}
        NativeTerrainMaterialSummary materials;
        for (U id: descriptors) {
            const auto* it=findNativeTerrainDrawRange(descriptorRanges_,id);
            if (!it)
                throw std::runtime_error("Unknown or unsupported native terrain draw descriptor "+std::to_string(id));
            if (it->stripCount>static_cast<size_t>((std::numeric_limits<I>::max)())-firsts.size())
                throw std::runtime_error("Too many native terrain selected strips");
            const auto begin=it->firstStrip, end=begin+it->stripCount;
            firsts.insert(firsts.end(),firsts_.begin()+begin,firsts_.begin()+end);
            counts.insert(counts.end(),counts_.begin()+begin,counts_.begin()+end);
            materials.include(it->materials);
        }
        drawSubmitted(framebuffer,width,height,clipFromPosition,preview,firsts,counts,view,depth,alpha,clipping,waterTexture,shared,materials);
    }

private:
    // Column-major clip transform is a required explicit input (raw or
    // decoded world units depending on resource origin metadata). No guessed
    // camera extraction or PS2 depth mapping.
    void drawSubmitted(U framebuffer, I width, I height,
                       const std::array<F,16>& clipFromPosition, Preview preview,
                       std::span<const I> submittedFirsts,std::span<const I> submittedCounts,const Perspective* view=nullptr,
                       DepthMode depth=DepthMode::LegacyDiagnostic24,AlphaMode alpha=AlphaMode::OpaqueDiagnostic,
                       ClipMode clipping=ClipMode::ExistingDiagnostic,U waterTexture=0,DrawScope* shared=nullptr,
                       std::optional<NativeTerrainMaterialSummary> selectedMaterials=std::nullopt) {
        const bool nativeClip=clipping==ClipMode::HomogeneousGpuDiagnostic;
        if (!ready_ || width<=0 || height<=0 ||
            !std::all_of(clipFromPosition.begin(),clipFromPosition.end(),[](F x){return std::isfinite(x);}) ||
            static_cast<U>(preview)>6u || static_cast<U>(alpha)>3u || static_cast<U>(clipping)>1u ||
            (nativeClip&&(!view||depth!=DepthMode::SharedOrdinary16||preview==Preview::Normal)) ||
            (alpha!=AlphaMode::OpaqueDiagnostic&&static_cast<U>(preview)<3u) ||
            ((alpha==AlphaMode::BlendDepthFailColor||alpha==AlphaMode::BlendDepthPass)&&!view) ||
            (static_cast<U>(preview)>=5u&&(!view||!::native_terrain::validFog(view->fog))) || static_cast<U>(depth)>1u ||
            (depth==DepthMode::SharedOrdinary16&&!view) ||
            submittedFirsts.size()!=submittedCounts.size() ||
            submittedFirsts.size()>static_cast<size_t>((std::numeric_limits<I>::max)()))
            throw std::runtime_error("Invalid native terrain draw input");
        if(view) {
            const auto finite=[](const auto& a){return std::all_of(a.begin(),a.end(),[](F v){return std::isfinite(v);});};
            if(!hasOrigins_ || !finite(view->mapScale) || !finite(view->viewportOrigin) || !finite(view->viewportSize) ||
               view->viewportSize[0]<=0 || view->viewportSize[1]<=0)
                throw std::runtime_error("Invalid native terrain perspective state");
        }
        if (submittedFirsts.empty()) return;
        if(nativeClip)ensureClipProgram();
        bool needsWater=false;
        if(static_cast<U>(preview)>=3u){
            // Only drawSelected supplies this summary, from the exact same
            // immutable ranges used to construct firsts/counts above. Generic
            // draw-all/standalone callers retain legacy per-strip validation.
            if(selectedMaterials){
                if(!selectedMaterials->allMaterials)throw std::runtime_error("Selected native terrain strip lacks a verified material binding");
                needsWater=selectedMaterials->anyWater;
            }else for(I first:submittedFirsts) {
                const auto it=std::lower_bound(firsts_.begin(),firsts_.end(),first);
                if(it==firsts_.end() || *it!=first || stripMaterials_[size_t(it-firsts_.begin())]==UINT32_MAX)
                    throw std::runtime_error("Selected native terrain strip lacks a verified material binding");
                needsWater|=bool(dynamicMaterials_[stripMaterials_[size_t(it-firsts_.begin())]]);
            }
        }
        if(needsWater&&!waterTexture)throw std::runtime_error("Selected native water material has no generated texture");
        std::optional<DrawScope> local;
        if(!shared){local.emplace(gl_);shared=&*local;}
        if(needsWater)shared->bindWater(waterTexture);
        const bool configure=!shared->configured;
        const bool alphaChanged=configure||shared->lastAlpha!=alpha;
        const auto location=[&](I legacy,size_t index){return nativeClip?clipUniforms_[index]:legacy;};
        if(configure){
            gl_.BindFramebuffer(kDrawFramebuffer,framebuffer);
            gl_.Viewport(0,0,width,height);
            gl_.Enable(kDepthTest); gl_.DepthFunc(depth==DepthMode::SharedOrdinary16?0x0203:0x0201);
            gl_.Disable(kCullFace);
            gl_.BindVertexArray(vao_); gl_.UseProgram(nativeClip?clipProgram_:program_);
            for (U i=0;i<4;++i) gl_.BindBufferBase(kSsbo,i,buffers_[i]);
            gl_.UniformMatrix4fv(location(clipLocation_,0),1,0,clipFromPosition.data());
            gl_.Uniform1ui(location(perspectiveLocation_,3),view?1u:0u);
            gl_.Uniform1ui(location(depthModeLocation_,7),depth==DepthMode::SharedOrdinary16?1u:0u);
            gl_.Uniform1ui(location(alphaReferenceLocation_,11),view?view->alphaReference:0u);
            if(view) {
                gl_.Uniform3fv(location(scaleLocation_,4),1,view->mapScale.data());
                gl_.Uniform2fv(location(viewportOriginLocation_,5),1,view->viewportOrigin.data());
                gl_.Uniform2fv(location(viewportSizeLocation_,6),1,view->viewportSize.data());
                const std::array<F,2> fogDistances{view->fog.nearDistance,view->fog.farDistance};
                const std::array<F,3> fogColor{F(view->fog.color[0]),F(view->fog.color[1]),F(view->fog.color[2])};
                gl_.Uniform2fv(location(fogDistancesLocation_,8),1,fogDistances.data());
                gl_.Uniform3fv(location(fogColorLocation_,9),1,fogColor.data());
            }
            gl_.Uniform1ui(location(countLocation_,1),static_cast<U>(firsts_.size()));
            gl_.Uniform1ui(location(vertexMapLocation_,12),vertexMapBase_);
            gl_.Uniform1ui(location(modeLocation_,2),static_cast<U>(preview));
        }
        if(alphaChanged){
            // Preserve each original FB_ONLY low/high operation. Only
            // suppress an actually identical GL state transition inside
            // the explicitly fixed-parameter scope.
            const auto writesDepth=[](AlphaMode a){return a==AlphaMode::OpaqueDiagnostic||a==AlphaMode::BlendDepthPass;};
            const auto writesAlpha=[](AlphaMode a){return a!=AlphaMode::RgbOnlyBlend;};
            const auto blends=[](AlphaMode a){return a!=AlphaMode::OpaqueDiagnostic;};
            if(configure||writesDepth(alpha)!=writesDepth(shared->lastAlpha))gl_.DepthMask(writesDepth(alpha)?1:0);
            if(configure||writesAlpha(alpha)!=writesAlpha(shared->lastAlpha))gl_.ColorMask(1,1,1,writesAlpha(alpha)?1:0);
            if(configure||blends(alpha)!=blends(shared->lastAlpha)){
                if(blends(alpha)){
                    gl_.Enable(kBlend);gl_.BlendEquationSeparate(0x8006,0x8006);
                    gl_.BlendFuncSeparate(0x8589,0x88fb,1,0); // SRC1_ALPHA / ONE_MINUS_SRC1_ALPHA
                }else gl_.Disable(kBlend);
            }
            gl_.Uniform1ui(location(alphaModeLocation_,10),static_cast<U>(alpha));
            shared->lastAlpha=alpha;
        }
        shared->configured=true;
        // gl_VertexID refers to the original flattened resource domain, so
        // uStripCount intentionally remains the *full* metadata table size.
        gl_.MultiDrawArrays(0x0005,submittedFirsts.data(),submittedCounts.data(),
                           static_cast<I>(submittedCounts.size()));
        if (const Enum error=gl_.GetError(); error!=0)
            throw std::runtime_error("Native terrain draw GL error "+std::to_string(error));
        // Proof only when every static material in this resident resource
        // is cached and this actual successful draw has no water material.
        if(rgbaCacheAllStatic_&&!needsWater&&static_cast<U>(preview)>=3u){static thread_local uint64_t draws{},strips{};++draws;strips+=submittedCounts.size();if(draws<=8||draws%120000==0)std::fprintf(stderr,"[native-terrain-rgba-cache-draw] draws=%llu strips=%llu exact=1\n",(unsigned long long)draws,(unsigned long long)strips);}
        if(vertexMapBase_!=nativeTerrainNoVertexMap){static thread_local uint64_t draws{},strips{};++draws;strips+=submittedCounts.size();if(draws<=8||draws%120000==0)std::fprintf(stderr,"[native-terrain-vertex-map-draw] draws=%llu strips=%llu exact=1\n",(unsigned long long)draws,(unsigned long long)strips);}
    }
};
#undef TERRAIN_GL_CALL
} // namespace drakengard::native_terrain

