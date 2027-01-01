#pragma once
#include "native_sp_particle_source.h"
#include "native_billboard_particle_source.h"
#include "native_actor_overlay_blend.h"
#include "native_particle_copy_region.h"
#include <string_view>
#include <cstdlib>
#include <stdexcept>
#include <string>
namespace drakengard {
// CSpEffectParticle source geometry, native GL GPU transform, atlas sample,
// per ordered sprite integer color blend, original RGB-only depth semantics.
class NativeSpParticleRenderer {
#ifdef _WIN32
#define P_CALL __stdcall
#else
#define P_CALL
#endif
 using U=uint32_t;using I=int32_t;using B=uint8_t;
 struct Api {
#define F(ret,name,...) using name##T=ret(P_CALL*)(__VA_ARGS__);name##T name=reinterpret_cast<name##T>(gpuProc("gl" #name))
 F(U,CreateShader,U);F(void,ShaderSource,U,I,const char*const*,const I*);F(void,CompileShader,U);F(void,GetShaderiv,U,U,I*);F(void,GetShaderInfoLog,U,I,I*,char*);F(void,DeleteShader,U);F(U,CreateProgram);F(void,AttachShader,U,U);F(void,LinkProgram,U);F(void,GetProgramiv,U,U,I*);F(void,GetProgramInfoLog,U,I,I*,char*);F(void,DeleteProgram,U);F(void,UseProgram,U);F(I,GetUniformLocation,U,const char*);
 F(void,UniformMatrix4fv,I,I,B,const float*);F(void,Uniform4fv,I,I,const float*);F(void,Uniform4ui,I,U,U,U,U);F(void,Uniform1f,I,float);F(void,Uniform1ui,I,U);
 F(void,GenVertexArrays,I,U*);F(void,DeleteVertexArrays,I,const U*);F(void,BindVertexArray,U);F(void,DrawArrays,U,I,I);
 F(void,GetIntegerv,U,I*);F(void,GetBooleanv,U,B*);F(B,IsEnabled,U);F(void,Enable,U);F(void,Disable,U);
 F(void,BindFramebuffer,U,U);F(void,Viewport,I,I,I,I);F(void,DepthMask,B);F(void,DepthFunc,U);F(void,ColorMask,B,B,B,B);F(void,ActiveTexture,U);F(void,BindTexture,U,U);F(void,BindSampler,U,U);F(U,GetError);
 F(void,GenTextures,I,U*);F(void,DeleteTextures,I,const U*);F(void,TexImage2D,U,I,I,I,I,I,U,U,const void*);F(void,TexParameteri,U,U,I);F(void,PixelStorei,U,I);F(void,BindBuffer,U,U);
#undef F
 };
 using Stringi=const uint8_t*(P_CALL*)(U,U);
#undef P_CALL
 std::unique_ptr<Api> a_;U program_{},vao_{},indices_{},clut_{};std::array<I,13> uni_{};uint64_t atlasHash_{};uint32_t atlasW_{},atlasH_{},atlasBits_{};NativeActorOverlayColorCopy previous_;
 bool regionOriginChecked_{},regionOriginKnown_{},regionClipControl_{};
 bool regionCopyTarget(I w,I h,bool ground) {
  // Bounded opt-in admission receipts; leave actual GL state unchanged.
  I profileMask{};bool profileQueried=false;
  const auto report=[&](unsigned reason,const char* label,const I* mode,I sampleBuffers,I samples,I smooth,const I* vp,I origin){
   static thread_local unsigned seen[2][8]{};auto& n=seen[ground?1:0][reason];if(n++<2)
    std::fprintf(stderr,"[native-particle-region-target] ground=%u reason=%s mode=%x,%x sample_buffers=%d samples=%d smooth=%d viewport=%d,%d,%d,%d origin=%x known=%u clip_control=%u profile_mask=%x profile_queried=%u\n",
       unsigned(ground),label,unsigned(mode[0]),unsigned(mode[1]),sampleBuffers,samples,smooth,vp[0],vp[1],vp[2],vp[3],unsigned(origin),unsigned(regionOriginKnown_),unsigned(regionClipControl_),unsigned(profileMask),unsigned(profileQueried));
  };
  static const bool enabled=[](){auto* q=std::getenv("DRAKENGARD_NATIVE_PARTICLE_REGION_COPY");return q&&q[0]=='1'&&!q[1];}();
  if(!enabled)return false;auto& a=*a_;
  if(w!=640||h!=480){I empty[4]{};report(1,"extent",empty,0,0,0,empty,0);return false;}
  // Only actual filled, non-multisample polygons. Do not alter GL state.
  I mode[2]{},samples{},sampleBuffers{},viewport[4]{};
  a.GetIntegerv(0x0b40,mode);a.GetIntegerv(0x80a8,&sampleBuffers);a.GetIntegerv(0x80a9,&samples);a.GetIntegerv(0x0ba2,viewport);
  // Preserve the original short-circuit gate: query smooth only if earlier
  // checks would reach it; -1 means unqueried, not disabled.
  I smooth=-1;
  // GL4.3 core §14.6.4 / Table23.10 has exactly one POLYGON_MODE enum
  // for both faces. Compatibility has independent front and back values.
  // Admit a zero/unwritten second value only after actual core-only profile
  // proof, never infer compatibility back-fill from front-fill.
  bool filled=mode[0]==0x1b02&&mode[1]==0x1b02;
  if(!filled&&mode[0]==0x1b02&&mode[1]==0){a.GetIntegerv(0x9126,&profileMask);profileQueried=true;filled=profileMask==0x00000001;}
  if(!filled){report(2,"mode",mode,sampleBuffers,samples,smooth,viewport,0);return false;}
  if(samples||sampleBuffers){report(3,"samples",mode,sampleBuffers,samples,smooth,viewport,0);return false;}
  smooth=a.IsEnabled(0x0b41);if(smooth){report(4,"smooth",mode,sampleBuffers,samples,smooth,viewport,0);return false;}
  if(viewport[0]||viewport[1]||viewport[2]!=w||viewport[3]!=h){report(5,"viewport",mode,sampleBuffers,samples,smooth,viewport,0);return false;}
  // GL4.5 / ARB_clip_control permits a different viewport Y mapping.
  // Cache only context capability; read actual origin on every eligible batch.
  if(!regionOriginChecked_){
   regionOriginChecked_=true;I major{},minor{},count{};a.GetIntegerv(0x821b,&major);a.GetIntegerv(0x821c,&minor);
   if(major>4||(major==4&&minor>=5)){regionClipControl_=regionOriginKnown_=true;}
   else if(major>=3){Stringi get{};try{get=reinterpret_cast<Stringi>(gpuProc("glGetStringi"));}catch(...){}
    if(get){a.GetIntegerv(0x821d,&count);if(count>=0){regionOriginKnown_=true;for(I i=0;i<count;++i){auto raw=get(0x1f03,U(i));if(!raw){regionOriginKnown_=false;break;}if(std::string_view(reinterpret_cast<const char*>(raw))=="GL_ARB_clip_control")regionClipControl_=true;}}}
   }
  }
  if(!regionOriginKnown_){report(6,"origin-unknown",mode,sampleBuffers,samples,smooth,viewport,0);return false;}
  I origin=0x8ca1;if(regionClipControl_){a.GetIntegerv(0x935c,&origin);if(origin!=0x8ca1){report(7,"origin",mode,sampleBuffers,samples,smooth,viewport,origin);return false;}}
  if(a.GetError())throw std::runtime_error("particle region target query");
  report(0,"admitted",mode,sampleBuffers,samples,smooth,viewport,origin);return true;
 }
 static constexpr std::array<U,7> caps{0x0be2,0x0b71,0x0b44,0x0c11,0x0bd0,0x8db9,0x8c89};
 struct Saved{Api& a;I fbo{},program{},vao{},depthFn{},active{},tex[3]{},sampler[3]{},vp[4]{},unpack{},align{},row{},skiprows{},skippixels{};B depthWrite{},mask[4]{},enabled[7]{};
  Saved(Api& g):a(g){a.GetIntegerv(0x8ca6,&fbo);a.GetIntegerv(0x8b8d,&program);a.GetIntegerv(0x85b5,&vao);a.GetIntegerv(0x0b74,&depthFn);a.GetIntegerv(0x0ba2,vp);a.GetBooleanv(0x0b72,&depthWrite);a.GetBooleanv(0x0c23,mask);for(unsigned i=0;i<caps.size();++i)enabled[i]=a.IsEnabled(caps[i]);a.GetIntegerv(0x84e0,&active);for(unsigned i=0;i<3;++i){a.ActiveTexture(0x84c0+i);a.GetIntegerv(0x8069,&tex[i]);a.GetIntegerv(0x8919,&sampler[i]);}a.GetIntegerv(0x88ef,&unpack);a.GetIntegerv(0x0cf5,&align);a.GetIntegerv(0x0cf2,&row);a.GetIntegerv(0x0cf3,&skiprows);a.GetIntegerv(0x0cf4,&skippixels);}
  ~Saved(){for(unsigned i=0;i<3;++i){a.ActiveTexture(0x84c0+i);a.BindTexture(0x0de1,U(tex[i]));a.BindSampler(i,U(sampler[i]));}a.ActiveTexture(U(active));a.BindBuffer(0x88ec,U(unpack));a.PixelStorei(0x0cf5,align);a.PixelStorei(0x0cf2,row);a.PixelStorei(0x0cf3,skiprows);a.PixelStorei(0x0cf4,skippixels);a.DepthMask(depthWrite);a.DepthFunc(U(depthFn));a.ColorMask(mask[0],mask[1],mask[2],mask[3]);for(unsigned i=0;i<caps.size();++i)(enabled[i]?a.Enable:a.Disable)(caps[i]);a.BindVertexArray(U(vao));a.UseProgram(U(program));a.BindFramebuffer(0x8ca9,U(fbo));a.Viewport(vp[0],vp[1],vp[2],vp[3]);}};
 U compile(U kind,const char* src){auto& a=*a_;U s=a.CreateShader(kind);a.ShaderSource(s,1,&src,nullptr);a.CompileShader(s);I ok{};a.GetShaderiv(s,0x8b81,&ok);if(!ok){char log[4096]{};a.GetShaderInfoLog(s,sizeof(log),nullptr,log);a.DeleteShader(s);throw std::runtime_error(log);}return s;}
 void initialize(){if(program_)return;auto& a=*a_;
 const char* vs=R"GLSL(#version 430 core
uniform mat4 camera;uniform vec4 sourcePt,lowerBound,upperBound;uniform float particleSize;uniform uint radiusLimit;uniform uint billboard;uniform vec4 billboardCorner[4],uvRectangle;
noperspective out vec2 uv;noperspective out float z;noperspective out float perspectiveQ;
void main(){
 if(billboard!=0u){
  vec4 p=billboardCorner[gl_VertexID];vec2 c=vec2(gl_VertexID&1,gl_VertexID>>1),xy=p.xy/16.0-vec2(1728,1808);
  gl_Position=vec4(xy.x/320.0-1.0,1.0-xy.y/240.0,0,1);perspectiveQ=billboard==2u?p.w:1.0;uv=billboard==2u?mix(uvRectangle.xy,uvRectangle.zw,c)*p.w:mix(uvRectangle.xy,uvRectangle.zw,c)+vec2(8);z=p.z;return;
 }
 perspectiveQ=1.0;vec4 clip=camera*sourcePt;vec3 p=clip.xyz/clip.w;vec3 q=trunc(p*16.0);
 if(any(isnan(q))||any(isinf(q))||any(lessThan(p,lowerBound.xyz))||any(greaterThan(p,upperBound.xyz))||q.z<0.0||q.z>2147483000.0){gl_Position=vec4(2.0,2.0,0,1);uv=vec2(0);z=0.0;return;}
 int fixedZ=int(q.z),r=min(int(trunc(particleSize)),int(radiusLimit<<12u)/(fixedZ+1));
 vec2 c=vec2(gl_VertexID&1,gl_VertexID>>1);
 vec2 xy=(q.xy+mix(vec2(-r),vec2(r),c))/16.0-vec2(1728,1808);
 gl_Position=vec4(xy.x/320.0-1.0,1.0-xy.y/240.0,0,1);uv=mix(vec2(8),vec2(488),c);z=float((uint(fixedZ)>>4u)&0xffffffu);
}
)GLSL";
 const char* fs=R"GLSL(#version 430 core
layout(binding=0) uniform sampler2D previous;layout(binding=1) uniform usampler2D indices;layout(binding=2) uniform usampler2D clut;
uniform uvec4 shadeRgb;uniform float shadeAlpha;uniform uint blendWord;uniform uint billboard;uniform uvec4 atlasInfo;
noperspective in vec2 uv;noperspective in float z;noperspective in float perspectiveQ;out vec4 outColor;
ivec4 texel(ivec2 p){ivec2 dim=ivec2(atlasInfo.xy);p=(p%dim+dim)%dim;uint k;
 if(atlasInfo.z==4u){uint packedByte=texelFetch(indices,ivec2(p.x>>1,p.y),0).r;k=(packedByte>>uint((p.x&1)*4))&15u;}
 else {k=texelFetch(indices,p,0).r;k=(k&0xe7u)|((k&8u)<<1u)|((k&16u)>>1u);}
 return ivec4(texelFetch(clut,ivec2(k,0),0));}
ivec4 filtered(){ivec2 q=ivec2(round(uv/perspectiveQ))-ivec2(8);ivec2 p=ivec2(floor(vec2(q)/16.0)),f=q-p*16;
 return (texel(p)*(16-f.x)*(16-f.y)+texel(p+ivec2(1,0))*f.x*(16-f.y)+texel(p+ivec2(0,1))*(16-f.x)*f.y+texel(p+ivec2(1,1))*f.x*f.y+128)>>8;}
ivec3 pick(uint sel,ivec4 src,ivec4 dst){return sel==0u?src.rgb:sel==1u?dst.rgb:ivec3(0);}
void main(){uint incoming=uint(clamp(floor(z+0.5),0.0,16777215.0));
 if(billboard==2u&&((incoming>65535u)!=(atlasInfo.w==1u)))discard;
 gl_FragDepth=1.0-float(min(incoming,65535u))/65535.0;
 ivec4 src=clamp((filtered()*ivec4(shadeRgb.rgb,clamp(int(trunc(shadeAlpha)),0,255)))>>7,ivec4(0),ivec4(255));
 ivec4 dst=ivec4(round(texelFetch(previous,ivec2(gl_FragCoord.xy),0)*255.0));
 uint a=blendWord&3u,b=(blendWord>>2u)&3u,c=(blendWord>>4u)&3u,d=(blendWord>>6u)&3u;
 int factor=c==0u?src.a:c==1u?dst.a:int((blendWord>>8u)&255u);
 ivec3 rgb=clamp(((pick(a,src,dst)-pick(b,src,dst))*factor>>7)+pick(d,src,dst),ivec3(0),ivec3(255));
 // TEST_2=53001: alpha NEVER + RGB_ONLY AFAIL, GEQUAL original Z.
 outColor=vec4(rgb,billboard!=0u?src.a:dst.a)/255.0;
}
)GLSL";
 U v=0,f=0,p=0;try{v=compile(0x8b31,vs);f=compile(0x8b30,fs);p=a.CreateProgram();a.AttachShader(p,v);a.AttachShader(p,f);a.LinkProgram(p);I ok{};a.GetProgramiv(p,0x8b82,&ok);if(!ok){char log[4096]{};a.GetProgramInfoLog(p,sizeof(log),nullptr,log);throw std::runtime_error(log);}std::array<const char*,13> names{"camera","sourcePt","lowerBound","upperBound","particleSize","radiusLimit","shadeRgb","shadeAlpha","blendWord","billboard","billboardCorner[0]","uvRectangle","atlasInfo"};for(unsigned i=0;i<names.size();++i){uni_[i]=a.GetUniformLocation(p,names[i]);if(uni_[i]<0)throw std::runtime_error(names[i]);}a.GenVertexArrays(1,&vao_);if(!vao_)throw std::runtime_error("particle VAO");a.GenTextures(1,&indices_);a.GenTextures(1,&clut_);if(!indices_||!clut_)throw std::runtime_error("particle source atlas textures");program_=p;p=0;}catch(...){if(p)a.DeleteProgram(p);if(v)a.DeleteShader(v);if(f)a.DeleteShader(f);throw;}a.DeleteShader(v);a.DeleteShader(f);}
 void uploadAtlas(uint64_t hash,uint32_t w,uint32_t h,uint32_t bits,const void* indexData,const void* palData){
  auto& a=*a_;if(atlasHash_==hash&&atlasW_==w&&atlasH_==h&&atlasBits_==bits)return;
  a.BindBuffer(0x88ec,0);a.PixelStorei(0x0cf5,1);a.PixelStorei(0x0cf2,0);a.PixelStorei(0x0cf3,0);a.PixelStorei(0x0cf4,0);
  auto upload=[&](U id,U unit,I fmt,I x,I y,U pixel,const void* data){a.ActiveTexture(unit);a.BindTexture(0x0de1,id);a.TexImage2D(0x0de1,0,fmt,x,y,0,pixel,0x1401,data);a.TexParameteri(0x0de1,0x2801,0x2600);a.TexParameteri(0x0de1,0x2800,0x2600);};
  upload(indices_,0x84c1,0x8232,bits==4?(w+1)/2:w,h,0x8d94,indexData);upload(clut_,0x84c2,0x8d7c,bits==4?16:256,1,0x8d99,palData);if(a.GetError())throw std::runtime_error("particle source atlas upload");
  atlasHash_=hash;atlasW_=w;atlasH_=h;atlasBits_=bits;
 }
public:
 bool draw(const NativeSpParticleBatch& p,U framebuffer,U colorTex,I w,I h,std::string& err){
  if(p.points.empty())return true;if(!p.asset||!framebuffer||!colorTex||w!=640||h!=480){err="unsupported native sprite particle parameters";return false;}
  try{if(!a_)a_=std::make_unique<Api>();auto& a=*a_;Saved restore(a);initialize();uploadAtlas(0x372f633e011fb951ull,32,32,8,p.asset->indices.data(),p.asset->clut.data());a.BindFramebuffer(0x8ca9,framebuffer);a.Viewport(0,0,w,h);a.UseProgram(program_);a.BindVertexArray(vao_);for(auto c:caps)a.Disable(c);a.Enable(0x0b71);a.DepthMask(0);a.DepthFunc(0x0203);a.ColorMask(1,1,1,0);a.ActiveTexture(0x84c1);a.BindTexture(0x0de1,indices_);a.BindSampler(1,0);a.ActiveTexture(0x84c2);a.BindTexture(0x0de1,clut_);a.BindSampler(2,0);a.ActiveTexture(0x84c0);a.BindSampler(0,0);
   a.Uniform1ui(uni_[9],0);a.Uniform4ui(uni_[12],32,32,8,0);a.UniformMatrix4fv(uni_[0],1,0,p.camera.data());a.Uniform4fv(uni_[2],1,p.lower.data());a.Uniform4fv(uni_[3],1,p.upper.data());a.Uniform1ui(uni_[5],p.radiusLimit);a.Uniform4ui(uni_[6],p.rgba[0],p.rgba[1],p.rgba[2],0);a.Uniform1f(uni_[7],p.alpha);a.Uniform1ui(uni_[8],uint32_t(p.blend&255)|uint32_t((p.blend>>32)&255)<<8);
   for(const auto& pt:p.points){if(!previous_.copy(colorTex,w,h))throw std::runtime_error("particle ordered color copy");a.BindTexture(0x0de1,previous_.texture());a.Uniform4fv(uni_[1],1,pt.position.data());a.Uniform1f(uni_[4],pt.size);a.DrawArrays(5,0,4);}
   if(a.GetError())throw std::runtime_error("particle sprite GL error");return true;
  }catch(const std::exception& e){err=e.what();return false;}
 }
 bool draw(const NativeBillboardParticleBatch& p,U framebuffer,U colorTex,I w,I h,std::string& err){
  if(!p.asset||p.acceptedQuads.size()!=p.acceptedCount||!nativeBillboardBlendSupported(p.blend)||p.clamp!=0||!framebuffer||!colorTex||w!=640||h!=480){err="unsupported native oriented particle parameters";return false;}
  try{if(!a_)a_=std::make_unique<Api>();auto& a=*a_;Saved restore(a);initialize();const auto& t=*p.asset;uploadAtlas(t.hash,t.width,t.height,t.bits,t.indices.data(),t.clut.data());
   a.BindFramebuffer(0x8ca9,framebuffer);a.Viewport(0,0,w,h);a.UseProgram(program_);a.BindVertexArray(vao_);for(auto c:caps)a.Disable(c);a.Enable(0x0b71);a.DepthMask(0);a.DepthFunc(0x0201);a.ColorMask(1,1,1,1);a.ActiveTexture(0x84c1);a.BindTexture(0x0de1,indices_);a.BindSampler(1,0);a.ActiveTexture(0x84c2);a.BindTexture(0x0de1,clut_);a.BindSampler(2,0);a.ActiveTexture(0x84c0);a.BindSampler(0,0);
   a.Uniform1ui(uni_[9],p.groundDecal?2:1);a.Uniform4ui(uni_[12],t.width,t.height,t.bits,0);const std::array<float,4> uv{float(p.uv[0]),float(p.uv[1]),float(p.uv[2]),float(p.uv[3])};a.Uniform4fv(uni_[11],1,uv.data());a.Uniform4ui(uni_[6],p.rgba&255,(p.rgba>>8)&255,(p.rgba>>16)&255,0);a.Uniform1f(uni_[7],float(p.rgba>>24));a.Uniform1ui(uni_[8],uint32_t(p.blend));
   const bool regionAllowed=regionCopyTarget(w,h,p.groundDecal);uint64_t regionQuads=0,regionPixels=0;
   for(const auto& q:p.acceptedQuads){
    // Snapshot once before the complete ordered quad, INCLUDING both disjoint
    // ground-decal depth classes. No read from live framebuffer, no reordering.
    const auto rect=regionAllowed?nativeParticleCopyRegion(q.corners,w,h):std::nullopt;
    const bool partial=rect&&uint64_t(rect->width)*rect->height<uint64_t(w)*h;
    if(regionAllowed&&!partial){static thread_local unsigned seen[2][2]{};auto& n=seen[p.groundDecal?1:0][rect?1:0];if(n++<2)std::fprintf(stderr,"[native-particle-region-bounds] ground=%u reason=%s xy16=%g,%g;%g,%g;%g,%g;%g,%g rect=%d,%d,%d,%d\n",unsigned(p.groundDecal),rect?"full":"empty-or-invalid",double(q.corners[0]),double(q.corners[1]),double(q.corners[4]),double(q.corners[5]),double(q.corners[8]),double(q.corners[9]),double(q.corners[12]),double(q.corners[13]),rect?rect->x:0,rect?rect->y:0,rect?rect->width:0,rect?rect->height:0);}
    if(partial){if(!previous_.copyRegion(colorTex,w,h,rect->x,rect->y,rect->width,rect->height))throw std::runtime_error("particle ordered region color copy");++regionQuads;regionPixels+=uint64_t(rect->width)*rect->height;}
    else if(!previous_.copy(colorTex,w,h))throw std::runtime_error("particle ordered color copy");
    a.BindTexture(0x0de1,previous_.texture());a.Uniform4fv(uni_[10],4,q.corners.data());if(!p.groundDecal){a.DepthFunc(q.depth>65535u?0x0207:0x0201);a.DrawArrays(5,0,4);}else{
    const float mn=std::min({q.corners[2],q.corners[6],q.corners[10],q.corners[14]}),mx=std::max({q.corners[2],q.corners[6],q.corners[10],q.corners[14]});
    if(mn<=65535.f){a.Uniform4ui(uni_[12],t.width,t.height,t.bits,0);a.DepthFunc(0x0201);a.DrawArrays(5,0,4);}
    if(mx>65535.f){a.Uniform4ui(uni_[12],t.width,t.height,t.bits,1);a.DepthFunc(0x0207);a.DrawArrays(5,0,4);}
   }}
   if(a.GetError())throw std::runtime_error("oriented particle GL error");
   if(regionQuads){struct Totals{uint64_t batches{},quads{},pixels{};};static thread_local Totals totals[2]{};auto& t=totals[p.groundDecal?1:0];++t.batches;t.quads+=regionQuads;t.pixels+=regionPixels;if(t.batches<=8||t.batches%120==0)std::fprintf(stderr,"[native-particle-region-copy] ground=%u batches=%llu quads=%llu pixels=%llu full_pixels=%llu ordered=1\n",unsigned(p.groundDecal),(unsigned long long)t.batches,(unsigned long long)t.quads,(unsigned long long)t.pixels,(unsigned long long)(t.quads*uint64_t(w)*h));}
   return true;
  }catch(const std::exception& e){err=e.what();return false;}
 }
 void shutdown(){if(!a_)return;previous_.release();if(program_)a_->DeleteProgram(program_);if(vao_)a_->DeleteVertexArrays(1,&vao_);if(indices_)a_->DeleteTextures(1,&indices_);if(clut_)a_->DeleteTextures(1,&clut_);a_.reset();program_=vao_=indices_=clut_=0;atlasHash_=0;atlasW_=atlasH_=atlasBits_=0;regionOriginChecked_=regionOriginKnown_=regionClipControl_=false;}
};
}
