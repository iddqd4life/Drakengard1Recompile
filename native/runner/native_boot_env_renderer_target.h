#pragma once
#include "native_boot_env_target_pool.h"
#include "native_model_pass.h"

namespace drakengard {
// Raster-only bridge into actual existing UI renderer State. Ownership never
// enters the window thread; it samples only the normal producer-fenced texture.
// Prior window consumer fence is ordered at prepareNativeModelPreview before
// any of these methods. Retired loans return to pool on the same raster queue.
class NativeBootEnvPassLease {
    std::optional<NativeBootEnvBorrowedTarget> loan_;
    bool clearConsumed_{};
    static NativeBootEnvTarget handles(const native_model_pass_detail::State& pass)noexcept{
        return {pass.texture,pass.framebuffer,pass.depth};
    }
    static void assign(native_model_pass_detail::State& pass,NativeBootEnvTarget t)noexcept{
        pass.texture=t.color;pass.framebuffer=t.framebuffer;pass.depth=t.depth;
    }
    static void deleteOwnedTarget(native_model_pass_detail::State& pass){
        using namespace native_model_pass_detail;
        const auto& g=glApi();
        if(pass.depth)g.deleteRenderbuffers(1,&pass.depth);
        if(pass.framebuffer)g.deleteFramebuffers(1,&pass.framebuffer);
        if(pass.texture)g.deleteTextures(1,&pass.texture);
        assign(pass,{});
    }
    bool detach(native_model_pass_detail::State& pass,bool priorConsumerOrdered)noexcept{
        if(!loan_)return true;
        if(!priorConsumerOrdered)return false;
        if(handles(pass)!=loan_->target||!nativeBootEnvTargets.releaseOnRaster(*loan_,priorConsumerOrdered)){
            // Never delete a possibly pool-owned GL name through State.
            assign(pass,{});hardNativeMarkFatal("boot-renderer-lease-detach");return false;
        }
        loan_.reset();clearConsumed_=false;assign(pass,{});return true;
    }
public:
    bool bind(native_model_pass_detail::State& pass,const std::optional<NativeBootEnvCommand>& command,NativeBootEnvDrawable domain,bool priorConsumerOrdered){
        if(!command)return detach(pass,priorConsumerOrdered);
        if(loan_&&loan_->command==*command&&loan_->domain==domain&&handles(pass)==loan_->target)return true;
        if((loan_||handles(pass))&&!priorConsumerOrdered)return false;
        auto next=nativeBootEnvTargets.adoptOnRaster(*command,domain);
        if(!next)return false; // exact source closure/target not available: no substitute
        if(loan_){if(!detach(pass,priorConsumerOrdered)){(void)nativeBootEnvTargets.releaseOnRaster(*next,true);return false;}}
        else try{deleteOwnedTarget(pass);}catch(...){(void)nativeBootEnvTargets.releaseOnRaster(*next,true);throw;}
        loan_=std::move(next);clearConsumed_=false;assign(pass,loan_->target);return true;
    }
    bool consumeClear(const native_model_pass_detail::State& pass,const NativeBootEnvCommand& command,
                      const std::array<uint8_t,4>& bytes,float depth,int w,int h)noexcept{
        if(!loan_||loan_->command!=command||handles(pass)!=loan_->target||clearConsumed_||
           command.plan.clearRgba!=bytes||command.plan.depthClear!=depth||
           uint32_t(w)!=command.plan.width||uint32_t(h)!=command.plan.height)return false;
        // The real fence-signaled clear is already in this exact FBO. Do not
        // clear a second/throwaway target or use a legacy surface as substitute.
        clearConsumed_=true;return true;
    }
    uint64_t renderedEpoch(const native_model_pass_detail::State& pass,const std::optional<NativeBootEnvCommand>& command)const noexcept{
        return command&&loan_&&loan_->command==*command&&clearConsumed_&&handles(pass)==loan_->target?loan_->epoch:0;
    }
    bool matchesRendered(const native_model_pass_detail::State& pass,const std::optional<NativeBootEnvCommand>& command)const noexcept{return command?renderedEpoch(pass,command)!=0:!loan_;}
    bool shutdown(native_model_pass_detail::State& pass,bool priorConsumerOrdered)noexcept{return detach(pass,priorConsumerOrdered);}
};
}
