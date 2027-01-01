#pragma once
// Native stage0 source continuation: exact neutral field only. This class
// never writes guest/MMIO or queues an invocation; host adapter owns those.
#include "native_display_env_ready_audit.h"
namespace drakengard {
inline bool nativeDisplayEnvStage0CutEnabled()noexcept{static const bool on=[](){const auto* p=std::getenv("DRAKENGARD_NATIVE_DISPLAY_ENV_STAGE0_CUT");return p&&p[0]=='1'&&!p[1];}();return on&&nativeDisplayEnvReadyAuditEnabled();}
class NativeDisplayEnvStage0CutTicket {
 enum class Phase:uint8_t{Idle,Claimed,Prepared,Ended,Queued,Entered,Advanced,Fault};Phase phase_{Phase::Idle};
 NativeDisplayKey key_{};std::shared_ptr<const NativeFieldScenePublished> pub_;uint64_t fence_{};uint32_t gp_{},displaySp_{};std::array<uint32_t,2> handlerIds_{};
 static bool roots(const NativeDisplayObjectSnapshot& s,const NativeDisplayKey& k)noexcept{if(!k||s.object!=k.object)return false;for(size_t i=0;i<nativeDisplayRanges.size();++i)if(s.activeRoots[i]!=k.root+nativeDisplayRanges[i].first*16u)return false;return true;}
 bool stage0(const NativeDisplayObjectSnapshot& s)const noexcept{return roots(s,key_)&&!s.stage&&!s.done;}
public:
 bool active()const noexcept{return phase_!=Phase::Idle;}
 bool faulted()const noexcept{return phase_==Phase::Fault;}void markFault()noexcept{if(active())phase_=Phase::Fault;}
 const NativeDisplayKey& key()const noexcept{return key_;}uint32_t gp()const noexcept{return gp_;}const auto& handlerIds()const noexcept{return handlerIds_;}uint64_t fence()const noexcept{return fence_;}uint64_t identity()const noexcept{return pub_&&pub_->nativeEnv?pub_->nativeEnv->sourceIdentity:0;}
 bool claim(const NativeDisplayEnvReadyCandidate& c,const NativeDisplayObjectSnapshot& s,uint32_t gp,const std::array<uint32_t,2>& handlerIds,bool samePair,bool callbackOwner,bool oldQueueIdle)noexcept{
  if(active()||!c.key||!c.pub||!c.pub->nativeEnv||c.pub->frameId!=c.key.frame||!c.fence||nativeEnvFenceReceipts.ready(c.pub)!=c.fence||!samePair||!callbackOwner||!oldQueueIdle||!gp||!handlerIds[0]||!handlerIds[1]||handlerIds[0]==handlerIds[1]||!c.displaySp||s.root!=c.key.root||!roots(s,c.key)||s.stage||s.done)return false;
  key_=c.key;pub_=c.pub;fence_=c.fence;gp_=gp;handlerIds_=handlerIds;displaySp_=c.displaySp;phase_=Phase::Claimed;return true;
 }
 bool prepare(const NativeDisplayObjectSnapshot& s)noexcept{if(phase_!=Phase::Claimed||!stage0(s))return false;phase_=Phase::Prepared;return true;}
 bool end(const NativeDisplayObjectSnapshot& s,uint32_t sp,uint32_t ra)noexcept{if(phase_!=Phase::Prepared||!stage0(s)||uint64_t(sp)+16u!=displaySp_||ra!=0x27f288u)return false;phase_=Phase::Ended;return true;}
 bool queue(const NativeDisplayObjectSnapshot& s,uint32_t owner,uint32_t sp,uint32_t pc,uint32_t gp,bool callbackOwner)noexcept{if(phase_!=Phase::Ended||!stage0(s)||owner!=key_.object||sp!=displaySp_||pc!=0x27f288u||gp!=gp_||!callbackOwner||nativeEnvFenceReceipts.ready(pub_)!=fence_)return false;phase_=Phase::Queued;return true;}
 bool enter(const NativeDisplayObjectSnapshot& s,uint32_t owner,uint32_t kind,uint32_t cause,uint32_t ra,uint32_t gp,bool callbackOwner)noexcept{if(phase_!=Phase::Queued||!stage0(s)||owner!=key_.object||kind||cause!=1||ra||gp!=gp_||!callbackOwner)return false;phase_=Phase::Entered;return true;}
 bool stageAdvanced(const NativeDisplayKey& k)noexcept{if(phase_!=Phase::Entered||k!=key_)return false;phase_=Phase::Advanced;return true;}
 // Empty range02 and subsequent native paired ranges may advance more than
 // one stage in this original invocation. Never synthesize any stage store.
 bool complete(const NativeDisplayKey& k,const NativeDisplayObjectSnapshot& s)noexcept{if(phase_!=Phase::Advanced||k!=key_||!roots(s,k)||!s.stage||s.stage>8||s.done!=(s.stage==8?1u:0u))return false;phase_=Phase::Idle;key_={};pub_.reset();fence_=0;gp_=displaySp_=0;handlerIds_={};return true;}
};
inline thread_local NativeDisplayEnvStage0CutTicket nativeDisplayEnvStage0CutTicket;
 inline void nativeDisplayEnvCutMarkFault(const char* reason)noexcept{auto& t=nativeDisplayEnvStage0CutTicket;if(!t.active()||t.faulted())return;const auto k=t.key();std::fprintf(stderr,"[native-display-env-stage0-cut-fault] source_frame=%llu root_gen=%llu root=%x object=%x reason=%s legacy_env_submit=0 fallback=0\n",(unsigned long long)k.frame,(unsigned long long)k.generation,k.root,k.object,reason);t.markFault();}
}
