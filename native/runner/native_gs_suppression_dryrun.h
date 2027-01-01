#pragma once

// DRY-RUN ONLY: this header classifies a revision-pinned field. It does NOT
// suppress a draw, alter GS state, mark VRAM invalid, or authorize skipping.
// One owner (GS submission thread, existing backend mutex). EE thread-local
// render IDs are not usable here when GIF worker is active. The integration
// must deliver ordered begin/end epochs on the GS queue (or explicitly drain
// it before switching), and prove the same field/native publication ID.
#include "gs_progressive_transfer.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace drakengard {

enum class NativeGsAuditViolation : uint8_t {
    None, Epoch, MissingClear, UnexpectedTarget, UnexpectedDepth, DisplaySequence,
    RetainedFramebufferAlias, RetainedDepthAlias, RetainedTextureAlias, ClutAlias,
    TransferSourceAlias, TransferDestinationAlias, DirectReadAlias, UnknownAccess,
    MissingNativePublication, Incomplete
};
enum class NativeGsAuditDraw : uint8_t { Retained, MainDisplayCandidate, FinalCopyCandidate };
struct NativeGsAuditReport {
    uint64_t epoch{};
    uint32_t mainDraws{}, copies{}, retained{}, uploads{}, localReads{}, clutLoads{}, finishes{};
    uint32_t blurScratchDraws{},blurCompositeDraws{};
    NativeGsAuditViolation firstViolation{};
    bool fullClear{}, gsSequenceConsistent{}, eligible{};
};

class NativeGsSuppressionDryRun {
    NativeGsAuditReport report_{};
    bool active_{};
    uint16_t copyVPhase_{};
    static constexpr uint32_t ProtectedFirst=0,ProtectedCount=310;
    static constexpr uint32_t RenderFbp=80,DisplayFbp=0,DepthFbp=230;
    void fail(NativeGsAuditViolation v) noexcept {
        if(report_.firstViolation==NativeGsAuditViolation::None)report_.firstViolation=v;
    }
    bool checkEpoch(uint64_t epoch) noexcept {
        if(!active_)return false;
        if(!epoch||epoch!=report_.epoch){fail(NativeGsAuditViolation::Epoch);return false;}
        return true;
    }
    static bool validPsm(uint32_t p) noexcept {
        switch(p) {
        case GS_PSM_CT32:case GS_PSM_CT24:case GS_PSM_CT16:case GS_PSM_CT16S:
        case GS_PSM_Z32:case GS_PSM_Z24:case GS_PSM_Z16:case GS_PSM_Z16S:
        case GS_PSM_T8:case GS_PSM_T4:case GS_PSM_T8H:case GS_PSM_T4HL:case GS_PSM_T4HH:return true;
        default:return false;
        }
    }
    // Existing exact block-table footprint implementation, including the
    // wrap across 4 MiB GS memory. Conservative at page granularity only.
    // Unknown coordinates or formats fail closed (true == possible alias).
    static bool rectangleAliases(uint32_t base,uint32_t bw,uint32_t psm,
                                 uint32_t x,uint32_t y,uint32_t w,uint32_t h,
                                 uint32_t first=ProtectedFirst,uint32_t count=ProtectedCount) noexcept {
        if(!w||!h||base>0x3fffu||bw>63u||!bw||!validPsm(psm)||
           x>2047u||y>2047u||w>2048u-x||h>2048u-y)return true;
        GSTransferCommand command{};
        command.bitbltbuf.dbp=base;command.bitbltbuf.dbw=uint8_t(bw);command.bitbltbuf.dpsm=uint8_t(psm);
        command.trxpos.dsax=uint16_t(x);command.trxpos.dsay=uint16_t(y);
        command.trxreg.rrw=uint16_t(w);command.trxreg.rrh=uint16_t(h);
        return gsProgressiveTransferOverlaps(command,first,count);
    }
    static bool zReads(const GSContext& c) noexcept {
        return ((c.test>>16)&1u)&&((c.test>>17)&3u)>=2u;
    }
    static bool exactMainDepth(const GSContext& c) noexcept {
        return c.zbuf.zbp==DepthFbp&&(c.zbuf.psm|48u)==GS_PSM_Z16S;
    }
    static bool exactMainFrame(const GSContext& c) noexcept {
        return c.frame.fbp==RenderFbp&&c.frame.fbw==10u&&c.frame.psm==GS_PSM_CT32&&
            c.scissor.x0<=c.scissor.x1&&c.scissor.y0<=c.scissor.y1&&
            c.scissor.x1<=639u&&c.scissor.y1<=479u;
    }
    static bool colorClear(const GSPrimitiveBatch& b) noexcept {
        const auto& c=b.state.context;
        return exactMainFrame(c)&&
            c.frame.fbmsk==0&&c.test==0x30000u&&!(b.state.scanmsk&3u)&&
            c.scissor.x0==0&&c.scissor.x1==639&&c.scissor.y0==0&&c.scissor.y1==479&&
            c.xyoffset.ofx==0&&c.xyoffset.ofy==0&&b.vertexCount==2&&
            b.state.prim.type==GS_PRIM_SPRITE&&!b.state.prim.tme&&!b.state.prim.abe&&!b.state.prim.fst&&
            b.vertices[0].x==0&&b.vertices[0].y==0&&b.vertices[1].x==640&&b.vertices[1].y==480;
    }
    static bool exactFullClear(const GSPrimitiveBatch& b) noexcept {
        return colorClear(b)&&exactMainDepth(b.state.context)&&!b.state.context.zbuf.zmask;
    }
    bool exactDisplayCopy(const GSPrimitiveBatch& b) noexcept {
        const auto& c=b.state.context;
        const uint32_t pass=report_.copies/10u,strip=report_.copies%10u;
        if(pass>=2u||!report_.fullClear||b.vertexCount!=2||b.state.prim.type!=GS_PRIM_SPRITE||
           !b.state.prim.tme||!b.state.prim.fst||b.state.prim.abe!=(pass==1u)||
           (b.state.scanmsk&3u)||c.frame.fbp!=DisplayFbp||c.frame.fbw!=10u||
           c.frame.psm!=GS_PSM_CT32||c.frame.fbmsk!=0||c.test!=0x30000u||
           !c.zbuf.zmask||c.scissor.x0!=0||c.scissor.x1!=639||c.scissor.y0!=0||c.scissor.y1!=255||
           c.xyoffset.ofx||c.xyoffset.ofy||c.tex0.tbp0!=RenderFbp*32u||c.tex0.tbw!=10u||
           c.tex0.psm!=GS_PSM_CT32||c.tex0.tfx!=1u||
           c.alpha!=(pass?0x4000000064ull:0x44ull))return false;
        const auto& a=b.vertices[0];const auto& z=b.vertices[1];
        if(!report_.copies)copyVPhase_=a.v;
        if((copyVPhase_!=8u&&copyVPhase_!=24u)||a.v!=copyVPhase_)return false;
        const float y=pass?0.5f:0.0f;
        return a.x==float(strip*64u)&&z.x==float((strip+1u)*64u)&&a.y==y&&z.y==y+256.0f&&
            a.u==strip*1024u+8u&&z.u==(strip+1u)*1024u+8u&&z.v==uint16_t(copyVPhase_+480u*16u);
    }
    static bool indexed(uint32_t p) noexcept {
        return p==GS_PSM_T4||p==GS_PSM_T8||p==GS_PSM_T8H||p==GS_PSM_T4HL||p==GS_PSM_T4HH;
    }
    static bool clutAliases(const GSTex0Reg& t,const GSTexClutReg& clut) noexcept {
        if(!indexed(t.psm))return false;
        // Match conservative source extent used by GpuBridge::clutSourcePages.
        if(t.cpsm!=GS_PSM_CT32&&t.cpsm!=GS_PSM_CT24&&t.cpsm!=GS_PSM_CT16&&t.cpsm!=GS_PSM_CT16S)return true;
        if(t.csm==0u)return rectangleAliases(t.cbp,1,t.cpsm,0,0,16,16);
        if(t.csm==1u)return rectangleAliases(t.cbp,std::max<uint32_t>(clut.cbw,1),t.cpsm,
                                            uint32_t(clut.cou)<<4,clut.cov,256,1);
        return true;
    }
    static bool textureAliases(const GSDrawState& s) noexcept {
        if(!s.prim.tme)return false;
        const auto& t=s.context.tex0;
        // Use the entire logical base texture. Region clamp could tighten
        // this later; treating full extent conservatively is safe for the
        // retained draw set. Mipmap level selection beyond base is unverified.
        if(!s.textureWidth||!s.textureHeight||((s.context.tex1>>2)&7u)!=0u)return true;
        return rectangleAliases(t.tbp0,t.tbw,t.psm,0,0,s.textureWidth,s.textureHeight);
    }
    static bool targetRect(const GSContext& c,uint32_t& x,uint32_t& y,uint32_t& w,uint32_t& h) noexcept {
        if(c.scissor.x1<c.scissor.x0||c.scissor.y1<c.scissor.y0)return false;
        x=c.scissor.x0;y=c.scissor.y0;w=uint32_t(c.scissor.x1)-x+1u;h=uint32_t(c.scissor.y1)-y+1u;
        return w&&h;
    }
public:
    static bool observedColorClear(const GSPrimitiveBatch& b) noexcept {return colorClear(b);}
    // All 2048 physical 256-byte blocks in pages [320,384) are permanently
    // tainted after first omitted scratch write. No restore/reset permitted.
    // Exact block-table footprint maps to these whole protected pages.
    static bool blurScratchAliases(uint32_t base,uint32_t bw,uint32_t psm,uint32_t x,uint32_t y,uint32_t w=1,uint32_t h=1)noexcept {
        return rectangleAliases(base,bw,psm,x,y,w,h,320,64);
    }
    static bool blurScratchClutAliases(const GSTex0Reg& t,const GSTexClutReg& clut)noexcept {
        if(!indexed(t.psm))return false;
        if(t.cpsm!=GS_PSM_CT32&&t.cpsm!=GS_PSM_CT24&&t.cpsm!=GS_PSM_CT16&&t.cpsm!=GS_PSM_CT16S)return true;
        if(t.csm==0u)return blurScratchAliases(t.cbp,1,t.cpsm,0,0,16,16);
        if(t.csm==1u)return blurScratchAliases(t.cbp,std::max<uint32_t>(clut.cbw,1),t.cpsm,uint32_t(clut.cou)<<4,clut.cov,256,1);
        return true;
    }
    static bool blurScratchDrawAliases(const GSPrimitiveBatch& b)noexcept {
        const auto& c=b.state.context;const auto& t=c.tex0;uint32_t x{},y{},w{},h{};
        if(!targetRect(c,x,y,w,h)||c.frame.fbp>511u||blurScratchAliases(c.frame.fbp*32,c.frame.fbw,c.frame.psm,x,y,w,h))return true;
        if((!c.zbuf.zmask||zReads(c))&&(c.zbuf.zbp>511u||blurScratchAliases(c.zbuf.zbp*32,c.frame.fbw,c.zbuf.psm|48u,x,y,w,h)))return true;
        if(!b.state.prim.tme)return false;
        if(!b.state.textureWidth||!b.state.textureHeight||((c.tex1>>2)&7u)!=0u||blurScratchAliases(t.tbp0,t.tbw,t.psm,0,0,b.state.textureWidth,b.state.textureHeight))return true;
        return blurScratchClutAliases(t,b.state.texclut);
    }
    static bool blurScratchTransferAliases(const GSTransferCommand& c)noexcept {
        if(c.direction==3)return false;if(c.direction>3)return true;
        const auto& b=c.bitbltbuf;const auto& p=c.trxpos;const auto& s=c.trxreg;
        if((c.direction==1||c.direction==2)&&blurScratchAliases(b.sbp,b.sbw,b.spsm,p.ssax,p.ssay,s.rrw,s.rrh))return true;
        return (c.direction==0||c.direction==2)&&blurScratchAliases(b.dbp,b.dbw,b.dpsm,p.dsax,p.dsay,s.rrw,s.rrh);
    }
    // Called ONLY with the consumed immediate one-shot permit from the
    // exact source/backend checker. Still require active display epoch and
    // exactly one complete 40+20 sequence; do not broaden normal draw().
    bool verifiedBlurOmission(uint64_t epoch,const GSPrimitiveBatch& b,unsigned ordinal)noexcept {
        if(!checkEpoch(epoch))return false;
        const auto& c=b.state.context;
        // Original field captures 6040/6218 and ordered23/24/25/27:
        // full clear -> exactly one FINISH -> blur -> final display copies.
        // FINISH remains a real retained sync, not a skipped command.
        const unsigned mismatch=(report_.firstViolation!=NativeGsAuditViolation::None?1u:0u)|(!report_.fullClear?2u:0u)|(report_.copies?4u:0u)|(report_.finishes!=1u?8u:0u)|
           (ordinal>=60||ordinal!=report_.blurScratchDraws+report_.blurCompositeDraws?16u:0u)|(b.vertexCount!=2?32u:0u)|(b.state.prim.type!=GS_PRIM_SPRITE?64u:0u)|(!c.zbuf.zmask?128u:0u)|(c.test!=0x30000?256u:0u);
        if(mismatch){std::fprintf(stderr,"[native-blur-experimental-audit-reject] mismatch=0x%x epoch=%llu prior_violation=%u full_clear=%u main=%u copies=%u finishes=%u expected_finishes=1 ordinal=%u prior_scratch=%u prior_composite=%u vertices=%u prim=%u zmask=%u test=0x%llx\n",mismatch,(unsigned long long)epoch,unsigned(report_.firstViolation),unsigned(report_.fullClear),report_.mainDraws,report_.copies,report_.finishes,ordinal,report_.blurScratchDraws,report_.blurCompositeDraws,unsigned(b.vertexCount),unsigned(b.state.prim.type),unsigned(c.zbuf.zmask),(unsigned long long)c.test);fail(NativeGsAuditViolation::DisplaySequence);return false;}
        if(ordinal<40){if(c.frame.fbp!=320u+32u*(ordinal/20u)||c.frame.fbw!=4u||c.frame.psm!=GS_PSM_CT32||c.frame.fbmsk!=0xff000000u||c.tex0.tbp0!=RenderFbp*32u){fail(NativeGsAuditViolation::UnexpectedTarget);return false;}++report_.blurScratchDraws;}
        else{if(!exactMainFrame(c)||c.tex0.tbp0!=0x2800u+0x400u*((ordinal-40u)/10u)){fail(NativeGsAuditViolation::UnexpectedTarget);return false;}++report_.blurCompositeDraws;++report_.mainDraws;}
        return true;
    }

    // Existing GS submission owner invokes these methods. 'ordered' means
    // all earlier queued GIF work has reached this boundary. 'fieldVerified'
    // is explicit revision/map/scene identity; no inference from a stale UI.
    bool begin(uint64_t epoch,bool fieldVerified,bool ordered) noexcept {
        if(active_){fail(NativeGsAuditViolation::Epoch);return false;}
        report_={};report_.epoch=epoch;copyVPhase_=0;
        if(!epoch||!fieldVerified||!ordered){fail(NativeGsAuditViolation::Epoch);return false;}
        active_=true;return true;
    }
    NativeGsAuditDraw draw(uint64_t epoch,const GSPrimitiveBatch& b) noexcept {
        if(!checkEpoch(epoch))return NativeGsAuditDraw::Retained;
        const auto& c=b.state.context;
        if(!b.vertexCount||b.vertexCount>3){fail(NativeGsAuditViolation::UnknownAccess);return NativeGsAuditDraw::Retained;}
        if(c.frame.fbp==RenderFbp) {
            if(!exactMainFrame(c)||report_.copies){fail(NativeGsAuditViolation::UnexpectedTarget);return NativeGsAuditDraw::Retained;}
            if((!c.zbuf.zmask||zReads(c))&&!exactMainDepth(c)){
                fail(NativeGsAuditViolation::UnexpectedDepth);return NativeGsAuditDraw::Retained;
            }
            if(!report_.fullClear) {
                if(!exactFullClear(b)){fail(NativeGsAuditViolation::MissingClear);return NativeGsAuditDraw::Retained;}
                report_.fullClear=true;
            }
            ++report_.mainDraws;
            // Main display samples don't need to be independently retained,
            // but CLUT loads are separate real commands and audited below.
            return NativeGsAuditDraw::MainDisplayCandidate;
        }
        if(c.frame.fbp==DisplayFbp) {
            if(!exactDisplayCopy(b)){fail(NativeGsAuditViolation::DisplaySequence);return NativeGsAuditDraw::Retained;}
            ++report_.copies;return NativeGsAuditDraw::FinalCopyCandidate;
        }
        ++report_.retained;
        uint32_t x{},y{},w{},h{};
        if(!targetRect(c,x,y,w,h)) {fail(NativeGsAuditViolation::UnknownAccess);return NativeGsAuditDraw::Retained;}
        // Scissor footprint deliberately overapproximates any primitive.
        // Frame reads and partially masked writes both matter; even a
        // seemingly fully masked draw is not trusted to have no side effects.
        if(c.frame.fbp>511u||rectangleAliases(c.frame.fbp*32u,c.frame.fbw,c.frame.psm,x,y,w,h))
            fail(NativeGsAuditViolation::RetainedFramebufferAlias);
        if(!c.zbuf.zmask||zReads(c)) {
            if(c.zbuf.zbp>511u||rectangleAliases(c.zbuf.zbp*32u,c.frame.fbw,c.zbuf.psm|48u,x,y,w,h))
                fail(NativeGsAuditViolation::RetainedDepthAlias);
        }
        if(textureAliases(b.state))fail(NativeGsAuditViolation::RetainedTextureAlias);
        // Even a previously loaded palette may alias on a later load;
        // this is conservative in addition to auditClut() on real loads.
        if(b.state.prim.tme&&clutAliases(c.tex0,b.state.texclut))fail(NativeGsAuditViolation::ClutAlias);
        return NativeGsAuditDraw::Retained;
    }
    void auditClut(uint64_t epoch,const GSTex0Reg& tex,const GSTexClutReg& clut) noexcept {
        if(!checkEpoch(epoch))return;
        if(!indexed(tex.psm)||tex.cld==0u||tex.cld>=6u)return;
        ++report_.clutLoads;
        // CLD 4/5 may use a cached palette; audit possible source anyway.
        if(clutAliases(tex,clut))fail(NativeGsAuditViolation::ClutAlias);
    }
    void auditTransfer(uint64_t epoch,const GSTransferCommand& c) noexcept {
        if(!checkEpoch(epoch))return;
        if(c.direction==3u)return;
        if(c.direction>3u){fail(NativeGsAuditViolation::UnknownAccess);return;}
        const auto& b=c.bitbltbuf;const auto& p=c.trxpos;const auto& s=c.trxreg;
        if(c.direction==1u||c.direction==2u){
            ++report_.localReads;
            if(rectangleAliases(b.sbp,b.sbw,b.spsm,p.ssax,p.ssay,s.rrw,s.rrh))
                fail(NativeGsAuditViolation::TransferSourceAlias);
        }
        if(c.direction==0u||c.direction==2u){
            ++report_.uploads;
            if(rectangleAliases(b.dbp,b.dbw,b.dpsm,p.dsax,p.dsay,s.rrw,s.rrh))
                fail(NativeGsAuditViolation::TransferDestinationAlias);
        }
    }
    void auditDirectRead(uint64_t epoch,uint32_t base,uint32_t bw,uint32_t psm,
                         uint32_t x,uint32_t y,uint32_t w=1,uint32_t h=1) noexcept {
        if(!checkEpoch(epoch))return;
        ++report_.localReads;
        if(rectangleAliases(base,bw,psm,x,y,w,h))fail(NativeGsAuditViolation::DirectReadAlias);
    }
    void auditDirectWrite(uint64_t epoch,uint32_t base,uint32_t bw,uint32_t psm,uint32_t x,uint32_t y) noexcept {
        if(!checkEpoch(epoch))return;
        if(rectangleAliases(base,bw,psm,x,y,1,1))fail(NativeGsAuditViolation::TransferDestinationAlias);
    }
    void auditUnknownAccess(uint64_t epoch) noexcept {
        if(checkEpoch(epoch))fail(NativeGsAuditViolation::UnknownAccess);
    }
    void auditFinish(uint64_t epoch) noexcept {if(checkEpoch(epoch))++report_.finishes;}
    NativeGsAuditReport end(uint64_t epoch,bool coherentNativePublication,bool sameEpoch) noexcept {
        if(!checkEpoch(epoch))return report_;

        if(!report_.fullClear||!report_.mainDraws||report_.copies!=20u||report_.finishes!=1u||
           ((report_.blurScratchDraws||report_.blurCompositeDraws)&&(report_.blurScratchDraws!=40u||report_.blurCompositeDraws!=20u)))
            fail(NativeGsAuditViolation::Incomplete);
        report_.gsSequenceConsistent=report_.firstViolation==NativeGsAuditViolation::None;
        if(!coherentNativePublication||!sameEpoch)fail(NativeGsAuditViolation::MissingNativePublication);
        active_=false;
        report_.eligible=report_.firstViolation==NativeGsAuditViolation::None;
        return report_;
    }
    const NativeGsAuditReport& report()const noexcept{return report_;}
    bool active()const noexcept{return active_;}
};

} // namespace drakengard


