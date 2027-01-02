#pragma once
// Read-only original fade source census; never authorizes omission.
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace drakengard {
inline bool nativeTitleFadeWitnessEnabled()noexcept{static const bool on=[](){auto* v=std::getenv("DRAKENGARD_NATIVE_TITLE_FADE_WITNESS");return v&&v[0]=='1'&&!v[1];}();return on;}
template<class T> inline T nativeTitleFadeRead(const uint8_t* m,uint32_t a)noexcept{T v{};if(m&&uint64_t(a)+sizeof(v)<=0x2000000u)std::memcpy(&v,m+a,sizeof(v));return v;}
struct NativeTitleFadeWitness {
 uint64_t serial{},seen{};uint32_t owner{},sp{},ra{},root{},cursor{},timer{},mode{};std::array<uint32_t,164> tails{};bool active{},first{},leaf{},second{},color{},resume{};const char* gap{};
 void fail(const char* x)noexcept{if(!gap)gap=x;}
 void entry(const uint8_t* m,uint32_t obj,uint32_t stack,uint32_t ret)noexcept{
  ++serial;active=false;if(!obj||obj>0x2000000u-0x138u||seen>=64)return;const auto t=nativeTitleFadeRead<uint32_t>(m,obj+0x124);if(!t)return;++seen;active=true;first=leaf=second=color=resume=false;gap=nullptr;owner=obj;sp=stack;ra=ret;timer=t;mode=nativeTitleFadeRead<uint32_t>(m,obj+0x134);root=nativeTitleFadeRead<uint32_t>(m,0x4f9250);cursor=nativeTitleFadeRead<uint32_t>(m,0x4f9254);for(uint32_t i=0;i<164;++i)tails[i]=nativeTitleFadeRead<uint32_t>(m,0x4f9258u+4u*i);if(ra!=0x27f7c8u||mode||!root||cursor!=root+0xa40u)fail("parent-scope");std::fprintf(stderr,"[native-title-fade-witness] phase=entry serial=%llu owner=%x sp=%x ra=%x timer=%u mode=%u root=%x cursor=%x slot162=%x gap=%s\n",(unsigned long long)serial,owner,sp,ra,timer,mode,root,cursor,tails[162],gap?gap:"-");
 }
 void firstRead(uint32_t v,uint32_t obj,uint32_t stack,uint32_t ret)noexcept{if(!active)return;if(first||v!=timer||obj!=owner||stack+0x20u!=sp||ret!=0x27807cu)fail("first-read");first=true;std::fprintf(stderr,"[native-title-fade-witness] phase=first-read serial=%llu actual_v0=%u gap=%s\n",(unsigned long long)serial,v,gap?gap:"-");}
 void leafEnter(uint32_t obj,uint32_t builder,uint32_t stack,uint32_t ret)noexcept{if(!active)return;if(leaf||!first||obj!=owner||builder!=0x4f94f0u||stack+0x20u!=sp||ret!=0x278104u)fail("leaf-entry");leaf=true;std::fprintf(stderr,"[native-title-fade-witness] phase=leaf-entry serial=%llu owner=%x builder=%x call=2780fc ret=%x sp=%x gap=%s\n",(unsigned long long)serial,obj,builder,ret,stack,gap?gap:"-");}
 void secondRead(uint32_t v,uint32_t stack,uint32_t ret)noexcept{if(!active)return;if(!leaf||second||v!=timer||stack+0x50u!=sp||ret!=0x2778acu)fail("second-read");second=true;std::fprintf(stderr,"[native-title-fade-witness] phase=second-read serial=%llu actual_v0=%u gap=%s\n",(unsigned long long)serial,v,gap?gap:"-");}
 void colorStore(const uint8_t* m,uint32_t addr,uint64_t val)noexcept{if(!active)return;if(!second||color||addr!=cursor+0x60u||nativeTitleFadeRead<uint64_t>(m,addr)!=val)fail("color-store");color=true;std::fprintf(stderr,"[native-title-fade-witness] phase=color-store serial=%llu pc=2778c0 addr=%x rgba=%016llx gap=%s\n",(unsigned long long)serial,addr,(unsigned long long)val,gap?gap:"-");}
 void parentResume(uint32_t obj,uint32_t stack,uint32_t ret)noexcept{if(!active)return;if(!color||resume||obj!=owner||stack+0x20u!=sp||ret!=0x278104u)fail("parent-resume");resume=true;}
 void closure(const uint8_t* m,uint32_t obj,uint32_t stack,uint32_t ret)noexcept{if(!active)return;if(!resume||obj!=owner||stack+0x20u!=sp||ret!=0x278104u||nativeTitleFadeRead<uint32_t>(m,0x4f9250)!=root||nativeTitleFadeRead<uint32_t>(m,0x4f9254)!=cursor+0xb0u)fail("closure");for(uint32_t i=0;i<164;++i)if(nativeTitleFadeRead<uint32_t>(m,0x4f9258u+4u*i)!=(i==162?cursor+0xa0u:tails[i]))fail("tail");std::fprintf(stderr,"[native-title-fade-witness] phase=closure serial=%llu owner=%x actual_parent_resume=%u slot162=%x cursor=%x timer=%u gap=%s source_census_only=1\n",(unsigned long long)serial,owner,unsigned(resume),nativeTitleFadeRead<uint32_t>(m,0x4f94e0),nativeTitleFadeRead<uint32_t>(m,0x4f9254),timer,gap?gap:"-");active=false;}
};
inline NativeTitleFadeWitness& nativeTitleFadeWitness()noexcept{static thread_local NativeTitleFadeWitness w;return w;}
}
