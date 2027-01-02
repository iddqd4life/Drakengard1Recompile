#pragma once

#include <concepts>
#include <atomic>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <type_traits>
#include <unordered_map>

namespace drakengard::native
{

// Host-side identity bookkeeping only. This class does not emulate guest
// instructions, scheduler behavior, or devices. The scheduler integration
// points are reset(), successful startThread(), makeDormant()/deleteThread(),
// and scheduler teardown. The source-overlay integration is opt-in and does
// not attach these identities to a game feature.
template <
    std::unsigned_integral Sequence = std::uint64_t,
    template <class> class Allocator = std::allocator>
class NativeGameTaskIdentity final
{
public:
    using Value = Sequence;

    struct Session
    {
        Session() = default;
        friend bool operator==(const Session &, const Session &) = default;
        explicit operator bool() const noexcept { return registryId_ != 0 && epoch_ != 0; }
        [[nodiscard]] Value epoch() const noexcept { return epoch_; }

    private:
        Session(std::uint64_t registryId, Value epoch) noexcept
            : registryId_(registryId), epoch_(epoch) {}
        std::uint64_t registryId_{};
        Value epoch_{};
        template <std::unsigned_integral, template <class> class>
        friend class NativeGameTaskIdentity;
    };

    struct Task
    {
        Task() = default;
        friend bool operator==(const Task &, const Task &) = default;
        explicit operator bool() const noexcept { return bool(session_) && lifetime_ != 0; }
        [[nodiscard]] Session session() const noexcept { return session_; }
        [[nodiscard]] int taskId() const noexcept { return taskId_; }
        [[nodiscard]] Value lifetime() const noexcept { return lifetime_; }
        [[nodiscard]] std::uintptr_t contextKey() const noexcept { return contextKey_; }

    private:
        Task(Session session, int taskId, Value lifetime, std::uintptr_t contextKey) noexcept
            : session_(session), taskId_(taskId), lifetime_(lifetime), contextKey_(contextKey) {}
        Session session_{};
        int taskId_{};
        Value lifetime_{};
        std::uintptr_t contextKey_{};
        template <std::unsigned_integral, template <class> class>
        friend class NativeGameTaskIdentity;
    };

    struct Call
    {
        Call() = default;
        friend bool operator==(const Call &, const Call &) = default;
        explicit operator bool() const noexcept { return bool(task_) && sequence_ != 0; }
        [[nodiscard]] Task task() const noexcept { return task_; }
        [[nodiscard]] Value sequence() const noexcept { return sequence_; }

    private:
        Call(Task task, Value sequence) noexcept : task_(task), sequence_(sequence) {}
        Task task_{};
        Value sequence_{};
        template <std::unsigned_integral, template <class> class>
        friend class NativeGameTaskIdentity;
    };

    NativeGameTaskIdentity() noexcept : registryId_(allocateRegistryId())
    {
        if (registryId_ == 0)
            failed_ = true;
    }

    NativeGameTaskIdentity(const NativeGameTaskIdentity &) = delete;
    NativeGameTaskIdentity &operator=(const NativeGameTaskIdentity &) = delete;

    // Called at the real scheduler reset boundary. Each reset gets a fresh
    // epoch even when guest task IDs and context storage are reused.
    [[nodiscard]] std::optional<Session> beginSession() noexcept
    {
        std::lock_guard lock(mutex_);
        if (failed_)
            return std::nullopt;
        const auto next = increment(sessionEpoch_);
        if (!next)
        {
            failClosed();
            return std::nullopt;
        }
        sessionEpoch_ = *next;
        activeSession_ = Session{registryId_, sessionEpoch_};
        tasks_.clear();
        calls_.clear();
        return activeSession_;
    }

    // Called only after the actual scheduler accepted a dormant task and
    // initialized its execution context. Restarting a dormant ID always
    // receives a distinct lifetime, even if contextKey is unchanged.
    [[nodiscard]] std::optional<Task> taskStarted(
        Session session, int taskId, std::uintptr_t contextKey) noexcept
    {
        std::lock_guard lock(mutex_);
        // The real scheduler reserves non-positive IDs for the main/dispatcher
        // boundary: main is 1, dispatcher IDs descend from -1. Only real
        // guest tasks (and main) belong in this registry.
        if (!sessionCurrent(session) || taskId <= 0 || contextKey == 0)
            return std::nullopt;

        const auto found = tasks_.find(taskId);
        if (found != tasks_.end() && found->second.running)
            return std::nullopt;

        const auto next = increment(taskLifetime_);
        if (!next)
        {
            failClosed();
            return std::nullopt;
        }
        taskLifetime_ = *next;
        Task task{session, taskId, taskLifetime_, contextKey};
        try
        {
            tasks_.insert_or_assign(taskId, TaskRecord{task, true});
        }
        catch (...)
        {
            failClosed();
            return std::nullopt;
        }
        eraseCallsForTask(taskId);
        return task;
    }

    // A real dormant transition invalidates every outstanding call for that
    // exact current lifetime. The next successful start creates a new token.
    [[nodiscard]] bool taskBecameDormant(const Task &task) noexcept
    {
        std::lock_guard lock(mutex_);
        if (!taskCurrent(task))
            return false;
        const auto found = tasks_.find(task.taskId_);
        found->second.running = false;
        eraseCallsForTask(task.taskId_);
        return true;
    }

    // Mirrors DeleteThread's dormant-only rule. Deleting a live task is
    // rejected and never authorizes or completes a call.
    [[nodiscard]] bool taskDeleted(const Task &task) noexcept
    {
        std::lock_guard lock(mutex_);
        if (!taskMatches(task))
            return false;
        const auto found = tasks_.find(task.taskId_);
        if (found->second.running)
            return false;
        eraseCallsForTask(task.taskId_);
        tasks_.erase(found);
        return true;
    }

    [[nodiscard]] std::optional<Call> beginCall(const Task &task) noexcept
    {
        std::lock_guard lock(mutex_);
        if (!taskCurrent(task))
            return std::nullopt;
        const auto next = increment(callSequence_);
        if (!next)
        {
            failClosed();
            return std::nullopt;
        }
        callSequence_ = *next;
        Call call{task, callSequence_};
        try
        {
            calls_.emplace(call.sequence_, call);
        }
        catch (...)
        {
            failClosed();
            return std::nullopt;
        }
        return call;
    }

    // Completion succeeds once, and only while its exact session and task
    // lifetime are still current. No scalar expected value is a receipt.
    [[nodiscard]] bool completeCall(const Call &call) noexcept
    {
        std::lock_guard lock(mutex_);
        if (!call || !taskCurrent(call.task_))
            return false;
        const auto found = calls_.find(call.sequence_);
        if (found == calls_.end() || found->second != call)
            return false;
        calls_.erase(found);
        return true;
    }

    // Scheduler teardown closes the epoch and invalidates all tasks/calls.
    [[nodiscard]] bool endSession(Session session) noexcept
    {
        std::lock_guard lock(mutex_);
        if (!sessionCurrent(session))
            return false;
        tasks_.clear();
        calls_.clear();
        activeSession_ = {};
        return true;
    }

    // Used by a source hook when the real lifecycle and registry tokens
    // disagree. It cannot authorize recovery or mint a new identity.
    void invalidate() noexcept
    {
        std::lock_guard lock(mutex_);
        failClosed();
    }

    [[nodiscard]] bool failedClosed() const noexcept
    {
        std::lock_guard lock(mutex_);
        return failed_;
    }

    [[nodiscard]] std::size_t activeTaskCount() const noexcept
    {
        std::lock_guard lock(mutex_);
        std::size_t count = 0;
        for (const auto &[id, record] : tasks_)
        {
            (void)id;
            count += record.running ? 1u : 0u;
        }
        return count;
    }

private:
    struct TaskRecord
    {
        Task task{};
        bool running{};
    };

    [[nodiscard]] static std::optional<Value> increment(Value value) noexcept
    {
        if (value == std::numeric_limits<Value>::max())
            return std::nullopt;
        return static_cast<Value>(value + Value{1});
    }

    [[nodiscard]] bool sessionCurrent(Session session) const noexcept
    {
        return !failed_ && session && session.registryId_ == registryId_ &&
               activeSession_ == session;
    }

    [[nodiscard]] bool taskMatches(const Task &task) const noexcept
    {
        if (!task || !sessionCurrent(task.session_))
            return false;
        const auto found = tasks_.find(task.taskId_);
        return found != tasks_.end() && found->second.task == task;
    }

    [[nodiscard]] bool taskCurrent(const Task &task) const noexcept
    {
        if (!taskMatches(task))
            return false;
        return tasks_.find(task.taskId_)->second.running;
    }

    void eraseCallsForTask(int taskId) noexcept
    {
        for (auto it = calls_.begin(); it != calls_.end();)
        {
            if (it->second.task_.taskId_ == taskId)
                it = calls_.erase(it);
            else
                ++it;
        }
    }

    void failClosed() noexcept
    {
        failed_ = true;
        activeSession_ = {};
        tasks_.clear();
        calls_.clear();
    }

    [[nodiscard]] static std::uint64_t allocateRegistryId() noexcept
    {
        static std::atomic<std::uint64_t> next{1u};
        auto candidate = next.load(std::memory_order_relaxed);
        for (;;)
        {
            if (candidate == 0u || candidate == std::numeric_limits<std::uint64_t>::max())
                return 0u;
            if (next.compare_exchange_weak(candidate, candidate + 1u,
                                           std::memory_order_relaxed,
                                           std::memory_order_relaxed))
                return candidate;
        }
    }

    mutable std::mutex mutex_;
    const std::uint64_t registryId_;
    Value sessionEpoch_{};
    Value taskLifetime_{};
    Value callSequence_{};
    Session activeSession_{};
    std::unordered_map<
        int, TaskRecord, std::hash<int>, std::equal_to<int>,
        Allocator<std::pair<const int, TaskRecord>>> tasks_;
    std::unordered_map<
        Value, Call, std::hash<Value>, std::equal_to<Value>,
        Allocator<std::pair<const Value, Call>>> calls_;
    bool failed_{};
};

} // namespace drakengard::native
