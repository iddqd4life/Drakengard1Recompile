#pragma once
#include <cstdint>
#include <memory>
#include <vector>
namespace drakengard {
struct NativeTitleLiveFrame;
struct NativeTitleDmaKey {uint64_t outer{},generation{},cycle{};uint32_t root{},object{},pack{},tadr{},arenaEnd{};bool operator==(const NativeTitleDmaKey&)const=default;explicit operator bool()const noexcept{return outer&&generation&&cycle&&root&&object&&pack&&tadr==root+0xd0u&&arenaEnd>root+0xa40u;}};
struct NativeTitleDmaTicket {NativeTitleDmaKey key;std::shared_ptr<const NativeTitleLiveFrame> frame;std::shared_ptr<const std::vector<uint8_t>> arena;};
}
