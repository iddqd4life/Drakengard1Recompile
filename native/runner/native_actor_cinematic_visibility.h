#pragma once
#include "native_actor_scene.h"
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
namespace drakengard {
inline bool nativeActorCinematicVisibilityEnabled()noexcept{static const bool on=[](){const char* q=std::getenv("DRAKENGARD_NATIVE_CINEMATIC_VISIBILITY");return q&&q[0]=='1'&&q[1]=='\0';}();return on;}
using NativeActorVisibilityVec=std::array<float,4>;
inline NativeActorVisibilityVec nativeActorVisibilityMul(const NativeActorSceneMatrix& m,NativeActorVisibilityVec v){NativeActorVisibilityVec out{};for(size_t row=0;row<4;++row)for(size_t col=0;col<4;++col)out[row]+=std::bit_cast<float>(m.words[col*4+row])*v[col];return out;}
struct NativeActorVisibilityBounds {
 size_t vertices{},finite{},inside{},positiveW{};uint32_t commonOutside{63};
 float xmin{std::numeric_limits<float>::infinity()},ymin{xmin},xmax{-xmin},ymax{-xmin},wmin{xmin},wmax{-xmin},zmin{xmin},zmax{-xmin};
 bool complete{};
};
inline void nativeActorVisibilityPoint(NativeActorVisibilityBounds& out,NativeActorVisibilityVec h,std::array<float,2> origin,std::array<float,2> size){
 // Deliberately mirror the active native shared-depth vertex shader, not an
 // inferred PS2 screen raster. Only a common clip plane is a conservative
 // proof of no triangles: no interior vertices alone proves nothing.
 ++out.vertices;const float x=(h[0]-origin[0]*h[3])*(2.f/size[0])-h[3],y=-((h[1]-origin[1]*h[3])*(2.f/size[1])-h[3]),z=h[3]-h[2]*(2.f/16777215.f),w=h[3];
 if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||!std::isfinite(w)){out.commonOutside=0;return;}++out.finite;
 const uint32_t mask=uint32_t(x<-w)|(uint32_t(x>w)<<1)|(uint32_t(y<-w)<<2)|(uint32_t(y>w)<<3)|(uint32_t(z<-w)<<4)|(uint32_t(z>w)<<5);out.commonOutside&=mask;if(!mask)++out.inside;
 out.wmin=std::min(out.wmin,w);out.wmax=std::max(out.wmax,w);if(w>0){++out.positiveW;const float px=(x/w+1.f)*size[0]*.5f,py=(1.f-y/w)*size[1]*.5f,zq=z/w;out.xmin=std::min(out.xmin,px);out.xmax=std::max(out.xmax,px);out.ymin=std::min(out.ymin,py);out.ymax=std::max(out.ymax,py);out.zmin=std::min(out.zmin,zq);out.zmax=std::max(out.zmax,zq);}
}
inline NativeActorVisibilityBounds computeNativeActorVisibilityBounds(const NativeActorSceneSubmission& d,std::array<float,2> origin,std::array<float,2> size){
 NativeActorVisibilityBounds out;if(!d.mesh||size[0]<=0||size[1]<=0)return out;const auto& b=d.mesh->bytes;
 const auto fits=[&](size_t o,size_t n){return o<=b.size()&&n<=b.size()-o;};const auto s16=[&](size_t o){return float(int16_t(uint16_t(b[o])|uint16_t(b[o+1])<<8));};
 for(const auto& part:d.mesh->parsed.mesh.parts)for(const auto& block:part.positionBlocks){if(!fits(block.positionsOffset,size_t(block.vertexCount)*6)||!fits(block.weightsOffset,size_t(block.vertexCount)*4)||!fits(block.boneIdsOffset,4))return out;
  for(size_t i=0;i<block.vertexCount;++i){const size_t p=block.positionsOffset+i*6;NativeActorVisibilityVec v{s16(p),s16(p+2),s16(p+4),1};NativeActorVisibilityVec sum{};float total=0;
   for(size_t j=0;j<4;++j){const uint32_t bone=b[block.boneIdsOffset+j];const float weight=float(b[block.weightsOffset+i*4+j])/255.f;if(weight<=0||bone>=d.pose.size())continue;const auto q=nativeActorVisibilityMul(d.pose[bone],v);for(size_t k=0;k<3;++k)sum[k]+=q[k]*weight;total+=weight;}
   if(total>0)for(size_t k=0;k<3;++k)v[k]=sum[k]/total;for(size_t k=0;k<3;++k)v[k]*=255.f;
   nativeActorVisibilityPoint(out,nativeActorVisibilityMul(d.camera,nativeActorVisibilityMul(d.scale,v)),origin,size);
  }}
 out.complete=out.vertices!=0&&out.vertices==out.finite;return out;
}
inline void logNativeActorCinematicVisibility(const NativeActorSceneFrame& f,std::array<float,2> origin,std::array<float,2> size){for(const auto&d:f.draws){if(nativeActorIsOffscreen(d))continue;const auto b=computeNativeActorVisibilityBounds(d,origin,size);std::fprintf(stderr,"[native-cinematic-actor-projection] frame=%llu ordinal=%u caller=%x mesh=%016llx material=%016llx slot=%u,%u bones=%zu ordinary=%u flags=%x vertices=%zu finite=%zu inside=%zu wpos=%zu common_outside=%x complete=%u xy=%g,%g,%g,%g w=%g,%g z=%g,%g\n",(unsigned long long)f.frameId,d.ordinal,d.sourceCaller,(unsigned long long)(d.mesh?d.mesh->parsed.key.hash:0),(unsigned long long)(d.material?d.material->hash:0),d.passInputs.primarySlot,d.passInputs.secondarySlot,d.pose.size(),unsigned(d.ordinaryLighting),d.mesh?d.mesh->parsed.groupFlags:0,b.vertices,b.finite,b.inside,b.positiveW,b.commonOutside,unsigned(b.complete),b.xmin,b.ymin,b.xmax,b.ymax,b.wmin,b.wmax,b.zmin,b.zmax);}}
void* gpuProc(const char*);
// Bounded diagnostic only. SAMPLES_PASSED counts actual native fragment depth
// and discard success before the later scene blur; never changes draw state.
class NativeActorCinematicSampleProbe {
#if defined(_WIN32)
#define VIS_CALL __stdcall
#else
#define VIS_CALL
#endif
 using U=uint32_t;using I=int32_t;
 using Gen=void(VIS_CALL*)(I,U*);using Begin=void(VIS_CALL*)(U,U);using End=void(VIS_CALL*)(U);using Get=void(VIS_CALL*)(U,U,U*);using Delete=void(VIS_CALL*)(I,const U*);using Current=void(VIS_CALL*)(U,U,I*);
#undef VIS_CALL
 U name_{};bool open_{};End end_{};Get get_{};Delete del_{};
public:
 explicit NativeActorCinematicSampleProbe(bool on){if(!on)return;auto gen=reinterpret_cast<Gen>(gpuProc("glGenQueries"));auto begin=reinterpret_cast<Begin>(gpuProc("glBeginQuery"));end_=reinterpret_cast<End>(gpuProc("glEndQuery"));get_=reinterpret_cast<Get>(gpuProc("glGetQueryObjectuiv"));del_=reinterpret_cast<Delete>(gpuProc("glDeleteQueries"));auto current=reinterpret_cast<Current>(gpuProc("glGetQueryiv"));if(!gen||!begin||!end_||!get_||!del_||!current)return;I active{};current(0x8914,0x8865,&active);if(active)return;gen(1,&name_);if(name_){begin(0x8914,name_);open_=true;}}
 NativeActorCinematicSampleProbe(const NativeActorCinematicSampleProbe&)=delete;
 ~NativeActorCinematicSampleProbe(){if(open_)end_(0x8914);if(name_)del_(1,&name_);}
 void finish(uint64_t frame,uint32_t ordinal,unsigned phase,size_t strips,bool submitted){if(!open_)return;end_(0x8914);open_=false;U samples{};get_(name_,0x8866,&samples);std::fprintf(stderr,"[native-cinematic-actor-samples] frame=%llu ordinal=%u phase=%u strips=%zu submitted=%u samples=%u\n",(unsigned long long)frame,ordinal,phase,strips,unsigned(submitted),samples);}
};
} // namespace drakengard


