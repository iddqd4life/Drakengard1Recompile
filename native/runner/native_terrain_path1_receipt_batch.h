#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <mutex>
namespace drakengard::terrain_path1 {
// Single exact VIF queue; parser and asynchronous producer may use different owners.
template<size_t Capacity=4u*1024u*1024u> class ReceiptBatch {
 std::mutex m_; std::array<char,Capacity> text_{}; std::array<uint64_t,3> samples_{}; uint64_t queue_{}; size_t used_{},samplesSize_{};
 bool flushUnlocked(FILE* out)noexcept{const bool ok=!used_||std::fwrite(text_.data(),1,used_,out)==used_;used_=0;return ok&&std::fflush(out)==0;}
public:
 bool begin(uint64_t queue)noexcept{std::lock_guard lock(m_);if(!queue||queue_)return false;queue_=queue;samplesSize_=used_=0;return true;}
 bool sample(uint64_t queue,uint64_t id)noexcept{std::lock_guard lock(m_);if(queue_!=queue||!id||samplesSize_==samples_.size())return false;samples_[samplesSize_++]=id;return true;}
 template<class... Args> bool write(FILE* out,uint64_t queue,uint64_t id,bool immediate,const char* fmt,Args...args)noexcept{
  std::lock_guard lock(m_);if(queue_!=queue||!queue||!id){std::fprintf(out,fmt,args...);return false;}
  for(size_t i=0;i<samplesSize_;++i)immediate|=samples_[i]==id;
  if(immediate)return std::fprintf(out,fmt,args...)>=0;
  const size_t available=Capacity-used_;const int n=std::snprintf(text_.data()+used_,available,fmt,args...);
  if(n<0||size_t(n)>=available){flushUnlocked(out);std::fprintf(out,fmt,args...);return false;}
  used_+=size_t(n);return true;
 }
 bool end(FILE* out,uint64_t queue)noexcept{std::lock_guard lock(m_);if(queue_!=queue||!queue)return false;const bool ok=flushUnlocked(out);queue_=0;samplesSize_=0;return ok;}
};
}
