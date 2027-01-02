# Keep the pinned checkout unchanged. Only the EE executor advances strict
# devices and delivers real completion events, including during guest spin loops.
if(NOT DRAKENGARD_PS2RECOMP_ROOT)
    set(DRAKENGARD_PS2RECOMP_ROOT "${CMAKE_SOURCE_DIR}")
endif()
file(READ "${DRAKENGARD_PS2RECOMP_ROOT}/ps2xRuntime/src/lib/Kernel/EeScheduler.cpp" scheduler_source)
file(READ "${DRAKENGARD_PS2RECOMP_ROOT}/ps2xRuntime/include/runtime/ee_scheduler.h" scheduler_header)
option(DRAKENGARD_NATIVE_GAME_TASK_IDENTITY "Enable executor-owned native game-task identity hooks" OFF)
macro(replace_scheduler anchor replacement)
    string(REPLACE "${anchor}" "${replacement}" scheduler_next "${scheduler_source}")
    if(scheduler_next STREQUAL scheduler_source)
        message(FATAL_ERROR "Pinned EE scheduler contract changed: ${anchor}")
    endif()
    set(scheduler_source "${scheduler_next}")
endmacro()
macro(replace_scheduler_header anchor replacement)
    string(REPLACE "${anchor}" "${replacement}" scheduler_header_next "${scheduler_header}")
    if(scheduler_header_next STREQUAL scheduler_header)
        message(FATAL_ERROR "Pinned EE scheduler header contract changed: ${anchor}")
    endif()
    set(scheduler_header "${scheduler_header_next}")
endmacro()
macro(replace_scheduler_once anchor replacement)
    string(FIND "${scheduler_source}" "${anchor}" native_identity_anchor_at)
    if(native_identity_anchor_at EQUAL -1)
        message(FATAL_ERROR "Native game-task identity source anchor missing: ${anchor}")
    endif()
    string(LENGTH "${anchor}" native_identity_anchor_length)
    math(EXPR native_identity_tail_at "${native_identity_anchor_at} + ${native_identity_anchor_length}")
    string(LENGTH "${scheduler_source}" native_identity_source_length)
    math(EXPR native_identity_tail_length "${native_identity_source_length} - ${native_identity_tail_at}")
    string(SUBSTRING "${scheduler_source}" ${native_identity_tail_at} ${native_identity_tail_length} native_identity_source_tail)
    string(FIND "${native_identity_source_tail}" "${anchor}" native_identity_duplicate_at)
    if(NOT native_identity_duplicate_at EQUAL -1)
        message(FATAL_ERROR "Native game-task identity source anchor is not unique: ${anchor}")
    endif()
    replace_scheduler("${anchor}" "${replacement}")
endmacro()
macro(replace_scheduler_header_once anchor replacement)
    string(FIND "${scheduler_header}" "${anchor}" native_identity_header_anchor_at)
    if(native_identity_header_anchor_at EQUAL -1)
        message(FATAL_ERROR "Native game-task identity header anchor missing: ${anchor}")
    endif()
    string(LENGTH "${anchor}" native_identity_header_anchor_length)
    math(EXPR native_identity_header_tail_at "${native_identity_header_anchor_at} + ${native_identity_header_anchor_length}")
    string(LENGTH "${scheduler_header}" native_identity_header_length)
    math(EXPR native_identity_header_tail_length "${native_identity_header_length} - ${native_identity_header_tail_at}")
    string(SUBSTRING "${scheduler_header}" ${native_identity_header_tail_at} ${native_identity_header_tail_length} native_identity_header_tail)
    string(FIND "${native_identity_header_tail}" "${anchor}" native_identity_header_duplicate_at)
    if(NOT native_identity_header_duplicate_at EQUAL -1)
        message(FATAL_ERROR "Native game-task identity header anchor is not unique: ${anchor}")
    endif()
    replace_scheduler_header("${anchor}" "${replacement}")
endmacro()
if(DRAKENGARD_SCHEDULER_TEST_ACCESS)
    replace_scheduler_header("class EeScheduler\n{"
        "class EeScheduler\n{\n    friend struct SchedulerTestAccess;")
endif()
replace_scheduler_header("    [[nodiscard]] uint64_t currentVSyncTick() const noexcept;"
    "    [[nodiscard]] uint64_t currentVSyncTick() const noexcept;\n    [[nodiscard]] uint64_t currentCycle() const noexcept { return m_eeCycle; }\n    void setRawGsVideoMode(int32_t mode) { if (m_executorThread != std::thread::id{}) assertExecutor(); m_rawGsVideoMode = mode; }\n    [[nodiscard]] int32_t rawGsVideoMode() const noexcept { return m_rawGsVideoMode; }")
replace_scheduler_header("    uint64_t m_vsyncTick = 0;"
    "    uint64_t m_vsyncTick = 0;\n    int32_t m_rawGsVideoMode = -1;")
replace_scheduler("    m_vsyncTick = 0;"
    "    m_vsyncTick = 0;\n    m_rawGsVideoMode = -1;\n    m_lastCatchUpTick = ~0ull;\n    m_hostCatchUpPoll = 0u;\n    m_vblankHeldSince = {};\n    m_vblankHeldCycle = 0u;\n    m_palProfileFields = 0u;\n    m_palRebaseCount = m_palDiscardedLagNs = m_palRetainedLagNs = m_palMaxRetainedLagNs = 0u;\n    m_palWaitCount = m_palWaitNs = m_palWakeLateNs = 0u;\n    m_palProfileWindowStart = {};")
replace_scheduler_header("    uint32_t setGsVSyncCallback(uint32_t callback, uint32_t gp, uint32_t sp);"
    "    uint32_t setGsVSyncCallback(uint32_t callback, uint32_t gp, uint32_t sp);\n    // Guest code slower than real time fast-forwards to the next event once its host deadline has passed, so busy-wait loops do not stretch VBlank and timer events. OncePerField skips to at most one event per field; Off lets emulated time slow down instead. DRAKENGARD_EE_CATCHUP=0|field|1 (PS2X_EE_CATCHUP alias) overrides the mode.\n    enum class WallClockCatchUp : uint8_t\n    {\n        Off,\n        OncePerField,\n        Full,\n    };\n    void setWallClockCatchUp(bool enabled) noexcept { m_wallClockCatchUp = enabled ? WallClockCatchUp::Full : WallClockCatchUp::Off; }\n    void setWallClockCatchUp(WallClockCatchUp mode) noexcept { m_wallClockCatchUp = mode; }\n    [[nodiscard]] WallClockCatchUp wallClockCatchUp() const noexcept;\n    [[nodiscard]] uint64_t catchUpCycles() const noexcept { return m_catchUpCycles.load(std::memory_order_relaxed); }\n    // A game that waits for its vblank by spinning on a counter instead of blocking (sceGsSyncV, WaitVSync): thread threadId is in that wait loop while its pc is in [begin, end). Its frame counts as complete there; with holdVBlank, a due VBlankStart also waits (up to the hold limit) while the thread runs outside the loop. end == 0 turns it off.\n    void setGuestFrameWait(int threadId, uint32_t begin, uint32_t end, bool holdVBlank) noexcept\n    {\n        // Publish end last so the executor reads a complete configuration; the fields are atomics because a game override may call this from another host thread.\n        m_frameWaitThread.store(threadId, std::memory_order_relaxed);\n        m_frameWaitPcBegin.store(begin, std::memory_order_relaxed);\n        m_frameWaitHoldsVBlank.store(holdVBlank, std::memory_order_relaxed);\n        m_frameWaitPcEnd.store(end, std::memory_order_release);\n    }\n    [[nodiscard]] uint64_t vblanksHeld() const noexcept { return m_vblanksHeld.load(std::memory_order_relaxed); }")
replace_scheduler_header("    void updateNextDeadline();"
    "    void updateNextDeadline();\n    // The setGuestFrameWait thread, when it is running or ready: whether it sits in its wait loop.\n    [[nodiscard]] std::optional<bool> guestFrameWaiting();")
replace_scheduler_header("    std::atomic<uint64_t> m_nextDeadlineCycle{0};"
    "    std::atomic<uint64_t> m_nextDeadlineCycle{0};\n    // Host deadline of the event at m_nextDeadlineCycle; lets slow guest code catch up to wall-clock time.\n    std::atomic<std::chrono::steady_clock::rep> m_nextDeadlineHostTicks{0};\n    uint32_t m_hostCatchUpPoll = 0;\n    // Default Full matches upstream and Drakengard's PAL frame-wait needs; the PAL VBlank rebase below stays in place for late fields.\n    WallClockCatchUp m_wallClockCatchUp = WallClockCatchUp::Full;\n    std::optional<WallClockCatchUp> m_envWallClockCatchUp;\n    uint64_t m_lastCatchUpTick = ~0ull;\n    std::atomic<uint64_t> m_catchUpCycles{0};\n    bool m_palTimingProfile = false, m_palRebaseCredit = false;\n    uint32_t m_palProfileFields = 0;\n    uint64_t m_palRebaseCount = 0, m_palDiscardedLagNs = 0, m_palRetainedLagNs = 0, m_palMaxRetainedLagNs = 0;\n    uint64_t m_palWaitCount = 0, m_palWaitNs = 0, m_palWakeLateNs = 0;\n    std::chrono::steady_clock::time_point m_palProfileWindowStart{};\n    // Guest-frame-wait hold state.\n    std::chrono::microseconds m_vblankHoldLimit{6000};\n    std::chrono::steady_clock::time_point m_vblankHeldSince{};\n    uint64_t m_vblankHeldCycle = 0;\n    std::atomic<uint64_t> m_vblanksHeld{0};\n    std::atomic<int> m_frameWaitThread{0};\n    std::atomic<uint32_t> m_frameWaitPcBegin{0};\n    std::atomic<uint32_t> m_frameWaitPcEnd{0};\n    std::atomic<bool> m_frameWaitHoldsVBlank{false};")
replace_scheduler("#include <algorithm>"
    "#include <algorithm>\n#include <cstdio>\n#include <cstdlib>")
replace_scheduler("EeScheduler::EeScheduler(PS2Runtime &runtime)\n    : m_runtime(runtime)\n{\n}"
    "EeScheduler::EeScheduler(PS2Runtime &runtime)\n    : m_runtime(runtime)\n{\n    // DRAKENGARD_EE_CATCHUP=0|field|1 (PS2X_EE_CATCHUP accepted as the upstream alias).\n    const auto parseCatchUp = [](const char *value) noexcept\n    {\n        if (std::strcmp(value, \"0\") == 0)\n            return WallClockCatchUp::Off;\n        if (std::strcmp(value, \"field\") == 0)\n            return WallClockCatchUp::OncePerField;\n        return WallClockCatchUp::Full;\n    };\n    if (const char *value = std::getenv(\"DRAKENGARD_EE_CATCHUP\"); value && *value)\n        m_envWallClockCatchUp = parseCatchUp(value);\n    else if (const char *alias = std::getenv(\"PS2X_EE_CATCHUP\"); alias && *alias)\n        m_envWallClockCatchUp = parseCatchUp(alias);\n}")
replace_scheduler("    if (const char *value = std::getenv(\"DRAKENGARD_EE_CATCHUP\"); value && *value)"
    "    m_palTimingProfile = std::getenv(\"DRAKENGARD_PROFILE\") && std::strcmp(std::getenv(\"DRAKENGARD_PROFILE\"), \"1\") == 0;\n    const char *palCredit = std::getenv(\"DRAKENGARD_PAL_REBASE_CREDIT\");\n    m_palRebaseCredit = palCredit && std::strcmp(palCredit, \"1\") == 0;\n    if (const char *value = std::getenv(\"DRAKENGARD_EE_CATCHUP\"); value && *value)")
replace_scheduler("    if (m_eeCycle < m_sliceEndCycle)\n    {\n        return false;\n    }"
    "    // Guest code that runs slower than real time (busy-wait loops) would otherwise stretch\n    // VBlank and timer events; once the host deadline has passed, fast-forward to the event.\n    const WallClockCatchUp catchUp = wallClockCatchUp();\n    if (catchUp != WallClockCatchUp::Off && nextEventCycle != 0u && (++m_hostCatchUpPoll & 0xFFu) == 0u &&\n        !(catchUp == WallClockCatchUp::OncePerField && m_lastCatchUpTick == m_vsyncTick))\n    {\n        const auto hostDeadline = std::chrono::steady_clock::time_point(\n            std::chrono::steady_clock::duration(m_nextDeadlineHostTicks.load(std::memory_order_acquire)));\n        if (std::chrono::steady_clock::now() >= hostDeadline)\n        {\n            m_lastCatchUpTick = m_vsyncTick;\n            const auto skipped = static_cast<uint32_t>(std::min<uint64_t>(\n                nextEventCycle - m_eeCycle, std::numeric_limits<uint32_t>::max()));\n            m_catchUpCycles.fetch_add(skipped, std::memory_order_relaxed);\n            accountCycles(skipped);\n            m_checkpointPending.store(true, std::memory_order_release);\n            return true;\n        }\n    }\n\n    if (m_eeCycle < m_sliceEndCycle)\n    {\n        return false;\n    }")
replace_scheduler("void EeScheduler::accountCycles(uint32_t cycles) noexcept"
    "EeScheduler::WallClockCatchUp EeScheduler::wallClockCatchUp() const noexcept\n{\n    return m_envWallClockCatchUp.value_or(m_wallClockCatchUp);\n}\n\nvoid EeScheduler::accountCycles(uint32_t cycles) noexcept")
replace_scheduler("void EeScheduler::bindMainContextForSyscall(R5900Context &ctx, uint8_t *rdram)\n{"
    "std::optional<bool> EeScheduler::guestFrameWaiting()\n{\n    const uint32_t end = m_frameWaitPcEnd.load(std::memory_order_acquire);\n    if (end == 0u)\n        return std::nullopt;\n    const int threadId = m_frameWaitThread.load(std::memory_order_relaxed);\n    const uint32_t begin = m_frameWaitPcBegin.load(std::memory_order_relaxed);\n    const auto it = m_threads.find(threadId);\n    if (it == m_threads.end())\n        return std::nullopt;\n    const GuestThread &thread = it->second;\n    // Blocked on something else (a semaphore, a sleep): neither drawing nor waiting for its vblank.\n    if (thread.status != EeThreadStatus::Running && thread.status != EeThreadStatus::Ready)\n        return std::nullopt;\n    const uint32_t pc = thread.activeContext().pc;\n    return pc >= begin && pc < end;\n}\n\nvoid EeScheduler::bindMainContextForSyscall(R5900Context &ctx, uint8_t *rdram)\n{")
replace_scheduler("    m_nextDeadlineCycle.store(it->deadlineCycle, std::memory_order_release);\n}"
    "    m_nextDeadlineCycle.store(it->deadlineCycle, std::memory_order_release);\n    m_nextDeadlineHostTicks.store(it->hostDeadline.time_since_epoch().count(), std::memory_order_release);\n}")
replace_scheduler_header("    [[nodiscard]] bool hasInvocation(GuestInvocationKind kind, uint64_t tag) const;"
    [=[    [[nodiscard]] bool hasInvocation(GuestInvocationKind kind, uint64_t tag) const;
    // Stable metadata on actual dispatcher-created DMAC invocations, including
    // when the guest handler has advanced PC or reused the cause argument.
    static constexpr uint64_t nativeDmacInvocationTag = 0x444d414300000000ull;
    struct NativeGraphicsDmacCallbacks {uint32_t enabled{},registered{},foreign{},pending{},active{};bool executor{};std::array<uint32_t,2> id{},handler{},argument{},gp{},count{};};
    static uint32_t nativeGraphicsDmacInvocationMask(const GuestInvocation& invocation) noexcept {
        if(invocation.kind!=GuestInvocationKind::Interrupt || (invocation.tag&0xffffffff00000000ull)!=nativeDmacInvocationTag)return 0u;
        const uint32_t cause=uint32_t(invocation.tag);return (cause==1u||cause==2u)?1u<<cause:0u;
    }
    static NativeGraphicsDmacCallbacks nativeGraphicsDmacCallbacksSnapshot(bool executor,uint32_t enabledMask,uint32_t gp,const std::array<uint32_t,2>& expectedIds,const std::unordered_map<int,EeIrqHandler>& handlers,const std::deque<GuestInvocation>& pending,const std::unordered_map<int,GuestThread>& threads,uint32_t expectedArgument=1u) noexcept {
        NativeGraphicsDmacCallbacks result{};result.executor=executor;if(!result.executor)return result;
        result.enabled=enabledMask&6u;uint32_t counts[2]{};
        for(const auto& item:handlers){const auto& h=item.second;if(!h.enabled||(h.cause!=1u&&h.cause!=2u))continue;
            const auto i=h.cause-1u;const uint32_t id=uint32_t(h.id);++result.count[i];
            // Source 127550 stores AddDmacHandler result IDs at object+164/160.
            // After PAL field re-registration a3=1 in actual source; the old
            // boot a3=0xa is not this field owner. 27F538 itself drops a1.
            if(result.count[i]==1u||id==expectedIds[i]){result.id[i]=id;result.handler[i]=h.handler;result.argument[i]=h.argument;result.gp[i]=h.gp;}
            if(expectedIds[0]&&expectedIds[1]&&expectedIds[0]!=expectedIds[1]&&h.id>0&&item.first==h.id&&id==expectedIds[i]&&h.handler==0x27f538u&&h.argument==expectedArgument&&h.gp==gp)++counts[i];else result.foreign|=1u<<h.cause;
        }
        for(uint32_t i=0;i<2;++i){if(counts[i]==1u)result.registered|=1u<<(i+1u);else if(counts[i]>1u)result.foreign|=1u<<(i+1u);}
        for(const auto& invocation:pending)result.pending|=nativeGraphicsDmacInvocationMask(invocation);
        for(const auto& item:threads)for(const auto& invocation:item.second.invocations)result.active|=nativeGraphicsDmacInvocationMask(invocation);
        return result;
    }
    NativeGraphicsDmacCallbacks nativeGraphicsDmacCallbacks(uint32_t gp,const std::array<uint32_t,2>& expectedIds) const noexcept {if(m_executorThread!=std::this_thread::get_id())return {};return nativeGraphicsDmacCallbacksSnapshot(true,m_enabledDmacMask,gp,expectedIds,m_dmacHandlers,m_pendingInvocations,m_threads);}
    NativeGraphicsDmacCallbacks nativeBootGraphicsDmacCallbacks(uint32_t gp,const std::array<uint32_t,2>& expectedIds) const noexcept {if(m_executorThread!=std::this_thread::get_id())return {};return nativeGraphicsDmacCallbacksSnapshot(true,m_enabledDmacMask,gp,expectedIds,m_dmacHandlers,m_pendingInvocations,m_threads,0xau);}
    using NativeDisplayEnvPoll=void(*)(void*,uint64_t);
    void setNativeDisplayEnvPoll(void* owner,NativeDisplayEnvPoll poll) {assertExecutor();m_nativeDisplayEnvOwner=owner;m_nativeDisplayEnvPoll=poll;}]=])
replace_scheduler("        invocation.kind = GuestInvocationKind::Interrupt;\n        invocation.context.pc = handler.handler;"
    "        invocation.kind = GuestInvocationKind::Interrupt;\n        if(dmac&&(cause==1u||cause==2u))invocation.tag=nativeDmacInvocationTag|uint64_t(cause);\n        else if(!dmac&&!cause&&drakengard::nativeBootFullWitnessEnabled())invocation.tag=drakengard::NativeBootGsIrqTag;\n        invocation.context.pc = handler.handler;")
# Native host graphics event is not ExternalWake, IRQ, timer or guest wait completion.
replace_scheduler_header("    ExternalWake,\n    Alarm," "    ExternalWake,\n    Alarm,\n    NativeDisplayEnvReady,")
replace_scheduler_header("    uint64_t m_vsyncTick = 0;" "    uint64_t m_vsyncTick = 0;\n    void* m_nativeDisplayEnvOwner{};\n    NativeDisplayEnvPoll m_nativeDisplayEnvPoll{};")
replace_scheduler("    case EeEventType::ExternalWake:\n        completeExternalWait(event.id, event.value, KE_OK);" "    case EeEventType::NativeDisplayEnvReady:\n        if(m_nativeDisplayEnvPoll) m_nativeDisplayEnvPoll(m_nativeDisplayEnvOwner,event.value);\n        break;\n    case EeEventType::ExternalWake:\n        completeExternalWait(event.id, event.value, KE_OK);")
if(DRAKENGARD_NATIVE_GAME_TASK_IDENTITY)
    replace_scheduler_header_once("#include \"ps2_runtime.h\"\n"
        "#include \"ps2_runtime.h\"\n#include \"native_game_task_identity.h\"\n")
    replace_scheduler_header_once("struct GuestThread\n{\n"
        "struct GuestThread\n{\n    drakengard::native::NativeGameTaskIdentity<>::Task nativeTaskIdentity{};\n")
    replace_scheduler_header_once("    std::unordered_map<int, GuestThread> m_threads;\n"
        "    drakengard::native::NativeGameTaskIdentity<> m_nativeTaskIdentity;\n    drakengard::native::NativeGameTaskIdentity<>::Session m_nativeTaskSession{};\n    std::unordered_map<int, GuestThread> m_threads;\n")
endif()
set(scheduler_header_file "${CMAKE_BINARY_DIR}/private_headers/runtime/ee_scheduler.h")
get_filename_component(scheduler_header_dir "${scheduler_header_file}" DIRECTORY)
file(MAKE_DIRECTORY "${scheduler_header_dir}")
file(CONFIGURE OUTPUT "${scheduler_header_file}" CONTENT "${scheduler_header}" @ONLY)
target_include_directories(ps2_runtime BEFORE PUBLIC "${CMAKE_BINARY_DIR}/private_headers")
set(scheduler_wait "                waitForEvent();\n                continue;")
replace_scheduler("${scheduler_wait}"
    "                if (drakengard::advanceFirmwareIopWhileEeIdle()) {\n                    for (uint32_t cause : m_runtime.memory().consumeCompletedDmacCauses()) dispatchIrq(true, cause);\n                    if (!m_pendingInvocations.empty()) continue;\n                }\n${scheduler_wait}")
set(scheduler_run_entry "    m_running.store(true, std::memory_order_release);")
replace_scheduler("${scheduler_run_entry}" "${scheduler_run_entry}\n    EeDeviceSafePoint devices;")
# Actual executor-owned registration and queued/live IRQ census. The callback
# uses scheduler private data without changing the generated scheduler header.
set(boot_gs_probe [=[    struct BootGsProbeScope {~BootGsProbeScope(){if(drakengard::nativeBootFullWitnessEnabled())drakengard::nativeBootGsWitnessBinding()={};}} bootGsProbeScope;
    if(drakengard::nativeBootFullWitnessEnabled()){
        auto& b=drakengard::nativeBootGsWitnessBinding();b={};b.owner=this;
        b.probe=[](void* owner,uint32_t gp,uint32_t expectedId)noexcept->drakengard::NativeBootGsWitness{
            auto& s=*static_cast<EeScheduler*>(owner);drakengard::NativeBootGsWitness q{};q.executor=s.m_executorThread==std::this_thread::get_id();if(!q.executor)return q;
            q.enabled=s.m_enabledIntcMask&1u;
            for(const auto& item:s.m_intcHandlers){const auto& h=item.second;if(!h.enabled||h.cause)continue;++q.count;const auto id=uint32_t(h.id);if(q.count==1u||id==expectedId){q.id=id;q.handler=h.handler;q.argument=h.argument;q.gp=h.gp;}
                if(expectedId&&h.id>0&&id==expectedId&&item.first==h.id&&h.handler==0x27f590u&&h.argument==0xau&&h.gp==gp)++q.registered;else ++q.foreign;}
            auto gs=[](const GuestInvocation& i){return i.kind==GuestInvocationKind::Interrupt&&i.tag==drakengard::NativeBootGsIrqTag;};
            for(const auto& i:s.m_pendingInvocations)q.pending+=unsigned(gs(i));
            for(const auto& item:s.m_threads)for(const auto& i:item.second.invocations)q.active+=unsigned(gs(i));
            return q;
        };
    }]=])
replace_scheduler("    EeDeviceSafePoint devices;" "    EeDeviceSafePoint devices;\n${boot_gs_probe}")
replace_scheduler("        processPendingEvents();"
    "        devices.advance(*this,m_runtime,m_eeCycle,(m_enabledIntcMask & 1u)!=0,thread(kMainThreadId) ? &thread(kMainThreadId)->context : nullptr);\n        processPendingEvents();\n        if(m_nativeDisplayEnvPoll)m_nativeDisplayEnvPoll(m_nativeDisplayEnvOwner,0);")
replace_scheduler("            function(m_rdram, &context, &m_runtime);"
    "            const uint32_t entryPc = context.pc;\n            const uint32_t entryRa = getRegU32(&context, 31);\n            const uint32_t entrySp = getRegU32(&context, 29);\n            function(m_rdram, &context, &m_runtime);\n            drakengard::diagnoseEeTransfer(\"scheduler\", entryPc, entryPc, entryRa, entrySp, m_rdram, context);")
replace_scheduler("    handlers.emplace(id,"
    "    logEeIrqRegistration(dmac,cause,handler,argument,gp);\n    handlers.emplace(id,")
replace_scheduler("    case EeEventType::VBlankStart:\n        ++m_vsyncTick;"
    "    case EeEventType::VBlankStart:\n        drakengard::firmwareIopVideoEvent(true);\n        ++m_vsyncTick;")
replace_scheduler("        m_runtime.memory().gs().vsyncTick.store(m_vsyncTick, std::memory_order_release);"
    "        drakengard::captureGsVBlank(m_runtime.gs(), m_vsyncTick);\n        m_runtime.memory().gs().vsyncTick.store(m_vsyncTick, std::memory_order_release);")
replace_scheduler("    case EeEventType::VBlankEnd:\n        dispatchIrq(false, 3u);"
    "    case EeEventType::VBlankEnd:\n        drakengard::firmwareIopVideoEvent(false);\n        dispatchIrq(false, 3u);")
replace_scheduler("        std::sort(due.begin(), due.end(),"
    "        if (due.size() > 1u) std::sort(due.begin(), due.end(),")
replace_scheduler("    std::sort(matching.begin(), matching.end(),"
    "    logEeIrqDelivery(dmac,cause,matching.size());\n    std::sort(matching.begin(), matching.end(),")
replace_scheduler("                m_eventCv.wait_until(lock, pacingDeadline, [this]()\n                                     { return !m_events.empty() ||\n                                              m_stopRequested.load(std::memory_order_acquire); });"
    "                if (m_palTimingProfile && m_rawGsVideoMode == 3)\n                {\n                    const auto waitStarted = std::chrono::steady_clock::now();\n                    m_eventCv.wait_until(lock, pacingDeadline, [this]()\n                                         { return !m_events.empty() ||\n                                                  m_stopRequested.load(std::memory_order_acquire); });\n                    const auto waitFinished = std::chrono::steady_clock::now();\n                    ++m_palWaitCount;\n                    m_palWaitNs += static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(waitFinished - waitStarted).count());\n                    if (waitFinished > pacingDeadline)\n                        m_palWakeLateNs += static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(waitFinished - pacingDeadline).count());\n                }\n                else\n                {\n                    m_eventCv.wait_until(lock, pacingDeadline, [this]()\n                                         { return !m_events.empty() ||\n                                                  m_stopRequested.load(std::memory_order_acquire); });\n                }")
replace_scheduler("void EeScheduler::dispatchIrq(bool dmac, uint32_t cause)\n{\n    assertExecutor();"
    "void EeScheduler::dispatchIrq(bool dmac, uint32_t cause)\n{\n    assertExecutor();\n    if (!dmac) drakengard::latchEeIntcCause(cause);")
replace_scheduler("    const uint32_t mask = dmac ? m_enabledDmacMask : m_enabledIntcMask;"
    "    const uint32_t mask = dmac ? m_enabledDmacMask : m_enabledIntcMask;\n    if (!dmac && cause == 2u) drakengard::cinematicVsyncIrq(mask,0,false);")
replace_scheduler("    logEeIrqDelivery(dmac,cause,matching.size());"
    "    if (!dmac && cause == 2u) drakengard::cinematicVsyncIrq(mask,static_cast<unsigned>(matching.size()),true);\n    logEeIrqDelivery(dmac,cause,matching.size());")
replace_scheduler("    std::memcpy(m_rdram + physical, &value, sizeof(value));"
    "    auto* writer = currentThread();\n    drakengard::traceEeWatchedWrite(m_rdram, physical, sizeof(value), value, 0u, \"SCHEDULER32\", writer ? &writer->activeContext() : nullptr);\n    std::memcpy(m_rdram + physical, &value, sizeof(value));")
replace_scheduler("    constexpr auto kVBlankPeriod = std::chrono::microseconds(16667);"
    "    constexpr auto kVBlankPeriod = std::chrono::microseconds(16667);\n    // Nominal interlaced PAL is 50 fields/s; non-interlaced PAL's ~49.76 Hz is not modeled.\n    constexpr auto kPalVBlankPeriod = std::chrono::microseconds(20000);")
replace_scheduler("    constexpr uint64_t kVBlankPeriodCycles = microsecondsToEeCycles(16667u);"
    "    constexpr uint64_t kVBlankPeriodCycles = microsecondsToEeCycles(16667u);\n    constexpr uint64_t kPalVBlankPeriodCycles = 5898240u;")
replace_scheduler("                scheduleEvent(scheduled.deadlineCycle + kVBlankDurationCycles,\n                              scheduled.hostDeadline + kVBlankDuration,\n                              EeEvent{EeEventType::VBlankEnd, 0, m_vsyncTick + 1u});\n                scheduleEvent(scheduled.deadlineCycle + kVBlankPeriodCycles,\n                              scheduled.hostDeadline + kVBlankPeriod,"
    "                uint64_t deadlineCycle = scheduled.deadlineCycle;\n                auto anchor = scheduled.hostDeadline;\n                const bool held = m_vblankHeldSince != std::chrono::steady_clock::time_point{};\n                if (m_frameWaitHoldsVBlank.load(std::memory_order_acquire) && guestFrameWaiting() == false)\n                {\n                    // Held (setGuestFrameWait holdVBlank): again in a moment, unless it has waited its limit.\n                    constexpr auto kHoldStep = std::chrono::microseconds(250);\n                    const auto now = std::chrono::steady_clock::now();\n                    if (!held)\n                    {\n                        m_vblankHeldSince = scheduled.hostDeadline;\n                        m_vblankHeldCycle = scheduled.deadlineCycle;\n                    }\n                    if (now - m_vblankHeldSince < m_vblankHoldLimit)\n                    {\n                        scheduleEvent(std::max(scheduled.deadlineCycle, m_eeCycle) + microsecondsToEeCycles(250u),\n                                      now + kHoldStep, scheduled.event);\n                        continue;\n                    }\n                    // The frame overran even the limit: it gets its second field as without the hold, the\n                    // fields keep their times.\n                    deadlineCycle = m_vblankHeldCycle;\n                    anchor = m_vblankHeldSince;\n                }\n                else if (held)\n                {\n                    // Released in time: the next field counts from now.\n                    m_vblanksHeld.fetch_add(1u, std::memory_order_relaxed);\n                }\n                m_vblankHeldSince = {};\n                const bool pal50 = m_rawGsVideoMode == 3;\n                const uint64_t periodCycles = pal50 ? kPalVBlankPeriodCycles : kVBlankPeriodCycles;\n                const auto hostPeriod = pal50 ? kPalVBlankPeriod : kVBlankPeriod;\n                const auto hostNow = std::chrono::steady_clock::now();\n                const auto lag = hostNow - anchor;\n                const bool rebased = lag >= hostPeriod;\n                const auto retainedLag = m_palRebaseCredit && pal50 && rebased && lag <= std::chrono::milliseconds(100)\n                    ? std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::milliseconds(10))\n                    : std::chrono::steady_clock::duration::zero();\n                const auto hostEpoch = rebased ? hostNow : anchor;\n                if (m_palTimingProfile && pal50 && rebased)\n                {\n                    const auto lagNs = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(lag).count());\n                    const auto retainedNs = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(retainedLag).count());\n                    ++m_palRebaseCount;\n                    m_palRetainedLagNs += retainedNs;\n                    m_palDiscardedLagNs += lagNs - retainedNs;\n                    m_palMaxRetainedLagNs = std::max(m_palMaxRetainedLagNs, retainedNs);\n                }\n                const uint64_t nextCycle = deadlineCycle + periodCycles;\n                scheduleEvent(deadlineCycle + kVBlankDurationCycles,\n                              hostEpoch + kVBlankDuration,\n                              EeEvent{EeEventType::VBlankEnd, 0, m_vsyncTick + 1u});\n                const auto nextHostDeadline = hostEpoch + hostPeriod - retainedLag;\n                scheduleEvent(nextCycle, nextHostDeadline,")
replace_scheduler("            processEvent(scheduled.event);"
    "            const bool palProfileField = m_palTimingProfile && scheduled.event.type == EeEventType::VBlankStart && m_rawGsVideoMode == 3;\n            processEvent(scheduled.event);\n            if (palProfileField)\n            {\n                const auto now = std::chrono::steady_clock::now();\n                if (m_palProfileWindowStart == std::chrono::steady_clock::time_point{})\n                {\n                    m_palProfileWindowStart = now;\n                    m_palProfileFields = 0u;\n                    m_palRebaseCount = m_palDiscardedLagNs = m_palRetainedLagNs = m_palMaxRetainedLagNs = 0u;\n                    m_palWaitCount = m_palWaitNs = m_palWakeLateNs = 0u;\n                }\n                else if (++m_palProfileFields == 50u)\n                {\n                    const double elapsedMs = std::chrono::duration<double, std::milli>(now - m_palProfileWindowStart).count();\n                    std::fprintf(stderr, \"[ee-pal-profile] vsync=%llu fields=50 elapsed_ms=%.3f rebases=%llu discarded_lag_ms=%.3f waits=%llu wait_ms=%.3f wake_late_ms=%.3f retained_lag_ms=%.3f pal_rebase_credit=%u max_retained_lag_ms=%.3f\",\n                                 static_cast<unsigned long long>(m_vsyncTick), elapsedMs,\n                                 static_cast<unsigned long long>(m_palRebaseCount), m_palDiscardedLagNs / 1.0e6,\n                                 static_cast<unsigned long long>(m_palWaitCount), m_palWaitNs / 1.0e6,\n                                 m_palWakeLateNs / 1.0e6, m_palRetainedLagNs / 1.0e6, static_cast<unsigned>(m_palRebaseCredit), m_palMaxRetainedLagNs / 1.0e6);\n                    std::fputc(10, stderr);\n                    m_palProfileFields = 0u;\n                    m_palRebaseCount = m_palDiscardedLagNs = m_palRetainedLagNs = m_palMaxRetainedLagNs = 0u;\n                    m_palWaitCount = m_palWaitNs = m_palWakeLateNs = 0u;\n                    m_palProfileWindowStart = now;\n                }\n            }")
if(DRAKENGARD_SCHEDULER_TEST_HOOKS)
    set(vblank_test_delivery "            if (scheduled.event.type == EeEventType::VBlankStart) drakengard::recordSchedulerTestDelivery(scheduled.sequence);\n")
    set(vblank_test_insertion "        if (event.type == EeEventType::VBlankStart) drakengard::recordSchedulerTestInsertion(m_deadlines.back().sequence, deadlineCycle, std::chrono::duration_cast<std::chrono::nanoseconds>(hostDeadline.time_since_epoch()).count());\n")
    replace_scheduler("        for (ScheduledEvent &scheduled : due)\n        {\n            if (scheduled.event.type == EeEventType::VBlankStart)"
        "        for (ScheduledEvent &scheduled : due)\n        {\n${vblank_test_delivery}            if (scheduled.event.type == EeEventType::VBlankStart)")
    replace_scheduler("        m_deadlines.push_back(ScheduledEvent{deadlineCycle, hostDeadline, event, ++m_eventSequence});"
        "        m_deadlines.push_back(ScheduledEvent{deadlineCycle, hostDeadline, event, ++m_eventSequence});\n${vblank_test_insertion}")
endif()
if(DRAKENGARD_NATIVE_GAME_TASK_IDENTITY)
    replace_scheduler_once("EeScheduler::~EeScheduler()\n{\n    requestStop();\n}"
        "EeScheduler::~EeScheduler()\n{\n    requestStop();\n    if (m_nativeTaskSession) (void)m_nativeTaskIdentity.endSession(m_nativeTaskSession);\n}")
    replace_scheduler_once("    m_executorThread = std::this_thread::get_id();\n    m_rdram = rdram;\n"
        "    m_executorThread = std::this_thread::get_id();\n    m_rdram = rdram;\n    m_nativeTaskSession = m_nativeTaskIdentity.beginSession().value_or(decltype(m_nativeTaskSession){});\n    struct NativeTaskResetGuard\n    {\n        drakengard::native::NativeGameTaskIdentity<> &registry;\n        bool committed{};\n        ~NativeTaskResetGuard() { if (!committed) registry.invalidate(); }\n    } nativeTaskResetGuard{m_nativeTaskIdentity};\n")
    replace_scheduler_once("    m_threads.emplace(main.id, std::move(main));\n"
        "    m_threads.emplace(main.id, std::move(main));\n    if (m_nativeTaskSession)\n    {\n        auto mainIt = m_threads.find(kMainThreadId);\n        const auto identity = mainIt == m_threads.end() ? std::optional<drakengard::native::NativeGameTaskIdentity<>::Task>{}\n            : m_nativeTaskIdentity.taskStarted(m_nativeTaskSession, kMainThreadId, reinterpret_cast<std::uintptr_t>(&mainIt->second.context));\n        if (identity) mainIt->second.nativeTaskIdentity = *identity;\n        else m_nativeTaskIdentity.invalidate();\n    }\n    else m_nativeTaskIdentity.invalidate();\n")
    replace_scheduler_once("    enqueueReady(*target);\n    requestPreemptionIfHigher(*target, interruptSafe);\n"
        "    enqueueReady(*target);\n    const auto nativeTaskIdentity = m_nativeTaskSession\n        ? m_nativeTaskIdentity.taskStarted(m_nativeTaskSession, id, reinterpret_cast<std::uintptr_t>(&target->context))\n        : std::optional<drakengard::native::NativeGameTaskIdentity<>::Task>{};\n    if (!nativeTaskIdentity)\n    {\n        removeReady(*target);\n        target->status = EeThreadStatus::Dormant;\n        target->nativeTaskIdentity = {};\n        m_nativeTaskIdentity.invalidate();\n        return KE_ERROR;\n    }\n    target->nativeTaskIdentity = *nativeTaskIdentity;\n    requestPreemptionIfHigher(*target, interruptSafe);\n")
    replace_scheduler_once("    m_threads.erase(it);\n    publishSnapshot();\n    return KE_OK;\n"
        "    if (it->second.nativeTaskIdentity && !m_nativeTaskIdentity.taskDeleted(it->second.nativeTaskIdentity))\n        m_nativeTaskIdentity.invalidate();\n    m_threads.erase(it);\n    publishSnapshot();\n    return KE_OK;\n")
    replace_scheduler_once("    if (deleteThreadRecord && id != kMainThreadId)\n    {\n        m_threads.erase(id);\n    }\n"
        "    if (deleteThreadRecord && id != kMainThreadId)\n    {\n        if (exiting->nativeTaskIdentity && !m_nativeTaskIdentity.taskDeleted(exiting->nativeTaskIdentity))\n            m_nativeTaskIdentity.invalidate();\n        m_threads.erase(id);\n    }\n")
    replace_scheduler_once("    item.suspendCount = 0;\n    item.wakeupCount = 0;\n    item.invocations.clear();\n"
        "    item.suspendCount = 0;\n    item.wakeupCount = 0;\n    item.invocations.clear();\n    if (item.id > 0 && (!item.nativeTaskIdentity || !m_nativeTaskIdentity.taskBecameDormant(item.nativeTaskIdentity)))\n        m_nativeTaskIdentity.invalidate();\n")
    replace_scheduler_once("    scheduleEvent(m_eeCycle + kVBlankPeriodCycles,\n                  std::chrono::steady_clock::now() + kVBlankPeriod,\n                  EeEvent{EeEventType::VBlankStart, 0, 0});\n    publishSnapshot();\n"
        "    scheduleEvent(m_eeCycle + kVBlankPeriodCycles,\n                  std::chrono::steady_clock::now() + kVBlankPeriod,\n                  EeEvent{EeEventType::VBlankStart, 0, 0});\n    publishSnapshot();\n    nativeTaskResetGuard.committed = true;\n")
    replace_scheduler_once("void EeScheduler::run()\n{\n    assertExecutor();\n    m_running.store(true, std::memory_order_release);\n"
        "void EeScheduler::run()\n{\n    assertExecutor();\n    struct NativeTaskSessionScope\n    {\n        drakengard::native::NativeGameTaskIdentity<> &registry;\n        drakengard::native::NativeGameTaskIdentity<>::Session session;\n        ~NativeTaskSessionScope()\n        {\n            if (session && !registry.endSession(session)) registry.invalidate();\n        }\n    } nativeTaskSessionScope{m_nativeTaskIdentity, m_nativeTaskSession};\n    m_running.store(true, std::memory_order_release);\n")
endif()
set(scheduler_file "${CMAKE_BINARY_DIR}/private_cooperative_Scheduler.cpp")
file(CONFIGURE OUTPUT "${scheduler_file}"
    CONTENT "#include \"native_cinematic_vsync_trace.h\"\n#include \"ee_device_safe_point.h\"\n#include \"ee_transfer_diagnostic.h\"\n#include \"gs_vblank_capture.h\"\n${scheduler_source}" @ONLY)
get_target_property(runtime_sources ps2_runtime SOURCES)
list(FILTER runtime_sources EXCLUDE REGEX "/EeScheduler[.]cpp$")
set_property(TARGET ps2_runtime PROPERTY SOURCES "${runtime_sources}")
target_sources(ps2_runtime PRIVATE "${scheduler_file}")
