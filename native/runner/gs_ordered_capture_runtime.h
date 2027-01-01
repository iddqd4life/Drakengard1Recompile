#pragma once
#include "native_gs_ordered_capture_protocol.h"
#include "gs_geometry_capture.h"
#include "native_gs_experimental_gate.h"
#include "runtime/gs/gs_types.h"
#include <array>
#include <fstream>
#include <utility>
#include <vector>
namespace drakengard {
using GsOrderedSeed=std::vector<std::pair<uint32_t,uint64_t>>;
inline uint64_t gsOrderedEncodePrim(const GSPrimReg& p)noexcept{return uint64_t(p.type)|uint64_t(p.iip)<<3|uint64_t(p.tme)<<4|uint64_t(p.fge)<<5|uint64_t(p.abe)<<6|uint64_t(p.aa1)<<7|uint64_t(p.fst)<<8|uint64_t(p.ctxt)<<9|uint64_t(p.fix)<<10;}
inline GsOrderedSeed gsOrderedMakeSeed(const GSContext* c,const GSPrimReg& prim,const GSPrimReg& prmode,bool prmodecont,const GSTexaReg& texa,const GSTexClutReg& texclut,uint64_t scan,uint64_t dimx,uint64_t dthe,uint64_t colclamp,bool pabe,uint8_t fogR,uint8_t fogG,uint8_t fogB,const GSBitBltBuf& b,const GSTrxPos& pos,const GSTrxReg& sz,uint32_t dir,unsigned vertexCount){
    GsOrderedSeed out;out.reserve(40);auto add=[&](uint32_t r,uint64_t v){out.emplace_back(r,v);};
    add(0,gsOrderedEncodePrim(prim));add(0x1a,prmodecont);add(0x1b,gsOrderedEncodePrim(prmode));
    for(unsigned i=0;i<2;++i){const auto& x=c[i];const auto& t=x.tex0;const auto& f=x.frame;const auto& z=x.zbuf;const auto& sc=x.scissor;
        add(6+i,uint64_t(t.tbp0)|uint64_t(t.tbw)<<14|uint64_t(t.psm)<<20|uint64_t(t.tw)<<26|uint64_t(t.th)<<30|uint64_t(t.tcc)<<34|uint64_t(t.tfx)<<35|uint64_t(t.cbp)<<37|uint64_t(t.cpsm)<<51|uint64_t(t.csm)<<55|uint64_t(t.csa)<<56|uint64_t(t.cld)<<61);
        add(8+i,x.clamp);add(0x14+i,x.tex1);add(0x18+i,uint64_t(x.xyoffset.ofx)|uint64_t(x.xyoffset.ofy)<<32);
        add(0x34+i,x.miptbp1);add(0x36+i,x.miptbp2);add(0x40+i,uint64_t(sc.x0)|uint64_t(sc.x1)<<16|uint64_t(sc.y0)<<32|uint64_t(sc.y1)<<48);
        add(0x42+i,x.alpha);add(0x47+i,x.test);add(0x4a+i,x.fba);add(0x4c+i,uint64_t(f.fbp)|uint64_t(f.fbw)<<16|uint64_t(f.psm)<<24|uint64_t(f.fbmsk)<<32);add(0x4e + i,uint64_t(z.zbp)|uint64_t(z.psm&15u)<<24|uint64_t(z.zmask)<<32);
    }
    add(0x1c,uint64_t(texclut.cbw)|uint64_t(texclut.cou)<<6|uint64_t(texclut.cov)<<12);add(0x22,scan);add(0x3b,uint64_t(texa.ta0)|uint64_t(texa.aem)<<15|uint64_t(texa.ta1)<<32);add(0x3d,uint64_t(fogR)|uint64_t(fogG)<<8|uint64_t(fogB)<<16);add(0x44,dimx);add(0x45,dthe);add(0x46,colclamp);add(0x49,pabe);
    add(0x50,uint64_t(b.sbp)|uint64_t(b.sbw)<<16|uint64_t(b.spsm)<<24|uint64_t(b.dbp)<<32|uint64_t(b.dbw)<<48|uint64_t(b.dpsm)<<56);
    add(0x51,uint64_t(pos.ssax)|uint64_t(pos.ssay)<<16|uint64_t(pos.dsax)<<32|uint64_t(pos.dsay)<<48|uint64_t(pos.dir)<<59);add(0x52,uint64_t(sz.rrw)|uint64_t(sz.rrh)<<32);add(0x53,dir);
    add(0x1000,vertexCount); // diagnostic pseudo-register: pending queue count, not a GS write
    return out;
}
inline GsOrderedCaptureProtocol gsOrderedCaptureProtocol;
inline const char* gsOrderedCaptureStatusName(GsOrderedCaptureStatus s)noexcept{
    switch(s){case GsOrderedCaptureStatus::Accepted:return "accepted";case GsOrderedCaptureStatus::Started:return "started";case GsOrderedCaptureStatus::Completed:return "completed";case GsOrderedCaptureStatus::Failed:return "failed";case GsOrderedCaptureStatus::Busy:return "busy";}return "unknown";
}
inline void gsOrderedCaptureEmit(const GsOrderedCaptureReceipt& r)noexcept{
    std::fprintf(stderr,"[gs-ordered-capture] request=%llu status=%s source=vblank_admitted_gs start_boundary=%llu end_boundary=%llu start_tick=%llu end_tick=%llu start_packet_record=%llu end_packet_record=%llu artifact=geometry-ordered-%llu.bin reason=%s\n",(unsigned long long)r.request,gsOrderedCaptureStatusName(r.status),(unsigned long long)r.start.serial,(unsigned long long)r.end.serial,(unsigned long long)r.start.tick,(unsigned long long)r.end.tick,(unsigned long long)r.start.packet,(unsigned long long)r.end.packet,(unsigned long long)r.request,r.reason?r.reason:"none");
}
inline uint64_t gsOrderedReadRequest()noexcept{
    static const char* path=std::getenv("DRAKENGARD_NATIVE_GS_ORDERED_CAPTURE_REQUEST_FILE");static bool warned=false;if(!path||!*path){if(!warned){std::fprintf(stderr,"[gs-ordered-capture] request=0 status=failed reason=missing_request_file_configuration\n");warned=true;}return 0;}
    try{std::ifstream in(path,std::ios::binary);if(!in)return 0;char b[32];in.read(b,sizeof(b));auto n=in.gcount();auto v=n>0&&n<sizeof(b)?parseGsOrderedCaptureRequest({b,size_t(n)}):std::nullopt;if(!v){if(!warned){std::fprintf(stderr,"[gs-ordered-capture] request=0 status=failed reason=invalid_request_id\n");warned=true;}return 0;}warned=false;return *v;}catch(...){return 0;}
}
// Caller holds actual frontend lock, GIF admission fence and drained backend FIFO.
inline void gsOrderedCaptureBoundary(const void* owner,uint64_t tick,const GsOrderedSeed& seed)noexcept{
    if(!gsOrderedGeometryEnabled())return;
    try{const bool tainted=nativeGsExperimentalTainted()||nativeGsExperimentalFatal();
        gsOrderedCaptureProtocol.boundary(owner,tick,gsGeometryCapture.orderedPacketRecords(),gsOrderedReadRequest(),tainted,gsGeometryCapture.active(),
            [&](uint64_t r,GsOrderedCaptureBoundary a){return gsGeometryCapture.beginOrdered(r,a.tick,seed);},
            [&](uint64_t r,GsOrderedCaptureBoundary,GsOrderedCaptureBoundary z){return gsGeometryCapture.finishOrdered(r,z.tick);},
            [&]{gsGeometryCapture.abortOrdered();},gsOrderedCaptureEmit,gsOrderedNonemptyCaptureEnabled()?8u:1u);
    }catch(...){gsOrderedCaptureProtocol.shutdown([&]{gsGeometryCapture.abortOrdered();},gsOrderedCaptureEmit);}
}
inline void gsOrderedCaptureShutdown(const void* owner)noexcept{if(gsOrderedGeometryEnabled()&&gsOrderedCaptureProtocol.owns(owner))gsOrderedCaptureProtocol.shutdown([&]{gsGeometryCapture.abortOrdered();},gsOrderedCaptureEmit);}
}