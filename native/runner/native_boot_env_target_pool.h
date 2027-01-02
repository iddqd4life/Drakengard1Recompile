#pragma once
#include "native_boot_env_target_disposition.h"
#include "native_field_env_baseline.h"
#include "gs_gpu_context.h"
#include "hard_native_failure.h"
#include <array>
#include <memory>
#include <optional>
#include <stdexcept>
#include <thread>

namespace drakengard {
struct NativeBootEnvTarget {
    uint32_t color{},framebuffer{},depth{};
    bool operator==(const NativeBootEnvTarget&)const=default;
    explicit operator bool()const noexcept{return color&&framebuffer&&depth;}
};
struct NativeBootEnvBorrowedTarget {
    NativeBootEnvCommand command;
    NativeBootEnvTarget target;
    uint64_t epoch{};
    NativeBootEnvDrawable domain{};
    explicit operator bool()const noexcept{return command&&target&&epoch;}
};
namespace native_boot_target_detail {
#ifdef _WIN32
#define BOOT_TARGET_CALL __stdcall
#else
#define BOOT_TARGET_CALL
#endif
template<class Fn> Fn load(const char* name){
    auto fn=reinterpret_cast<Fn>(gpuProc(name));
    if(!fn)throw std::runtime_error(name);
    return fn;
}
using U=uint32_t;using I=int32_t;using B=uint8_t;using Sync=void*;
struct Gl {
#define BOOT_FN(ret,name,symbol,...) using name##Type=ret(BOOT_TARGET_CALL*)(__VA_ARGS__); name##Type name=load<name##Type>(symbol)
    BOOT_FN(void,genTextures,"glGenTextures",I,U*);BOOT_FN(void,bindTexture,"glBindTexture",U,U);
    BOOT_FN(void,texParameteri,"glTexParameteri",U,U,I);BOOT_FN(void,texImage2D,"glTexImage2D",U,I,I,I,I,I,U,U,const void*);
    BOOT_FN(void,deleteTextures,"glDeleteTextures",I,const U*);
    BOOT_FN(void,genFramebuffers,"glGenFramebuffers",I,U*);BOOT_FN(void,bindFramebuffer,"glBindFramebuffer",U,U);
    BOOT_FN(void,framebufferTexture2D,"glFramebufferTexture2D",U,U,U,U,I);
    BOOT_FN(U,checkFramebufferStatus,"glCheckFramebufferStatus",U);BOOT_FN(void,deleteFramebuffers,"glDeleteFramebuffers",I,const U*);
    BOOT_FN(void,genRenderbuffers,"glGenRenderbuffers",I,U*);BOOT_FN(void,bindRenderbuffer,"glBindRenderbuffer",U,U);
    BOOT_FN(void,renderbufferStorage,"glRenderbufferStorage",U,U,I,I);BOOT_FN(void,framebufferRenderbuffer,"glFramebufferRenderbuffer",U,U,U,U);
    BOOT_FN(void,deleteRenderbuffers,"glDeleteRenderbuffers",I,const U*);
    BOOT_FN(void,getIntegerv,"glGetIntegerv",U,I*);BOOT_FN(void,getBooleanv,"glGetBooleanv",U,B*);
    BOOT_FN(void,getDoublev,"glGetDoublev",U,double*);BOOT_FN(B,isEnabled,"glIsEnabled",U);
    BOOT_FN(void,enable,"glEnable",U);BOOT_FN(void,disable,"glDisable",U);
    BOOT_FN(void,viewport,"glViewport",I,I,I,I);BOOT_FN(void,depthRange,"glDepthRange",double,double);
    BOOT_FN(void,colorMask,"glColorMask",B,B,B,B);BOOT_FN(void,depthMask,"glDepthMask",B);BOOT_FN(void,depthFunc,"glDepthFunc",U);
    BOOT_FN(void,clearBufferfv,"glClearBufferfv",U,I,const float*);
    BOOT_FN(U,getError,"glGetError");BOOT_FN(Sync,fenceSync,"glFenceSync",U,U);
    BOOT_FN(U,clientWaitSync,"glClientWaitSync",Sync,U,uint64_t);BOOT_FN(void,deleteSync,"glDeleteSync",Sync);
    BOOT_FN(void,flush,"glFlush");
#undef BOOT_FN
};
#undef BOOT_TARGET_CALL
struct Bindings {
    const Gl& g; I draw{},read{},texture{},depth{};
    explicit Bindings(const Gl& gl):g(gl){
        g.getIntegerv(0x8ca6,&draw);g.getIntegerv(0x8caa,&read);
        g.getIntegerv(0x8069,&texture);g.getIntegerv(0x8ca7,&depth);
    }
    ~Bindings(){g.bindFramebuffer(0x8ca9,U(draw));g.bindFramebuffer(0x8ca8,U(read));g.bindTexture(0x0de1,U(texture));g.bindRenderbuffer(0x8d41,U(depth));}
};
inline void deleteTarget(const Gl& g,NativeBootEnvTarget& t)noexcept{
    if(t.depth)g.deleteRenderbuffers(1,&t.depth);
    if(t.framebuffer)g.deleteFramebuffers(1,&t.framebuffer);
    if(t.color)g.deleteTextures(1,&t.color);
    t={};
}
inline bool createTarget(const Gl& g,NativeBootEnvTarget& t){
    Bindings restore(g);
    if(g.getError())return false;
    g.genTextures(1,&t.color);g.bindTexture(0x0de1,t.color);
    g.texParameteri(0x0de1,0x2801,0x2600);g.texParameteri(0x0de1,0x2800,0x2600);
    g.texImage2D(0x0de1,0,0x8058,640,480,0,0x1908,0x1401,nullptr);
    g.genFramebuffers(1,&t.framebuffer);g.bindFramebuffer(0x8d40,t.framebuffer);
    g.framebufferTexture2D(0x8d40,0x8ce0,0x0de1,t.color,0);
    g.genRenderbuffers(1,&t.depth);g.bindRenderbuffer(0x8d41,t.depth);
    g.renderbufferStorage(0x8d41,0x81a6,640,480);
    g.framebufferRenderbuffer(0x8d40,0x8d00,0x8d41,t.depth);
    const bool complete=t&&g.checkFramebufferStatus(0x8d40)==0x8cd5&&!g.getError();
    if(!complete)deleteTarget(g,t);
    return complete;
}
inline bool clearTarget(const Gl& g,const NativeBootEnvTarget& target,const NativeFieldEnvPlan& plan){
    if(!target||!plan||g.getError())return false;
    Bindings restore(g);g.bindFramebuffer(0x8d40,target.framebuffer);
    if(g.checkFramebufferStatus(0x8d40)!=0x8cd5)return false;
    {
        NativeFieldEnvBaselineScope scope(g,plan);
        const float rgba[4]{plan.clearRgba[0]/255.f,plan.clearRgba[1]/255.f,
                            plan.clearRgba[2]/255.f,plan.clearRgba[3]/255.f};
        g.clearBufferfv(0x1800,0,rgba);g.clearBufferfv(0x1801,0,&plan.depthClear);
    }
    return g.getError()==0;
}
}

// GL resources and all transitions stay on the single persistent raster
// owner. The EE sees only a fence-completed epoch, never handles or proof from
// another frame. Preallocate bounded targets before any source omission.
class NativeBootEnvTargetPool {
    using Sync=native_boot_target_detail::Sync;
    enum class Phase:uint8_t {Free,Pending,Ready,Borrowed,Quarantined};
    struct Slot {
        NativeBootEnvTarget target;
        Phase phase{Phase::Free};
        std::optional<NativeBootEnvCommand> command;
        uint64_t epoch{};
        NativeBootEnvDrawable domain{};
        Sync fence{};
    };
    NativeBootEnvMailbox& mailbox_;
    NativeBootEnvDisplayDisposition& disposition_;
    std::array<Slot,6> slots_{};
    std::unique_ptr<native_boot_target_detail::Gl> gl_;
    std::thread::id owner_{};
    uint64_t nextEpoch_{};bool closeAfterLoans_{};
    bool owner()const noexcept{return gl_&&owner_==std::this_thread::get_id();}
    bool borrowedExists()const noexcept{for(const auto& s:slots_)if(s.phase==Phase::Borrowed)return true;return false;}
    bool freeExists()const noexcept{for(const auto& s:slots_)if(s.target&&s.phase==Phase::Free)return true;return false;}
    void available()noexcept{try{mailbox_.setRasterAvailable(owner()&&freeExists()&&!hardNativeFailureFatal());}catch(...){hardNativeMarkFatal("boot-target-availability");}}
    void clearOwner(Slot& s)noexcept{s.command.reset();s.domain={};s.phase=Phase::Free;}
    void fail(Slot* slot,const NativeBootEnvCommand& command,const char* why)noexcept{
        if(slot){if(slot->fence){gl_->deleteSync(slot->fence);slot->fence=nullptr;}slot->phase=Phase::Quarantined;}
        try{if(!mailbox_.finish(command,NativeBootEnvRasterStatus::Failed,0))std::fprintf(stderr,"[native-boot-env-target-finish-rejected] serial=%llu\n",(unsigned long long)command.key.serial);}catch(...){}
        std::fprintf(stderr,"[native-boot-env-target-failed] serial=%llu reason=%s\n",(unsigned long long)command.key.serial,why);
        hardNativeMarkFatal("boot-target-failed");available();
    }
public:
    NativeBootEnvTargetPool(NativeBootEnvMailbox& mailbox,NativeBootEnvDisplayDisposition& disposition):mailbox_(mailbox),disposition_(disposition){}
    NativeBootEnvTargetPool(const NativeBootEnvTargetPool&)=delete;
    bool provisionOnRaster()noexcept{
        if(gl_)return false;
        try{
            mailbox_.setRasterAvailable(false);
            gl_=std::make_unique<native_boot_target_detail::Gl>();owner_=std::this_thread::get_id();
            for(auto& s:slots_)if(!native_boot_target_detail::createTarget(*gl_,s.target))throw std::runtime_error("incomplete boot target");
            // Availability is announced by service installation owner only
            // after its persistent raster callback is installed.
            return true;
        }catch(...){
            if(gl_)for(auto& s:slots_)native_boot_target_detail::deleteTarget(*gl_,s.target);
            gl_.reset();owner_={};return false;
        }
    }
    bool provisionedOnRaster()const noexcept{return owner();}
    void enableClaimsOnRaster()noexcept{available();}
    void disableClaims()noexcept{mailbox_.stopRasterClaims();}
    void serviceOnRaster()noexcept{
        if(!owner())return;
        try{
            for(auto& s:slots_)if(s.phase==Phase::Ready&&s.command&&disposition_.recyclableUnadopted(*s.command)){
                std::fprintf(stderr,"[native-boot-env-target-discard] serial=%llu epoch=%llu explicit_display_closed=1\n",(unsigned long long)s.command->key.serial,(unsigned long long)s.epoch);
                clearOwner(s);
            }
            available();
            for(auto& s:slots_)if(s.phase==Phase::Pending&&s.command){
                const auto c=*s.command;const auto status=gl_->clientWaitSync(s.fence,0,0);
                if(status==0x911b)return;
                gl_->deleteSync(s.fence);s.fence=nullptr;
                if(status!=0x911a&&status!=0x911c){fail(&s,c,"fence");return;}
                s.phase=Phase::Ready;
                std::fprintf(stderr,"[native-boot-env-target-ready] serial=%llu root_gen=%llu frame=%llu root=%x object=%x epoch=%llu color=%u fbo=%u depth=%u identity=%016llx fence=signaled clear=1\n",(unsigned long long)c.key.serial,(unsigned long long)c.key.generation,(unsigned long long)c.key.outerFrame,c.key.root,c.key.object,(unsigned long long)s.epoch,s.target.color,s.target.framebuffer,s.target.depth,(unsigned long long)c.plan.sourceIdentity);
                if(!mailbox_.finish(c,NativeBootEnvRasterStatus::Ready,s.epoch)){
                    s.phase=Phase::Quarantined;hardNativeMarkFatal("boot-target-terminal");available();
                }
                return;
            }
            if(hardNativeFailureFatal())return;
            auto c=mailbox_.takePending();if(!c)return;
            Slot* slot=nullptr;for(auto& s:slots_)if(s.target&&s.phase==Phase::Free){slot=&s;break;}
            if(!slot||!(*c)||nextEpoch_==UINT64_MAX){fail(slot,*c,"no-free-target");return;}
            slot->command=*c;slot->epoch=++nextEpoch_;slot->phase=Phase::Pending;available();
            if(!native_boot_target_detail::clearTarget(*gl_,slot->target,c->plan)){
                fail(slot,*c,"typed-clear");return;
            }
            slot->fence=gl_->fenceSync(0x9117,0);
            if(!slot->fence){fail(slot,*c,"fence-create");return;}
            gl_->flush();
        }catch(...){for(auto& s:slots_)if(s.phase==Phase::Pending&&s.command){fail(&s,*s.command,"raster-exception");return;}hardNativeMarkFatal("boot-target-service");available();}
    }
    std::optional<NativeBootEnvBorrowedTarget> adoptOnRaster(const NativeBootEnvCommand& command,NativeBootEnvDrawable domain)noexcept{
        if(!owner()||mailbox_.rasterClaimsStopped()||(command.drawableScope!=NativeBootTextScope::Default&&hardNativeFailureFatal())||!disposition_.adoptable(command,domain))return {};
        for(auto& s:slots_)if(s.phase==Phase::Ready&&s.command&&*s.command==command&&s.epoch&&s.target){
            s.phase=Phase::Borrowed;s.domain=domain;
            std::fprintf(stderr,"[native-boot-env-target-adopt] serial=%llu epoch=%llu domain=%u color=%u fbo=%u depth=%u exact_same_target=1\n",(unsigned long long)command.key.serial,(unsigned long long)s.epoch,unsigned(domain),s.target.color,s.target.framebuffer,s.target.depth);
            return NativeBootEnvBorrowedTarget{command,s.target,s.epoch,domain};
        }
        return {};
    }
    // Called after the raster producer has ordered itself after the existing
    // window consumer fence (same context/queue); never recycle borrowed
    // images merely because a newer source key exists.
    bool releaseOnRaster(const NativeBootEnvBorrowedTarget& loan,bool priorConsumerOrdered)noexcept{
        if(!owner()||!loan||!priorConsumerOrdered)return false;
        for(auto& s:slots_)if(s.phase==Phase::Borrowed&&s.command&&*s.command==loan.command&&s.target==loan.target&&s.epoch==loan.epoch&&s.domain==loan.domain){
            clearOwner(s);if(closeAfterLoans_&&!borrowedExists())return closeOnRaster();available();return true;
        }
        return false;
    }
    // Joint preflight can stop before the window presenter has returned its
    // last borrowed image. Preserve pool-owned names; the exact last ordered
    // loan return closes the pool, not a second or unproven consumer fence.
    bool closeWhenLoansReturnedOnRaster()noexcept{
        disableClaims();if(!gl_)return true;if(!owner())return false;
        if(borrowedExists()){closeAfterLoans_=true;std::fprintf(stderr,"[native-boot-env-target-close-deferred] consumer_order_required=1\n");return true;}
        return closeOnRaster();
    }
    bool closeOnRaster()noexcept{
        disableClaims();if(!gl_)return true;if(!owner())return false;
        for(const auto& s:slots_)if(s.phase==Phase::Borrowed)return false;
        // Shutdown only after runtime/EE stopped. No new or fabricated terminal.
        for(auto& s:slots_){if(s.fence)gl_->deleteSync(s.fence);native_boot_target_detail::deleteTarget(*gl_,s.target);s={};}
        if(closeAfterLoans_)std::fprintf(stderr,"[native-boot-env-target-close-final] ordered_last_loan=1\n");gl_.reset();owner_={};closeAfterLoans_=false;return true;
    }
};
inline NativeBootEnvTargetPool nativeBootEnvTargets(nativeBootEnvMailbox,nativeBootEnvDisplayDisposition);
}
