include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/pinned_patch.cmake")
function(drakengard_adapt_vu_bank_cache_header variable)
    set(header "${${variable}}")
    drakengard_replace_pinned(header
        [=[    std::array<DecodedInstructionPair, kMaxDecodedPairs> m_decodedCodeCache{};
    std::array<drakengard::PairExecPlan, kMaxDecodedPairs> m_execPlanCache{};
    std::unique_ptr<uint8_t[]> m_fastBlockLengthCache;]=]
        [=[    std::array<DecodedInstructionPair, kMaxDecodedPairs> m_decodedCodeCache{};
    std::array<drakengard::PairExecPlan, kMaxDecodedPairs> m_execPlanCache{};
    std::unique_ptr<uint8_t[]> m_fastBlockLengthCache;
    // Optional immutable decoded program banks. Original default storage is retained.
    struct DecodedBank {
        std::array<DecodedInstructionPair, kMaxDecodedPairs> decoded{};
        std::array<drakengard::PairExecPlan, kMaxDecodedPairs> plans{};
        std::unique_ptr<uint8_t[]> lengths;
        std::array<uint8_t,0x4000> original{};
        uint64_t stamp{};
        bool valid{},fast{},fmac{};
    };
    std::array<std::unique_ptr<DecodedBank>,6> m_decodedBanks{};
    DecodedBank* m_activeDecodedBank=nullptr;
    uint64_t m_decodedBankSerial{};
    struct DecodeBankStats {uint64_t rebuilds{},hits{},misses{},evictions{},compares{},allocationFailures{};};
    DecodeBankStats m_decodeBankStats{};
    auto& activeDecodedCache() noexcept {return m_activeDecodedBank?m_activeDecodedBank->decoded:m_decodedCodeCache;}
    auto& activePlanCache() noexcept {return m_activeDecodedBank?m_activeDecodedBank->plans:m_execPlanCache;}
    auto& activeBlockLengths() noexcept {return m_activeDecodedBank?m_activeDecodedBank->lengths:m_fastBlockLengthCache;}
#ifdef DRAKENGARD_VU_BANK_CACHE_TEST
    bool m_enableBankCache{};
public:
    const DecodeBankStats& decodeBankStatsForTest() const noexcept {return m_decodeBankStats;}
    void enableDecodeBankCacheForTest(bool enabled) noexcept {m_enableBankCache=enabled;}
    static constexpr size_t decodeBankMemoryForTest() noexcept {return sizeof(DecodedBank)+kMaxDecodedPairs;}
private:
#endif]=] "VU1 exact decoded bank cache declaration")
    set(${variable} "${header}" PARENT_SCOPE)
endfunction()
function(drakengard_adapt_vu_bank_cache variable)
    set(source "${${variable}}")
    string(FIND "${source}" "void VU1Interpreter::rebuildDecodedCodeCache(" start)
    string(FIND "${source}" "VU1Interpreter::DecodedInstructionPair VU1Interpreter::getDecodedInstructionPairForPc(" end)
    if(start LESS 0 OR end LESS start)
        message(FATAL_ERROR "Pinned VU1 exact cache rebuild boundaries changed")
    endif()
    string(SUBSTRING "${source}" 0 ${start} prefix)
    math(EXPR length "${end}-${start}")
    string(SUBSTRING "${source}" ${start} ${length} rebuild)
    string(SUBSTRING "${source}" ${end} -1 suffix)
    string(REPLACE "m_decodedCodeCache[" "bankDecoded[" rebuild "${rebuild}")
    string(REPLACE "m_execPlanCache[" "bankPlans[" rebuild "${rebuild}")
    string(REPLACE "m_fastBlockLengthCache" "bankLengths" rebuild "${rebuild}")
    drakengard_replace_pinned(rebuild
        [=[    const uint32_t pairCount = std::min<uint32_t>(codeSize / 8u, kMaxDecodedPairs);
    const bool comparable = m_decodedCodeCacheValid]=]
        [=[    // VU1 execution owner only. Code cannot change during a run; these banks own
    // their source bytes and decoded plans, and the active pointer switches
    // solely at the existing generation boundary before borrowing run pointers.
    static const bool cacheRequested=[] {const char* v=std::getenv("DRAKENGARD_VU1_BANK_CACHE");return v&&std::strcmp(v,"1")==0;}();
    static const bool cacheProfile=[] {const char* v=std::getenv("DRAKENGARD_VU1_BANK_CACHE_PROFILE");return v&&std::strcmp(v,"1")==0;}();
#ifdef DRAKENGARD_VU_BANK_CACHE_TEST
    const bool bankEnabled=(cacheRequested||m_enableBankCache)&&m_unit==Unit::VU1&&memory&&codeSize==0x4000u;
#else
    const bool bankEnabled=cacheRequested&&m_unit==Unit::VU1&&memory&&codeSize==0x4000u;
#endif
    const auto reportBankStats=[&] {
        const auto& s=m_decodeBankStats;
        if(cacheProfile&&m_unit==Unit::VU1&&((s.hits+s.rebuilds)&1023u)==0u){
            size_t banks=0;for(auto& b:m_decodedBanks)banks+=bool(b);
            std::fprintf(stderr,"[vu-bank-cache] enabled=%u hits=%llu rebuilds=%llu misses=%llu evictions=%llu comparisons=%llu allocation_failures=%llu banks=%zu max_bank_bytes=%zu\n",
                unsigned(bankEnabled),static_cast<unsigned long long>(s.hits),static_cast<unsigned long long>(s.rebuilds),static_cast<unsigned long long>(s.misses),static_cast<unsigned long long>(s.evictions),static_cast<unsigned long long>(s.compares),static_cast<unsigned long long>(s.allocationFailures),banks,sizeof(DecodedBank)+kMaxDecodedPairs);
        }
    };
    DecodedBank* newBank=nullptr;
    if(bankEnabled){
        const bool fast=drakengard::vuFastBlockEnabled(),fmac=drakengard::vuFastBlockFmacEnabled();
        const auto match=[&](DecodedBank* bank){
            if(!bank||!bank->valid||bank->fast!=fast||bank->fmac!=fmac)return false;
            ++m_decodeBankStats.compares;return std::memcmp(bank->original.data(),vuCode,codeSize)==0;
        };
        DecodedBank* hit=nullptr;
        if(match(m_activeDecodedBank))hit=m_activeDecodedBank;
        else for(auto& slot:m_decodedBanks)if(slot.get()!=m_activeDecodedBank&&match(slot.get())){hit=slot.get();break;}
        if(hit){
            ++m_decodeBankStats.hits;hit->stamp=++m_decodedBankSerial;m_activeDecodedBank=hit;
            m_cachedVuCode=vuCode;m_cachedMemory=memory;m_cachedCodeSize=codeSize;m_cachedCodeGeneration=generation;m_decodedCodeCacheValid=true;
            reportBankStats();return;
        }
        ++m_decodeBankStats.misses;
        auto* victim=&m_decodedBanks[0];for(auto& slot:m_decodedBanks){if(!slot){victim=&slot;break;}if(!(*victim)||slot->stamp<(*victim)->stamp)victim=&slot;}
        if(!*victim){try{*victim=std::make_unique<DecodedBank>();}catch(const std::bad_alloc&){++m_decodeBankStats.allocationFailures;}}
        else if((*victim)->valid)++m_decodeBankStats.evictions;
        if(*victim){newBank=victim->get();newBank->valid=false;newBank->fast=fast;newBank->fmac=fmac;m_activeDecodedBank=newBank;}
        else m_activeDecodedBank=nullptr;
        m_decodedCodeCacheValid=false;
    }else if(m_activeDecodedBank){m_activeDecodedBank=nullptr;m_decodedCodeCacheValid=false;}
    ++m_decodeBankStats.rebuilds;
    auto& bankDecoded=activeDecodedCache();auto& bankPlans=activePlanCache();auto& bankLengths=activeBlockLengths();
    const uint32_t pairCount = std::min<uint32_t>(codeSize / 8u, kMaxDecodedPairs);
    const bool comparable = m_decodedCodeCacheValid]=] "VU1 exact bank lookup before rebuild")
    drakengard_replace_pinned(rebuild
        [=[    m_cachedVuCode = vuCode;
    m_cachedMemory = memory;
    m_cachedCodeSize = codeSize;
    m_cachedCodeGeneration = generation;
    m_decodedCodeCacheValid = true;]=]
        [=[    if(newBank){std::memcpy(newBank->original.data(),vuCode,codeSize);newBank->stamp=++m_decodedBankSerial;newBank->valid=true;}
    m_cachedVuCode = vuCode;
    m_cachedMemory = memory;
    m_cachedCodeSize = codeSize;
    m_cachedCodeGeneration = generation;
    m_decodedCodeCacheValid = true;
    reportBankStats();]=] "VU1 exact decoded bank publish")
    set(source "${prefix}${rebuild}${suffix}")
    drakengard_replace_pinned(source
        [=[    return m_decodedCodeCache[pairIndex];]=]
        [=[    return activeDecodedCache()[pairIndex];]=] "VU1 active exact bank lookup")
    drakengard_replace_pinned(source
        [=[    const DecodedInstructionPair *decodedCache = nullptr;]=]
        [=[    const DecodedInstructionPair *decodedCache = nullptr;
    const drakengard::PairExecPlan *plansCache=nullptr;
    const uint8_t* blockLengths=nullptr;]=] "VU1 immutable bank run pointers")
    drakengard_replace_pinned(source
        [=[            decodedCache = m_decodedCodeCache.data();]=]
        [=[            decodedCache = activeDecodedCache().data();
            plansCache=activePlanCache().data();
            blockLengths=activeBlockLengths().get();]=] "VU1 active immutable bank run pointers")
    drakengard_replace_pinned(source
        [=[            execPlanPtr = &m_execPlanCache[m_state.pc >> 3];]=]
        [=[            execPlanPtr = &plansCache[m_state.pc >> 3];]=] "VU1 active plan run lookup")
    drakengard_replace_pinned(source
        [=[                m_fastBlockLengthCache &&]=]
        [=[                blockLengths &&]=] "VU1 active fast block check")
    drakengard_replace_pinned(source
        [=[std::min<uint64_t>(m_fastBlockLengthCache[blockIndex], budgetEnd - m_cycle)]=]
        [=[std::min<uint64_t>(blockLengths[blockIndex], budgetEnd - m_cycle)]=] "VU1 active fast block run length")
    drakengard_replace_pinned(source
        [=[const drakengard::PairExecPlan &blockPlan = m_execPlanCache[blockIndex + pair];]=]
        [=[const drakengard::PairExecPlan &blockPlan = plansCache[blockIndex + pair];]=] "VU1 active fast block plan")
    set(${variable} "${source}" PARENT_SCOPE)
endfunction()
