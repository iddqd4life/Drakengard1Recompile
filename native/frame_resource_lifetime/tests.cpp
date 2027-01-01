#include "frame_resource_lifetime.h"

#include <array>
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <thread>

using namespace drakengard::frame_resource_lifetime;

namespace {
void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}

void testStaleGenerationsAndWrongOrder() {
    Registry registry;
    require(!registry.acquireProducer(0, 1), "zero resource id rejected");
    require(!registry.acquireProducer(1, 0), "zero generation rejected");
    require(registry.acquireProducer(7, 4), "first producer lease accepted");
    require(!registry.acquireProducer(7, 5), "busy resource cannot be reacquired");
    require(!registry.acquireConsumer(7, 4), "consumer cannot precede producer completion");
    require(!registry.producerCompleted(7, 4, Completion::Signaled),
            "producer cannot complete before submission");
    require(registry.producerSubmitted(7, 4), "producer submission accepted");
    require(registry.producerCompleted(7, 4, Completion::Signaled),
            "known producer completion accepted");
    require(!registry.acquireConsumer(7, 3), "stale consumer generation rejected");
    require(registry.acquireConsumer(7, 4), "matching consumer lease accepted");
    require(!registry.consumerCompleted(7, 4, Completion::Signaled),
            "consumer cannot complete before submission");
    require(registry.consumerSubmitted(7, 4), "consumer submission accepted");
    require(!registry.consumerCompleted(7, 3, Completion::Signaled),
            "stale completion cannot release current resource");
}

void testCancellationAndReuse() {
    Registry registry;
    require(registry.acquireProducer(2, 1), "producer lease acquired");
    require(registry.cancelProducer(2, 1), "unsubmitted producer lease cancelled");
    require(!registry.acquireProducer(2, 1), "cancelled generation cannot be reused");
    require(registry.acquireProducer(2, 2), "newer generation can acquire resource");
    require(registry.producerSubmitted(2, 2), "producer submitted");
    require(registry.producerCompleted(2, 2, Completion::Signaled), "producer complete");
    require(registry.acquireConsumer(2, 2), "consumer acquired ready resource");
    require(registry.cancelConsumer(2, 2), "unsubmitted consumer lease cancelled");
    require(registry.inspect(2).state == State::Ready, "cancel restores ready state");
    require(registry.acquireConsumer(2, 2), "consumer can retry ready generation");
    require(registry.consumerSubmitted(2, 2), "consumer submitted");
    require(registry.consumerCompleted(2, 2, Completion::Signaled), "consumer complete");
    require(registry.inspect(2).state == State::Free, "both completions release resource");
    require(!registry.acquireProducer(2, 2), "completed generation remains stale");
    require(registry.acquireProducer(2, 3), "resource safely reused with newer generation");
}

void testUnknownAndFailedCompletionQuarantine() {
    Registry unknownProducer;
    require(unknownProducer.acquireProducer(3, 1), "unknown producer acquired");
    require(unknownProducer.producerSubmitted(3, 1), "unknown producer submitted");
    require(unknownProducer.producerCompleted(3, 1, Completion::Unknown),
            "unknown producer completion recorded");
    require(unknownProducer.inspect(3).state == State::Quarantined,
            "unknown producer completion quarantines resource");
    require(!unknownProducer.acquireProducer(3, 2), "quarantined producer resource held");
    require(!unknownProducer.acquireConsumer(3, 1), "unknown producer is not consumable");

    Registry failedConsumer;
    require(failedConsumer.acquireProducer(4, 1), "failed consumer producer acquired");
    require(failedConsumer.producerSubmitted(4, 1), "producer submitted");
    require(failedConsumer.producerCompleted(4, 1, Completion::Signaled), "producer completed");
    require(failedConsumer.acquireConsumer(4, 1), "consumer acquired");
    require(failedConsumer.consumerSubmitted(4, 1), "consumer submitted");
    require(failedConsumer.consumerCompleted(4, 1, Completion::Failed),
            "failed consumer completion recorded");
    require(failedConsumer.inspect(4).state == State::Quarantined,
            "failed consumer completion quarantines resource");
    require(!failedConsumer.acquireProducer(4, 2), "failed consumer resource cannot be reused");
}

void testConcurrentOwnershipIsSerializedByRegistry() {
    Registry registry;
    constexpr size_t contenders = 16;
    std::array<std::thread, contenders> workers;
    std::atomic<size_t> ready{};
    std::atomic<bool> start{};
    std::atomic<size_t> acquired{};
    for (auto& worker : workers) {
        worker = std::thread([&] {
            ready.fetch_add(1, std::memory_order_release);
            while (!start.load(std::memory_order_acquire)) std::this_thread::yield();
            if (registry.acquireProducer(99, 1))
                acquired.fetch_add(1, std::memory_order_relaxed);
        });
    }
    while (ready.load(std::memory_order_acquire) != contenders) std::this_thread::yield();
    start.store(true, std::memory_order_release);
    for (auto& worker : workers) worker.join();
    require(acquired.load(std::memory_order_relaxed) == 1,
            "concurrent acquisition must admit exactly one producer");
    require(registry.inspect(99).state == State::ProducerOwned,
            "concurrent acquisition left an invalid state");
    require(registry.cancelProducer(99, 1), "winning producer lease could not be cancelled");
}
} // namespace

int main() {
    testStaleGenerationsAndWrongOrder();
    testCancellationAndReuse();
    testUnknownAndFailedCompletionQuarantine();
    testConcurrentOwnershipIsSerializedByRegistry();
    std::cout << "frame resource lifetime model tests passed\n";
}
