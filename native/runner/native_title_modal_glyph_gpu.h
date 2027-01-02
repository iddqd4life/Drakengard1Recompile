#pragma once
// PRIVATE PROPOSAL. Exact authored card-text raster; no source cut permission.
// All color/depth writes are actual native GL operations on the title target.
// No legacy state, packets, VRAM, readback or game-thread GPU wait.
#include "native_hud_font.h"
#include "native_title_modal_glyph_range.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
namespace drakengard {
using NativeTitleModalGlyphRecord=std::array<uint32_t,8>;
inline bool nativeTitleModalGlyphWitnessedCall(uint32_t call)noexcept{return call==0x2ee52cu||call==0x2ee56cu;}
inline bool nativeTitleModalGlyphWitnessedRange(const NativeTitleModalGlyphRange& r)noexcept{
 if(r.kind==NativeTitleModalGlyphKind::DirectCardText)return nativeTitleModalGlyphWitnessedCall(r.sourceCall)&&r.slot==163u&&r.groupOrdinal&&r.count&&r.count<=256u&&!r.sourceYq4;
 // Actual run927 formatter, ID43, two real groups; 17 attempts each,
 // last two are sentinel/control records and never GPU draws.
 if(r.kind==NativeTitleModalGlyphKind::DirectCardFormattedText){const bool shadow=r.sourceCall==0x2ef018u;return nativeTitleModalGlyphFormattedCall(r.sourceCall)&&r.slot==159u&&r.count==15u&&r.groupOrdinal==(shadow?1u:2u)&&!(r.sourceYq4&15)&&r.sourceYq4>=(shadow?3:2)*16&&r.sourceYq4<=(shadow?243:242)*16;}
 return false;
}
// Actual formatter parent computes both Y values from one pre-update S4.
// A single group or separated/relabelled pair never authorizes a draw.
inline bool nativeTitleModalGlyphFormatterPair(std::span<const NativeTitleModalGlyphRange> ranges)noexcept{
 if(ranges.empty()||ranges.front().kind!=NativeTitleModalGlyphKind::DirectCardFormattedText)return true;
 if(ranges.size()!=2)return false;
 const auto& a=ranges[0];const auto& b=ranges[1];
 return nativeTitleModalGlyphWitnessedRange(a)&&nativeTitleModalGlyphWitnessedRange(b)&&a.kind==b.kind&&a.sourceCall==0x2ef018u&&b.sourceCall==0x2ef040u&&a.frameId==b.frameId&&uint64_t(a.first)+a.count==b.first&&a.sourceYq4==b.sourceYq4+16;
}
inline bool nativeTitleModalGlyphWitnessedRecord(const NativeTitleModalGlyphRange& r,const NativeTitleModalGlyphRecord& rec,uint32_t local,int32_t previousX)noexcept{
 if((rec[0]&15u)||(rec[1]&15u)||rec[2]!=320u)return false;
 if(r.kind==NativeTitleModalGlyphKind::DirectCardText){const uint32_t expectedRgb=r.sourceCall==0x2ee52cu?0x202020u:0x4e5f64u;return (rec[5]&0xffffffu)==expectedRgb;}
 if(r.kind!=NativeTitleModalGlyphKind::DirectCardFormattedText)return false;
 const bool shadow=r.sourceCall==0x2ef018u;const int32_t x0=shadow?33*16:32*16,y=r.sourceYq4,x=int32_t(rec[0]);
 // Cursor is genuine formatter leaf source, never reconstructed here.
 // Bounds and exact first position are independently witnessed; exact
 // later inputs/advances are authenticated by the source transaction.
 return rec[5]==(shadow?0x40000000u:0x4000647fu)&&int32_t(rec[1])==y&&x>=x0&&x<=x0+157*16&&(!local?x==x0:x>previousX);
}
inline bool nativeTitleModalGlyphRequestedRanges(std::span<const NativeTitleModalGlyphRange> ranges)noexcept{
 for(const auto& r:ranges)if(r.kind==NativeTitleModalGlyphKind::DirectCardFormattedText&&!nativeTitleModalGlyphFormatterRequested())return false;
 return true;
}
inline bool nativeTitleModalGlyphSourceRecord(const NativeHudSceneSubmission& d,NativeTitleModalGlyphRecord& out)noexcept{
 if(d.sourceFunction!=0x2a6708u||d.gameCaller!=0x2a6c7cu||!d.archive||d.archive->rootIndex!=NativeHudBuiltinFontRootIndex||
    d.archive->textures.size()!=224||d.archive->identities.size()!=224||d.entryIndex>=224||!d.contentId||
    d.contentId!=d.archive->identities[d.entryIndex]||d.rect.depth!=0xffffu||d.alternateQuad||d.alternateRotate||
    d.rect.transform!=std::array<float,4>{}||d.rect.source!=std::array<float,4>{0,0,24,24}||
    d.magicCoreWidth!=UINT32_MAX||d.magicChargeWidthAfter!=UINT32_MAX||d.aerialPlan||d.pausePanelEvidence)return false;
 const auto& t=d.archive->textures[d.entryIndex];
 const uint32_t block=0x410u+(d.entryIndex/2u)*288u,palette=NativeHudBuiltinFontExtent+64u*(d.entryIndex&1u);
 if(t.texelOffset!=block||t.paletteOffset!=palette||t.texelBytes!=288||t.paletteBytes!=64||t.width!=24||t.height!=24||t.bitsPerTexel!=4||
   d.rect.texture!=std::array<uint32_t,4>{block,palette,4,24}||d.rect.textureHeight!=24)return false;
 const auto& dst=d.rect.destination;const auto& c=d.rect.rgbaScale;
 // Source q4 coordinates, one bounded authored integer square. This bound
 // guarantees the full integer rational bilinear denominator fits uint32.
 auto exact=[](float v,float low,float high){return std::isfinite(v)&&v>=low&&v<=high&&std::trunc(v)==v;};
 if(!exact(dst[0]*16.f,-32768.f,32767.f)||!exact(dst[1]*16.f,-32768.f,32767.f)||!exact(dst[2],1.f,128.f)||dst[2]!=dst[3])return false;
 for(float v:c)if(!exact(v*128.f,0.f,255.f))return false;
 if(c[3]>1.f)return false; // actual wrapper admission alpha <= 128
 out={uint32_t(int32_t(dst[0]*16.f)),uint32_t(int32_t(dst[1]*16.f)),uint32_t(dst[2])*16u,block,palette,
      uint32_t(c[0]*128.f)|(uint32_t(c[1]*128.f)<<8)|(uint32_t(c[2]*128.f)<<16)|(uint32_t(c[3]*128.f)<<24),d.entryIndex,d.ordinal};
 return true;
}
inline bool nativeTitleModalBuiltinArchiveExact(const NativeHudArchiveRef& a)noexcept{
 if(!a||a->rootIndex!=NativeHudBuiltinFontRootIndex||a->bytes.size()!=NativeHudBuiltinFontExtent+128u||
    nativeHudFontHash(std::span<const uint8_t>(a->bytes).first(NativeHudBuiltinFontExtent))!=NativeHudBuiltinFontHash)return false;
 for(unsigned parity=0;parity<2;++parity)for(unsigned i=0;i<16;++i){
  const auto p=NativeHudBuiltinFontExtent+parity*64u+i*4u;
  if(a->bytes[p]!=255||a->bytes[p+1]!=255||a->bytes[p+2]!=255||a->bytes[p+3]!=nativeHudFontCoverage(uint8_t(i),parity!=0))return false;
 }return true;
}
struct NativeTitleModalGlyphBatch{
 NativeHudArchiveRef archive;
 std::vector<NativeTitleModalGlyphRecord> records;
 std::vector<uint32_t> bins; // [tile offset,count] pairs, then input-order indices
 uint32_t first{},count{};
};
inline constexpr int nativeModalGlyphTile=16,nativeModalGlyphTilesX=40,nativeModalGlyphTilesY=30;
inline std::optional<NativeTitleModalGlyphBatch> buildNativeTitleModalGlyphBatch(const NativeHudSceneFrame& f,std::span<const NativeTitleModalGlyphRange> ranges)noexcept{
 try{
  if(!f.frameId||ranges.empty()||ranges.size()>64||!nativeTitleModalGlyphFormatterPair(ranges))return {};
  NativeTitleModalGlyphBatch b;b.first=ranges.front().first;
  uint64_t next=b.first;uint32_t previousGroup{},previousSlot{};bool first=true;std::vector<uint32_t> seenGroups;
  const auto kind=ranges.front().kind;
  for(const auto& r:ranges){
   if(r.kind!=kind||r.frameId!=f.frameId||!nativeTitleModalGlyphWitnessedRange(r)||
      r.first!=next||uint64_t(r.first)+r.count>f.draws.size()||r.contentIds.size()!=r.count||
      (!first&&(r.slot<previousSlot||(r.slot==previousSlot&&r.groupOrdinal<=previousGroup)))||std::find(seenGroups.begin(),seenGroups.end(),r.groupOrdinal)!=seenGroups.end()||b.records.size()+r.count>8192)return {};
   first=false;previousGroup=r.groupOrdinal;previousSlot=r.slot;seenGroups.push_back(r.groupOrdinal);int32_t previousX{};
   for(uint32_t i=0;i<r.count;++i){
    const auto& d=f.draws[r.first+i];NativeTitleModalGlyphRecord rec{};
    if(d.ordinal!=r.first+i||d.contentId!=r.contentIds[i]||!nativeTitleModalGlyphSourceRecord(d,rec))return {};
    if(!nativeTitleModalGlyphWitnessedRecord(r,rec,i,previousX))return {};previousX=int32_t(rec[0]);
    if(!b.archive){if(!nativeTitleModalBuiltinArchiveExact(d.archive))return {};b.archive=d.archive;}
    if(b.archive!=d.archive)return {};
    uint64_t id{};if(!nativeHudContentIdentity(d.archive->bytes,d.archive->textures[d.entryIndex],id)||id!=d.contentId)return {};
    b.records.push_back(rec);
   }next+=r.count;
  }
  b.count=uint32_t(b.records.size());
  constexpr uint32_t tiles=nativeModalGlyphTilesX*nativeModalGlyphTilesY;
  std::array<std::vector<uint32_t>,tiles> tmp;
  // Conservative tile binning of immutable authored rectangles only.
  // Actual pixel coverage and all sampling/geometry occur in the GPU shader.
  const auto floorDiv=[](int v,int divisor){return v>=0?v/divisor:-((-v+divisor-1)/divisor);};
  for(uint32_t i=0;i<b.count;++i){
   const auto& r=b.records[i];const int x=int32_t(r[0]),y=int32_t(r[1]),s=int(r[2]);
   int l=std::max(0,floorDiv(x,256)),t=std::max(0,floorDiv(y,256));
   int rr=std::min(nativeModalGlyphTilesX-1,floorDiv(x+s,256)),bb=std::min(nativeModalGlyphTilesY-1,floorDiv(y+s,256));
   for(int ty=t;ty<=bb;++ty)for(int tx=l;tx<=rr;++tx)tmp[ty*nativeModalGlyphTilesX+tx].push_back(i);
  }
  b.bins.resize(tiles*2);
  for(uint32_t i=0;i<tiles;++i){b.bins[2*i]=uint32_t(b.bins.size());b.bins[2*i+1]=uint32_t(tmp[i].size());b.bins.insert(b.bins.end(),tmp[i].begin(),tmp[i].end());}
  return b;
 }catch(...){return {};}
}
struct NativeTitleModalGlyphBatchSpan {size_t rangeFirst{},rangeCount{};uint32_t first{},count{};};
// Ordered immutable range list may contain native sprites/solids/dim markers
// between its direct groups. Batch only truly consecutive final draw ordinals.
inline std::optional<std::vector<NativeTitleModalGlyphBatchSpan>> nativeTitleModalGlyphBatchSpans(const NativeHudSceneFrame& f,std::span<const NativeTitleModalGlyphRange> ranges)noexcept{
 try{
  if(!f.frameId||ranges.size()>64||!nativeTitleModalGlyphFormatterPair(ranges))return {};std::vector<NativeTitleModalGlyphBatchSpan> out;
  uint64_t previousEnd=0;uint32_t previousSlot=0,previousGroup=0;std::vector<uint32_t> seen;
  const auto kind=ranges.empty()?NativeTitleModalGlyphKind{}:ranges.front().kind;
  for(size_t i=0;i<ranges.size();++i){const auto& r=ranges[i];
   if(r.frameId!=f.frameId||r.kind!=kind||!nativeTitleModalGlyphWitnessedRange(r)||r.contentIds.size()!=r.count||r.first<previousEnd||uint64_t(r.first)+r.count>f.draws.size()||(i&&(r.slot<previousSlot||(r.slot==previousSlot&&r.groupOrdinal<=previousGroup)))||std::find(seen.begin(),seen.end(),r.groupOrdinal)!=seen.end())return {};
   if(out.empty()||r.first!=previousEnd)out.push_back({i,1,r.first,r.count});else{++out.back().rangeCount;out.back().count+=r.count;}
   for(uint32_t j=0;j<r.count;++j)if(f.draws[r.first+j].sourceFunction==0x2e8874u||(f.draws[r.first+j].sourceFunction==0x2c1624u&&!f.draws[r.first+j].archive))return {}; // dedicated source marker cannot be swallowed
   previousEnd=uint64_t(r.first)+r.count;previousSlot=r.slot;previousGroup=r.groupOrdinal;seen.push_back(r.groupOrdinal);
  }return out;
 }catch(...){return {};}
}
inline constexpr std::string_view nativeTitleModalGlyphVertex=R"GLSL(#version 430 core
void main(){ vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(p*2.0-1.0,0,1); }
)GLSL";
inline std::string nativeTitleModalGlyphFragment(){
 return "#version 430 core\n"+std::string(nativeHudSampleGlsl)+R"GLSL(
layout(std430,binding=1) readonly buffer GlyphRecords { uint records[]; };
layout(std430,binding=2) readonly buffer GlyphBins { uint bins[]; };
layout(binding=0) uniform sampler2D previousColor;
layout(location=0) out vec4 resultColor;
uniform uint uCount;
uint coverage(uint byteOffset,uint palette,uvec2 texel){return sampleNativeHudRaw(byteOffset,palette,4u,24u,texel).a;}
void main(){
 ivec2 pixel=ivec2(gl_FragCoord.xy),logical=ivec2(pixel.x,479-pixel.y);
 if(any(lessThan(logical,ivec2(0)))||any(greaterThanEqual(logical,ivec2(640,480))))discard;
 uint tile=uint((logical.y>>4)*40+(logical.x>>4));
 uint at=bins[tile*2u],count=bins[tile*2u+1u];bool touched=false;
 ivec4 dst=ivec4(round(texelFetch(previousColor,pixel,0)*255.0));
 for(uint k=0u;k<count;++k){
  uint index=bins[at+k];if(index>=uCount)continue;
  uint q=index*8u;ivec2 start=ivec2(int(records[q]),int(records[q+1u]));uint den=records[q+2u];
  ivec2 delta=logical*16+ivec2(8)-start;
  if(any(lessThan(delta,ivec2(0)))||any(greaterThanEqual(delta,ivec2(int(den)))))continue;
  // UV endpoints .5 and 23.5. Rational numerator preserves every authored
  // subpixel without a float/4-bit interpolation approximation.
  uvec2 num=uvec2(delta)*23u,texel=num/den,frac=num%den;
  uint b=records[q+3u],p=records[q+4u];
  uint c00=coverage(b,p,texel),c10=c00,c01=c00,c11=c00;
  if(frac.x!=0u)c10=coverage(b,p,texel+uvec2(1,0));
  if(frac.y!=0u)c01=coverage(b,p,texel+uvec2(0,1));
  if(frac.x!=0u&&frac.y!=0u)c11=coverage(b,p,texel+uvec2(1,1));
  uint area=den*den;
  uint a=((c00*(den-frac.x)+c10*frac.x)*(den-frac.y)+(c01*(den-frac.x)+c11*frac.x)*frac.y+area/2u)/area;
  uint rgba=records[q+5u];ivec4 col=ivec4(int(rgba&255u),int((rgba>>8u)&255u),int((rgba>>16u)&255u),int(rgba>>24u));
  ivec4 src=clamp((ivec4(255,255,255,int(a))*col)>>7,ivec4(0),ivec4(255));
  // Original ALPHA44 integer blend, raw modulated A stored, depth ALWAYS
  // with max authored Z. Zero coverage is still an A=0 and depth write.
  dst.rgb=clamp(dst.rgb+(((src.rgb-dst.rgb)*src.a)>>7),ivec3(0),ivec3(255));
  dst.a=src.a;touched=true;
 }
 if(!touched)discard;
 resultColor=vec4(dst)/255.0;gl_FragDepth=0.0;
}
)GLSL";
}
void* gpuProc(const char*);
#ifdef _WIN32
#define DRAKENGARD_MODAL_GLYPH_CALL __stdcall
#else
#define DRAKENGARD_MODAL_GLYPH_CALL
#endif
class NativeTitleModalGlyphGpuRenderer {
 using U=uint32_t;using I=int32_t;using B=uint8_t;
 static constexpr U Tex2D=0x0de1,DrawFbo=0x8ca9,Rbo=0x8d41,Ssbo=0x90d2,Rgba8=0x8058,Depth24=0x81a6;
 static constexpr std::array<U,21> caps{0x0be2,0x0b71,0x0c11,0x0b44,0x0b90,0x0bd0,0x8db9,0x0bf2,0x8c89,0x809e,0x80a0,0x8e51,0x8037,0x3000,0x3001,0x3002,0x3003,0x3004,0x3005,0x3006,0x3007};
 struct Api {
#define MG_FN(R,N,...) using N##T=R(DRAKENGARD_MODAL_GLYPH_CALL*)(__VA_ARGS__);N##T N=load<N##T>("gl" #N)
  MG_FN(U,GetError);MG_FN(void,GetIntegerv,U,I*);MG_FN(void,GetDoublev,U,double*);MG_FN(void,GetIntegeri_v,U,U,I*);MG_FN(void,GetBooleanv,U,B*);MG_FN(B,IsEnabled,U);MG_FN(void,Enable,U);MG_FN(void,Disable,U);
  MG_FN(void,BindFramebuffer,U,U);MG_FN(U,CheckFramebufferStatus,U);MG_FN(void,GetFramebufferAttachmentParameteriv,U,U,U,I*);MG_FN(void,BindRenderbuffer,U,U);MG_FN(void,GetRenderbufferParameteriv,U,U,I*);
  MG_FN(void,ActiveTexture,U);MG_FN(void,BindTexture,U,U);MG_FN(void,BindSampler,U,U);MG_FN(void,GenTextures,I,U*);MG_FN(void,DeleteTextures,I,const U*);MG_FN(void,TexParameteri,U,U,I);MG_FN(void,TexStorage2D,U,I,U,I,I);MG_FN(void,GetTexLevelParameteriv,U,I,U,I*);
  MG_FN(void,CopyImageSubData,U,U,I,I,I,I,U,U,I,I,I,I,I,I,I);
  MG_FN(U,CreateShader,U);MG_FN(void,ShaderSource,U,I,const char*const*,const I*);MG_FN(void,CompileShader,U);MG_FN(void,GetShaderiv,U,U,I*);MG_FN(void,GetShaderInfoLog,U,I,I*,char*);MG_FN(void,DeleteShader,U);
  MG_FN(U,CreateProgram);MG_FN(void,AttachShader,U,U);MG_FN(void,LinkProgram,U);MG_FN(void,GetProgramiv,U,U,I*);MG_FN(void,GetProgramInfoLog,U,I,I*,char*);MG_FN(void,DeleteProgram,U);MG_FN(void,UseProgram,U);MG_FN(I,GetUniformLocation,U,const char*);MG_FN(void,Uniform1ui,I,U);
  MG_FN(void,GenVertexArrays,I,U*);MG_FN(void,DeleteVertexArrays,I,const U*);MG_FN(void,BindVertexArray,U);MG_FN(void,GenBuffers,I,U*);MG_FN(void,DeleteBuffers,I,const U*);MG_FN(void,BindBuffer,U,U);MG_FN(void,BindBufferBase,U,U,U);MG_FN(void,BufferData,U,ptrdiff_t,const void*,U);
  MG_FN(void,PolygonMode,U,U);MG_FN(void,DepthRange,double,double);MG_FN(void,Viewport,I,I,I,I);MG_FN(void,ColorMask,B,B,B,B);MG_FN(void,DepthMask,B);MG_FN(void,DepthFunc,U);MG_FN(void,DrawArrays,U,I,I);MG_FN(void,MemoryBarrier,U);
#undef MG_FN
  template<class T>static T load(const char* n){auto p=reinterpret_cast<T>(gpuProc(n));if(!p)throw std::runtime_error(std::string("missing modal glyph GL ")+n);return p;}
 };
 struct Saved{
  Api& a;I fbo{},rbo{},tex{},active{},sampler{},program{},vao{},ssbo{},depthFunc{};std::array<I,4> vp{};std::array<I,2> polygon{};std::array<double,2> depthRange{};std::array<I,3> bindings{};std::array<B,4> mask{};B depth{};std::array<B,caps.size()> enabled{};
  explicit Saved(Api& v):a(v){
   a.GetIntegerv(0x8ca6,&fbo);a.GetIntegerv(0x8ca7,&rbo);a.GetIntegerv(0x84e0,&active);a.ActiveTexture(0x84c0);a.GetIntegerv(0x8069,&tex);a.GetIntegeri_v(0x8919,0,&sampler);
   a.GetIntegerv(0x8b8d,&program);a.GetIntegerv(0x85b5,&vao);a.GetIntegerv(0x90d3,&ssbo);a.GetIntegerv(0x0b74,&depthFunc);a.GetIntegerv(0x0ba2,vp.data());a.GetIntegerv(0x0b40,polygon.data());a.GetDoublev(0x0b70,depthRange.data());a.GetBooleanv(0x0c23,mask.data());a.GetBooleanv(0x0b72,&depth);
   for(U i=0;i<bindings.size();++i)a.GetIntegeri_v(0x90d3,i,&bindings[i]);for(size_t i=0;i<caps.size();++i)enabled[i]=a.IsEnabled(caps[i]);
  }
  ~Saved(){for(size_t i=0;i<caps.size();++i)(enabled[i]?a.Enable:a.Disable)(caps[i]);a.DepthFunc(U(depthFunc));a.DepthMask(depth);a.ColorMask(mask[0],mask[1],mask[2],mask[3]);a.Viewport(vp[0],vp[1],vp[2],vp[3]);a.PolygonMode(0x0408,U(polygon[0]));a.DepthRange(depthRange[0],depthRange[1]);for(U i=0;i<bindings.size();++i)a.BindBufferBase(Ssbo,i,U(bindings[i]));a.BindBuffer(Ssbo,U(ssbo));a.BindVertexArray(U(vao));a.UseProgram(U(program));a.BindTexture(Tex2D,U(tex));a.BindSampler(0,U(sampler));a.ActiveTexture(U(active));a.BindRenderbuffer(Rbo,U(rbo));a.BindFramebuffer(DrawFbo,U(fbo));}
 };
 std::optional<Api> api_;U program_{},vao_{},scratch_{};std::array<U,3> buffers_{};I count_{-1};NativeHudArchiveRef uploaded_;
 static bool target(Api& a,U fbo,U color,U depth){
  if(!fbo||!color||!depth)return false;a.BindFramebuffer(DrawFbo,fbo);
  if(a.CheckFramebufferStatus(DrawFbo)!=0x8cd5)return false;
  auto attach=[&](U slot,U param){I v{};a.GetFramebufferAttachmentParameteriv(DrawFbo,slot,param,&v);return U(v);};
  if(attach(0x8ce0,0x8cd0)!=0x1702||attach(0x8ce0,0x8cd1)!=color||attach(0x8ce0,0x8cd2)!=0||attach(0x8ce0,0x8da7)!=0||attach(0x8d00,0x8cd0)!=Rbo||attach(0x8d00,0x8cd1)!=depth)return false;
  a.BindTexture(Tex2D,color);I w{},h{},fmt{};a.GetTexLevelParameteriv(Tex2D,0,0x1000,&w);a.GetTexLevelParameteriv(Tex2D,0,0x1001,&h);a.GetTexLevelParameteriv(Tex2D,0,0x1003,&fmt);
  if(w!=640||h!=480||fmt!=I(Rgba8))return false;
  a.BindRenderbuffer(Rbo,depth);I samples{};a.GetRenderbufferParameteriv(Rbo,0x8d42,&w);a.GetRenderbufferParameteriv(Rbo,0x8d43,&h);a.GetRenderbufferParameteriv(Rbo,0x8d44,&fmt);a.GetRenderbufferParameteriv(Rbo,0x8cab,&samples);
  I draw{};a.GetIntegerv(0x8825,&draw);return w==640&&h==480&&fmt==I(Depth24)&&samples==0&&draw==0x8ce0&&!a.GetError();
 }
 static U compile(Api& a,U kind,std::string_view code){
  U s=a.CreateShader(kind);if(!s)throw std::runtime_error("modal glyph shader allocation");const char* p=code.data();I len=I(code.size());a.ShaderSource(s,1,&p,&len);a.CompileShader(s);I ok{};a.GetShaderiv(s,0x8b81,&ok);
  if(!ok){char log[4096]{};a.GetShaderInfoLog(s,sizeof log,nullptr,log);a.DeleteShader(s);throw std::runtime_error(log);}return s;
 }
 void initialize(Api& a){
  if(program_)return;U v{},f{},p{},vao{},scratch{};std::array<U,3> b{};
  try{v=compile(a,0x8b31,nativeTitleModalGlyphVertex);f=compile(a,0x8b30,nativeTitleModalGlyphFragment());p=a.CreateProgram();if(!p)throw std::runtime_error("modal glyph program");a.AttachShader(p,v);a.AttachShader(p,f);a.LinkProgram(p);I ok{};a.GetProgramiv(p,0x8b82,&ok);if(!ok){char log[4096]{};a.GetProgramInfoLog(p,sizeof log,nullptr,log);throw std::runtime_error(log);}
   const I count=a.GetUniformLocation(p,"uCount");if(count<0)throw std::runtime_error("modal glyph count uniform");a.GenVertexArrays(1,&vao);a.GenBuffers(3,b.data());a.GenTextures(1,&scratch);
   if(!vao||!scratch||std::any_of(b.begin(),b.end(),[](U n){return !n;}))throw std::runtime_error("modal glyph GPU resources");
   a.BindTexture(Tex2D,scratch);a.TexParameteri(Tex2D,0x2801,0x2600);a.TexParameteri(Tex2D,0x2800,0x2600);a.TexStorage2D(Tex2D,1,Rgba8,640,480);
   if(a.GetError())throw std::runtime_error("modal glyph scratch allocation");program_=p;vao_=vao;scratch_=scratch;buffers_=b;count_=count;
  }catch(...){if(p)a.DeleteProgram(p);if(vao)a.DeleteVertexArrays(1,&vao);if(scratch)a.DeleteTextures(1,&scratch);a.DeleteBuffers(3,b.data());if(v)a.DeleteShader(v);if(f)a.DeleteShader(f);throw;}
  a.DeleteShader(v);a.DeleteShader(f);
 }
public:
 NativeTitleModalGlyphGpuRenderer()=default;NativeTitleModalGlyphGpuRenderer(const NativeTitleModalGlyphGpuRenderer&)=delete;NativeTitleModalGlyphGpuRenderer& operator=(const NativeTitleModalGlyphGpuRenderer&)=delete;
 bool provision(U fbo,U color,U depth,std::string* err=nullptr)noexcept{
  try{if(!api_)api_.emplace();auto& a=*api_;if(a.GetError()){if(err)*err="prior modal glyph GL error";return false;}Saved save(a);if(!target(a,fbo,color,depth)){if(err)*err="modal glyph native target mismatch";return false;}initialize(a);return !a.GetError();}catch(const std::exception& e){if(err)*err=e.what();return false;}
 }
 bool prepare(const NativeHudSceneFrame& f,std::span<const NativeTitleModalGlyphRange> ranges,U fbo,U color,U depth,std::string* err=nullptr)noexcept{
  if(!nativeTitleModalGlyphRequestedRanges(ranges)||!buildNativeTitleModalGlyphBatch(f,ranges)){if(err)*err="modal glyph semantic range mismatch/unrequested family";return false;}
  return provision(fbo,color,depth,err);
 }
 bool draw(const NativeHudSceneFrame& f,std::span<const NativeTitleModalGlyphRange> ranges,U fbo,U color,U depth,std::string* err=nullptr)noexcept{
  if(!nativeTitleModalGlyphRequestedRanges(ranges)){if(err)*err="modal glyph formatter family not requested";return false;}auto batch=buildNativeTitleModalGlyphBatch(f,ranges);if(!batch){if(err)*err="modal glyph semantic range mismatch";return false;}
  try{if(!api_)api_.emplace();auto& a=*api_;if(a.GetError()){if(err)*err="prior modal glyph GL error";return false;}Saved save(a);if(!target(a,fbo,color,depth)){if(err)*err="modal glyph native target mismatch";return false;}initialize(a);
   if(scratch_==color)return false;
   if(uploaded_!=batch->archive){a.BindBuffer(Ssbo,buffers_[0]);auto& bytes=batch->archive->bytes;a.BufferData(Ssbo,ptrdiff_t(bytes.size()),bytes.data(),0x88e4);if(a.GetError())return false;uploaded_=batch->archive;}
   a.BindBuffer(Ssbo,buffers_[1]);a.BufferData(Ssbo,ptrdiff_t(batch->records.size()*sizeof(NativeTitleModalGlyphRecord)),batch->records.data(),0x88e0);
   a.BindBuffer(Ssbo,buffers_[2]);a.BufferData(Ssbo,ptrdiff_t(batch->bins.size()*sizeof(U)),batch->bins.data(),0x88e0);
   for(U i=0;i<buffers_.size();++i)a.BindBufferBase(Ssbo,i,buffers_[i]);if(a.GetError())throw std::runtime_error("modal glyph GPU input");
   // Real native color snapshot, no framebuffer feedback/readback.
   a.MemoryBarrier(0x400|0x20|0x100);a.CopyImageSubData(color,Tex2D,0,0,0,0,scratch_,Tex2D,0,0,0,0,640,480,1);a.MemoryBarrier(0x100|0x8);
   a.BindTexture(Tex2D,scratch_);a.BindSampler(0,0);a.UseProgram(program_);a.Uniform1ui(count_,batch->count);a.BindVertexArray(vao_);a.Viewport(0,0,640,480);a.PolygonMode(0x0408,0x1b02);a.DepthRange(0.0,1.0);
   for(U c:caps)a.Disable(c);a.Enable(0x0b71);a.DepthFunc(0x0207);a.DepthMask(1);a.ColorMask(1,1,1,1);
   if(a.GetError())throw std::runtime_error("modal glyph GPU draw state");a.DrawArrays(0x0004,0,3);a.MemoryBarrier(0x400|0x8|0x100|0x20);
   if(a.GetError())throw std::runtime_error("modal glyph GPU draw");return true;
  }catch(const std::exception& e){if(err)*err=e.what();return false;}
 }
 void shutdown()noexcept{if(api_){auto& a=*api_;if(program_)a.DeleteProgram(program_);if(vao_)a.DeleteVertexArrays(1,&vao_);if(scratch_)a.DeleteTextures(1,&scratch_);a.DeleteBuffers(3,buffers_.data());}program_=vao_=scratch_=0;buffers_={};count_=-1;uploaded_.reset();api_.reset();}
};
#undef DRAKENGARD_MODAL_GLYPH_CALL
}
