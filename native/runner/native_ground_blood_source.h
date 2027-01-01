#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>
#include <memory>
#include <mutex>
#include <cstdio>
#include <cstring>
#include "native_billboard_particle_source.h"
namespace drakengard {
// Source geometry retained from original 234864; no GIF/VIF or raster data.
struct NativeGroundBloodSource {
 std::array<float,3> center{},normal{},tangent{};
 float radius{},age{},lifetime{};
 uint16_t type{};uint32_t rgba{};
};
struct NativeGroundBloodVertex {float x{},y{},z{},q{},s{},t{};};
inline bool nativeGroundBloodProject(const NativeGroundBloodSource& r,const std::array<float,16>& m,std::array<NativeGroundBloodVertex,4>& out){
 if(r.type>1||!std::isfinite(r.age)||!std::isfinite(r.lifetime)||!std::isfinite(r.radius)||r.age<0||r.age>=r.lifetime||r.radius<=0)return false;
 const auto& a=r.normal;const auto& b=r.tangent;
 std::array<float,4> u{(a[1]*b[2]-a[2]*b[1])*r.radius,(a[2]*b[0]-a[0]*b[2])*r.radius,(a[0]*b[1]-a[1]*b[0])*r.radius,0},v{b[0]*r.radius,b[1]*r.radius,b[2]*r.radius,0},c{r.center[0],r.center[1],r.center[2],1};
 // Keep authored multiplication order: transform basis vectors and center first, then combine corner coordinates.
 auto mul=[&](const std::array<float,4>& p){std::array<float,4> x{};for(unsigned i=0;i<4;i++)x[i]=((m[i]*p[0]+m[i+4]*p[1])+m[i+8]*p[2])+m[i+12]*p[3];return x;};
 auto U=mul(u),V=mul(v),C=mul(c);
 for(unsigned j=0;j<4;j++){
  const float x=(j&1)?-1.f:1.f,y=(j&2)?-1.f:1.f;
  std::array<float,4> p{};for(unsigned i=0;i<4;i++)p[i]=(U[i]*x+V[i]*y)+C[i];
  if(!std::isfinite(p[3])||p[3]<=0.f)return false;const float q=1.f/p[3];
  const float X=std::trunc(p[0]*q*16.f),Y=std::trunc(p[1]*q*16.f),Z=std::trunc(p[2]*q*16.f);
  if(!std::isfinite(X)||!std::isfinite(Y)||!std::isfinite(Z)||X<0||X>65535||Y<0||Y>65535||Z<0||Z>=2147483520.f)return false;
  out[j]={X,Y,float(((uint32_t(Z)>>4)+16u)&0xffffffu),q,float(j&1)*q,float(j>>1)*q};
 }
 return true;
}
inline uint64_t nativeGroundBloodDigest(std::span<const uint8_t> v){uint64_t h=14695981039346656037ull;for(uint8_t b:v)h=(h^b)*1099511628211ull;return h;}
struct NativeGroundBloodAtlas {std::array<std::vector<uint8_t>,2> index;std::array<uint8_t,64> palette{};};
inline bool nativeGroundBloodAtlas(std::span<const uint8_t> raw,NativeGroundBloodAtlas& out){
 // Verified original efblood.zim descriptor1: PSMT4 256x128, two contiguous horizontal 128 pages.
 if(raw.size()!=19648)return false;
 auto indices=raw.subspan(0xaa0,16384),pal=raw.subspan(0x4c60,64);
 if(nativeGroundBloodDigest(indices)!=0xadea75a4f4de0a2full||nativeGroundBloodDigest(pal)!=0x9044eba2bdd47f9dull)return false;
 for(unsigned k=0;k<2;k++){out.index[k].resize(8192);for(unsigned y=0;y<128;y++)for(unsigned x=0;x<64;x++)out.index[k][y*64+x]=indices[y*128+k*64+x];}
 for(unsigned i=0;i<64;i++)out.palette[i]=pal[i];return true;
}
// Authentic raw wZIM source is delivered to original fn2A78AC (a1), before relocation.
class NativeGroundBloodRegistry {
 std::mutex mutex_;std::array<std::shared_ptr<const NativeBillboardAtlas>,2> halves_{};
public:
 bool registerSource(std::span<const uint8_t> ram,uint32_t source){
  if(!particleAtlasRange(ram,source,19648)||particleAtlasRead32(ram,source)!=0x4d495a77u||particleAtlasRead32(ram,source+8)!=2||particleAtlasRead32(ram,source+12)!=2||particleAtlasRead32(ram,source+16)!=32||particleAtlasRead32(ram,source+20)!=112)return false;
  if(particleAtlasRead32(ram,source+72)!=0xa00||particleAtlasRead16(ram,source+76)!=1||particleAtlasRead32(ram,source+92)!=16384||particleAtlasRead32(ram,source+128)!=0x4bc0)return false;
  std::lock_guard lock(mutex_);if(halves_[0])return true;
  NativeGroundBloodAtlas atlas;if(!nativeGroundBloodAtlas(ram.subspan(source,19648),atlas))return false;
  for(unsigned i=0;i<2;++i){auto a=std::make_shared<NativeBillboardAtlas>();a->source=source;a->descriptor=source+72;a->id=0x100+i;a->width=a->height=128;a->bits=4;a->originalTex0=0x2006c505dd40ae60ull+i*32;a->indices=std::move(atlas.index[i]);a->clut.assign(atlas.palette.begin(),atlas.palette.end());a->hash=nativeGroundBloodDigest(a->indices);for(auto b:a->clut)a->hash=(a->hash^b)*1099511628211ull;halves_[i]=std::move(a);}
  std::fprintf(stderr,"[native-ground-blood-atlas] source=%x halves=2 width=128 height=128 hashes=%llx,%llx\n",source,(unsigned long long)halves_[0]->hash,(unsigned long long)halves_[1]->hash);return true;
 }
 std::shared_ptr<const NativeBillboardAtlas> resolve(uint16_t type,uint64_t tex0){if(type>1||tex0!=0x2006c505dd40ae60ull+type*32)return {};std::lock_guard lock(mutex_);return halves_[type];}
};
inline NativeGroundBloodRegistry nativeGroundBloodRegistry;
inline bool nativeGroundBloodProofEnabled(){static const bool on=[](){const auto* p=std::getenv("DRAKENGARD_NATIVE_GROUND_BLOOD_PROOF");return p&&p[0]=='1'&&!p[1];}();return on;}
struct NativeGroundBloodReference {std::array<uint64_t,4> xyz{};std::array<float,4> q{};};
struct NativeGroundBloodBatch {uint32_t queue{},queueOrdinal{},slot{},referenceQuads{};std::vector<NativeBillboardParticleBatch> quads;};
inline uint64_t nativeGroundBloodGroupDigest(const NativeGroundBloodBatch& g){uint64_t h=14695981039346656037ull;auto mix=[&](uint64_t v){for(unsigned i=0;i<8;i++){h=(h^(v&255u))*1099511628211ull;v>>=8;}};mix(g.queue);mix(g.queueOrdinal);mix(g.slot);for(const auto& b:g.quads){mix(b.asset->hash);mix(b.rgba);for(const auto& c:b.acceptedQuads)for(float x:c.corners)mix(std::bit_cast<uint32_t>(x));}return h;}
struct NativeGroundBloodPresentedGroup{uint64_t frame{},digest{};uint32_t slot{},queue{},ordinal{},quads{};};
// Trivially destructible and constant-initialized TLS avoids MinGW/Clang
// cross-static-library dynamic TLS initialization routines. Overflow fails closed.
struct NativeGroundBloodPresentLedger {std::array<NativeGroundBloodPresentedGroup,192> groups{};uint32_t count{};bool overflow{};};
inline constinit thread_local NativeGroundBloodPresentLedger nativeGroundBloodPendingPresent{};
inline void nativeGroundBloodBeginDraw(){nativeGroundBloodPendingPresent.count=0;nativeGroundBloodPendingPresent.overflow=false;}
inline void nativeGroundBloodRememberDraw(uint64_t f,const NativeGroundBloodBatch& g){if(!nativeGroundBloodProofEnabled())return;auto& p=nativeGroundBloodPendingPresent;if(p.count>=p.groups.size()){p.overflow=true;return;}p.groups[p.count++]={f,nativeGroundBloodGroupDigest(g),g.slot,g.queue,g.queueOrdinal,uint32_t(g.quads.size())};}
// GPU drawing and window presentation are different threads. Copy immutable
// frame receipts while still on the owning GPU worker, never read its TLS on UI.
inline std::vector<NativeGroundBloodPresentedGroup> nativeGroundBloodPrepareProof(uint64_t f){
 std::vector<NativeGroundBloodPresentedGroup> result;if(!nativeGroundBloodProofEnabled()||!f)return result;const auto& p=nativeGroundBloodPendingPresent;
 if(p.overflow){std::fprintf(stderr,"[native-ground-blood-draw-rejected] frame=%llu reason=proof-capacity\n",(unsigned long long)f);return result;}
 for(uint32_t i=0;i<p.count;i++)if(p.groups[i].frame==f)result.push_back(p.groups[i]);return result;
}
inline bool nativeGroundBloodPresent(uint64_t f,std::span<const NativeGroundBloodPresentedGroup> groups){
 if(!nativeGroundBloodProofEnabled()||!f||groups.empty())return false;static thread_local uint64_t last{};if(f==last)return false;
 for(const auto& g:groups)if(g.frame!=f||!g.quads)return false;
 last=f;for(const auto& g:groups)std::fprintf(stderr,"[native-ground-blood-present] frame=%llu slot=%u queue=%x ordinal=%u quads=%u digest=%llx\n",(unsigned long long)f,g.slot,g.queue,g.ordinal,g.quads,(unsigned long long)g.digest);return true;
}
inline bool nativeGroundBloodReferenceMatches(const NativeBillboardParticleBatch& b,const NativeGroundBloodReference& ref){
 if(b.acceptedQuads.size()!=1)return false;const auto& c=b.acceptedQuads.front().corners;int maxXY=0,maxZ=0;float maxQ=0;
 for(unsigned i=0;i<4;i++){const auto w=ref.xyz[i];maxXY=std::max({maxXY,std::abs(int(c[4*i])-int(w&0xffff)),std::abs(int(c[4*i+1])-int((w>>16)&0xffff))});maxZ=std::max(maxZ,std::abs(int(c[4*i+2])-int((w>>32)&0xffffff)));if(!std::isfinite(ref.q[i])||ref.q[i]<=0.f)return false;maxQ=std::max(maxQ,std::abs(c[4*i+3]-ref.q[i])/ref.q[i]);}
 const bool okay=maxXY<=1&&maxZ<=1&&maxQ<=0.00001f;if(!okay){static unsigned reports{};if(reports++<64)std::fprintf(stderr,"[native-ground-blood-corner-mismatch] xy=%d z=%d q_rel=%g\n",maxXY,maxZ,double(maxQ));}return okay;
}
inline bool nativeGroundBloodRead(std::span<const uint8_t> ram,uint32_t record,uint32_t rgba,uint64_t tex0,const std::array<float,16>& camera,NativeBillboardParticleBatch& out){
 if(!particleAtlasRange(ram,record,64))return false;
 NativeGroundBloodSource d;auto f=[&](uint32_t p){return std::bit_cast<float>(particleAtlasRead32(ram,record+p));};d.age=f(0);d.lifetime=f(4);d.radius=f(8);d.type=particleAtlasRead16(ram,record+12);d.rgba=rgba;
 for(unsigned i=0;i<3;i++){d.center[i]=f(16+4*i);d.normal[i]=f(32+4*i);d.tangent[i]=f(48+4*i);}
 auto atlas=nativeGroundBloodRegistry.resolve(d.type,tex0);std::array<NativeGroundBloodVertex,4> vs{};if(!atlas||!nativeGroundBloodProject(d,camera,vs))return false;
 NativeBillboardParticleBatch b;b.asset=std::move(atlas);b.sourceCount=b.acceptedCount=1;b.rgba=rgba;b.blend=0x42;b.uv={0,0,2048,2048};b.groundDecal=true;
 NativeBillboardAcceptedQuad q;q.sourceIndex=0;q.depth=uint32_t(vs[0].z);for(unsigned j=0;j<4;j++){q.corners[4*j]=vs[j].x;q.corners[4*j+1]=vs[j].y;q.corners[4*j+2]=vs[j].z;q.corners[4*j+3]=vs[j].q;}b.acceptedQuads.push_back(q);out=std::move(b);return true;
}
}
