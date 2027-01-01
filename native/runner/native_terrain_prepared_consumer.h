#pragma once
#include "native_terrain_render_reservation.h"
namespace drakengard {
// Single ownership token from raster-prepared result to UI consumer. Handles
// GLsync as opaque identity; actual GL wait/delete/flush live at their owners.
// Destruction never claims a sampled texture completed without a real fence.
struct NativeTerrainConsumerReturn {NativeTerrainRenderLease lease;void* producer{},*consumer{};bool sampled{};};
class NativeTerrainPreparedConsumerTransfer {
 using ReturnFn=void(*)(void*,NativeTerrainConsumerReturn) noexcept;
 NativeTerrainConsumerReturn row_{};void* owner_{};ReturnFn return_{};bool everBound_{};
 void send()noexcept{if(owner_){auto* p=owner_;owner_=nullptr;return_(p,row_);row_={};}}
public:
 NativeTerrainPreparedConsumerTransfer()=default;~NativeTerrainPreparedConsumerTransfer(){send();}
 NativeTerrainPreparedConsumerTransfer(const NativeTerrainPreparedConsumerTransfer&)=delete;NativeTerrainPreparedConsumerTransfer& operator=(const NativeTerrainPreparedConsumerTransfer&)=delete;
 bool bind(NativeTerrainRenderLease l,void* producer,void* owner,ReturnFn fn)noexcept{if(everBound_||!l||!producer||!owner||!fn)return false;everBound_=true;row_={l,producer,nullptr,false};owner_=owner;return_=fn;return true;}
 void* producerFence()const{return row_.producer;}
 bool producerConsumed()noexcept{if(!owner_||!row_.producer||row_.sampled)return false;row_.producer=nullptr;return true;}
 bool sampled()noexcept{if(!owner_||row_.producer||row_.sampled)return false;row_.sampled=true;return true;}
 bool finish(void* consumer)noexcept{if(!owner_||!row_.sampled||row_.producer||!consumer)return false;row_.consumer=consumer;send();return true;}
};
}

