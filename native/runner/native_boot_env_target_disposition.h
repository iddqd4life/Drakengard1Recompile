#pragma once
#include "native_boot_env_mailbox.h"
#include <mutex>
#include <cstdio>
#include <optional>

namespace drakengard {
// Independent EE publication disposition. Source closure occurs after all
// actual display-end hooks, not at command claim or GL readiness. No GL names
// or wait cross to EE. Older unadopted leases may recycle only after an exact
// later display closure, or their own explicit no-drawable closure.
enum class NativeBootEnvDrawable:uint8_t {Title=1,Story=2,Loading=4};
class NativeBootEnvDisplayDisposition {
    mutable std::mutex mutex_;
    std::optional<NativeBootEnvCommand> staged_,closed_;
    uint8_t stagedMask_{},closedMask_{};
public:
    bool mark(const NativeBootEnvCommand& command,NativeBootEnvDrawable domain)noexcept{
        try{
            std::lock_guard lock(mutex_);
            const auto bit=uint8_t(domain);
            if(!command||(bit!=1&&bit!=2&&bit!=4)||(closed_&&command.key.serial<=closed_->key.serial)||
               (staged_&&*staged_!=command)||(stagedMask_&bit)||!nativeBootTextScopeAllowsMark(command.drawableScope,bit,stagedMask_))return false;
            staged_=command;stagedMask_|=bit;return true;
        }catch(...){return false;}
    }
    bool close(const NativeBootEnvCommand& command)noexcept{
        try{
            std::lock_guard lock(mutex_);
            if(!command||(closed_&&command.key.serial<=closed_->key.serial)||(staged_&&*staged_!=command)||!nativeBootTextScopeAllowsClose(command.drawableScope,staged_?stagedMask_:0))return false;
            closed_=command;closedMask_=staged_?stagedMask_:0;
            staged_.reset();stagedMask_=0;
            std::fprintf(stderr,"[native-boot-env-display-closed] serial=%llu root_gen=%llu frame=%llu root=%x object=%x drawable_mask=%u exact_source_close=1\n",(unsigned long long)command.key.serial,(unsigned long long)command.key.generation,(unsigned long long)command.key.outerFrame,command.key.root,command.key.object,unsigned(closedMask_));return true;
        }catch(...){return false;}
    }
    bool adoptable(const NativeBootEnvCommand& command,NativeBootEnvDrawable domain)const noexcept{
        try{std::lock_guard lock(mutex_);const auto bit=uint8_t(domain);return (bit==1||bit==2||bit==4)&&closed_&&*closed_==command&&(closedMask_&bit)&&nativeBootTextScopeAllowsMark(command.drawableScope,bit,0);}
        catch(...){return false;}
    }
    bool recyclableUnadopted(const NativeBootEnvCommand& command)const noexcept{
        try{
            std::lock_guard lock(mutex_);
            return closed_&&(closed_->key.serial>command.key.serial||(*closed_==command&&!closedMask_));
        }catch(...){return false;}
    }
};
inline NativeBootEnvDisplayDisposition nativeBootEnvDisplayDisposition;
inline bool nativeBootEnvDisplayClosed(const NativeBootEnvCommand& command)noexcept{
    return nativeBootEnvDisplayDisposition.close(command);
}
template<class ClearDescriptor>
inline bool nativeBootEnvClearMatches(const NativeBootEnvCommand& command,const ClearDescriptor& d)noexcept {
    if(!command||d.enabled!=1||d.width!=command.plan.width||d.height!=command.plan.height||
       (d.rgbaq>>32)!=command.clearQ)return false;
    for(unsigned i=0;i<4;++i)if(uint8_t(d.rgbaq>>(8*i))!=command.plan.clearRgba[i])return false;
    return true;
}
}
