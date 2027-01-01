#pragma once

#include "native_mesh.h"
#include "native_material.h"
#include "native_model_projection.h"
#include "native_actor_lighting.h"
#include "native_actor_sampling.h"
#include "native_actor_rect_sampling.h"
#include "native_actor_material.h"
#include "native_scene_depth.h"
#include "native_actor_overlay.h"
#include "native_actor_overlay_blend.h"
#include "native_actor_fast_blend_plan.h"
#include "native_actor_immutable_residency.h"
#include "native_actor_special_lighting.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <exception>
#include <limits>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace drakengard {
void* gpuProc(const char* name);
}

namespace drakengard::native_model {
#if defined(_WIN32)
#define DRAKENGARD_NATIVE_GL_CALL __stdcall
#else
#define DRAKENGARD_NATIVE_GL_CALL
#endif
// Shared16Diagnostic is only for a shared scene target cleared to 1.0.
// It matches ordinary in-range GS Z ordering; high-Z/ADC and nonordinary
// material/depth-write branches are still diagnostic, not native parity.
enum class DepthMode { LegacyDiagnostic, Shared16Diagnostic };
enum class StripPassKind : uint32_t { Opaque=1, Flag8Base=2, Flag8Overlay=3, DeferredType1=4, Diagnostic=5, SpecialOpaque=6, SpecialDiagnostic=SpecialOpaque };
struct StripPass {
    StripPassKind kind{};
    uint32_t stripIndex{}, material{}, test{};
    uint8_t alpha{};
    std::array<int32_t,4> colorAdd{};
    uint32_t colorTexture{};
    NativeActorOverlayColorCopy* scratch{};
    NativeActorFastBlendRoute fastBlend{NativeActorFastBlendRoute::Existing};
};
class Renderer {
    using Enum = uint32_t;
    using UInt = uint32_t;
    using Int = int32_t;
    using Size = int32_t;
    using Bitfield = uint32_t;
    using Float = float;
    using Char = char;
    using GenBuffers = void (DRAKENGARD_NATIVE_GL_CALL*)(Size, UInt*);
    using BindBuffer = void (DRAKENGARD_NATIVE_GL_CALL*)(Enum, UInt);
    using BufferData = void (DRAKENGARD_NATIVE_GL_CALL*)(Enum, ptrdiff_t, const void*, Enum);
    using BindBufferBase = void (DRAKENGARD_NATIVE_GL_CALL*)(Enum, UInt, UInt);
    using DeleteBuffers = void (DRAKENGARD_NATIVE_GL_CALL*)(Size, const UInt*);
    using CreateShader = UInt (DRAKENGARD_NATIVE_GL_CALL*)(Enum);
    using ShaderSource = void (DRAKENGARD_NATIVE_GL_CALL*)(UInt, Size, const Char* const*, const Int*);
    using CompileShader = void (DRAKENGARD_NATIVE_GL_CALL*)(UInt);
    using GetShaderiv = void (DRAKENGARD_NATIVE_GL_CALL*)(UInt, Enum, Int*);
    using GetShaderInfoLog = void (DRAKENGARD_NATIVE_GL_CALL*)(UInt, Size, Size*, Char*);
    using DeleteShader = void (DRAKENGARD_NATIVE_GL_CALL*)(UInt);
    using CreateProgram = UInt (DRAKENGARD_NATIVE_GL_CALL*)();
    using AttachShader = void (DRAKENGARD_NATIVE_GL_CALL*)(UInt, UInt);
    using LinkProgram = void (DRAKENGARD_NATIVE_GL_CALL*)(UInt);
    using GetProgramiv = void (DRAKENGARD_NATIVE_GL_CALL*)(UInt, Enum, Int*);
    using GetProgramInfoLog = void (DRAKENGARD_NATIVE_GL_CALL*)(UInt, Size, Size*, Char*);
    using DeleteProgram = void (DRAKENGARD_NATIVE_GL_CALL*)(UInt);
    using UseProgram = void (DRAKENGARD_NATIVE_GL_CALL*)(UInt);
    using GetUniformLocation = Int (DRAKENGARD_NATIVE_GL_CALL*)(UInt, const Char*);
    using Uniform1ui = void (DRAKENGARD_NATIVE_GL_CALL*)(Int, UInt);
    using Uniform2fv = void (DRAKENGARD_NATIVE_GL_CALL*)(Int, Size, const Float*);
    using UniformMatrix4fv = void (DRAKENGARD_NATIVE_GL_CALL*)(Int, Size, uint8_t, const Float*);
    using DepthFunc = void (DRAKENGARD_NATIVE_GL_CALL*)(Enum);
    using DispatchCompute = void (DRAKENGARD_NATIVE_GL_CALL*)(UInt, UInt, UInt);
    using MemoryBarrier = void (DRAKENGARD_NATIVE_GL_CALL*)(Bitfield);
    using Uniform4iv = void (DRAKENGARD_NATIVE_GL_CALL*)(Int, Size, const Int*);
    using ActiveTexture = void (DRAKENGARD_NATIVE_GL_CALL*)(Enum);
    using BindTexture = void (DRAKENGARD_NATIVE_GL_CALL*)(Enum, UInt);
    using DepthMask = void (DRAKENGARD_NATIVE_GL_CALL*)(uint8_t);
    using ColorMask = void (DRAKENGARD_NATIVE_GL_CALL*)(uint8_t,uint8_t,uint8_t,uint8_t);
    using BlendFuncSeparate = void (DRAKENGARD_NATIVE_GL_CALL*)(Enum,Enum,Enum,Enum);
    using BlendEquationSeparate = void (DRAKENGARD_NATIVE_GL_CALL*)(Enum,Enum);
    using GetStringi = const uint8_t* (DRAKENGARD_NATIVE_GL_CALL*)(Enum,UInt);
    using TextureBarrierFn = void (DRAKENGARD_NATIVE_GL_CALL*)();
    using GetFramebufferAttachmentParameteriv = void (DRAKENGARD_NATIVE_GL_CALL*)(Enum,Enum,Enum,Int*);
    using MultiDrawArrays = void (DRAKENGARD_NATIVE_GL_CALL*)(Enum, const Int*, const Size*, Size);
    using GenVertexArrays = void (DRAKENGARD_NATIVE_GL_CALL*)(Size, UInt*);
    using BindVertexArray = void (DRAKENGARD_NATIVE_GL_CALL*)(UInt);
    using DeleteVertexArrays = void (DRAKENGARD_NATIVE_GL_CALL*)(Size, const UInt*);
    using GetIntegerv = void (DRAKENGARD_NATIVE_GL_CALL*)(Enum, Int*);
    using GetIntegeri_v = void (DRAKENGARD_NATIVE_GL_CALL*)(Enum, UInt, Int*);
    using IsEnabled = uint8_t (DRAKENGARD_NATIVE_GL_CALL*)(Enum);
    using Enable = void (DRAKENGARD_NATIVE_GL_CALL*)(Enum);
    using Disable = void (DRAKENGARD_NATIVE_GL_CALL*)(Enum);
    using Viewport = void (DRAKENGARD_NATIVE_GL_CALL*)(Int, Int, Size, Size);
    using BindFramebuffer = void (DRAKENGARD_NATIVE_GL_CALL*)(Enum, UInt);

    struct Api {
#define LOAD(name) name name##Fn = reinterpret_cast<name>(drakengard::gpuProc("gl" #name))
        LOAD(GenBuffers); LOAD(BindBuffer); LOAD(BufferData); LOAD(BindBufferBase);
        LOAD(DeleteBuffers); LOAD(CreateShader); LOAD(ShaderSource); LOAD(CompileShader);
        LOAD(GetShaderiv); LOAD(GetShaderInfoLog); LOAD(DeleteShader); LOAD(CreateProgram);
        LOAD(AttachShader); LOAD(LinkProgram); LOAD(GetProgramiv); LOAD(GetProgramInfoLog);
        LOAD(DeleteProgram); LOAD(UseProgram); LOAD(GetUniformLocation); LOAD(Uniform1ui);
        LOAD(Uniform2fv); LOAD(UniformMatrix4fv); LOAD(DepthFunc);
        LOAD(DispatchCompute); LOAD(MemoryBarrier); LOAD(MultiDrawArrays);
        LOAD(GenVertexArrays); LOAD(BindVertexArray); LOAD(DeleteVertexArrays);
        LOAD(GetIntegerv); LOAD(GetIntegeri_v); LOAD(IsEnabled); LOAD(Enable); LOAD(Disable);
        LOAD(Viewport); LOAD(BindFramebuffer); LOAD(Uniform4iv); LOAD(ActiveTexture); LOAD(BindTexture); LOAD(DepthMask); LOAD(ColorMask); LOAD(BlendFuncSeparate); LOAD(BlendEquationSeparate); LOAD(GetFramebufferAttachmentParameteriv);
#undef LOAD
    };

    static constexpr Enum kSsbo = 0x90D2, kDynamicDraw = 0x88E8, kStaticDraw = 0x88E4;
    static constexpr Enum kComputeShader = 0x91B9, kShaderStorageBarrier = 0x2000;
    static constexpr Enum kDrawFramebuffer = 0x8CA9, kReadFramebuffer = 0x8CA8;
    static constexpr Enum kDrawFramebufferBinding = 0x8CA6, kReadFramebufferBinding = 0x8CAA;
    static constexpr Enum kShaderStorageBinding = 0x90D3, kCurrentProgram = 0x8B8D;
    static constexpr Enum kVertexArrayBinding = 0x85B5, kViewport = 0x0BA2;
    static constexpr Enum kDepthTest = 0x0B71, kCullFace = 0x0B44;
    static constexpr Enum kTriangleStrip = 0x0005;

    struct Ref { UInt pairOffset, vertexBase, uvBase, material, winding, modelFlags, groupFlags, reserved2; };
    struct BlockMeta { UInt first, count, positions, normals; };
    struct ComponentMeta { UInt boneIds, weights, reserved0, reserved1; };
    struct TextureMeta {
        UInt texel, palette, width, height;
        UInt logicalWidth, logicalHeight, verifiedRect, reserved;
    };
    static_assert(sizeof(Ref) == 32 && sizeof(BlockMeta) == 16 &&
                  sizeof(ComponentMeta) == 16 && sizeof(TextureMeta) == 32);

    Api* api_{};
    UInt computeProgram_{}, drawProgram_{}, sharedDepthProgram_{}, fastSharedDepthProgram_{}, vao_{}, buffers_[8]{};
    bool fastUnavailable_{},barrierChecked_{};TextureBarrierFn textureBarrier_{};
    Int computeBlocks_{-1}, computeVertices_{-1};
    struct DrawUniforms {
        Int blocks{-1}, materials{-1}, poseCount{-1}, projection{-1};
        Int camera{-1}, scale{-1}, origin{-1}, size{-1};
        Int lighting{-1}, light{-1}, color{-1};
        Int passKind{-1}, passMaterial{-1}, passTest{-1}, passAlpha{-1}, passAdd{-1}, failPass{-1}, fastBlend{-1}, impostorFog{-1},depthClass{-1};
    } legacyUniforms_, sharedDepthUniforms_, fastSharedDepthUniforms_;
    // Owned exact snapshots avoid stale reuse when a caller mutates a span
    // in place, changes the parsed topology, or reuses its allocation.
    struct GeometryResource {
        bool valid{}, boundsReady{};
        std::shared_ptr<const NativeActorSceneMesh> source;
        std::vector<uint8_t> bytes;
        NativeMesh mesh;
        std::vector<Int> firsts;
        std::vector<Size> counts;
        UInt blockCount{}, vertexCount{};
    } geometry_;
    struct MaterialResource {
        bool valid{};
        std::shared_ptr<const NativeActorSceneMaterial> source;
        std::vector<uint8_t> bytes;
        UInt textureCount{};
    } materials_;

public:
    struct ResourceStats {
        uint64_t geometryUploads{}, materialUploads{}, poseUploads{}, boundsComputes{};
        uint64_t fastDirectStrips{}, barrierTriangles{}, colorCopyTriangles{}, setupBatches{}, mergedStrips{};
    };
private:
    ResourceStats stats_{};
    std::vector<uint8_t> poseBytes_;
    bool hasProjection_{}, hasLighting_{};
    std::array<float, 16> camera_{}, scale_{}, light_{}, color_{};
    std::array<float, 2> origin_{}, size_{};

    static bool equalBytes(std::span<const uint8_t> bytes, const std::vector<uint8_t>& cached) {
        return bytes.size() == cached.size() && std::equal(bytes.begin(), bytes.end(), cached.begin());
    }

    // Only fields consumed by this renderer participate. Never compare the
    // address or size of the NativeMesh object: its topology is mutable.
    static bool equalTopology(const NativeMesh& a, const NativeMesh& b) {
        if (a.parts.size() != b.parts.size()) return false;
        for (size_t i = 0; i < a.parts.size(); ++i) {
            const auto& x = a.parts[i];
            const auto& y = b.parts[i];
            if (x.vertexCount != y.vertexCount || x.uvDataOffset != y.uvDataOffset ||
                x.modelFlags != y.modelFlags ||
                x.positionBlocks.size() != y.positionBlocks.size() ||
                x.drawGroups.size() != y.drawGroups.size()) return false;
            for (size_t j = 0; j < x.positionBlocks.size(); ++j) {
                const auto& m = x.positionBlocks[j];
                const auto& n = y.positionBlocks[j];
                if (m.vertexCount != n.vertexCount || m.boneIdsOffset != n.boneIdsOffset ||
                    m.positionsOffset != n.positionsOffset || m.normalsOffset != n.normalsOffset ||
                    m.weightsOffset != n.weightsOffset) return false;
            }
            for (size_t j = 0; j < x.drawGroups.size(); ++j) {
                const auto& m = x.drawGroups[j];
                const auto& n = y.drawGroups[j];
                if (m.material != n.material || m.flags != n.flags || m.strips.size() != n.strips.size()) return false;
                for (size_t k = 0; k < m.strips.size(); ++k) {
                    const auto& u = m.strips[k];
                    const auto& v = n.strips[k];
                    if (u.indicesOffset != v.indicesOffset || u.count != v.count ||
                        u.winding != v.winding) return false;
                }
            }
        }
        return true;
    }

    void upload(UInt binding, const void* data, size_t size, Enum usage) {
        api_->BindBufferFn(kSsbo, buffers_[binding]);
        api_->BufferDataFn(kSsbo, static_cast<ptrdiff_t>(size), data, usage);
    }

    void ensureGeometry(std::span<const uint8_t> bytes, const NativeMesh& mesh,
                        const std::shared_ptr<const NativeActorSceneMesh>& source={}) {
        const bool immutable=nativeActorImmutableGeometrySource(source,bytes,mesh);
        if(geometry_.valid&&immutable&&geometry_.source==source)return;
        if (geometry_.valid && equalBytes(bytes, geometry_.bytes) &&
            equalTopology(mesh, geometry_.mesh)){if(immutable)geometry_.source=source;return;}

        GeometryResource next;
        next.bytes.assign(bytes.begin(), bytes.end());
        next.mesh = mesh;
        std::vector<uint32_t> raw((next.bytes.size() + 3) / 4);
        if (!next.bytes.empty()) std::memcpy(raw.data(), next.bytes.data(), next.bytes.size());
        std::vector<Ref> refs;
        std::vector<BlockMeta> blockMeta;
        std::vector<ComponentMeta> componentMeta;
        UInt vertexBase = 0;
        for (const auto& part : next.mesh.parts) {
            UInt localBase = 0;
            for (const auto& block : part.positionBlocks) {
                blockMeta.push_back({vertexBase + localBase, block.vertexCount,
                    static_cast<UInt>(block.positionsOffset), static_cast<UInt>(block.normalsOffset)});
                componentMeta.push_back({static_cast<UInt>(block.boneIdsOffset),
                    static_cast<UInt>(block.weightsOffset), 0, 0});
                localBase += block.vertexCount;
            }
            for (const auto& group : part.drawGroups) for (const auto& strip : group.strips) {
                const UInt first = static_cast<UInt>(refs.size());
                for (UInt j = 0; j < strip.count; ++j) {
                    refs.push_back({static_cast<UInt>(strip.indicesOffset + size_t(j) * 4),
                        vertexBase, static_cast<UInt>(part.uvDataOffset), group.material,
                        strip.winding ? 1u : 0u, part.modelFlags, group.flags, 0});
                }
                next.firsts.push_back(static_cast<Int>(first));
                next.counts.push_back(static_cast<Size>(strip.count));
            }
            vertexBase += part.vertexCount;
        }
        if (!vertexBase || refs.empty() || blockMeta.empty())
            throw std::string("Native mesh has no draw data");
        next.blockCount = static_cast<UInt>(blockMeta.size());
        next.vertexCount = vertexBase;

        // Finish allocations/validation before replacing any resident buffer.
        // If a later operation throws, old snapshots must not claim validity.
        geometry_.valid = false;
        upload(0, raw.data(), raw.size() * sizeof(uint32_t), kStaticDraw);
        upload(1, refs.data(), refs.size() * sizeof(Ref), kStaticDraw);
        upload(2, blockMeta.data(), blockMeta.size() * sizeof(BlockMeta), kStaticDraw);
        const std::array<Int, 6> initial{INT32_MAX, INT32_MAX, INT32_MAX,
                                        INT32_MIN, INT32_MIN, INT32_MIN};
        upload(3, initial.data(), sizeof(initial), kDynamicDraw);
        upload(4, componentMeta.data(), componentMeta.size() * sizeof(ComponentMeta), kStaticDraw);
        next.valid = true;if(immutable)next.source=source;
        geometry_ = std::move(next);
        ++stats_.geometryUploads;
    }

    void ensureMaterials(std::span<const uint8_t> alltx,const std::shared_ptr<const NativeActorSceneMaterial>& source={}) {
        const bool immutable=nativeActorImmutableMaterialSource(source,alltx);
        if(materials_.valid&&immutable&&materials_.source==source)return;
        if (materials_.valid && equalBytes(alltx, materials_.bytes)){if(immutable)materials_.source=source;return;}
        MaterialResource next;
        next.bytes.assign(alltx.begin(), alltx.end());
        std::vector<NativeMaterialTexture> parsed;
        if(!next.bytes.empty()) {
            if(next.bytes.size()>=4 && drakengard::nativeMaterialU32(next.bytes,0)==0x006b7066u) {
                NativeActorMaterialArchive archive;
                if(!drakengard::parseNativeActorMaterials(next.bytes,0,archive))
                    throw std::string("NativeMaterial rejected variable FPK");
                parsed=std::move(archive.textures);
            } else {
                NativeMaterialTable legacy{};
                if(!drakengard::parseNativeMaterial(next.bytes,legacy))
                    throw std::string("NativeMaterial rejected alltx.bin");
                parsed.assign(legacy.begin(),legacy.end());
            }
        }
        next.textureCount=static_cast<UInt>(parsed.size());
        std::vector<uint32_t> words(std::max<size_t>(1, (next.bytes.size() + 3) / 4));
        if (!next.bytes.empty()) std::memcpy(words.data(), next.bytes.data(), next.bytes.size());
        std::vector<TextureMeta> metadata(std::max<size_t>(1,parsed.size()));
        for (size_t i = 0; i < parsed.size(); ++i) {
            const auto& t = parsed[i];
            // The import pitch is the actual uploaded rectangle; TEX0 carries
            // separate logical repeat dimensions. Only the observed H1-sized
            // PSMT8 upload/state family is enabled for rectangular filtering.
            const size_t tex0At=size_t(t.texelOffset)-NativeMaterialTexelOffset+0x38;
            const auto tex0=nativeMaterialU64(next.bytes,tex0At);
            const UInt logicalWidth=1u<<((tex0>>26)&15u), logicalHeight=1u<<((tex0>>30)&15u);
            const bool verifiedRect=t.bitsPerTexel==8u&&t.width==384u && t.height==256u &&
                logicalWidth==512u && logicalHeight==256u && ((tex0>>14)&63u)==6u &&
                ((tex0>>34)&7u)==1u && t.csm1;
            metadata[i] = {t.texelOffset,t.paletteOffset,t.width,t.height,
                           logicalWidth,logicalHeight,verifiedRect?1u:0u,t.bitsPerTexel};
        }
        materials_.valid = false;
        upload(5, words.data(), words.size() * sizeof(uint32_t), kStaticDraw);
        upload(6, metadata.data(), metadata.size()*sizeof(TextureMeta), kStaticDraw);
        next.valid = true;if(immutable)next.source=source;
        materials_ = std::move(next);
        ++stats_.materialUploads;
    }

    static const char* computeSource() {
        return R"GLSL(#version 430 core
layout(local_size_x=64) in;
layout(std430,binding=0) readonly buffer Raw { uint raw[]; };
layout(std430,binding=2) readonly buffer Blocks { uvec4 blockMeta[]; };
layout(std430,binding=3) buffer Bounds { int minX; int minY; int minZ; int maxX; int maxY; int maxZ; };
uniform uint uBlocks; uniform uint uVertices;
uint b8(uint p) { uint w=raw[p>>2]; return (w >> ((p&3u)*8u)) & 255u; }
uint b16(uint p) { return b8(p) | (b8(p+1u)<<8); }
int s16(uint p) { uint x=b16(p); return x>=32768u ? int(x)-65536 : int(x); }
void main() {
    uint id=gl_GlobalInvocationID.x;
    if(id>=uVertices) return;
    for(uint i=0u;i<uBlocks;i++) {
        uvec4 b=blockMeta[i];
        if(id>=b.x && id<b.x+b.y) {
            uint p=b.z+(id-b.x)*6u;
            int x=s16(p), y=s16(p+2u), z=s16(p+4u);
            atomicMin(minX,x); atomicMin(minY,y); atomicMin(minZ,z);
            atomicMax(maxX,x); atomicMax(maxY,y); atomicMax(maxZ,z);
            return;
        }
    }
})GLSL";
    }
    static const char* vertexSource(bool sharedDepth = false) {
        static const std::string source = [] {
            std::string s = "#version 430 core\n";
            s.append(drakengard::nativeModelProjectionGlsl);
            s.append(drakengard::nativeSceneDepthGlsl);
            s.append(drakengard::nativeActorLightingGlsl);
            s.append(drakengard::nativeActorSpecialLightingGlsl);
            s.append(drakengard::nativeActorOverlayGlsl);
            s += R"GLSL(
layout(std430,binding=0) readonly buffer Raw { uint raw[]; };
struct DrawRef { uvec4 source; uvec4 flags; };
layout(std430,binding=1) readonly buffer Refs { DrawRef refs[]; };
layout(std430,binding=2) readonly buffer Blocks { uvec4 blockMeta[]; };
layout(std430,binding=3) readonly buffer Bounds { int minX; int minY; int minZ; int maxX; int maxY; int maxZ; };
layout(std430,binding=4) readonly buffer Components { uvec4 componentMeta[]; };
layout(std430,binding=7) readonly buffer Pose { mat4 bones[]; };
uniform uint uBlocks;
uniform uint uPoseCount;
uniform uint uHasProjection, uHasLighting;
uniform uint uPassKind,uPassMaterial,uPassAlpha;
uniform ivec4 uPassAdd;
uniform mat4 uCamera, uScale, uLight, uColor;
uniform vec2 uOrigin, uSize;
out vec3 vNormal;
noperspective out vec2 vUv;
noperspective out vec4 vGuestColor;
#ifdef DRK_SHARED_DEPTH16
noperspective out float vGsZ;
noperspective out float vSourceFog;
#endif
flat out uint vMaterial;
flat out uint vWinding;
flat out uint vNativeLight;
flat out uint vGroupType;
uint b8(uint p) { uint w=raw[p>>2]; return (w >> ((p&3u)*8u)) & 255u; }
uint b16(uint p) { return b8(p) | (b8(p+1u)<<8); }
int s16(uint p) { uint x=b16(p); return x>=32768u ? int(x)-65536 : int(x); }
void main() {
    uvec4 source=refs[gl_VertexID].source;
    uvec4 flags=refs[gl_VertexID].flags;
    uint pair=source.x;
    uint vertex=source.y+b16(pair);
    uvec4 b=uvec4(0), c=uvec4(0);
    for(uint i=0u;i<uBlocks;i++) {
        uvec4 candidate=blockMeta[i];
        if(vertex>=candidate.x && vertex<candidate.x+candidate.y) {
            b=candidate; c=componentMeta[i]; break;
        }
    }
    uint local=vertex-b.x, pOffset=b.z+local*6u;
    vec3 p=vec3(s16(pOffset),s16(pOffset+2u),s16(pOffset+4u));
    vec3 n=vec3(s16(b.w+local*6u),s16(b.w+local*6u+2u),s16(b.w+local*6u+4u));
    vec3 rawNormal=n, weightedRawNormal=n*255.0;
    uint uvOffset=b16(pair+2u);
    vec4 weights=vec4(b8(c.y+local*4u),b8(c.y+local*4u+1u),
                      b8(c.y+local*4u+2u),b8(c.y+local*4u+3u))/255.0;
    if(uPoseCount>0u) {
        vec3 posedPosition=vec3(0.0), posedNormal=vec3(0.0);
        float total=0.0;
        for(uint i=0u;i<4u;i++) {
            uint bone=b8(c.x+i);
            float weight=weights[i];
            if(bone>=uPoseCount || weight<=0.0) continue;
            posedPosition+=(bones[bone]*vec4(p,1.0)).xyz*weight;
            posedNormal+=mat3(bones[bone])*n*weight;
            total+=weight;
        }
        weightedRawNormal=posedNormal*255.0;
        if(total>0.0) { p=posedPosition/total; n=posedNormal/total; }
        if(uHasProjection==0u) p-=bones[0][3].xyz;
    }
    vGroupType=flags.z & 7u;
    // The ordinary CSFg branch has a verified VU vertex color oracle.
    // Other model flags / faders keep the explicitly diagnostic preview shading.
    vNativeLight=(uHasLighting!=0u && (flags.y==0u || flags.y==1u) && vGroupType<=1u)?1u:0u;
    vGuestColor=vNativeLight!=0u?nativeActorLightRgba8(uLight,uColor,n):vec4(0.0);
    bool specialLight=uPassKind==6u && uHasLighting!=0u && flags.y==0x1800u && (flags.z==0x800u||flags.z==0x1000u);
    if(specialLight){vNativeLight=1u;vGuestColor=nativeActorSpecialLightRgba8(uLight,uColor,weightedRawNormal);}
    if(uPassKind==2u || uPassKind==3u) {
        vNativeLight=1u;
        vGuestColor=nativeActorOverlayBaseRgba8(uLight,uColor,weightedRawNormal,float(uPassAlpha));
        if(uPassKind==3u) {
            // Packed RGBA consumes the low byte even for signed added words.
            vGuestColor=vec4((uvec4(ivec4(vGuestColor))+uvec4(uPassAdd))&uvec4(255u));
        }
    }
    if(uHasProjection!=0u) {
#ifdef DRK_SHARED_DEPTH16
        vec4 h=uCamera*uScale*vec4(p*255.0,1.0);
        vec2 xy=(h.xy-uOrigin*h.w)*(2.0/uSize)-h.w;
        // Keep clip depth broad (packed XYZF2 range). Exact 16-bit ordering
        // is supplied at the fragment, not by narrowing the clip volume.
        gl_Position=vec4(xy.x,-xy.y,h.w-h.z*(2.0/16777215.0),h.w);
        // Special VU0 q13.z=3, subtract from projected Z before FTOI4.
        if(specialLight)h.z-=3.0*h.w;
        vGsZ=nativeSceneVertexGsZ(h);
        // fn28ef18 -> fn2A08A0 semantic near=0/far=100000.
        vSourceFog=floor(clamp(255.0+(-255.0/100000.0)*h.w,0.0,255.0));
#else
        gl_Position=nativeModelClip(uCamera,uScale,p,uOrigin,uSize);
#endif
    } else {
#ifdef DRK_SHARED_DEPTH16
        vGsZ=0.0; vSourceFog=255.0; // Shared mode rejects missing projection on the host.
#endif
        vec3 center=vec3(float(minX+maxX),float(minY+maxY),float(minZ+maxZ))*0.5;
        float extent=max(max(float(maxX-minX),float(maxY-minY)),float(maxZ-minZ));
        p=(p-center)*(1.55/max(extent,1.0)); p.y=-p.y; n.y=-n.y;
        gl_Position=vec4(p.xy,clamp(p.z*0.15,-0.8,0.8),1.0);
    }
    vNormal=normalize(n);
    vUv=vec2(float(b16(source.z+uvOffset)),float(b16(source.z+uvOffset+2u)))*(1.0/16.0);
    if(uPassKind==3u) vUv=nativeActorOverlaySt(rawNormal,weightedRawNormal)*64.0;
    vMaterial=uPassKind!=0u ? uPassMaterial : source.w;
    vWinding=flags.x;
})GLSL";
            return s;
        }();
        static const std::string shared = [] {
            auto s=source;
            s.insert(s.find('\n')+1,"#define DRK_SHARED_DEPTH16 1\n");
            return s;
        }();
        return (sharedDepth ? shared : source).c_str();
    }
    static const char* fragmentSource(bool sharedDepth = false,bool fastBlend=false) {
        static const std::string source = [] {
            std::string s = "#version 430 core\n";
            s.append(drakengard::nativeMaterialGlsl);
            s.append(drakengard::nativeActorSamplingGlsl);
            s.append(drakengard::nativeActorRectSamplingGlsl);
            s.append(drakengard::nativeActorLightingGlsl);
            s.append(drakengard::nativeActorOverlayGlsl);
            s.append(drakengard::nativeSceneDepthGlsl);
            s.append(drakengard::nativeActorOverlayBlendGlsl);
            s.append(drakengard::nativeActorFastBlendGlsl);
            s += R"GLSL(
struct TextureRecord {uvec4 upload;uvec4 logical;};
layout(std430,binding=6) readonly buffer MaterialTable { TextureRecord textureMeta[]; };
uniform uint uMaterialCount,uPassKind,uPassTest,uFailPass;
uniform uint uImpostorFog; // high byte: verified source setup marker; 0 = main target
uniform uint uDepthClass; // world PSMZ16S: ordinary=0, full-width exceptional=1
layout(binding=0) uniform sampler2D uPreviousColor;
in vec3 vNormal;
noperspective in vec2 vUv;
noperspective in vec4 vGuestColor;
#ifdef DRK_SHARED_DEPTH16
noperspective in float vGsZ;
noperspective in float vSourceFog;
#endif
flat in uint vMaterial;
flat in uint vWinding;
flat in uint vNativeLight;
flat in uint vGroupType;
#ifdef DRK_FAST_ACTOR_BLEND
layout(location=0,index=0) out vec4 color;
layout(location=0,index=1) out vec4 blendFactor;
uniform uint uFastBlend;
#else
out vec4 color;
#endif
void main() {
#ifdef DRK_FAST_ACTOR_BLEND
    blendFactor=vec4(0.0);
#endif
#ifdef DRK_SHARED_DEPTH16
    uint incomingZ=nativeSceneIncomingZ(vGsZ);
    // GEQUAL compares full incoming Z but writes low16 for exceptional Z.
    // Fixed depth cannot express that asymmetric case. Do not silently wrap.
    if(uImpostorFog!=0u) gl_FragDepth=float(0xffffffu-incomingZ)/16777215.0;
    else {
        bool inRange=nativeSceneDepth16InRange(incomingZ);
        if(uDepthClass==1u){if(inRange)discard;gl_FragDepth=nativeSceneDepth16(incomingZ&65535u);}
        else {if(!inRange)discard;gl_FragDepth=nativeSceneDepth16(incomingZ);}
    }
#endif
    vec3 n=normalize(gl_FrontFacing?vNormal:-vNormal);
    if(vWinding!=0u) n=-n;
    float light=0.28+0.72*max(dot(n,normalize(vec3(-0.4,0.7,0.6))),0.0);
    vec4 base=vec4(0.72,0.62,0.43,1.0);
    if(vMaterial<uMaterialCount) {
        uvec4 t=textureMeta[vMaterial].upload;
        uvec4 logical=textureMeta[vMaterial].logical;
        uint x=uint(clamp(vUv.x,0.0,float(t.z-1u)));
        uint y=uint(clamp(vUv.y,0.0,float(t.w-1u)));
        if(vNativeLight!=0u && (t.z&(t.z-1u))==0u && (t.w&(t.w-1u))==0u)
            base=sampleNativeActorLinearRepeat(t,vUv,logical.w);
        else if(vNativeLight!=0u && logical.z!=0u) {
            // H1 only: imported rectangle 384x256 inside 512x256 logical repeat.
            // A nonzero tap into unknown padding is diagnostic/unsupported.
            if(!sampleNativeActorLinearRepeatRect(t,logical.xy,vUv,base)) discard;
        } else
            base=sampleNativeMaterial(t.x,t.y,y*t.z+x,logical.w);
    }
    if(vNativeLight!=0u) {
        if(vMaterial<uMaterialCount)
            color=nativeActorModulateRgba8(base,vGuestColor);
        else
            color=vGuestColor/255.0;
        // Ordinary opaque group: TEST2 alpha GEQUAL 6, KEEP on failure.
        // Type 1's RGB_ONLY alpha-fail and destination blend are not yet matched.
        if(uPassKind==0u && vGroupType==0u && color.a<6.0/255.0) discard;
        if(uPassKind!=0u) {
            ivec4 src=ivec4(round(color*255.0));
#ifdef DRK_SHARED_DEPTH16
            if(uImpostorFog!=0u) {
                int f=int(clamp(vSourceFog,0.0,255.0));
                ivec3 fogRgb=ivec3(uvec3(uImpostorFog,uImpostorFog>>8u,uImpostorFog>>16u)&255u);
                src.rgb=((src.rgb*f)>>8)+((fogRgb*(255-f))>>8);
                color=vec4(src)/255.0;
            }
#endif
            if((uPassKind==1u || uPassKind==6u) && src.a<6) discard;
            if(uPassKind==2u && uPassTest==0x5006du && src.a<=6) discard;
            if(uPassKind==3u) {
                // All validated reflection fog bytes are 255.
                src.rgb=(src.rgb*255)>>8;
                #ifdef DRK_FAST_ACTOR_BLEND
                if(uFastBlend==2u) color=nativeActorFastAddKnownAd255(src);
                else
#endif
                color=nativeActorOverlayBlendRgba8(src,uPreviousColor);
            }
            if(uPassKind==4u) {
                bool pass=src.a>64;
                if(pass==(uFailPass!=0u)) discard;
                #ifdef DRK_FAST_ACTOR_BLEND
                if(uFastBlend==1u) nativeActorFastSourceOver128(src,color,blendFactor);
                else
#endif
                {ivec4 dst=ivec4(round(texelFetch(uPreviousColor,ivec2(gl_FragCoord.xy),0)*255.0));
                color=vec4(clamp(dst.rgb+(((src.rgb-dst.rgb)*src.a)>>7),ivec3(0),ivec3(255)),src.a)/255.0;}
            }
        }
    } else {
        color=vec4(base.rgb*light,base.a);
    }
})GLSL";
            return s;
        }();
        static const std::string shared = [] {
            auto s=source;
            s.insert(s.find('\n')+1,"#define DRK_SHARED_DEPTH16 1\n");
            return s;
        }();
        static const std::string fastShared=[] {
            auto s=shared;s.insert(s.find('\n')+1,"#define DRK_FAST_ACTOR_BLEND 1\n");return s;
        }();
        return (fastBlend?fastShared:(sharedDepth?shared:source)).c_str();
    }

    DrawUniforms drawUniforms(UInt program) const {
        const auto location=[&](const char* name){return api_->GetUniformLocationFn(program,name);};
        return {location("uBlocks"),location("uMaterialCount"),location("uPoseCount"),
            location("uHasProjection"),location("uCamera"),location("uScale"),
            location("uOrigin"),location("uSize"),location("uHasLighting"),
            location("uLight"),location("uColor"),location("uPassKind"),location("uPassMaterial"),
            location("uPassTest"),location("uPassAlpha"),location("uPassAdd"),location("uFailPass"),location("uFastBlend"),location("uImpostorFog"),location("uDepthClass")};
    }

    bool enableTextureBarrierForTarget(UInt colorTexture) {
        if(!barrierChecked_) {
            barrierChecked_=true;
            try {
                Int major{},minor{},count{};api_->GetIntegervFn(0x821b,&major);api_->GetIntegervFn(0x821c,&minor);api_->GetIntegervFn(0x821d,&count);
                bool arb=false,nv=false;
                const auto getStringi=reinterpret_cast<GetStringi>(drakengard::gpuProc("glGetStringi"));
                for(Int i=0;i<count;++i)if(const auto* raw=getStringi(0x1f03,UInt(i))) {
                    const std::string_view ext(reinterpret_cast<const char*>(raw));arb|=ext=="GL_ARB_texture_barrier";nv|=ext=="GL_NV_texture_barrier";
                }
                const auto loadOptional=[](const char* name) noexcept -> TextureBarrierFn {try{return reinterpret_cast<TextureBarrierFn>(drakengard::gpuProc(name));}catch(...){return nullptr;}};
                const auto core=loadOptional("glTextureBarrier"),vendor=loadOptional("glTextureBarrierNV");
                const auto mode=nativeActorBarrierCapability(unsigned(major),unsigned(minor),arb,nv,core!=nullptr,vendor!=nullptr);
                textureBarrier_=mode==NativeActorTextureBarrier::CoreOrArb?core:mode==NativeActorTextureBarrier::Nv?vendor:nullptr;
            }catch(...){textureBarrier_=nullptr;}
        }
        if(!textureBarrier_||!colorTexture)return false;
        // Same draw attachment and mip level: never permit feedback against
        // an arbitrary texture name passed by a diagnostic caller.
        Int type{},name{},level{};
        api_->GetFramebufferAttachmentParameterivFn(kDrawFramebuffer,0x8ce0,0x8cd0,&type);
        api_->GetFramebufferAttachmentParameterivFn(kDrawFramebuffer,0x8ce0,0x8cd1,&name);
        if(type!=0x1702||UInt(name)!=colorTexture)return false;
        api_->GetFramebufferAttachmentParameterivFn(kDrawFramebuffer,0x8ce0,0x8cd2,&level);
        return level==0;
    }

    UInt compile(Enum type, const char* source) {
        const UInt shader = api_->CreateShaderFn(type);
        api_->ShaderSourceFn(shader, 1, &source, nullptr);
        api_->CompileShaderFn(shader);
        Int ok{};
        api_->GetShaderivFn(shader, 0x8B81, &ok);
        if (!ok) {
            std::array<char, 2048> log{};
            api_->GetShaderInfoLogFn(shader, static_cast<Size>(log.size()), nullptr, log.data());
            api_->DeleteShaderFn(shader);
            throw std::string("GLSL compile failed: ") + log.data();
        }
        return shader;
    }
    UInt link(Enum type, const char* source, const char* fragment = nullptr) {
        const UInt a = compile(type, source);
        UInt b=0;try{b=fragment?compile(0x8B30,fragment):0;}catch(...){api_->DeleteShaderFn(a);throw;}
        const UInt p = api_->CreateProgramFn();
        api_->AttachShaderFn(p, a);
        if (b) api_->AttachShaderFn(p, b);
        api_->LinkProgramFn(p);
        api_->DeleteShaderFn(a);
        if (b) api_->DeleteShaderFn(b);
        Int ok{};
        api_->GetProgramivFn(p, 0x8B82, &ok);
        if (!ok) {
            std::array<char, 2048> log{};
            api_->GetProgramInfoLogFn(p, static_cast<Size>(log.size()), nullptr, log.data());
            api_->DeleteProgramFn(p);
            throw std::string("GLSL link failed: ") + log.data();
        }
        return p;
    }

public:
    Renderer() = default;
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    ResourceStats resourceStats() const noexcept { return stats_; }

    bool initialize(std::string* error = nullptr) {
        if (computeProgram_) return true;
        try {
            api_ = new Api;
            computeProgram_ = link(kComputeShader, computeSource());
            drawProgram_ = link(0x8B31, vertexSource(), fragmentSource());
            computeBlocks_ = api_->GetUniformLocationFn(computeProgram_, "uBlocks");
            computeVertices_ = api_->GetUniformLocationFn(computeProgram_, "uVertices");
            legacyUniforms_ = drawUniforms(drawProgram_);
            api_->GenBuffersFn(8, buffers_);
            api_->GenVertexArraysFn(1, &vao_);
            return true;
        } catch (const std::string& e) {
            if (error) *error = e;
            shutdown();
            return false;
        } catch (const std::exception& e) {
            if (error) *error = e.what();
            shutdown();
            return false;
        } catch (...) {
            if (error) *error = "NativeModelRenderer initialization failed";
            shutdown();
            return false;
        }
    }

    bool setPose(std::span<const uint8_t> matrices, std::string* error = nullptr) {
        if (matrices.size() % 64 != 0 || matrices.size() > 128u * 64u) {
            if (error) *error = "Pose must contain up to 128 complete 64-byte mat4 matrices";
            return false;
        }
        poseBytes_.assign(matrices.begin(), matrices.end());
        return true;
    }

    // Camera matrices and viewport are immutable inputs from the scene adapter.
    bool setProjection(std::span<const uint8_t, 64> camera,
                       std::span<const uint8_t, 64> scale,
                       std::array<float, 2> origin, std::array<float, 2> size) {
        hasProjection_ = false;
        std::memcpy(camera_.data(), camera.data(), camera.size());
        std::memcpy(scale_.data(), scale.data(), scale.size());
        const auto finite = [](float x) { return std::isfinite(x); };
        if (!std::all_of(camera_.begin(), camera_.end(), finite) ||
            !std::all_of(scale_.begin(), scale_.end(), finite) ||
            !std::all_of(origin.begin(), origin.end(), finite) ||
            !std::all_of(size.begin(), size.end(), [](float x) { return std::isfinite(x) && x > 0; }))
            return false;
        origin_ = origin;
        size_ = size;
        return hasProjection_ = true;
    }

    bool setLighting(std::span<const uint8_t, 64> light,
                     std::span<const uint8_t, 64> color) {
        hasLighting_ = false;
        std::memcpy(light_.data(), light.data(), light.size());
        std::memcpy(color_.data(), color.data(), color.size());
        const auto finite=[](float x){ return std::isfinite(x); };
        if (!std::all_of(light_.begin(), light_.end(), finite) ||
            !std::all_of(color_.begin(), color_.end(), finite))
            return false;
        return hasLighting_ = true;
    }
    void clearLighting() noexcept { hasLighting_ = false; }

    // The caller owns and clears an RGBA8+depth target. GL bindings and viewport
    // changed here are restored before return; no readback occurs.
    bool draw(std::span<const uint8_t> bytes, const NativeMesh& mesh,
              uint32_t framebuffer, int32_t width, int32_t height,
              std::span<const uint8_t> alltx = {}, std::string* error = nullptr,
              DepthMode depthMode = DepthMode::LegacyDiagnostic, const StripPass* stripPass=nullptr) {
        const bool sharedDepth=depthMode==DepthMode::Shared16Diagnostic;
        if(stripPass && (!sharedDepth || !hasLighting_) && stripPass->kind!=StripPassKind::Diagnostic) {
            if(error) *error="Verified strip requires shared depth and captured lighting"; return false;
        }
        if(sharedDepth && !hasProjection_) {
            if(error) *error="Shared16Diagnostic depth requires a projected scene";
            return false;
        }
        if (!computeProgram_ && !initialize(error)) return false;
        try {
            if(sharedDepth && !sharedDepthProgram_) {
                sharedDepthProgram_=link(0x8B31,vertexSource(true),fragmentSource(true));
                sharedDepthUniforms_=drawUniforms(sharedDepthProgram_);
            }
            using FastRoute=NativeActorFastBlendRoute;
            FastRoute route=stripPass?stripPass->fastBlend:FastRoute::Existing;
            if(stripPass&&((route==FastRoute::SourceOver128&&stripPass->kind!=StripPassKind::DeferredType1)||
               ((route==FastRoute::AddKnownAd255||route==FastRoute::TextureBarrier)&&stripPass->kind!=StripPassKind::Flag8Overlay)))route=FastRoute::Existing;
            bool direct=sharedDepth&&(route==FastRoute::SourceOver128||route==FastRoute::AddKnownAd255)&&!fastUnavailable_;
            if(direct&&!fastSharedDepthProgram_) {
                Int maxDual{};api_->GetIntegervFn(0x88fc,&maxDual);
                if(maxDual>0)try{fastSharedDepthProgram_=link(0x8B31,vertexSource(true),fragmentSource(true,true));fastSharedDepthUniforms_=drawUniforms(fastSharedDepthProgram_);}catch(...){fastUnavailable_=true;}
                else fastUnavailable_=true;
                direct=fastSharedDepthProgram_!=0&&!fastUnavailable_;
            }
            if(!direct&&(route==FastRoute::SourceOver128||route==FastRoute::AddKnownAd255))route=FastRoute::Existing;
            const auto& uniforms=direct?fastSharedDepthUniforms_:(sharedDepth?sharedDepthUniforms_:legacyUniforms_);
            struct State {
                Int drawFbo{}, readFbo{}, program{}, vao{}, ssbo{}, viewport[4]{}, depthFunc{};
                Int indexed[8]{};
                bool depth{}, cull{};
            } state;
            api_->GetIntegervFn(kDrawFramebufferBinding, &state.drawFbo);
            api_->GetIntegervFn(kReadFramebufferBinding, &state.readFbo);
            api_->GetIntegervFn(kCurrentProgram, &state.program);
            api_->GetIntegervFn(kVertexArrayBinding, &state.vao);
            api_->GetIntegervFn(kShaderStorageBinding, &state.ssbo);
            api_->GetIntegervFn(kViewport, state.viewport);
            for (UInt i = 0; i < 8; ++i) api_->GetIntegeri_vFn(kShaderStorageBinding, i, &state.indexed[i]);
            api_->GetIntegervFn(0x0B74, &state.depthFunc);
            state.depth = api_->IsEnabledFn(kDepthTest) != 0;
            state.cull = api_->IsEnabledFn(kCullFace) != 0;

            struct Restore {
                Api& gl; State& s;
                ~Restore() {
                    gl.BindFramebufferFn(kDrawFramebuffer, static_cast<UInt>(s.drawFbo));
                    gl.BindFramebufferFn(kReadFramebuffer, static_cast<UInt>(s.readFbo));
                    gl.UseProgramFn(static_cast<UInt>(s.program));
                    gl.BindVertexArrayFn(static_cast<UInt>(s.vao));
                    for (UInt i = 0; i < 8; ++i)
                        gl.BindBufferBaseFn(kSsbo, i, static_cast<UInt>(s.indexed[i]));
                    gl.BindBufferFn(kSsbo, static_cast<UInt>(s.ssbo));
                    gl.ViewportFn(s.viewport[0], s.viewport[1], s.viewport[2], s.viewport[3]);
                    gl.DepthFuncFn(static_cast<UInt>(s.depthFunc));
                    if (s.depth) gl.EnableFn(kDepthTest); else gl.DisableFn(kDepthTest);
                    if (s.cull) gl.EnableFn(kCullFace); else gl.DisableFn(kCullFace);
                }
            } restore{*api_, state};

            ensureGeometry(bytes, mesh);
            ensureMaterials(alltx);
            // Pose SSBO changes with animation; all other model resources are
            // resident. Rebind every draw because the caller's indexed SSBOs
            // are restored when we leave.
            std::vector<uint32_t> poseWords(std::max<size_t>(16, poseBytes_.size() / 4));
            if (!poseBytes_.empty()) std::memcpy(poseWords.data(), poseBytes_.data(), poseBytes_.size());
            upload(7, poseWords.data(), poseWords.size() * sizeof(uint32_t), kDynamicDraw);
            ++stats_.poseUploads;
            for (UInt i = 0; i < 8; ++i)
                api_->BindBufferBaseFn(kSsbo, i, buffers_[i]);

            if (!hasProjection_ && !geometry_.boundsReady) {
                api_->UseProgramFn(computeProgram_);
                api_->Uniform1uiFn(computeBlocks_, geometry_.blockCount);
                api_->Uniform1uiFn(computeVertices_, geometry_.vertexCount);
                api_->DispatchComputeFn((geometry_.vertexCount + 63) / 64, 1, 1);
                api_->MemoryBarrierFn(kShaderStorageBarrier);
                geometry_.boundsReady = true;
                ++stats_.boundsComputes;
            }
            api_->BindFramebufferFn(kDrawFramebuffer, framebuffer);
            api_->ViewportFn(0, 0, width, height);
            api_->EnableFn(kDepthTest);
            api_->DepthFuncFn(sharedDepth ? 0x0203 : 0x0201); // GL_LEQUAL for GS GEQUAL; legacy GL_LESS.
            api_->DisableFn(kCullFace);
            api_->BindVertexArrayFn(vao_);
            api_->UseProgramFn(direct?fastSharedDepthProgram_:(sharedDepth?sharedDepthProgram_:drawProgram_));
            api_->Uniform1uiFn(uniforms.blocks, geometry_.blockCount);
            api_->Uniform1uiFn(uniforms.materials, materials_.textureCount);
            api_->Uniform1uiFn(uniforms.poseCount, static_cast<UInt>(poseBytes_.size() / 64));
            api_->Uniform1uiFn(uniforms.projection, hasProjection_ ? 1u : 0u);
            api_->Uniform1uiFn(uniforms.lighting, hasLighting_ ? 1u : 0u);
            if (hasLighting_) {
                api_->UniformMatrix4fvFn(uniforms.light, 1, 0, light_.data());
                api_->UniformMatrix4fvFn(uniforms.color, 1, 0, color_.data());
            }
            if (hasProjection_) {
                api_->UniformMatrix4fvFn(uniforms.camera, 1, 0, camera_.data());
                api_->UniformMatrix4fvFn(uniforms.scale, 1, 0, scale_.data());
                api_->Uniform2fvFn(uniforms.origin, 1, origin_.data());
                api_->Uniform2fvFn(uniforms.size, 1, size_.data());
            }
            api_->Uniform1uiFn(uniforms.impostorFog,0u);api_->Uniform1uiFn(uniforms.depthClass,0u);
            api_->Uniform1uiFn(uniforms.passKind,stripPass?static_cast<UInt>(stripPass->kind):0u);
            if(!stripPass) {
                api_->MultiDrawArraysFn(kTriangleStrip,geometry_.firsts.data(),geometry_.counts.data(),
                                       static_cast<Size>(geometry_.counts.size()));
            } else {
                if(stripPass->stripIndex>=geometry_.firsts.size())throw std::string("Invalid selected strip");
                const Int first=geometry_.firsts[stripPass->stripIndex];
                const Size count=geometry_.counts[stripPass->stripIndex];
                api_->Uniform1uiFn(uniforms.passMaterial,stripPass->material);
                api_->Uniform1uiFn(uniforms.passTest,stripPass->test);
                api_->Uniform1uiFn(uniforms.passAlpha,stripPass->alpha);
                api_->Uniform4ivFn(uniforms.passAdd,1,stripPass->colorAdd.data());
                if(direct)api_->Uniform1uiFn(uniforms.fastBlend,route==FastRoute::SourceOver128?1u:2u);
                // Diagnostic passes retain preview shading. Other selected
                // passes explicitly own write masks and integer blending.
                struct PassRestore {
                    Api& gl;
                    Int active{}, binding{}, depthMask{}, colorMask[4]{};
                    bool blend{},restoreBlendParams{};Int srcRgb{},dstRgb{},srcAlpha{},dstAlpha{},eqRgb{},eqAlpha{};
                    PassRestore(Api& a,bool changeBlend):gl(a),restoreBlendParams(changeBlend) {
                        if(restoreBlendParams){gl.GetIntegervFn(0x80c9,&srcRgb);gl.GetIntegervFn(0x80c8,&dstRgb);gl.GetIntegervFn(0x80cb,&srcAlpha);gl.GetIntegervFn(0x80ca,&dstAlpha);gl.GetIntegervFn(0x8009,&eqRgb);gl.GetIntegervFn(0x883d,&eqAlpha);}
                        gl.GetIntegervFn(0x84e0,&active);gl.ActiveTextureFn(0x84c0);
                        gl.GetIntegervFn(0x8069,&binding);
                        gl.GetIntegervFn(0x0b72,&depthMask);gl.GetIntegervFn(0x0c23,colorMask);
                        blend=gl.IsEnabledFn(0x0be2)!=0;gl.DisableFn(0x0be2);
                        gl.DepthMaskFn(1);gl.ColorMaskFn(1,1,1,1);
                    }
                    ~PassRestore(){
                        gl.BindTextureFn(0x0de1,UInt(binding));gl.ActiveTextureFn(UInt(active));
                        gl.DepthMaskFn(uint8_t(depthMask));
                        gl.ColorMaskFn(uint8_t(colorMask[0]),uint8_t(colorMask[1]),uint8_t(colorMask[2]),uint8_t(colorMask[3]));
                        if(restoreBlendParams){gl.BlendEquationSeparateFn(UInt(eqRgb),UInt(eqAlpha));gl.BlendFuncSeparateFn(UInt(srcRgb),UInt(dstRgb),UInt(srcAlpha),UInt(dstAlpha));}
                        if(blend)gl.EnableFn(0x0be2);else gl.DisableFn(0x0be2);
                    }
                } selectedState(*api_,direct);
                const bool overlay=stripPass->kind==StripPassKind::Flag8Overlay;
                const bool deferred=stripPass->kind==StripPassKind::DeferredType1;
                const bool directSource=deferred&&route==FastRoute::SourceOver128&&direct;
                const bool directAdd=overlay&&route==FastRoute::AddKnownAd255&&direct;
                if(directSource||directAdd) {
                    api_->EnableFn(0x0be2);api_->BlendEquationSeparateFn(0x8006,0x8006);
                    const auto factors=directSource?nativeActorSourceOver128Blend:nativeActorAddKnownAd255Blend;
                    api_->BlendFuncSeparateFn(factors[0],factors[1],factors[2],factors[3]);++stats_.fastDirectStrips;
                }
                const bool barrier=overlay&&route==FastRoute::TextureBarrier&&enableTextureBarrierForTarget(stripPass->colorTexture);
                if(directAdd) {
                    // Verified Ad255 is invariant on this entire paired strip.
                    api_->MultiDrawArraysFn(kTriangleStrip,&first,&count,1);
                } else if(overlay||deferred) {
                    if(!directSource&&!barrier&&(!stripPass->scratch||!stripPass->colorTexture))throw std::string("Missing ordered blend color target");
                    if(barrier)api_->BindTextureFn(0x0de1,stripPass->colorTexture);
                    for(Int v=0;v+2<count;++v) {
                        if(barrier){textureBarrier_();++stats_.barrierTriangles;}
                        else if(!directSource){
                            if(!stripPass->scratch->copy(stripPass->colorTexture,width,height))throw std::string("Ordered actor destination color copy failed");
                            api_->BindTextureFn(0x0de1,stripPass->scratch->texture());++stats_.colorCopyTriangles;
                        }
                        const Int tri=first+v;
                        const Size count3=3;
                        api_->Uniform1uiFn(uniforms.failPass,0u);
                        api_->MultiDrawArraysFn(kTriangleStrip,&tri,&count3,1);
                        if(deferred) {
                            // RGB_ONLY fail cannot update alpha or depth.
                            api_->Uniform1uiFn(uniforms.failPass,1u);
                            api_->DepthMaskFn(0);api_->ColorMaskFn(1,1,1,0);
                            api_->MultiDrawArraysFn(kTriangleStrip,&tri,&count3,1);
                            api_->DepthMaskFn(1);api_->ColorMaskFn(1,1,1,1);
                        }
                    }
                } else api_->MultiDrawArraysFn(kTriangleStrip,&first,&count,1);
            }
            return true;
        } catch (const std::string& e) {
            if (error) *error = e;
            return false;
        } catch (const std::exception& e) {
            if (error) *error = e.what();
            return false;
        } catch (...) {
            if (error) *error = "NativeModelRenderer draw failed";
            return false;
        }
    }

    // One adjacent scene actor/phase, preserving operation order. Kept
    // separate from the tested baseline draw path for opt-in A/B validation.
    bool drawStripBatch(std::span<const uint8_t> bytes,const NativeMesh& mesh,uint32_t framebuffer,
                       int32_t width,int32_t height,std::span<const uint8_t> alltx,
                       std::span<const StripPass> passes,std::string* error=nullptr,uint32_t impostorFog=0,bool extendedDepth16=false,
                       const std::shared_ptr<const NativeActorSceneMesh>& immutableMesh={},const std::shared_ptr<const NativeActorSceneMaterial>& immutableMaterial={}) {
        using FastRoute=NativeActorFastBlendRoute;
        if(error)error->clear();
        if(passes.empty()||width<=0||height<=0||!hasProjection_){if(error)*error="Invalid ordered strip batch";return false;}
        if(impostorFog && ((impostorFog>>24u)!=1u || (width!=128&&width!=192&&width!=256) || height!=width ||
           std::any_of(passes.begin(),passes.end(),[](const StripPass& p){
               const bool opaque=p.kind==StripPassKind::Opaque&&p.test==0x5006bu&&p.alpha==0x80;
               const bool deferred=p.kind==StripPassKind::DeferredType1&&p.test==0x5340du&&p.alpha==0x44&&p.colorTexture&&p.scratch;
               return (!opaque&&!deferred)||p.fastBlend!=FastRoute::Existing;
           }))){if(error)*error="Unverified offscreen actor state";return false;}
        // Source-exact exceptional compare is currently admitted only by the
        // actual cinematic ordinary model route, never by an offscreen source
        // or a material/test family without an exact GEQUAL contract.
        if(extendedDepth16&&(impostorFog||std::any_of(passes.begin(),passes.end(),[](const StripPass& p){return !((p.kind==StripPassKind::Opaque&&p.test==0x5006bu)||(p.kind==StripPassKind::DeferredType1&&p.test==0x5340du));}))){if(error)*error="Unverified extended PSMZ16S source state";return false;}
        for(const auto& pass:passes)if(!hasLighting_&&pass.kind!=StripPassKind::Diagnostic){if(error)*error="Missing batch actor lighting";return false;}
        if(!computeProgram_&&!initialize(error))return false;
        try {
            if(!sharedDepthProgram_){sharedDepthProgram_=link(0x8B31,vertexSource(true),fragmentSource(true));sharedDepthUniforms_=drawUniforms(sharedDepthProgram_);}
            const bool wantsDirect=std::any_of(passes.begin(),passes.end(),[](const StripPass& p){return p.fastBlend==FastRoute::SourceOver128||p.fastBlend==FastRoute::AddKnownAd255;});
            if(wantsDirect&&!fastUnavailable_&&!fastSharedDepthProgram_){
                Int maxDual{};api_->GetIntegervFn(0x88fc,&maxDual);
                if(maxDual>0)try{fastSharedDepthProgram_=link(0x8B31,vertexSource(true),fragmentSource(true,true));fastSharedDepthUniforms_=drawUniforms(fastSharedDepthProgram_);}catch(...){fastUnavailable_=true;}
                else fastUnavailable_=true;
            }
            // Exactly the state touched by the ordinary draw/selected pass,
            // saved only once. Scope restores caller state on every exit.
            struct State {
                Api& gl;Int drawFbo{},readFbo{},program{},vao{},ssbo{},viewport[4]{},depthFunc{},indexed[8]{};
                Int active{},binding{},depthMask{},colorMask[4]{},srcRgb{},dstRgb{},srcAlpha{},dstAlpha{},eqRgb{},eqAlpha{};
                bool depth{},cull{},blend{};
                explicit State(Api& a):gl(a){
                    gl.GetIntegervFn(kDrawFramebufferBinding,&drawFbo);gl.GetIntegervFn(kReadFramebufferBinding,&readFbo);
                    gl.GetIntegervFn(kCurrentProgram,&program);gl.GetIntegervFn(kVertexArrayBinding,&vao);gl.GetIntegervFn(kShaderStorageBinding,&ssbo);gl.GetIntegervFn(kViewport,viewport);
                    for(UInt i=0;i<8;++i)gl.GetIntegeri_vFn(kShaderStorageBinding,i,&indexed[i]);gl.GetIntegervFn(0x0b74,&depthFunc);
                    depth=gl.IsEnabledFn(kDepthTest)!=0;cull=gl.IsEnabledFn(kCullFace)!=0;blend=gl.IsEnabledFn(0x0be2)!=0;
                    gl.GetIntegervFn(0x84e0,&active);gl.ActiveTextureFn(0x84c0);gl.GetIntegervFn(0x8069,&binding);
                    gl.GetIntegervFn(0x0b72,&depthMask);gl.GetIntegervFn(0x0c23,colorMask);
                    gl.GetIntegervFn(0x80c9,&srcRgb);gl.GetIntegervFn(0x80c8,&dstRgb);gl.GetIntegervFn(0x80cb,&srcAlpha);gl.GetIntegervFn(0x80ca,&dstAlpha);gl.GetIntegervFn(0x8009,&eqRgb);gl.GetIntegervFn(0x883d,&eqAlpha);
                }
                ~State(){
                    gl.BindFramebufferFn(kDrawFramebuffer,UInt(drawFbo));gl.BindFramebufferFn(kReadFramebuffer,UInt(readFbo));gl.UseProgramFn(UInt(program));gl.BindVertexArrayFn(UInt(vao));
                    for(UInt i=0;i<8;++i)gl.BindBufferBaseFn(kSsbo,i,UInt(indexed[i]));gl.BindBufferFn(kSsbo,UInt(ssbo));gl.ViewportFn(viewport[0],viewport[1],viewport[2],viewport[3]);gl.DepthFuncFn(UInt(depthFunc));
                    gl.DepthMaskFn(uint8_t(depthMask));gl.ColorMaskFn(uint8_t(colorMask[0]),uint8_t(colorMask[1]),uint8_t(colorMask[2]),uint8_t(colorMask[3]));
                    gl.BlendEquationSeparateFn(UInt(eqRgb),UInt(eqAlpha));gl.BlendFuncSeparateFn(UInt(srcRgb),UInt(dstRgb),UInt(srcAlpha),UInt(dstAlpha));
                    (depth?gl.EnableFn:gl.DisableFn)(kDepthTest);(cull?gl.EnableFn:gl.DisableFn)(kCullFace);(blend?gl.EnableFn:gl.DisableFn)(0x0be2);
                    gl.ActiveTextureFn(0x84c0);gl.BindTextureFn(0x0de1,UInt(binding));gl.ActiveTextureFn(UInt(active));
                }
            } restore(*api_);
            ensureGeometry(bytes,mesh,immutableMesh);ensureMaterials(alltx,immutableMaterial);
            for(const auto& p:passes)if(p.stripIndex>=geometry_.firsts.size())throw std::string("Invalid selected batch strip");
            std::vector<uint32_t> poseWords(std::max<size_t>(16,poseBytes_.size()/4));
            if(!poseBytes_.empty())std::memcpy(poseWords.data(),poseBytes_.data(),poseBytes_.size());
            upload(7,poseWords.data(),poseWords.size()*sizeof(uint32_t),kDynamicDraw);++stats_.poseUploads;++stats_.setupBatches;
            for(UInt i=0;i<8;++i)api_->BindBufferBaseFn(kSsbo,i,buffers_[i]);
            api_->BindFramebufferFn(kDrawFramebuffer,framebuffer);api_->ViewportFn(0,0,width,height);api_->EnableFn(kDepthTest);api_->DepthFuncFn(0x0203);api_->DisableFn(kCullFace);api_->BindVertexArrayFn(vao_);
            api_->DepthMaskFn(1);api_->ColorMaskFn(1,1,1,1);api_->DisableFn(0x0be2);api_->BlendEquationSeparateFn(0x8006,0x8006);
            // Common matrix uniforms are program-local. Initialize each used
            // variant only once per actor batch, then switch without upload.
            UInt currentProgram{};std::array<bool,2> ready{};
            auto selectProgram=[&](bool direct)->const DrawUniforms& {
                const UInt program=direct?fastSharedDepthProgram_:sharedDepthProgram_;
                const auto& u=direct?fastSharedDepthUniforms_:sharedDepthUniforms_;
                if(currentProgram!=program){api_->UseProgramFn(program);currentProgram=program;}
                if(!ready[direct]){
                    api_->Uniform1uiFn(u.impostorFog,impostorFog);api_->Uniform1uiFn(u.depthClass,0u);
                    api_->Uniform1uiFn(u.blocks,geometry_.blockCount);api_->Uniform1uiFn(u.materials,materials_.textureCount);api_->Uniform1uiFn(u.poseCount,UInt(poseBytes_.size()/64));
                    api_->Uniform1uiFn(u.projection,1);api_->Uniform1uiFn(u.lighting,hasLighting_?1u:0u);
                    if(hasLighting_){api_->UniformMatrix4fvFn(u.light,1,0,light_.data());api_->UniformMatrix4fvFn(u.color,1,0,color_.data());}
                    api_->UniformMatrix4fvFn(u.camera,1,0,camera_.data());api_->UniformMatrix4fvFn(u.scale,1,0,scale_.data());api_->Uniform2fvFn(u.origin,1,origin_.data());api_->Uniform2fvFn(u.size,1,size_.data());ready[direct]=true;
                }
                return u;
            };
            const auto routeFor=[&](const StripPass& p){
                auto r=p.fastBlend;
                if(r==FastRoute::SourceOver128&&(p.kind!=StripPassKind::DeferredType1||!fastSharedDepthProgram_||fastUnavailable_))return FastRoute::Existing;
                if(r==FastRoute::AddKnownAd255&&(p.kind!=StripPassKind::Flag8Overlay||!fastSharedDepthProgram_||fastUnavailable_))return FastRoute::Existing;
                if(r==FastRoute::TextureBarrier&&p.kind!=StripPassKind::Flag8Overlay)return FastRoute::Existing;
                return r;
            };
            const auto canMerge=[](const StripPass& a,const StripPass& b){
                return a.kind!=StripPassKind::Flag8Overlay&&a.kind!=StripPassKind::DeferredType1&&a.kind==b.kind&&
                       uint64_t(a.stripIndex)+1==b.stripIndex&&a.material==b.material&&a.test==b.test&&a.alpha==b.alpha&&a.colorAdd==b.colorAdd&&
                       a.fastBlend==FastRoute::Existing&&b.fastBlend==FastRoute::Existing;
            };
            FastRoute blendMode=FastRoute::Existing;UInt checkedTarget=0,boundTexture=UInt(restore.binding);bool checkedBarrier=false;
            const auto bindTexture=[&](UInt texture){if(boundTexture!=texture){api_->BindTextureFn(0x0de1,texture);boundTexture=texture;}};
            for(size_t i=0;i<passes.size();) {
                const auto& p=passes[i];const auto route=routeFor(p);
                const bool overlay=p.kind==StripPassKind::Flag8Overlay,deferred=p.kind==StripPassKind::DeferredType1;
                const bool directSource=deferred&&route==FastRoute::SourceOver128,directAdd=overlay&&route==FastRoute::AddKnownAd255;
                const bool direct=directSource||directAdd;const auto& u=selectProgram(direct);
                const auto desiredBlend=direct?route:FastRoute::Existing;
                if(blendMode!=desiredBlend){
                    if(direct){const auto f=directSource?nativeActorSourceOver128Blend:nativeActorAddKnownAd255Blend;api_->EnableFn(0x0be2);api_->BlendFuncSeparateFn(f[0],f[1],f[2],f[3]);}
                    else api_->DisableFn(0x0be2);blendMode=desiredBlend;
                }
                api_->Uniform1uiFn(u.passKind,UInt(p.kind));api_->Uniform1uiFn(u.passMaterial,p.material);api_->Uniform1uiFn(u.passTest,p.test);api_->Uniform1uiFn(u.passAlpha,p.alpha);api_->Uniform4ivFn(u.passAdd,1,p.colorAdd.data());
                if(direct){api_->Uniform1uiFn(u.fastBlend,directSource?1u:2u);++stats_.fastDirectStrips;}
                const Int first=geometry_.firsts[p.stripIndex];const Size count=geometry_.counts[p.stripIndex];
                bool barrier=false;
                if(overlay&&route==FastRoute::TextureBarrier){if(checkedTarget!=p.colorTexture){checkedTarget=p.colorTexture;checkedBarrier=enableTextureBarrierForTarget(p.colorTexture);}barrier=checkedBarrier;}
                // Avoid keeping a live attachment bound to the sampler on
                // passes which should not read it, even with inactive branch.
                if(!barrier&&boundTexture==p.colorTexture)bindTexture(0);
                // Incoming >65535 is unconditionally GEQUAL against stored
                // uint16, yet writes only low16. Split each triangle in two
                // disjoint fragment sets; preserve inter-triangle source order.
                // For ordinary lit source, front-facing parity is not used by
                // the color shader: its native guest vertex lighting wins.
                const auto depthTriangle=[&](Int tri){const Size n=3;
                    if(!extendedDepth16){api_->MultiDrawArraysFn(kTriangleStrip,&tri,&n,1);return;}
                    api_->Uniform1uiFn(u.depthClass,0u);api_->DepthFuncFn(0x0203);api_->MultiDrawArraysFn(kTriangleStrip,&tri,&n,1);
                    api_->Uniform1uiFn(u.depthClass,1u);api_->DepthFuncFn(0x0207);api_->MultiDrawArraysFn(kTriangleStrip,&tri,&n,1);
                    api_->Uniform1uiFn(u.depthClass,0u);api_->DepthFuncFn(0x0203);
                };
                if(directAdd){api_->MultiDrawArraysFn(kTriangleStrip,&first,&count,1);++i;}
                else if(overlay||deferred){
                    if(!directSource&&!barrier&&(!p.scratch||!p.colorTexture))throw std::string("Missing ordered batch color target");
                    if(barrier)bindTexture(p.colorTexture);
                    for(Int v=0;v+2<count;++v){
                        if(barrier){textureBarrier_();++stats_.barrierTriangles;}
                        else if(!directSource){if(!p.scratch->copy(p.colorTexture,width,height))throw std::string("Ordered batch destination copy failed");bindTexture(p.scratch->texture());++stats_.colorCopyTriangles;}
                        const Int tri=first+v;api_->Uniform1uiFn(u.failPass,0u);depthTriangle(tri);
                        if(deferred){api_->Uniform1uiFn(u.failPass,1u);api_->DepthMaskFn(0);api_->ColorMaskFn(1,1,1,0);depthTriangle(tri);api_->DepthMaskFn(1);api_->ColorMaskFn(1,1,1,1);}
                    }
                    if(barrier)bindTexture(0);++i;
                }else if(extendedDepth16){for(Int v=0;v+2<count;++v)depthTriangle(first+v);++i;
                }else {
                    size_t end=i+1;while(end<passes.size()&&canMerge(passes[end-1],passes[end]))++end;
                    api_->MultiDrawArraysFn(kTriangleStrip,geometry_.firsts.data()+p.stripIndex,geometry_.counts.data()+p.stripIndex,Size(end-i));
                    stats_.mergedStrips+=end-i-1;i=end;
                }
            }
            return true;
        }catch(const std::string& e){if(error)*error=e;return false;}
         catch(const std::exception& e){if(error)*error=e.what();return false;}
         catch(...){if(error)*error="Ordered actor batch failed";return false;}
    }

    void shutdown() {
        if (api_) {
            if (buffers_[0] || buffers_[1] || buffers_[2] || buffers_[3] ||
                buffers_[4] || buffers_[5] || buffers_[6] || buffers_[7])
                api_->DeleteBuffersFn(8, buffers_);
            if (vao_) api_->DeleteVertexArraysFn(1, &vao_);
            if (drawProgram_) api_->DeleteProgramFn(drawProgram_);
            if (sharedDepthProgram_) api_->DeleteProgramFn(sharedDepthProgram_);
            if (fastSharedDepthProgram_) api_->DeleteProgramFn(fastSharedDepthProgram_);
            if (computeProgram_) api_->DeleteProgramFn(computeProgram_);
            delete api_;
        }
        api_ = nullptr; computeProgram_ = drawProgram_ = sharedDepthProgram_ = fastSharedDepthProgram_ = vao_ = 0;
        fastUnavailable_=barrierChecked_=false;textureBarrier_=nullptr;
        std::fill(std::begin(buffers_), std::end(buffers_), 0u);
        geometry_ = {};
        materials_ = {};
        stats_ = {};
        clearLighting();
    }
};
} // namespace drakengard::native_model
#undef DRAKENGARD_NATIVE_GL_CALL

