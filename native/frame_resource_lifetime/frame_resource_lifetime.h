#pragma once

#include <cstdint>
#include <map>
#include <mutex>

namespace drakengard::frame_resource_lifetime {

using ResourceId = std::uint64_t;
using Generation = std::uint64_t;

// This is an administrative lifetime model only. Completion is an explicit
// caller-supplied fact; this type does not query or wait for a GPU.
enum class State : std::uint8_t {
    Free,
    ProducerOwned,
    ProducerPending,
    Ready,
    ConsumerOwned,
    ConsumerPending,
    Quarantined,
};

enum class Completion : std::uint8_t {
    Signaled,
    Unknown,
    Failed,
};

struct Snapshot {
    State state{State::Free};
    Generation generation{};
    Generation lastGeneration{};
};

// A resource can be reused only after a known producer completion followed by
// a known consumer completion. Unknown or failed completion quarantines it.
// There is deliberately no reset/recovery operation: a caller must provision
// a different resource identity after uncertainty.
class Registry final {
public:
    bool acquireProducer(ResourceId id, Generation generation) {
        const std::lock_guard lock(mutex_);
        if (!id || !generation) return false;
        auto& entry = entries_[id];
        if (entry.state != State::Free || generation <= entry.lastGeneration)
            return false;
        entry.state = State::ProducerOwned;
        entry.generation = generation;
        entry.lastGeneration = generation;
        return true;
    }

    bool producerSubmitted(ResourceId id, Generation generation) {
        const std::lock_guard lock(mutex_);
        return transition(id, generation, State::ProducerOwned, State::ProducerPending);
    }

    bool producerCompleted(ResourceId id, Generation generation, Completion result) {
        const std::lock_guard lock(mutex_);
        if (!matches(id, generation, State::ProducerPending)) return false;
        auto& entry = entries_.find(id)->second;
        if (result == Completion::Signaled) {
            entry.state = State::Ready;
        } else {
            entry.state = State::Quarantined;
        }
        return true;
    }

    bool cancelProducer(ResourceId id, Generation generation) {
        const std::lock_guard lock(mutex_);
        if (!matches(id, generation, State::ProducerOwned)) return false;
        entries_.find(id)->second.state = State::Free;
        return true;
    }

    bool acquireConsumer(ResourceId id, Generation generation) {
        const std::lock_guard lock(mutex_);
        return transition(id, generation, State::Ready, State::ConsumerOwned);
    }

    bool consumerSubmitted(ResourceId id, Generation generation) {
        const std::lock_guard lock(mutex_);
        return transition(id, generation, State::ConsumerOwned, State::ConsumerPending);
    }

    bool consumerCompleted(ResourceId id, Generation generation, Completion result) {
        const std::lock_guard lock(mutex_);
        if (!matches(id, generation, State::ConsumerPending)) return false;
        auto& entry = entries_.find(id)->second;
        entry.state = result == Completion::Signaled ? State::Free : State::Quarantined;
        return true;
    }

    bool cancelConsumer(ResourceId id, Generation generation) {
        const std::lock_guard lock(mutex_);
        if (!matches(id, generation, State::ConsumerOwned)) return false;
        entries_.find(id)->second.state = State::Ready;
        return true;
    }

    Snapshot inspect(ResourceId id) const {
        const std::lock_guard lock(mutex_);
        const auto it = entries_.find(id);
        if (it == entries_.end()) return {};
        return {it->second.state, it->second.generation, it->second.lastGeneration};
    }

private:
    struct Entry {
        State state{State::Free};
        Generation generation{};
        Generation lastGeneration{};
    };

    bool matches(ResourceId id, Generation generation, State expected) const {
        const auto it = entries_.find(id);
        return id && generation && it != entries_.end() &&
               it->second.generation == generation && it->second.state == expected;
    }

    bool transition(ResourceId id, Generation generation, State from, State to) {
        if (!matches(id, generation, from)) return false;
        entries_.find(id)->second.state = to;
        return true;
    }

    mutable std::mutex mutex_;
    std::map<ResourceId, Entry> entries_;
};

} // namespace drakengard::frame_resource_lifetime
