#pragma once
#include "native_particle_lines.h"
#include "native_actor_overlay_blend.h"
#include "native_scene_depth.h"
#include <stdexcept>
#include <string>
#include <string_view>
#include <cstdlib>
namespace drakengard {
class NativeParticleLineRenderer {
#ifdef _WIN32
#define P_CALL __stdcall
#else
#define P_CALL
#endif
 using U=uint32_t;using I=int32_t;using B=uint8_t;
 struct Api {
#define F(ret,name,...) using name##T=ret(P_CALL*)(__VA_ARGS__);name##T name=reinterpret_cast<name##T>(gpuProc("gl" #name))
 F(U,CreateShader,U);F(void,ShaderSource,U,I,const char*const*,const I*);F(void,CompileShader,U);F(void,GetShaderiv,U,U,I*);F(void,GetShaderInfoLog,U,I,I*,char*);F(void,DeleteShader,U);F(U,CreateProgram);F(void,AttachShader,U,U);F(void,LinkProgram,U);F(void,GetProgramiv,U,U,I*);F(void,GetProgramInfoLog,U,I,I*,char*);F(void,DeleteProgram,U);F(void,UseProgram,U);F(I,GetUniformLocation,U,const char*);
 F(void,UniformMatrix4fv,I,I,B,const float*);F(void,Uniform3i,I,I,I,I);F(void,Uniform4ui,I,U,U,U,U);F(void,Uniform1i,I,I);
 F(void,GenVertexArrays,I,U*);F(void,DeleteVertexArrays,I,const U*);F(void,BindVertexArray,U);F(void,DrawArrays,U,I,I);
 F(void,GetIntegerv,U,I*);F(void,GetBooleanv,U,B*);F(B,IsEnabled,U);F(void,Enable,U);F(void,Disable,U);
 F(void,BindFramebuffer,U,U);F(void,Viewport,I,I,I,I);F(void,DepthMask,B);F(void,DepthFunc,U);F(void,ColorMask,B,B,B,B);F(void,ActiveTexture,U);F(void,BindTexture,U,U);F(void,BindSampler,U,U);F(U,GetError);
#undef F
 };
 using Barrier=void(P_CALL*)();
 using Stringi=const uint8_t*(P_CALL*)(U,U);
 using Attachment=void(P_CALL*)(U,U,U,I*);
 using Level=void(P_CALL*)(U,I,U,I*);
 using Parameter=void(P_CALL*)(U,U,I*);
 using GetFloat=void(P_CALL*)(U,float*);
#undef P_CALL
 std::unique_ptr<Api> a_;U program_{},vao_{};std::array<I,4> uni_{};NativeActorOverlayColorCopy previous_;
 Barrier barrier_{};bool barrierChecked_{};
 template<typename T> static T optionalProc(const char* n) noexcept {try{return reinterpret_cast<T>(gpuProc(n));}catch(...){return nullptr;}}
 // Shader reads precisely its own destination pixel. Draw exactly one
 // non-multisample GL_LINES segment per barrier, never batch overlapping
 // lines or alter integer blend, point order, projection, or depth test.
 bool orderedLineBarrier(U target,I w,I h) {
  static const bool enabled=[](){auto* q=std::getenv("DRAKENGARD_NATIVE_LINE_COLOR_BARRIER");return q&&q[0]=='1'&&!q[1];}();
  if(!enabled)return false;auto& a=*a_;
  if(!barrierChecked_){barrierChecked_=true;I major{},minor{},count{};a.GetIntegerv(0x821b,&major);a.GetIntegerv(0x821c,&minor);
   bool supported=major>4||(major==4&&minor>=5);
   if(!supported){auto get=optionalProc<Stringi>("glGetStringi");if(get){a.GetIntegerv(0x821d,&count);for(I i=0;i<count&&!supported;++i)if(auto v=get(0x1f03,U(i)))supported=std::string_view(reinterpret_cast<const char*>(v))=="GL_ARB_texture_barrier";}}
   if(supported)barrier_=optionalProc<Barrier>("glTextureBarrier");
  }
  if(!barrier_)return false;
  auto attach=optionalProc<Attachment>("glGetFramebufferAttachmentParameteriv");auto level=optionalProc<Level>("glGetTexLevelParameteriv");auto param=optionalProc<Parameter>("glGetTexParameteriv");
  auto getFloat=optionalProc<GetFloat>("glGetFloatv");if(!attach||!level||!param||!getFloat)return false;
  float lineWidth{};getFloat(0x0b21,&lineWidth);if(lineWidth!=1.f||a.IsEnabled(0x0b20))return false;
  I type{},tex{},lod{},draw{},samples{},sampleBuffers{};
  a.GetIntegerv(0x8825,&draw);a.GetIntegerv(0x80a8,&sampleBuffers);a.GetIntegerv(0x80a9,&samples);
  attach(0x8ca9,0x8ce0,0x8cd0,&type);attach(0x8ca9,0x8ce0,0x8cd1,&tex);
  if(draw!=0x8ce0||sampleBuffers||samples||type!=0x1702||U(tex)!=target)return false;
  attach(0x8ca9,0x8ce0,0x8cd2,&lod);if(lod!=0)return false;
  I prev{},width{},height{},format{},base{},minFilter{},compare{},swizzle[4]{};a.GetIntegerv(0x8069,&prev);a.BindTexture(0x0de1,target);
  level(0x0de1,0,0x1000,&width);level(0x0de1,0,0x1001,&height);level(0x0de1,0,0x1003,&format);
  param(0x0de1,0x813c,&base);param(0x0de1,0x2801,&minFilter);param(0x0de1,0x884c,&compare);param(0x0de1,0x8e46,swizzle);
  a.BindTexture(0x0de1,U(prev));
  if(a.GetError())throw std::runtime_error("particle line barrier target query");
  return width==w&&height==h&&format==0x8058&&base==0&&compare==0&&swizzle[0]==0x1903&&swizzle[1]==0x1904&&swizzle[2]==0x1905&&swizzle[3]==0x1906&&(minFilter==0x2600||minFilter==0x2601);
 }
 static constexpr std::array<U,7> caps{0x0be2,0x0b71,0x0b44,0x0c11,0x0bd0,0x8db9,0x8c89};
 struct Saved{Api& a;I fbo{},program{},vao{},depthFn{},active{},tex{},sampler{},vp[4]{};B depthWrite{},mask[4]{},enabled[7]{};
  Saved(Api& g):a(g){a.GetIntegerv(0x8ca6,&fbo);a.GetIntegerv(0x8b8d,&program);a.GetIntegerv(0x85b5,&vao);a.GetIntegerv(0x0b74,&depthFn);a.GetIntegerv(0x0ba2,vp);a.GetBooleanv(0x0b72,&depthWrite);a.GetBooleanv(0x0c23,mask);for(unsigned i=0;i<caps.size();++i)enabled[i]=a.IsEnabled(caps[i]);a.GetIntegerv(0x84e0,&active);a.ActiveTexture(0x84c0);a.GetIntegerv(0x8069,&tex);a.GetIntegerv(0x8919,&sampler);}
  ~Saved(){a.ActiveTexture(0x84c0);a.BindTexture(0x0de1,U(tex));a.BindSampler(0,U(sampler));a.ActiveTexture(U(active));a.DepthMask(depthWrite);a.DepthFunc(U(depthFn));a.ColorMask(mask[0],mask[1],mask[2],mask[3]);for(unsigned i=0;i<caps.size();++i)(enabled[i]?a.Enable:a.Disable)(caps[i]);a.BindVertexArray(U(vao));a.UseProgram(U(program));a.BindFramebuffer(0x8ca9,U(fbo));a.Viewport(vp[0],vp[1],vp[2],vp[3]);}};
 U compile(U kind,const char* src){auto& a=*a_;U s=a.CreateShader(kind);a.ShaderSource(s,1,&src,nullptr);a.CompileShader(s);I ok{};a.GetShaderiv(s,0x8b81,&ok);if(!ok){char log[4096]{};a.GetShaderInfoLog(s,sizeof(log),nullptr,log);a.DeleteShader(s);throw std::runtime_error(log);}return s;}
 void initialize(){if(program_)return;auto& a=*a_;
 const char* vs=R"GLSL(#version 430 core
uniform mat4 currentM,previousM;uniform ivec3 sourcePt;uniform uvec4 color;
noperspective out float z; noperspective out vec4 rgba;
vec4 project(mat4 m){vec4 p=m*vec4(vec3(sourcePt)/32768.0,1.0);return trunc(vec4(p.xyz/p.w,p.w)*16.0);}
bool valid(vec4 p){return !any(isnan(p))&&!any(isinf(p))&&all(greaterThanEqual(p,vec4(0)))&&all(lessThan(p.xy,vec2(65536)));}
void main(){vec4 a=project(currentM),b=project(previousM);vec4 p=gl_VertexID==0?a:b;
 if(!valid(a)||!valid(b)){gl_Position=vec4(2.0,2.0,0,1);z=0;rgba=vec4(0);return;}
 vec2 xy=p.xy/16.0-vec2(1728,1808);gl_Position=vec4(xy.x/320.0-1.0,1.0-xy.y/240.0,0,1);
 z=floor(p.z/16.0);rgba=vec4(color.rgb,gl_VertexID==0?float(color.a):0.0);}
)GLSL";
 const char* fs=R"GLSL(#version 430 core
layout(binding=0) uniform sampler2D previous; noperspective in float z;noperspective in vec4 rgba;out vec4 outColor;
void main(){uint depth=uint(clamp(floor(z+0.5),0.0,65535.0));gl_FragDepth=1.0-float(depth)/65535.0;
 ivec4 src=ivec4(clamp(floor(rgba+0.5),vec4(0),vec4(255)));ivec4 dst=ivec4(round(texelFetch(previous,ivec2(gl_FragCoord.xy),0)*255.0));
 outColor=vec4(clamp(dst.rgb+(((src.rgb-dst.rgb)*src.a)>>7),ivec3(0),ivec3(255)),src.a)/255.0;
}
)GLSL";
 U v=0,f=0,p=0;try{v=compile(0x8b31,vs);f=compile(0x8b30,fs);p=a.CreateProgram();a.AttachShader(p,v);a.AttachShader(p,f);a.LinkProgram(p);I ok{};a.GetProgramiv(p,0x8b82,&ok);if(!ok){char log[4096]{};a.GetProgramInfoLog(p,sizeof(log),nullptr,log);throw std::runtime_error(log);}std::array<const char*,4> names{"currentM","previousM","sourcePt","color"};for(unsigned i=0;i<4;++i){uni_[i]=a.GetUniformLocation(p,names[i]);if(uni_[i]<0)throw std::runtime_error(names[i]);}a.GenVertexArrays(1,&vao_);if(!vao_)throw std::runtime_error("particle VAO");program_=p;p=0;}catch(...){if(p)a.DeleteProgram(p);if(v)a.DeleteShader(v);if(f)a.DeleteShader(f);throw;}a.DeleteShader(v);a.DeleteShader(f);}
public:
 // Native WGL/GL line raster coverage and rounding are explicit diagnostic
 // vs exact GS line rules. GPU evaluates all authored positions and both
 // projection matrices, with depth read and no depth write.
 bool draw(const NativeParticleLines& p,U framebuffer,U colorTex,I w,I h,std::string& err){
  if(p.alpha!=0x44||p.points.size()!=p.sourceCount||!framebuffer||!colorTex||w!=640||h!=480){err="unsupported native particle line parameters";return false;}
  try{if(!a_)a_=std::make_unique<Api>();auto& a=*a_;Saved restore(a);initialize();a.BindFramebuffer(0x8ca9,framebuffer);a.Viewport(0,0,w,h);a.UseProgram(program_);a.BindVertexArray(vao_);for(auto c:caps)a.Disable(c);a.Enable(0x0b71);a.DepthMask(0);a.DepthFunc(0x0201);a.ColorMask(1,1,1,1);a.ActiveTexture(0x84c0);a.BindSampler(0,0);
   a.UniformMatrix4fv(uni_[0],1,0,p.matrix.data());a.UniformMatrix4fv(uni_[1],1,0,p.matrix.data()+16);a.Uniform4ui(uni_[3],p.rgba&255,(p.rgba>>8)&255,(p.rgba>>16)&255,p.rgba>>24);
   const bool useBarrier=orderedLineBarrier(colorTex,w,h);
   if(useBarrier)a.BindTexture(0x0de1,colorTex);
   for(auto pt:p.points){
    if(useBarrier)barrier_();
    else {if(!previous_.copy(colorTex,w,h))throw std::runtime_error("particle ordered color copy");a.BindTexture(0x0de1,previous_.texture());}
    a.Uniform3i(uni_[2],pt[0],pt[1],pt[2]);a.DrawArrays(1,0,2);
   }
   if(useBarrier){a.BindTexture(0x0de1,0);if(a.GetError())throw std::runtime_error("particle line GL barrier error");static thread_local uint64_t batches{},points{};++batches;points+=p.points.size();if(batches<=8||batches%120==0)std::fprintf(stderr,"[native-line-color-barrier] batches=%llu points=%llu full_copies=0 ordered=1\n",(unsigned long long)batches,(unsigned long long)points);}
   if(a.GetError())throw std::runtime_error("particle line GL error");return true;
  }catch(const std::exception& e){err=e.what();return false;}
 }
 void shutdown(){if(!a_)return;previous_.release();if(program_)a_->DeleteProgram(program_);if(vao_)a_->DeleteVertexArrays(1,&vao_);a_.reset();program_=vao_=0;barrier_=nullptr;barrierChecked_=false;}
};
}
