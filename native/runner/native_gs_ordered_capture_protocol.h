#pragma once
// Private ordered GS capture boundary protocol. Pure CPU, no renderer mutation.
#include <charconv>
#include <cstdint>
#include <optional>
#include <string_view>
namespace drakengard {
struct GsOrderedCaptureBoundary {uint64_t serial{},tick{},packet{};};
enum class GsOrderedCaptureStatus:uint8_t{Accepted,Started,Completed,Failed,Busy};
struct GsOrderedCaptureReceipt {uint64_t request{};GsOrderedCaptureStatus status{};GsOrderedCaptureBoundary start{},end{};const char* reason{};};
inline std::optional<uint64_t> parseGsOrderedCaptureRequest(std::string_view text)noexcept{
    while(!text.empty()&&(text.back()=='\n'||text.back()=='\r'))text.remove_suffix(1);
    if(text.empty()||text.size()>20)return {};uint64_t n{};auto r=std::from_chars(text.data(),text.data()+text.size(),n);
    return r.ec==std::errc{}&&r.ptr==text.data()+text.size()&&n?std::optional<uint64_t>{n}:std::nullopt;
}
class GsOrderedCaptureProtocol {
    uint64_t highestRequest_{},active_{},serial_{},lastTick_{},lastPacket_{};
    bool haveBoundary_{};const void* owner_{};GsOrderedCaptureBoundary start_{};unsigned maxIntervals_{1};
public:
    bool active()const noexcept{return active_!=0;}
    uint64_t request()const noexcept{return active_;}
    bool owns(const void* owner)const noexcept{return active_&&owner_==owner;}
    // Invoke only on actual ordered GS boundary, after admission fence +
    // frontend lock + backend FIFO drain. Tick/packet IDs are measured, not time.
    template<class Begin,class Complete,class Abort,class Emit>
    void boundary(const void* owner,uint64_t tick,uint64_t packet,uint64_t requested,bool tainted,bool captureAlive,
                  Begin&& begin,Complete&& complete,Abort&& abort,Emit&& emit,unsigned maxIntervals=1){
        const GsOrderedCaptureBoundary now{++serial_,tick,packet};
        const bool valid=owner&&(!haveBoundary_||(owner==owner_&&tick>lastTick_&&packet>=lastPacket_));
        haveBoundary_=true;owner_=owner;lastTick_=tick;lastPacket_=packet;
        const bool newRequest=requested>highestRequest_;
        if(newRequest)highestRequest_=requested;
        if(active_){
            // A busy request is terminally rejected, never silently restarted
            // or opportunistically admitted after this one completes.
            if(newRequest)emit(GsOrderedCaptureReceipt{requested,GsOrderedCaptureStatus::Busy,{},now,"in-flight capture"});
            if(!valid||tainted||!captureAlive){abort();emit(GsOrderedCaptureReceipt{active_,GsOrderedCaptureStatus::Failed,start_,now,!valid?"boundary owner/order changed":tainted?"tainted GS":"capture aborted/cap"});}
            // Optional bounded hold across actual admitted boundaries, no
            // additional wait or lock. Keep original seed and exact IDs.
            else if(now.packet==start_.packet&&now.serial-start_.serial<maxIntervals_)return;
            else if(complete(active_,start_,now))emit(GsOrderedCaptureReceipt{active_,GsOrderedCaptureStatus::Completed,start_,now,maxIntervals_>1&&now.packet==start_.packet?"empty_boundary_limit":nullptr});
            else{abort();emit(GsOrderedCaptureReceipt{active_,GsOrderedCaptureStatus::Failed,start_,now,"atomic publication failed"});}
            active_=0;start_={};return;
        }
        if(!newRequest)return;
        if(!valid||tainted){emit(GsOrderedCaptureReceipt{requested,GsOrderedCaptureStatus::Failed,{},now,!valid?"boundary owner/order changed":"tainted GS"});return;}
        emit(GsOrderedCaptureReceipt{requested,GsOrderedCaptureStatus::Accepted,now,{},nullptr});
        if(!begin(requested,now)){abort();emit(GsOrderedCaptureReceipt{requested,GsOrderedCaptureStatus::Failed,now,now,"begin/no-overwrite failed"});return;}
        active_=requested;start_=now;maxIntervals_=maxIntervals>8?8:maxIntervals?maxIntervals:1;emit(GsOrderedCaptureReceipt{requested,GsOrderedCaptureStatus::Started,now,{},nullptr});
    }
    template<class Abort,class Emit> void shutdown(Abort&& abort,Emit&& emit){
        if(active_){abort();emit(GsOrderedCaptureReceipt{active_,GsOrderedCaptureStatus::Failed,start_,{serial_,lastTick_,lastPacket_},"shutdown before completion"});active_=0; start_={};}
    }
};
}
