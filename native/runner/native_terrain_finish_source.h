#pragma once
// Exact CDraTaskVSync source FINISH transaction at 127230..1273e8.
// This validates original completion only; no graphics transport replay.
// Source fn2a7634 closes any original slot group with END, retaining bits16..25
// of the previously allocated terminal qword. Capture exact source bytes first.
struct NativeTerrainEndSource {uint32_t tail{},cursor{},beforeLo{};bool prepared{};};
inline bool nativeTerrainEndPrepare(NativeTerrainEndSource& q,std::span<const uint8_t> b,uint32_t tail,uint32_t cursor)noexcept{
 using namespace ::native_terrain;
 if(q.prepared||tail<0x10000u||cursor<0x10000u||(tail&15u)||(cursor&15u)||!fits(tail,16,b.size())||!fits(cursor,16,b.size()))return false;
 q={tail,cursor,read32(b,tail),true};return true;
}
inline bool nativeTerrainEndConfirm(const NativeTerrainEndSource& q,std::span<const uint8_t> b,uint32_t tail,uint32_t cursor)noexcept{
 using namespace ::native_terrain;
 return q.prepared&&tail==q.tail&&cursor==q.cursor&&fits(tail,16,b.size())&&read32(b,tail)==((q.beforeLo&0x03ff0000u)|0x70000000u)&&read32(b,tail+4)==(cursor&0x0fffffffu)&&!read32(b,tail+8)&&!read32(b,tail+12);
}
struct NativeTerrainFinishSource {
 uint32_t start{},tail{},cursor{},packetBeforeLo{},packetBeforeHi{},tailBeforeLo{};
 bool beforeClose{},valid{};
};
inline bool nativeTerrainFinishBeginReceipt(NativeTerrainFinishSource& q,std::span<const uint8_t> b,uint32_t start) noexcept {
 using namespace ::native_terrain;
 if(start<0x10000u||(start&15u)||!fits(start,0x40,b.size()))return false;
 q={};q.start=start;q.packetBeforeLo=read32(b,start);q.packetBeforeHi=read32(b,start+4);return true;
}
inline bool nativeTerrainFinishCloseReceipt(NativeTerrainFinishSource& q,std::span<const uint8_t> b,uint32_t tail,uint32_t cursor) noexcept {
 using namespace ::native_terrain;
 if(!q.start||q.beforeClose||tail!=q.start+0x30u||cursor!=tail+0x10u||!fits(tail,16,b.size())||!fits(0x4f9284u,4,b.size())||read32(b,0x4f9284u)!=tail)return false;
 // 127344,127368,127374,12738c construct CNT2 + DIRECT2, and
 // 12730c constructs one packed A+D with FINISH register 0x61.
 // FINISH ignores payload data; 1272a4 intentionally only writes its register.
 if(read32(b,q.start)!=((q.packetBeforeLo&0x03ff0000u)|0x10000002u)||read32(b,q.start+4)!=q.packetBeforeHi||read32(b,q.start+8)||read32(b,q.start+12)!=0x50000002u||read64(b,q.start+16)!=0x1000000000008001ull||read64(b,q.start+24)!=0xeull||read64(b,q.start+40)!=0x61ull)return false;
 q.tail=tail;q.cursor=cursor;q.tailBeforeLo=read32(b,tail);q.beforeClose=true;return true;
}
inline bool nativeTerrainFinishEndReceipt(NativeTerrainFinishSource& q,std::span<const uint8_t> b,uint32_t tail) noexcept {
 using namespace ::native_terrain;
 if(!q.beforeClose||q.valid||tail!=q.tail||!fits(0x4f9254u,4,b.size())||read32(b,0x4f9254u)!=q.cursor||!fits(tail,16,b.size()))return false;
 // 2a76e4 explicitly zeroes only lower16. 2a76f8 preserves bits16..25
 // of the existing allocator memory and sets END, clearing PCE and IRQ.
 // 2a7708 writes next arena cursor, 2a7710 clears both transfer words.
 if(read32(b,tail)!=((q.tailBeforeLo&0x03ff0000u)|0x70000000u)||read32(b,tail+4)!=(q.cursor&0x0fffffffu)||read32(b,tail+8)||read32(b,tail+12))return false;
 q.valid=true;return true;
}

