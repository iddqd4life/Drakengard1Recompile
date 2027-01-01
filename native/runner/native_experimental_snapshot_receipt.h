#pragma once
// Exact successful-write receipt for private D1FIELD2 (three serialized
// sections only). Additional native bundle components are checked live by
// the render owner and separately attested; not part of this byte checksum.
#include <array>
#include <algorithm>
#include <cstdint>
#include <span>
namespace drakengard {
struct NativeExperimentalSnapshotHeader {
 uint64_t frame{},fnv{},bytes{};uint32_t actors{},terrain{},hud{},waterDraws{};bool waterAnimation{};
};
inline bool inspectNativeExperimentalSnapshot(std::span<const uint8_t> b,NativeExperimentalSnapshotHeader& out)noexcept {
 out={};using Bytes=std::span<const uint8_t>;
 const auto magic=[](Bytes p,const char* s){return p.size()>=8&&std::equal(p.begin(),p.begin()+8,s);};
 const auto read=[](Bytes p,size_t o,size_t n){uint64_t v=0;if(o>p.size()||n>p.size()-o)return v;for(size_t i=0;i<n;++i)v|=uint64_t(p[o+i])<<(i*8);return v;};
 const auto hash=[](Bytes p){uint64_t h=14695981039346656037ull;for(auto v:p)h=(h^v)*1099511628211ull;return h;};
 if(b.size()<32||b.size()>80u*1024u*1024u||!magic(b,"D1FIELD2"))return false;
 const size_t footer=b.size()-8;const auto digest=read(b,footer,8);if(digest!=hash(b.first(footer)))return false;
 size_t pos=12;std::array<Bytes,3> s{};
 for(auto& sec:s){if(pos>footer||4>footer-pos)return false;const uint64_t n=read(b,pos,4);pos+=4;if(!n||n>64u*1024u*1024u||n>footer-pos)return false;sec=b.subspan(pos,size_t(n));pos+=n;}
 if(pos!=footer||s[0].size()<44||s[1].size()<64||s[2].size()<28||!magic(s[0],"DRACT01\0")||!magic(s[1],"D1TERSN2")||!magic(s[2],"D1HUDSN4"))return false;
 if(read(s[0],8,4)!=3||read(s[0],12,4)!=s[0].size()||read(s[0],16,8)!=hash(s[0].subspan(24)))return false;
 for(size_t n=1;n<3;++n)if(read(s[n],s[n].size()-8,8)!=hash(s[n].first(s[n].size()-8)))return false;
 const uint64_t f=read(s[0],24,8);if(!f||read(s[1],8,8)!=f||read(s[2],8,8)!=f)return false;
 const uint32_t a=uint32_t(read(s[0],40,4)),t=uint32_t(read(s[1],16,4)),h=uint32_t(read(s[2],16,4)),w=uint32_t(read(s[1],36,4)),wa=uint32_t(read(s[1],40,4));
 if(!a||!t||!h||a>8192||t>8192||h>8192||w>t||wa>1||(wa&&!w))return false;
 out={f,digest,b.size(),a,t,h,w,wa!=0};return true;
}
}
