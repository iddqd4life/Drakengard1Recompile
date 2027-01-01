#pragma once

#include "../iop_probe/spu_core_mix.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include "../iop_probe/spu_gaussian.h"

namespace drakengard {
class EzSoundMixer {
public:
    using Stereo = std::array<int16_t, 2>;
    static constexpr size_t VoiceCount = 48;

private:
    struct Voice {
        std::span<const int16_t> samples{};
        size_t position{};
        uint16_t fraction{}, pitch{0x1000};
        int32_t leftGain{}, rightGain{};
        bool playing{};
    };
    std::array<Voice, VoiceCount> voices_{};

    static int32_t interpolate(const Voice& voice) noexcept {
        static const auto gaussian = spuGaussianTable();
        const auto& samples = voice.samples;
        const size_t last = samples.size() - 1;
        const size_t next = voice.position < last ? voice.position + 1 : last;
        const size_t afterNext = last - voice.position >= 2 ? voice.position + 2 : last;
        const std::array<size_t, 4> indices{
            voice.position ? voice.position - 1 : 0,
            voice.position, next, afterNext
        };
        int64_t value{};
        for (size_t tap = 0; tap < indices.size(); ++tap)
            value += (int64_t(gaussian[(voice.fraction & 0xff0) >> 4][tap]) *
                      samples[indices[tap]]) >> 15;
        return SpuCoreMix::clip(value);
    }

public:
    // PCM is borrowed: its storage must remain valid until the voice is stopped
    // or reaches the end. All methods require single-threaded access.
    bool start(size_t index, std::span<const int16_t> samples,
               int32_t leftGain, int32_t rightGain, uint16_t pitch = 0x1000) noexcept {
        if (index >= voices_.size() || samples.empty()) return false;
        voices_[index] = {samples, 0, 0, std::min<uint16_t>(pitch, 0x3fff),
                          std::clamp(leftGain, 0, 32768),
                          std::clamp(rightGain, 0, 32768), true};
        return true;
    }

    void stop(size_t index) noexcept {
        if (index < voices_.size()) voices_[index].playing = false;
    }

    Stereo mixFrame() noexcept {
        int64_t left{}, right{};
        for (auto& voice : voices_) {
            if (!voice.playing) continue;
            const int32_t sample = interpolate(voice);
            left += SpuCoreMix::gain(sample, voice.leftGain);
            right += SpuCoreMix::gain(sample, voice.rightGain);
            const uint32_t position = voice.fraction + voice.pitch;
            voice.position += position >> 12;
            voice.fraction = uint16_t(position & 0xfff);
            if (voice.position >= voice.samples.size()) voice.playing = false;
        }
        return {static_cast<int16_t>(SpuCoreMix::clip(left)),
                static_cast<int16_t>(SpuCoreMix::clip(right))};
    }
};
} // namespace drakengard
