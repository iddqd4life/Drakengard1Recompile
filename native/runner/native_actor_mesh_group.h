#pragma once

#include "native_actor_draw_descriptor.h"
#include "native_mesh.h"
#include <algorithm>
#include <string_view>

namespace drakengard {

struct NativeActorMeshResourceKey {
    uint64_t hash{};
    uint32_t byteCount{}, groupIndex{};
    bool operator==(const NativeActorMeshResourceKey&) const = default;
};
struct NativeActorMeshGroup {
    NativeActorMeshResourceKey key{};
    uint32_t groupCount{}, groupFlags{}, descriptorOffset{};
    NativeMesh mesh;
};
struct NativeActorSubmissionKey {
    uint64_t candidateFrame{}, invocationOrdinal{};
    NativeActorMeshResourceKey resource{};
    uint32_t bankOffset{}, selectedIndex{};
};

// Cache hash is a lookup hint only: compare immutable source bytes as well
// before reusing a cached resource. Guest pointers are never identity.
inline NativeActorMeshResourceKey nativeActorMeshKey(std::span<const uint8_t> bytes,
                                                     uint32_t groupIndex) noexcept {
    uint64_t hash=14695981039346656037ull;
    for(uint8_t b:bytes) { hash^=b; hash*=1099511628211ull; }
    return {hash,uint32_t(bytes.size()),groupIndex};
}

namespace native_actor_mesh_detail {
inline bool range(std::span<const uint8_t> bytes,uint64_t offset,uint64_t size) noexcept {
    return offset<=bytes.size() && size<=bytes.size()-offset;
}
inline uint32_t word(std::span<const uint8_t> bytes,size_t offset) noexcept {
    return uint32_t(bytes[offset]) | uint32_t(bytes[offset+1])<<8 |
           uint32_t(bytes[offset+2])<<16 | uint32_t(bytes[offset+3])<<24;
}
inline void put(std::span<uint8_t> bytes,size_t offset,uint32_t value) noexcept {
    for(unsigned i=0;i<4;++i) bytes[offset+i]=uint8_t(value>>(i*8));
}
} // namespace native_actor_mesh_detail

// Resolve a raw CSFg entry in a relocated runtime allshp.bin FPK. The
// returned span is ephemeral: consume/copy before guest execution resumes.
inline std::span<const uint8_t> nativeActorMeshBytes(std::span<const uint8_t> ram,
                                                    const NativeActorDrawDescriptor& d) noexcept {
    using namespace native_actor_mesh_detail;
    const uint64_t bank=d.bank;
    if(!range(ram,bank,0x4a) || word(ram,size_t(bank))!=0x006b7066u ||
       std::string_view(reinterpret_cast<const char*>(ram.data()+bank+0x40),10)!="allshp.bin")
        return {};
    const uint32_t count=word(ram,size_t(bank)+8), table=word(ram,size_t(bank)+0x14),
                   data=word(ram,size_t(bank)+0x28), payload=word(ram,size_t(bank)+0x2c);
    if(d.selectedIndex>=count || table<0x4a || table>data ||
       uint64_t(count)*16>data-table || !range(ram,bank+data,payload)) return {};
    const size_t rec=size_t(bank+table+uint64_t(d.selectedIndex)*16);
    const uint32_t ptr=word(ram,rec), rel=word(ram,rec+4), size=word(ram,rec+8);
    if(word(ram,rec+12)!=0x00637366u || size<0x4c || rel>payload || size>payload-rel ||
       ptr!=d.mesh || uint64_t(ptr)!=bank+data+rel) return {};
    return ram.subspan(ptr,size);
}

// The old parser consumes a one-group header with descriptor at 0x34.
// Resolve the selected descriptor through the real outer table, then adapt
// only the metadata on a temporary private copy. Returned payload offsets
// still point into the unmodified source bytes. Do this only on resource
// cache miss; never copy/hash geometry once per actor draw.
inline bool parseNativeActorMeshGroup(std::span<const uint8_t> bytes,uint32_t index,
                                      NativeActorMeshGroup& result) {
    using namespace native_actor_mesh_detail;
    if(bytes.size()<0x4c || bytes.size()>UINT32_MAX || word(bytes,0)!=NativeMesh::Magic) return false;
    const uint32_t count=word(bytes,4)&0xffffu;
    if(index>=count || count>1024 || !range(bytes,0x30,uint64_t(count)*4)) return false;
    const uint32_t group=word(bytes,0x30+index*4);
    if(group<0x30+count*4 || !range(bytes,group,0x18)) return false;
    const uint32_t flag=word(bytes,group), draw=word(bytes,group+4),
                   posA=word(bytes,group+8), posB=word(bytes,group+0xc),
                   uv=word(bytes,group+0x10), end=word(bytes,group+0x14);
    // Verified ordinary CSFg layouts use identical position streams. Other
    // formats / unproven descriptor structures fail closed.
    if(posA!=posB || draw<0x4c || uint64_t(group)+0x18>draw ||
       draw>=posB || posB>=uv || uv>=end || end>bytes.size()) return false;
    // Do not patch over another group's payload. The selected payload begins
    // at draw and everything before it is ignored by NativeMesh's topology parser.
    std::vector<uint8_t> adapted(bytes.begin(),bytes.begin()+end);
    put(adapted,0x38,draw);
    put(adapted,0x40,posB);
    put(adapted,0x44,uv);
    put(adapted,0x48,end);
    constexpr uint32_t offset=0;
    NativeMesh mesh;
    if(!NativeMesh::parse(adapted,std::span<const uint32_t>(&offset,1),mesh)) return false;
    result={nativeActorMeshKey(bytes,index),count,flag,group,std::move(mesh)};
    return true;
}

} // namespace drakengard

