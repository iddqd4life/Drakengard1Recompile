#pragma once

#include <atomic>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <limits>
#include <string>
#include <system_error>
#include <vector>
#include <utility>
#include "gs_capture_trace_meta.h"

namespace drakengard {

// DRKGEO1 is little-endian; request() is UI-safe, while all other methods are GS-owner-only.
class GsGeometryCapture {
    static constexpr std::size_t maxBytes = 32u * 1024u * 1024u;

    std::atomic<bool> requested_{};
    std::atomic<bool> pairedRequested_{};
    bool capturing_{};
    uint64_t startFrame_{}, orderedRequest_{}, orderedPacketRecords_{};
    std::vector<uint8_t> bytes_;

    static void log(const char* message) noexcept {
        std::fprintf(stderr, "[gs-geometry-capture] %s\n", message);
    }

    void abort(const char* message) noexcept {
        log(message);
        capturing_ = false;
        bytes_.clear();
    }

    void appendU32(uint32_t value) {
        for (unsigned i = 0; i < 4; ++i)
            bytes_.push_back(static_cast<uint8_t>(value >> (i * 8)));
    }

    void appendU64(uint64_t value) {
        for (unsigned i = 0; i < 8; ++i)
            bytes_.push_back(static_cast<uint8_t>(value >> (i * 8)));
    }

    bool appendRecord(uint32_t type, const uint8_t* payload, uint32_t size) {
        if (size > maxBytes - bytes_.size() ||
            8u > maxBytes - bytes_.size() - size) {
            abort("limit: capture size exceeded");
            return false;
        }
        appendU32(type);
        appendU32(size);
        if (size) bytes_.insert(bytes_.end(), payload, payload + size);
        return true;
    }

    bool writeFile(uint64_t endFrame, uint64_t orderedRequest=0) {
        const char* directory = std::getenv("DRAKENGARD_FIELD_CAPTURE_DIR");
        if (!directory || !*directory) {
            log("failed: missing capture directory");
            return false;
        }

        const std::filesystem::path dir(directory);
        std::filesystem::create_directories(dir);
        auto path = dir / (orderedRequest?"geometry-ordered-"+std::to_string(orderedRequest)+".bin":"geometry-" + std::to_string(endFrame) + ".bin");
        if (std::filesystem::exists(path)) {
            log("failed: output exists; not overwriting");
            return false;
        }

        static std::atomic<uint64_t> tempSequence{};
        for (unsigned attempt = 0; attempt < 16; ++attempt) {
            auto temporary = path;
            temporary += ".tmp-" + std::to_string(static_cast<unsigned long long>(
                std::chrono::steady_clock::now().time_since_epoch().count())) + "-" +
                std::to_string(static_cast<unsigned long long>(
                    tempSequence.fetch_add(1, std::memory_order_relaxed))) + "-" +
                std::to_string(attempt);
            const auto tempName = temporary.string();
            std::FILE* out = std::fopen(tempName.c_str(), "wbx");
            if (!out) continue;

            for (unsigned i = 0; i < 8; ++i)
                bytes_[16 + i] = static_cast<uint8_t>(endFrame >> (i * 8));
            const bool written = std::fwrite(bytes_.data(), 1, bytes_.size(), out) == bytes_.size() &&
                                 std::fflush(out) == 0;
            const bool closed = std::fclose(out) == 0;
            if (!written || !closed) {
                std::error_code ignored;
                std::filesystem::remove(temporary, ignored);
                log("failed: writing output");
                return false;
            }

            std::error_code linkError;
            std::filesystem::create_hard_link(temporary, path, linkError);
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            if (linkError) {
                log("failed: publishing output");
                return false;
            }
            std::fprintf(stderr, "[gs-geometry-capture] saved frame=%llu bytes=%zu\n",
                         static_cast<unsigned long long>(endFrame), bytes_.size());
            return true;
        }
        log("failed: could not create unique temporary output");
        return false;
    }

    void begin(uint64_t frame) {
        capturing_ = false;
        bytes_.clear();
        bytes_.reserve(maxBytes);
        bytes_.insert(bytes_.end(), {'D','R','K','G','E','O','1',0});
        appendU64(frame);
        appendU64(0);
        startFrame_ = frame;
        capturing_ = true;
    }

public:
    void request() noexcept { if(!gsOrderedGeometryEnabled())requested_.store(true, std::memory_order_release); }
    void requestPaired() noexcept { if(!gsOrderedGeometryEnabled())pairedRequested_.store(true, std::memory_order_release); }
    bool takePairedRequest() noexcept { return pairedRequested_.exchange(false, std::memory_order_acq_rel); }

    void marker(uint64_t frame) noexcept {
        if(gsOrderedGeometryEnabled())return;
        try {
            if (requested_.exchange(false, std::memory_order_acq_rel)) {
                begin(frame);
                return;
            }
            if (capturing_ && frame != startFrame_) {
                writeFile(frame);
                capturing_ = false;
                bytes_.clear();
            }
        } catch (...) {
            abort("failed: capture aborted");
        }
    }

    bool active() const noexcept { return capturing_; }
    uint64_t orderedPacketRecords()const noexcept{return orderedPacketRecords_;}
    bool beginOrdered(uint64_t request,uint64_t tick,const std::vector<std::pair<uint32_t,uint64_t>>& seed)noexcept{
        if(!gsOrderedGeometryEnabled()||capturing_||orderedRequest_||!request||nativeGsExperimentalTainted())return false;
        try{const auto* dir=std::getenv("DRAKENGARD_FIELD_CAPTURE_DIR");if(!dir||!*dir)return false;
            const auto path=std::filesystem::path(dir)/("geometry-ordered-"+std::to_string(request)+".bin");if(std::filesystem::exists(path))return false;
            begin(tick);orderedRequest_=request;
            // DRKGEO1 extension type4: decoded register seed, not GIF writes.
            std::vector<uint8_t> payload;payload.reserve(4+seed.size()*12);auto put=[&](uint64_t v,unsigned n){for(unsigned i=0;i<n;++i)payload.push_back(uint8_t(v>>(8*i)));};
            put(seed.size(),4);for(auto [addr,value]:seed){put(addr,4);put(value,8);}
            return appendRecord(4,payload.data(),uint32_t(payload.size()));
        }catch(...){abort("ordered begin failed");orderedRequest_=0;return false;}
    }
    bool finishOrdered(uint64_t request,uint64_t tick)noexcept{
        if(!capturing_||request!=orderedRequest_||tick==startFrame_||nativeGsExperimentalTainted())return false;
        try{const bool ok=writeFile(tick,request);capturing_=false;orderedRequest_=0;bytes_.clear();return ok;}
        catch(...){abort("ordered publication failed");orderedRequest_=0;return false;}
    }
    void abortOrdered()noexcept{capturing_=false;orderedRequest_=0;bytes_.clear();}
    bool orderedPacketMetadata(const uint8_t* data,uint32_t size,bool native){
        // Type5 precedes each packet record, including duplicate native fast-path
        // records. Record ID is actual frontend hook order, scope issue ID is
        // independent arbiter provenance; direct/unmapped path explicitly 0.
        const auto& m=gsCapturePacketMetadata;bool scoped=m.data==data&&m.bytes==size;auto* src=scoped?m.source:nullptr;
        std::vector<uint8_t> payload;payload.reserve(96+(src?src->count*20:0));auto put=[&](uint64_t v,unsigned n){for(unsigned i=0;i<n;++i)payload.push_back(uint8_t(v>>(8*i)));};
        put(orderedPacketRecords_,8);put(scoped?m.issue:0,8);put(scoped?m.path:0,4);put(size,4);put(native,4);put(src!=nullptr,4);put(src?src->overflow:0,4);put(src?src->tadr:0,4);put(src?src->chcr:0,4);put(src?src->count:0,4);
        if(src)for(size_t i=0;i<src->count;++i){const auto& s=src->spans[i];put(s.offset,4);put(s.source,4);put(s.bytes,4);put(s.tag,4);put(s.scratch,4);}
        const auto k=scoped?m.kick:GsKickOrigin{};put(k.known,4);put(k.submitPc,4);put(k.vuAddress,4);put(k.bytes,4);put(k.issueCycle,8);put(k.submitCycle,8);
        return appendRecord(5,payload.data(),uint32_t(payload.size()));
    }


    void packet(const uint8_t* data, uint32_t size, bool native) noexcept {
        if(gsOrderedGeometryEnabled())++orderedPacketRecords_;
        if (!capturing_) return;
        try {
            if (!data) {
                abort("failed: null packet");
                return;
            }
            if(orderedRequest_&&!orderedPacketMetadata(data,size,native))return;
            appendRecord(native ? 2u : 1u, data, size);
        } catch (...) {
            abort("failed: capture aborted");
        }
    }

    template<class Vertex, class Prim, class Context>
    void vertex(bool drawing, unsigned count, const Vertex& v, const Prim& prim,
                const Context& ctx) noexcept {
        if (!capturing_) return;
        try {
            if (bytes_.size() > maxBytes - 8u - 64u) {
                abort("limit: capture size exceeded");
                return;
            }
            appendU32(3);
            appendU32(64);
            appendU32(drawing ? 1u : 0u);
            appendU32(count);
            appendU32(static_cast<uint32_t>(prim.type));
            appendU32(static_cast<uint32_t>(ctx.frame.fbp));
            appendU32(static_cast<uint32_t>(ctx.tex0.tbp0));
            appendU32(static_cast<uint32_t>(ctx.xyoffset.ofx));
            appendU32(static_cast<uint32_t>(ctx.xyoffset.ofy));
            appendU32(std::bit_cast<uint32_t>(v.x));
            appendU32(std::bit_cast<uint32_t>(v.y));
            const double z = static_cast<double>(v.z);
            // Packed GS Z can round to 2^32, outside the integer conversion range.
            appendU32(z >= static_cast<double>(std::numeric_limits<uint32_t>::max())
                          ? std::numeric_limits<uint32_t>::max()
                          : z > 0.0 ? static_cast<uint32_t>(z) : 0u);
            appendU32(static_cast<uint32_t>(v.u));
            appendU32(static_cast<uint32_t>(v.v));
            appendU32(static_cast<uint32_t>(ctx.test));
            appendU32(static_cast<uint32_t>(ctx.alpha));
            appendU32(static_cast<uint32_t>(prim.abe));
            appendU32(static_cast<uint32_t>(prim.tme));
        } catch (...) {
            abort("failed: capture aborted");
        }
    }
};

inline GsGeometryCapture gsGeometryCapture;

} // namespace drakengard
