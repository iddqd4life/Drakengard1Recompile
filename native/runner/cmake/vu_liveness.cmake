include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/pinned_patch.cmake")

function(drakengard_adapt_vu_liveness variable)
    set(text "${${variable}}")
    drakengard_replace_pinned(text
        [=[                        m_state.pc = blockPc;
                        m_cycle = blockCycle;]=]
        [=[                        m_state.pc = blockPc;
                        m_cycle = blockCycle;
                        if(m_unit==Unit::VU1&&drakengard::vuLiveEnabled())drakengard::vuLiveTrace().pair(m_state,blockDecoded,m_cycle);]=]
        "VU1 liveness drakengard_adapt_vu_liveness 0")
    drakengard_replace_pinned(text
        [=[            }
            if (execPlan.upperOpId == drakengard::VuUpperOpId::Nop2ff)
                m_currentUpperInstruction = decoded.upper;]=]
        [=[            }
            if(m_unit==Unit::VU1&&drakengard::vuLiveEnabled())drakengard::vuLiveTrace().pair(m_state,decoded,m_cycle);
            if (execPlan.upperOpId == drakengard::VuUpperOpId::Nop2ff)
                m_currentUpperInstruction = decoded.upper;]=]
        "VU1 liveness drakengard_adapt_vu_liveness 1")
    drakengard_replace_pinned(text
        [=[        // VI0 is immutable. Preserve the first writable destination in mask order.]=]
        [=[        if(m_unit==Unit::VU1&&drakengard::vuLiveEnabled())drakengard::vuLiveTrace().pair(m_state,decoded,m_cycle);
        // VI0 is immutable. Preserve the first writable destination in mask order.]=]
        "VU1 liveness drakengard_adapt_vu_liveness 2")
    drakengard_replace_pinned(text
        [=[        drakengard::copyVuKickQword(m_xgkick.packet.data() + qwordOffset, m_activeVuData,]=]
        [=[        if(m_unit==Unit::VU1&&drakengard::vuLiveEnabled())drakengard::vuLiveTrace().access(drakengard::LiveKick,(m_xgkick.sourceAddress+qwordOffset)&(m_activeVuDataSize-1u),16,15,0,m_cycle);
        drakengard::copyVuKickQword(m_xgkick.packet.data() + qwordOffset, m_activeVuData,]=]
        "VU1 liveness drakengard_adapt_vu_liveness 3")
    drakengard_replace_pinned(text
        [=[bool VU1Interpreter::tryBulkXgkickPayload(uint64_t availableCycles)
{]=]
        [=[bool VU1Interpreter::tryBulkXgkickPayload(uint64_t availableCycles)
{
    if(drakengard::vuLiveEnabled()&&drakengard::vuLiveTrace().active())return false;]=]
        "VU1 liveness drakengard_adapt_vu_liveness 4")
    set(${variable} "#include \"vu_liveness_trace.h\"\n${text}" PARENT_SCOPE)
endfunction()

function(drakengard_adapt_vif_liveness variable)
    set(text "${${variable}}")
    drakengard_replace_pinned(text
        [=[std::memcpy(m_vu1Code + destAddr, data + pos, copyBytes);]=]
        [=[std::memcpy(m_vu1Code + destAddr, data + pos, copyBytes);
                    if(drakengard::vuLiveEnabled())drakengard::vuLiveTrace().access(drakengard::LiveCodeUpload,destAddr,copyBytes,0,0);]=]
        "VU1 liveness drakengard_adapt_vif_liveness 0")
    drakengard_replace_pinned(text
        [=[            if (!fastUnpack && m_vu1Data && totalBytes > 0 && pos + totalBytes <= sizeBytes)]=]
        [=[            const bool liveUnpack=drakengard::vuLiveEnabled()&&drakengard::vuLiveTrace().active();
            if (liveUnpack) {
                if (fastUnpack) {
                    const uint8_t supplied=vn==1u?12u:vn==2u?14u:15u;
                    const bool add=(vif1_regs.mode&3u)==1u||(vif1_regs.mode&3u)==2u;
                    for(uint32_t n=0;n<writeVectorCount;++n)
                        drakengard::vuLiveTrace().access(drakengard::LiveVif,(vuAddr+n)*16u,16u,add?(15u&~supplied):0u,add?15u:supplied);
                } else if (!m_vu1Data || !totalBytes || pos+totalBytes>sizeBytes) {
                    drakengard::vuLiveTrace().access(drakengard::LiveVifUnknown,vuAddr*16u,0,0,0,0,true);
                }
            }
            if (!fastUnpack && m_vu1Data && totalBytes > 0 && pos + totalBytes <= sizeBytes)]=]
        "VU1 liveness drakengard_adapt_vif_liveness 1")
    drakengard_replace_pinned(text
        [=[std::memcpy(m_vu1Data + destOff, srcVec, copyBytes);]=]
        [=[std::memcpy(m_vu1Data + destOff, srcVec, copyBytes);
                        if(liveUnpack)drakengard::vuLiveTrace().access(drakengard::LiveVifUnknown,destOff,copyBytes,0,0,0,true);]=]
        "VU1 liveness drakengard_adapt_vif_liveness 2")
    drakengard_replace_pinned(text
        [=[                    const uint32_t maskCycle = (cyclePos > 3u) ? 3u : cyclePos;]=]
        [=[                    const uint32_t maskCycle = (cyclePos > 3u) ? 3u : cyclePos;
                    uint8_t liveRead=0,liveWrite=0;
                    const uint8_t supplied=liveUnpack&&handledFormat ? (components==1||vl==3u ?15u:uint8_t((15u<<(4u-components))&15u)) : 0u;]=]
        "VU1 liveness drakengard_adapt_vif_liveness 3")
    drakengard_replace_pinned(text
        [=[                        uint32_t writeVal = lanes[field];]=]
        [=[                        if(liveUnpack){
                            const uint8_t lane=uint8_t(8u>>field);
                            if(maskSpec==1u||maskSpec==2u)liveWrite|=lane;
                            else if(maskSpec==0u&&handledFormat){
                                if(supplied&lane)liveWrite|=lane;
                                else if(canAdd&&(mode==1u||mode==2u)){liveRead|=lane;liveWrite|=lane;}
                            }
                        }
                        uint32_t writeVal = lanes[field];]=]
        "VU1 liveness drakengard_adapt_vif_liveness 4")
    drakengard_replace_pinned(text
        [=[                    std::memcpy(m_vu1Data + destOff, lanes, sizeof(lanes));]=]
        [=[                    std::memcpy(m_vu1Data + destOff, lanes, sizeof(lanes));
                    if(liveUnpack)drakengard::vuLiveTrace().access(drakengard::LiveVif,destOff,16u,liveRead,liveWrite);]=]
        "VU1 liveness drakengard_adapt_vif_liveness 5")
    set(${variable} "#include \"vu_liveness_trace.h\"\n${text}" PARENT_SCOPE)
endfunction()

function(drakengard_adapt_memory_liveness variable)
    set(text "${${variable}}")
    drakengard_replace_pinned(text
        [=[if (const uint8_t *vuMem = mapVuMemory(physAddr, sizeof(uint8_t), vuOffset, vuLimit))
    {]=]
        [=[if (const uint8_t *vuMem = mapVuMemory(physAddr, sizeof(uint8_t), vuOffset, vuLimit))
    {
        if(vuMem==m_vu1Data&&drakengard::vuLiveEnabled())drakengard::vuLiveTrace().access(drakengard::LiveEeRead,vuOffset,sizeof(uint8_t),0,0);]=]
        "VU1 liveness drakengard_adapt_memory_liveness 0")
    drakengard_replace_pinned(text
        [=[if (const uint8_t *vuMem = mapVuMemory(physAddr, sizeof(uint16_t), vuOffset, vuLimit))
    {]=]
        [=[if (const uint8_t *vuMem = mapVuMemory(physAddr, sizeof(uint16_t), vuOffset, vuLimit))
    {
        if(vuMem==m_vu1Data&&drakengard::vuLiveEnabled())drakengard::vuLiveTrace().access(drakengard::LiveEeRead,vuOffset,sizeof(uint16_t),0,0);]=]
        "VU1 liveness drakengard_adapt_memory_liveness 1")
    drakengard_replace_pinned(text
        [=[if (const uint8_t *vuMem = mapVuMemory(physAddr, sizeof(uint32_t), vuOffset, vuLimit))
    {]=]
        [=[if (const uint8_t *vuMem = mapVuMemory(physAddr, sizeof(uint32_t), vuOffset, vuLimit))
    {
        if(vuMem==m_vu1Data&&drakengard::vuLiveEnabled())drakengard::vuLiveTrace().access(drakengard::LiveEeRead,vuOffset,sizeof(uint32_t),0,0);]=]
        "VU1 liveness drakengard_adapt_memory_liveness 2")
    drakengard_replace_pinned(text
        [=[if (const uint8_t *vuMem = mapVuMemory(physAddr, sizeof(uint64_t), vuOffset, vuLimit))
    {]=]
        [=[if (const uint8_t *vuMem = mapVuMemory(physAddr, sizeof(uint64_t), vuOffset, vuLimit))
    {
        if(vuMem==m_vu1Data&&drakengard::vuLiveEnabled())drakengard::vuLiveTrace().access(drakengard::LiveEeRead,vuOffset,sizeof(uint64_t),0,0);]=]
        "VU1 liveness drakengard_adapt_memory_liveness 3")
    drakengard_replace_pinned(text
        [=[if (const uint8_t *vuMem = mapVuMemory(physAddr, sizeof(__m128i), vuOffset, vuLimit))
    {]=]
        [=[if (const uint8_t *vuMem = mapVuMemory(physAddr, sizeof(__m128i), vuOffset, vuLimit))
    {
        if(vuMem==m_vu1Data&&drakengard::vuLiveEnabled())drakengard::vuLiveTrace().access(drakengard::LiveEeRead,vuOffset,sizeof(__m128i),0,0);]=]
        "VU1 liveness drakengard_adapt_memory_liveness 4")
    drakengard_replace_pinned(text
        [=[if (uint8_t *vuMem = mapVuMemory(physAddr, sizeof(uint8_t), vuOffset, vuLimit))
        {]=]
        [=[if (uint8_t *vuMem = mapVuMemory(physAddr, sizeof(uint8_t), vuOffset, vuLimit))
        {
            if(vuMem==m_vu1Data&&drakengard::vuLiveEnabled())drakengard::vuLiveTrace().access(drakengard::LiveEeWrite,vuOffset,sizeof(uint8_t),0,0);]=]
        "VU1 liveness drakengard_adapt_memory_liveness 5")
    drakengard_replace_pinned(text
        [=[if (uint8_t *vuMem = mapVuMemory(physAddr, sizeof(uint16_t), vuOffset, vuLimit))
        {]=]
        [=[if (uint8_t *vuMem = mapVuMemory(physAddr, sizeof(uint16_t), vuOffset, vuLimit))
        {
            if(vuMem==m_vu1Data&&drakengard::vuLiveEnabled())drakengard::vuLiveTrace().access(drakengard::LiveEeWrite,vuOffset,sizeof(uint16_t),0,0);]=]
        "VU1 liveness drakengard_adapt_memory_liveness 6")
    drakengard_replace_pinned(text
        [=[if (uint8_t *vuMem = mapVuMemory(physAddr, sizeof(uint32_t), vuOffset, vuLimit))
        {]=]
        [=[if (uint8_t *vuMem = mapVuMemory(physAddr, sizeof(uint32_t), vuOffset, vuLimit))
        {
            if(vuMem==m_vu1Data&&drakengard::vuLiveEnabled())drakengard::vuLiveTrace().access(drakengard::LiveEeWrite,vuOffset,sizeof(uint32_t),0,0);]=]
        "VU1 liveness drakengard_adapt_memory_liveness 7")
    drakengard_replace_pinned(text
        [=[if (uint8_t *vuMem = mapVuMemory(physAddr, sizeof(uint64_t), vuOffset, vuLimit))
        {]=]
        [=[if (uint8_t *vuMem = mapVuMemory(physAddr, sizeof(uint64_t), vuOffset, vuLimit))
        {
            if(vuMem==m_vu1Data&&drakengard::vuLiveEnabled())drakengard::vuLiveTrace().access(drakengard::LiveEeWrite,vuOffset,sizeof(uint64_t),0,0);]=]
        "VU1 liveness drakengard_adapt_memory_liveness 8")
    drakengard_replace_pinned(text
        [=[if (uint8_t *vuMem = mapVuMemory(physAddr, sizeof(__m128i), vuOffset, vuLimit))
        {]=]
        [=[if (uint8_t *vuMem = mapVuMemory(physAddr, sizeof(__m128i), vuOffset, vuLimit))
        {
            if(vuMem==m_vu1Data&&drakengard::vuLiveEnabled())drakengard::vuLiveTrace().access(drakengard::LiveEeWrite,vuOffset,sizeof(__m128i),0,0);]=]
        "VU1 liveness drakengard_adapt_memory_liveness 9")
    drakengard_replace_pinned(text
        [=[const uint32_t qwc = m_ioRegisters[channelBase + 0x20];]=]
        [=[const uint32_t qwc = m_ioRegisters[channelBase + 0x20];
            if(madr>=PS2_VU1_DATA_BASE&&madr<PS2_VU1_DATA_BASE+PS2_VU1_DATA_SIZE&&drakengard::vuLiveEnabled())
                drakengard::vuLiveTrace().access(drakengard::LiveDmaAttempt,madr-PS2_VU1_DATA_BASE,(qwc&0xffffu)*16u,0,0,0,true);]=]
        "VU1 liveness drakengard_adapt_memory_liveness 10")
    set(${variable} "#include \"vu_liveness_trace.h\"\n${text}" PARENT_SCOPE)
endfunction()

