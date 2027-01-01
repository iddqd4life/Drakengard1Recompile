#pragma once
#include "native_actor_draw_descriptor.h"
#include "native_actor_scene.h"
#include <array>
#include <span>
#include <vector>
namespace drakengard {
// Actual source table expansion at 29DD4C, before the original state-only
// packet prelude. No invented guest stack aliases, no guest writes.
struct NativeActorParentSourceRow {NativeActorDrawDescriptor descriptor;uint32_t successor{};};
inline bool nativeActorParentSameDescriptor(const NativeActorDrawDescriptor&a,const NativeActorDrawDescriptor&b)noexcept {
    return a.caller==b.caller&&a.resource==b.resource&&a.bankOffset==b.bankOffset&&a.bank==b.bank&&a.selectedIndex==b.selectedIndex&&a.groupIndex==b.groupIndex&&a.groupCount==b.groupCount&&a.mesh==b.mesh&&a.meshFlags==b.meshFlags&&a.group==b.group&&a.pose==b.pose&&a.textureArchive==b.textureArchive&&a.lightMatrix==b.lightMatrix&&a.colorMatrix==b.colorMatrix&&a.groupStreams==b.groupStreams;
}
inline bool nativeActorParentSamePrepared(const NativeActorSceneSubmission&a,const NativeActorSceneSubmission&b)noexcept {
    if(a.bankOffset!=b.bankOffset||a.selectedIndex!=b.selectedIndex||a.sourceCaller!=b.sourceCaller||a.mesh!=b.mesh||a.material!=b.material||a.ordinaryLighting!=b.ordinaryLighting||a.passInputs!=b.passInputs||a.camera.words!=b.camera.words||a.scale.words!=b.scale.words||a.light.words!=b.light.words||a.color.words!=b.color.words||a.pose.size()!=b.pose.size())return false;
    for(size_t i=0;i<a.pose.size();++i)if(a.pose[i].words!=b.pose[i].words)return false;return true;
}
inline bool nativeActorParentSourceRows(std::span<const uint8_t> ram,uint32_t sp,uint32_t resource,uint32_t gp,std::vector<NativeActorParentSourceRow>& result) {
    using namespace native_actor_mesh_detail;result.clear();
    if(ram.size()!=0x2000000u||gp!=0x572c70u||!range(ram,sp,0x200u)||resource<0x10000u||!range(ram,resource,0x318u)||word(ram,sp+0x1f8u)!=0x19de5cu||word(ram,sp+0x1fcu)||word(ram,sp+0x194u)||!word(ram,resource+0x64u)||!word(ram,resource+0x68u)||word(ram,0x571468u)!=8u||word(ram,0x57146cu)!=14u)return false;
    NativeActorDrawDescriptor common{};common.caller=0x19de5cu;common.resource=resource;common.bankOffset=0x88u;common.bank=word(ram,resource+0x88u);common.pose=word(ram,sp+0x190u);common.textureArchive=word(ram,resource+0xa8u);common.lightMatrix=word(ram,sp+0x198u);common.colorMatrix=word(ram,sp+0x19cu);
    if(common.bank<0x10000u||!range(ram,common.bank,0x4au)||common.pose<0x10000u||!range(ram,common.pose,64u)||common.textureArchive<0x10000u||!range(ram,common.textureArchive,0x49u)||common.lightMatrix!=resource+0x100u||common.colorMatrix!=resource+0x140u)return false;
    const uint32_t table=word(ram,common.bank+0x14u);uint32_t node=word(ram,resource+0x314u);std::array<uint32_t,128> visited{};size_t nodes=0;
    // 3424B8 selector index/next then 2926F0/292744 exact source group table.
    while(node){if(nodes>=visited.size()||node<0x10000u||(node&3u)||!range(ram,node,8u)||std::find(visited.begin(),visited.begin()+nodes,node)!=visited.begin()+nodes)return false;visited[nodes++]=node;
        auto d=common;d.selectedIndex=word(ram,node);const auto successor=word(ram,node+4u);if(d.selectedIndex>=128u)return false;
        const uint64_t row=uint64_t(d.bank)+table+uint64_t(d.selectedIndex)*16u;if(!range(ram,row,16u))return false;d.mesh=word(ram,size_t(row));
        if(d.mesh<0x10000u||!range(ram,d.mesh,0x34u)||word(ram,d.mesh)!=0x67465343u)return false;
        d.groupCount=word(ram,d.mesh+4u)&0xffffu;d.meshFlags=word(ram,d.mesh+8u);
        if(!d.groupCount||d.groupCount>256u-result.size()||!range(ram,uint64_t(d.mesh)+0x30u,uint64_t(d.groupCount)*4u)||(d.meshFlags!=0u&&d.meshFlags!=1u&&d.meshFlags!=8u&&d.meshFlags!=0x1800u))return false;
        const auto mesh=nativeActorMeshBytes(ram,d);if(mesh.empty())return false;
        constexpr std::array<uint32_t,4> offsets{8,4,0xc,0x10};
        for(uint32_t group=0;group<d.groupCount;++group){d.groupIndex=group;const auto rel=word(ram,d.mesh+0x30u+group*4u);if(!range(mesh,rel,0x14u))return false;d.group=d.mesh+rel;
            for(size_t i=0;i<offsets.size();++i){const auto stream=word(ram,d.group+offsets[i]);if(!range(mesh,stream,1u))return false;d.groupStreams[i]=d.mesh+stream;}
            result.push_back({d,successor});
        }node=successor;
    }
    return !result.empty();
}
}
