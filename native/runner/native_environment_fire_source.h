#pragma once
#include "native_ground_blood_source.h"
#include "native_scene_mode.h"
#include <optional>
namespace drakengard {
// Original effire.zim, PAL root23 child3 authenticated by full source hash and payload.
class NativeEnvironmentFireAtlas {
 std::mutex mutex_;std::shared_ptr<const NativeBillboardAtlas> atlas_;
public:
 bool registerSource(std::span<const uint8_t> ram,uint32_t source){
  if(!particleAtlasRange(ram,source,67136)||particleAtlasRead32(ram,source)!=0x4d495a77u||particleAtlasRead32(ram,source+8)!=1||particleAtlasRead32(ram,source+12)!=1||particleAtlasRead32(ram,source+16)!=32||particleAtlasRead32(ram,source+20)!=72||particleAtlasRead64(ram,source+56)!=0x20078105a9342c00ull)return false;
  const auto raw=ram.subspan(source,67136);if(nativeGroundBloodDigest(raw)!=0x9a3e2ad43aadc9e9ull)return false;
  auto p=raw.subspan(0x160,65536),clut=raw.subspan(0x10220,1024);if(nativeGroundBloodDigest(p)!=0x99db224c3c5d7152ull||nativeGroundBloodDigest(clut)!=0x4763acc2f4ace88aull)return false;
  std::lock_guard lock(mutex_);if(atlas_)return true;auto a=std::make_shared<NativeBillboardAtlas>();a->source=source;a->descriptor=source+32;a->id=0x110;a->width=1024;a->height=64;a->bits=8;a->originalTex0=0x20078106a9342c00ull;a->indices.assign(p.begin(),p.end());a->clut.assign(clut.begin(),clut.end());a->hash=0x5f9347405a794595ull;atlas_=a;
  std::fprintf(stderr,"[native-env-fire-atlas] source=%x width=1024 height=64 hash=%llx\n",source,(unsigned long long)a->hash);return true;
 }
 std::shared_ptr<const NativeBillboardAtlas> resolve(){std::lock_guard lock(mutex_);return atlas_;}
};
inline NativeEnvironmentFireAtlas nativeEnvironmentFireAtlas;
inline bool nativeEnvironmentFireDirectEnabled(){static const bool on=[](){auto* v=std::getenv("DRAKENGARD_NATIVE_ENV_FIRE_DIRECT");return v&&v[0]=='1'&&!v[1];}();return on&&nativeRenderExclusive();}
inline bool nativeEnvironmentFireProofEnabled(){static const bool on=[](){auto* v=std::getenv("DRAKENGARD_NATIVE_ENV_FIRE_PROOF");return v&&v[0]=='1'&&!v[1];}();return (on||nativeEnvironmentFireDirectEnabled())&&nativeRenderExclusive();}
struct NativeEnvironmentFireCandidate {NativeBillboardParticleBatch batch;uint32_t record{};float distance{};};
// 237914/2381F8/237994: no VU state read. Original camera+0x20 matrix,
// camera world center and independent authored billboard basis/age curve.
inline std::optional<NativeEnvironmentFireCandidate> nativeEnvironmentFireCandidate(std::span<const uint8_t> ram,uint32_t camera,uint32_t record,uint32_t queue,uint32_t ordinal,uint64_t blend){
 if(!particleAtlasRange(ram,camera,0x110)||!particleAtlasRange(ram,record,64)||(blend!=0x48&&blend!=0x42))return {};
 auto F=[&](uint32_t a){return std::bit_cast<float>(particleAtlasRead32(ram,a));};const auto type=particleAtlasRead16(ram,record+12);if(type>1||blend!=(type==0?0x48u:0x42u))return {};
 const float age=F(record),life=F(record+4),size=F(record+8),angle=F(record+0x1c)-F(camera+0x18);const uint32_t rgba=particleAtlasRead32(ram,record+0x30);
 if(!std::isfinite(age)||!std::isfinite(life)||!std::isfinite(size)||!std::isfinite(angle)||age<0||life<=age||size<=0||std::abs(angle)>65536.f||(rgba>>24)<12)return {};
 std::array<float,16> m{};std::memcpy(m.data(),ram.data()+camera+0x20,64);for(float f:m)if(!std::isfinite(f))return {};
 const float x=F(record+16),y=F(record+20),z=F(record+24),dx=x-F(camera),dy=y-F(camera+4),dz=z-F(camera+8);
 const float dist=std::sqrt((dx*dx+dy*dy)+dz*dz);if(!std::isfinite(dist)||dist<1.f||dist>6000.f)return {};
 std::array<float,4> v{};for(unsigned i=0;i<4;i++)v[i]=((m[i]*x+m[i+4]*y)+m[i+8]*z)+m[i+12];if(!std::isfinite(v[3])||v[3]<=0)return {};const float q=1.f/v[3];for(unsigned i=0;i<3;i++)v[i]*=q;
 const float fz=v[2]*16.f;if(!std::isfinite(fz)||fz<0||fz>=2147483520.f)return {};const uint32_t d=uint32_t(fz)>>4,depth=std::min(d+(d>>3),65535u);
 float radius=size;const float phase=age/life,cut=std::bit_cast<float>(0x3eccccccu);if(phase<cut)radius*=std::cos((cut-phase)*std::bit_cast<float>(0x403c7edcu));
 // Source 237A0C..237A68 uses cosine and signed sqrt(1-cos^2).
 const int turn=int(angle*std::bit_cast<float>(0x3ea2f983u));const float reduced=angle-float((turn+(turn>0))>>1)*std::bit_cast<float>(0x40c90fdbu);const float c=std::cos(reduced);float s=std::sqrt(std::max(0.f,1.f-c*c));if(reduced<0)s=-s;
 const float sx=(F(camera+0x108)*F(camera+0xf8))*q,sy=(F(camera+0x10c)*F(camera+0xf8))*q;const float ux=sx*c,uy=sy*s,vx=sx*(-s),vy=sy*c;
 const float cxf=F(camera+0x100),cyf=F(camera+0x104);if(!std::isfinite(cxf)||!std::isfinite(cyf)||cxf<0||cyf<0||cxf>4096||cyf>4096)return {};const int cx=int(cxf),cy=int(cyf),w=int16_t(particleAtlasRead16(ram,camera+0xe4)),h=int16_t(particleAtlasRead16(ram,camera+0xe6));if(w<=0||h<=0||w>4096||h>4096)return {};
 const int minX=(cx-(w>>1))*16,minY=(cy-(h>>1))*16,maxX=minX+w*16,maxY=minY+h*16;
 NativeEnvironmentFireCandidate out;out.record=record;out.distance=dist;auto& b=out.batch;b.queue=queue;b.queueOrdinal=ordinal;b.slot=144;b.sourceCount=b.acceptedCount=1;b.rgba=rgba;b.blend=blend;b.sortKey=dist;b.environmentFire=true;b.asset=nativeEnvironmentFireAtlas.resolve();if(!b.asset)return {};
 const uint16_t u=uint16_t((uint32_t(phase*16.f)&15)*1024);b.uv={u,0,uint16_t(u+1008),1008};NativeBillboardAcceptedQuad a;a.depth=depth;unsigned common=15;
 for(unsigned j=0;j<4;j++){const float px=(j&1?radius:-radius),py=(j&2?radius:-radius);const float X=((ux*px+vx*py)+v[0])*16.f,Y=((uy*px+vy*py)+v[1])*16.f;if(!std::isfinite(X)||!std::isfinite(Y)||X<2.f||Y<2.f||X>=65408.f||Y>=65408.f)return {};const int xx=int(X),yy=int(Y);common&=(xx<minX?1u:0u)|(yy<minY?2u:0u)|(xx>maxX?4u:0u)|(yy>maxY?8u:0u);a.corners[4*j]=float(xx);a.corners[4*j+1]=float(yy);a.corners[4*j+2]=float(depth);a.corners[4*j+3]=1.f;}
 if(common)return {};b.acceptedQuads.push_back(a);return out;
}
}

