#pragma once
// Quality-only readback. A synchronous read of the FINAL window backbuffer
// immediately before swap is paired with an after-EndDrawing receipt. Never
// sample the native FBO alone: that would miss explicit missing-draw black.
#include "native_quality_source.h"
#include "host_picture_fit.h"
#include "rlgl.h"
#include <array>
#include <vector>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <cmath>
#include <algorithm>
namespace drakengard {
struct NativeQualityMetrics {uint64_t count{},sum{},le8{},le16{},le32{};unsigned maximum{};};
inline NativeQualityMetrics nativeQualityMetrics(const uint8_t* rgba,int width,int height,int x0,int y0,int x1,int y1)noexcept{
 NativeQualityMetrics o;if(!rgba||width<=0||height<=0||x0<0||y0<0||x1>width||y1>height||x1<=x0||y1<=y0)return o;
 for(int y=y0;y<y1;++y){auto p=rgba+(size_t(y)*width+x0)*4;for(int x=x0;x<x1;++x,p+=4){unsigned v=(54u*p[0]+183u*p[1]+19u*p[2]+128u)>>8;unsigned rgb=std::max({p[0],p[1],p[2]});++o.count;o.sum+=v;o.maximum=std::max(o.maximum,rgb);o.le8+=rgb<=8;o.le16+=rgb<=16;o.le32+=rgb<=32;}}return o;
}
struct NativeQualityScene {uint64_t frame{};uint32_t domain{},state{},mode{},aux{},draws{};int alphaMilli{-1};bool authoredBlank{};};
inline bool nativeQualityNearBlack(const NativeQualityMetrics& m)noexcept{return m.count&&(m.maximum<=8||(m.le16*1000>=m.count*999&&m.sum*10<=m.count*25));}
class NativeQualityProbe {
 std::ofstream csv_;std::filesystem::path dir_;uint64_t sequence_{};bool enabled_{},initialized_{},pending_{},episode_{};unsigned screenshots_{};std::vector<uint8_t> priorPixels_;int priorW_{},priorH_{};uint64_t priorSeq_{};
 struct Sample{uint64_t seq{},readStart{},readEnd{};NativeQualityScene scene{};NativeQualitySource source{};NativeQualityMetrics metrics{};bool drawn{};int width{},height{},x0{},y0{},x1{},y1{};bool warning{};};Sample current_{};
 void save(const uint8_t* b,int w,int h,uint64_t seq,const char* suffix)noexcept{if(!b||w<=0||h<=0||screenshots_>=64)return;try{const auto file=dir_/(std::to_string(seq)+"-"+suffix+".png");Image img{const_cast<uint8_t*>(b),w,h,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};if(ExportImage(img,file.string().c_str()))++screenshots_;}catch(...) {}}
 bool initialize()noexcept{if(initialized_)return enabled_;initialized_=true;try{const auto* p=nativeQualityDirectory();if(!p)return false;dir_=std::filesystem::path(p);if(!std::filesystem::is_directory(dir_))return false;csv_.open(dir_/"frames.csv",std::ios::out|std::ios::trunc);if(!csv_)return false;csv_<<"seq,pre_us,read_end_us,post_us,drawn,frame,domain,state,mode,aux,draws,alpha_milli,authored_blank,source_serial,source_frame,source_us,source_domain,source_state,source_mode,source_aux,width,height,x0,y0,x1,y1,pixels,luma_sum,max_rgb,le8,le16,le32,candidate\n";csv_.flush();return enabled_=bool(csv_);}catch(...){return false;}}
public:
 void before(bool exclusive,bool drawn,const NativeQualityScene& scene,float sw,float sh)noexcept{
  if(!exclusive||!nativeQualityDirectory()||!initialize())return;try{
   pending_=false;Sample q{};q.seq=++sequence_;q.readStart=nativeQualityClock();q.drawn=drawn;q.scene=scene;q.source=nativeQualityCurrentSource();
   q.width=GetRenderWidth();q.height=GetRenderHeight();const auto fit=fitGamePicture(sw,sh,true);
   if(sw>0&&sh>0&&q.width>0&&q.height>0&&q.width<=8192&&q.height<=8192){q.x0=std::clamp(int(std::ceil(fit.x*q.width/sw)),0,q.width);q.y0=std::clamp(int(std::ceil(fit.y*q.height/sh)),0,q.height);q.x1=std::clamp(int(std::floor((fit.x+fit.width)*q.width/sw)),0,q.width);q.y1=std::clamp(int(std::floor((fit.y+fit.height)*q.height/sh)),0,q.height);
    rlDrawRenderBatchActive();auto* pixels=rlReadScreenPixels(q.width,q.height);if(pixels){q.metrics=nativeQualityMetrics(pixels,q.width,q.height,q.x0,q.y0,q.x1,q.y1);
     q.warning=!q.drawn||(!q.scene.authoredBlank&&nativeQualityNearBlack(q.metrics));
     if(q.warning&&!episode_){save(priorPixels_.data(),priorW_,priorH_,priorSeq_,"before");save(pixels,q.width,q.height,q.seq,"candidate");}
     if(!q.warning&&episode_)save(pixels,q.width,q.height,q.seq,"after");episode_=q.warning;
     priorPixels_.assign(pixels,pixels+size_t(q.width)*q.height*4);priorW_=q.width;priorH_=q.height;priorSeq_=q.seq;Image image{pixels,q.width,q.height,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};UnloadImage(image);
    }
   }
   q.readEnd=nativeQualityClock();current_=q;pending_=true;
  }catch(...){pending_=false;}
 }
 void after()noexcept{if(!pending_)return;pending_=false;try{const auto& q=current_;const auto& s=q.scene;const auto& a=q.source;const auto& m=q.metrics;
  csv_<<q.seq<<','<<q.readStart<<','<<q.readEnd<<','<<nativeQualityClock()<<','<<q.drawn<<','<<s.frame<<','<<s.domain<<','<<s.state<<','<<s.mode<<','<<s.aux<<','<<s.draws<<','<<s.alphaMilli<<','<<s.authoredBlank<<','<<a.serial<<','<<a.frame<<','<<a.us<<','<<a.domain<<','<<a.state<<','<<a.mode<<','<<a.aux<<','<<q.width<<','<<q.height<<','<<q.x0<<','<<q.y0<<','<<q.x1<<','<<q.y1<<','<<m.count<<','<<m.sum<<','<<m.maximum<<','<<m.le8<<','<<m.le16<<','<<m.le32<<','<<q.warning<<'\n';csv_.flush();
 }catch(...) {}}
};
inline NativeQualityProbe nativeQualityProbe;
}
