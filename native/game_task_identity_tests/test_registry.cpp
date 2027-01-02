#include "native_game_task_identity.h"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <memory>
#include <new>

using Registry = drakengard::native::NativeGameTaskIdentity<>;

struct AllocationFailure
{
    inline static bool fail = false;
};

template <class T>
struct FailingAllocator
{
    using value_type = T;

    FailingAllocator() noexcept = default;
    template <class U>
    FailingAllocator(const FailingAllocator<U> &) noexcept {}

    [[nodiscard]] T *allocate(std::size_t count)
    {
        if (AllocationFailure::fail)
            throw std::bad_alloc{};
        return std::allocator<T>{}.allocate(count);
    }

    void deallocate(T *memory, std::size_t count) noexcept
    {
        std::allocator<T>{}.deallocate(memory, count);
    }

    template <class U>
    friend bool operator==(const FailingAllocator &, const FailingAllocator<U> &) noexcept
    {
        return true;
    }
};

int main()
{
    Registry registry;
    const auto session1 = registry.beginSession();
    assert(session1);

    // IDs and opaque context storage may be reused, but each successful
    // scheduler start creates a fresh lifetime.
    const auto first = registry.taskStarted(*session1, 7, 0x1000u);
    assert(first);
    assert(!registry.taskStarted(*session1, 7, 0x1000u)); // no duplicate live start
    const auto mainTask = registry.taskStarted(*session1, 1, 0x1010u);
    assert(mainTask); // scheduler's main thread ID is positive one
    assert(!registry.taskStarted(*session1, 0, 0x1000u));
    assert(!registry.taskStarted(*session1, -1, 0x1000u));
    const auto firstCall = registry.beginCall(*first);
    assert(firstCall);
    assert(!registry.beginCall(Registry::Task{})); // fabricated/empty identity
    assert(registry.completeCall(*firstCall));
    assert(!registry.completeCall(*firstCall)); // duplicate completion

    const auto pending = registry.beginCall(*first);
    assert(pending);
    assert(registry.taskBecameDormant(*first));
    assert(!registry.completeCall(*pending)); // dormant invalidates completion
    assert(registry.taskDeleted(*first));

    const auto restarted = registry.taskStarted(*session1, 7, 0x1000u);
    assert(restarted && restarted->lifetime() != first->lifetime());
    assert(!registry.completeCall(*pending)); // same context, stale lifetime
    assert(!registry.taskBecameDormant(*first)); // stale lifecycle event
    assert(!registry.taskDeleted(*first));
    const auto resumedCall = registry.beginCall(*restarted);
    assert(resumedCall && registry.completeCall(*resumedCall));

    // A different task can interleave without sharing sequence or lifetime.
    const auto other = registry.taskStarted(*session1, 8, 0x1000u);
    assert(other && other->lifetime() != restarted->lifetime());
    const auto callA = registry.beginCall(*restarted);
    const auto callB = registry.beginCall(*other);
    assert(callA && callB && callA->sequence() != callB->sequence());
    assert(registry.completeCall(*callB));
    assert(registry.completeCall(*callA));

    const auto staleSessionTask = *restarted;
    const auto staleSessionCall = registry.beginCall(staleSessionTask);
    assert(staleSessionCall);
    const auto session2 = registry.beginSession(); // reset boundary
    assert(session2 && session2->epoch() != session1->epoch());
    assert(!registry.completeCall(*staleSessionCall));
    assert(!registry.taskBecameDormant(*restarted));

    // Restart lifecycle in a new epoch, then explicit teardown invalidates it.
    const auto afterReset = registry.taskStarted(*session2, 7, 0x1000u);
    assert(afterReset);
    const auto teardownCall = registry.beginCall(*afterReset);
    assert(teardownCall);
    assert(registry.endSession(*session2));
    assert(!registry.completeCall(*teardownCall));
    assert(!registry.taskStarted(*session2, 7, 0x1000u));
    assert(registry.activeTaskCount() == 0);

    // Distinct registry instances cannot accept one another's tokens even
    // when all local counters, task IDs and context keys are equal.
    Registry registryA;
    Registry registryB;
    const auto sessionA = registryA.beginSession();
    const auto sessionB = registryB.beginSession();
    assert(sessionA && sessionB && sessionA->epoch() == sessionB->epoch());
    const auto taskA = registryA.taskStarted(*sessionA, 4, 0x6000u);
    const auto taskB = registryB.taskStarted(*sessionB, 4, 0x6000u);
    assert(taskA && taskB && *taskA != *taskB);
    const auto callA2 = registryA.beginCall(*taskA);
    assert(callA2);
    assert(!registryB.beginCall(*taskA));
    assert(!registryB.completeCall(*callA2));
    assert(!registryB.taskBecameDormant(*taskA));

    // Small counter type makes overflow reachable without test-only mutation.
    using TinyRegistry = drakengard::native::NativeGameTaskIdentity<std::uint8_t>;
    TinyRegistry tiny;
    std::optional<TinyRegistry::Session> tinySession;
    for (unsigned i = 0; i < 255; ++i)
        tinySession = tiny.beginSession();
    assert(tinySession && tinySession->epoch() == 255);
    assert(!tiny.beginSession());
    assert(tiny.failedClosed());
    assert(!tiny.taskStarted(*tinySession, 1, 0x2000u));

    TinyRegistry taskOverflow;
    const auto taskSession = taskOverflow.beginSession();
    assert(taskSession);
    for (unsigned id = 1; id <= 255; ++id)
        assert(taskOverflow.taskStarted(*taskSession, static_cast<int>(id), 0x3000u + id));
    assert(!taskOverflow.taskStarted(*taskSession, 256, 0x4000u));
    assert(taskOverflow.failedClosed());

    TinyRegistry callOverflow;
    const auto callSession = callOverflow.beginSession();
    assert(callSession);
    const auto callTask = callOverflow.taskStarted(*callSession, 3, 0x5000u);
    assert(callTask);
    for (unsigned i = 0; i < 255; ++i)
    {
        const auto call = callOverflow.beginCall(*callTask);
        assert(call && callOverflow.completeCall(*call));
    }
    assert(!callOverflow.beginCall(*callTask));
    assert(callOverflow.failedClosed());

    using FailingRegistry =
        drakengard::native::NativeGameTaskIdentity<std::uint64_t, FailingAllocator>;
    AllocationFailure::fail = false;
    FailingRegistry taskAllocationFailure;
    const auto allocationSession = taskAllocationFailure.beginSession();
    assert(allocationSession);
    AllocationFailure::fail = true;
    assert(!taskAllocationFailure.taskStarted(*allocationSession, 9, 0x7000u));
    assert(taskAllocationFailure.failedClosed());
    AllocationFailure::fail = false;

    FailingRegistry callAllocationFailure;
    const auto callAllocationSession = callAllocationFailure.beginSession();
    assert(callAllocationSession);
    const auto allocationTask = callAllocationFailure.taskStarted(*callAllocationSession, 9, 0x7000u);
    assert(allocationTask);
    AllocationFailure::fail = true;
    assert(!callAllocationFailure.beginCall(*allocationTask));
    assert(callAllocationFailure.failedClosed());
    AllocationFailure::fail = false;

    std::cout << "native task identity registry checks passed\n";
    return 0;
}
