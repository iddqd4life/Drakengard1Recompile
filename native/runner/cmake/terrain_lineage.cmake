include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/pinned_patch.cmake")
function(drakengard_terrain_lineage_core variable)
    set(text "${${variable}}")
    drakengard_replace_pinned(text [=[    m_xgkick.issueCycle = m_cycle;]=] [=[    m_xgkick.issueCycle = m_cycle;
    if(m_unit==Unit::VU1)drakengard::terrainLineageKickIssue(this,m_cycle,m_state.pc,m_xgkick.sourceAddress);]=] "terrain lineage core 0")
    drakengard_replace_pinned(text [=[    drakengard::vu1TraceOnPacket(m_xgkick.packet.data(), m_xgkick.totalBytes);]=] [=[    drakengard::vu1TraceOnPacket(m_xgkick.packet.data(), m_xgkick.totalBytes);
    if(m_unit==Unit::VU1)drakengard::terrainLineageKickFinish(this,m_xgkick.issueCycle,m_xgkick.sourceAddress,m_xgkick.packet.data(),m_xgkick.totalBytes);]=] "terrain lineage core 1")
    set(${variable} "#include \"native_terrain_lineage_runtime.h\"\n${text}" PARENT_SCOPE)
endfunction()

function(drakengard_terrain_lineage_memory variable)
    set(text "${${variable}}")
    drakengard_replace_pinned(text [=[                    if(channelBase==0x10009000u) drakengard::waterVifBegin();]=] [=[                    if(channelBase==0x10009000u) drakengard::waterVifBegin();
                    if(channelBase==0x10009000u) drakengard::terrainLineageChainBegin(tagAddr,chcr);]=] "terrain lineage memory 0")
    drakengard_replace_pinned(text [=[                            if(channelBase==0x10009000u) drakengard::waterVifAppend(chainBuf.size(),src,chunk,scratch,base2+src);]=] [=[                            if(channelBase==0x10009000u) drakengard::waterVifAppend(chainBuf.size(),src,chunk,scratch,base2+src);
                            if(channelBase==0x10009000u) drakengard::terrainLineageAppend(chainBuf.size(),src,chunk,scratch,base2+src,false);]=] "terrain lineage memory 1")
    drakengard_replace_pinned(text [=[                        chainBuf.insert(chainBuf.end(), localBase + tagPhys + 8u, localBase + tagPhys + 16u);]=] [=[                        if(channelBase==0x10009000u)drakengard::terrainLineageAppend(chainBuf.size(),tagPhys+8u,8u,tagScratch,localBase+tagPhys+8u,true);
                        chainBuf.insert(chainBuf.end(), localBase + tagPhys + 8u, localBase + tagPhys + 16u);]=] "terrain lineage memory 2")
    drakengard_replace_pinned(text [=[                        if(channelBase==0x10009000u) drakengard::waterVifTag(physTag,drakengard::traceNativeWaterDmaTag(m_rdram,physTag,id,tagQwc,tagInSPR,addr,asp,asr0,asr1,true));]=] [=[                        if(channelBase==0x10009000u) drakengard::waterVifTag(physTag,drakengard::traceNativeWaterDmaTag(m_rdram,physTag,id,tagQwc,tagInSPR,addr,asp,asr0,asr1,true));
                        if(channelBase==0x10009000u)drakengard::terrainLineageTag(physTag,tagInSPR,tp,transferTagData);]=] "terrain lineage memory 3")
    drakengard_replace_pinned(text [=[                    int tagsProcessed = 0;]=] [=[                    int tagsProcessed = 0;
                    bool terrainLineageEnded=false;]=] "terrain lineage memory 4")
    drakengard_replace_pinned(text [=[                        if (irq && tieEnabled)
                            endChain = true;
                        if (endChain)
                            break;]=] [=[                        if (irq && tieEnabled)
                            endChain = true;
                        if (endChain){terrainLineageEnded=true;break;}]=] "terrain lineage memory 5")
    drakengard_replace_pinned(text [=[                            drakengard::waterVifQueue(pt.chainData.data(),pt.chainData.size());]=] [=[                            drakengard::waterVifQueue(pt.chainData.data(),pt.chainData.size());
                            drakengard::terrainLineageChainQueue(pt.chainData.data(),pt.chainData.size(),terrainLineageEnded);]=] "terrain lineage memory 6")
    drakengard_replace_pinned(text [=[            drakengard::WaterVifScope waterScope(p.chainData.data(),static_cast<uint32_t>(p.chainData.size()),drakengard::waterVifTake(p.chainData.data(),p.chainData.size()));]=] [=[            drakengard::WaterVifScope waterScope(p.chainData.data(),static_cast<uint32_t>(p.chainData.size()),drakengard::waterVifTake(p.chainData.data(),p.chainData.size()));
            drakengard::TerrainLineageScope terrainLineage(p.chainData.data(),static_cast<uint32_t>(p.chainData.size()));]=] "terrain lineage memory 7")
    set(${variable} "#include \"native_terrain_lineage_runtime.h\"\n${text}" PARENT_SCOPE)
endfunction()

function(drakengard_terrain_lineage_vif variable)
    set(text "${${variable}}")
    drakengard_replace_pinned(text [=[            if (m_vu1MscalCallback) {]=] [=[            if (m_vu1MscalCallback) {
                drakengard::TerrainLineageRun terrainLineage(data,pos-4,startPC,runTop,runItop,getVU1CodeGeneration(),drakengard::terrainLineageCodeHash(m_vu1Code,getVU1CodeGeneration()));]=] "terrain lineage vif 0")
    drakengard_replace_pinned(text [=[            if (m_vu1MscntCallback) {]=] [=[            if (m_vu1MscntCallback) {
                drakengard::TerrainLineageRun terrainLineage(data,pos-4,0xffffffffu,runTop,runItop,getVU1CodeGeneration(),drakengard::terrainLineageCodeHash(m_vu1Code,getVU1CodeGeneration()));]=] "terrain lineage vif 1")
    drakengard_replace_pinned(text [=[            uint32_t destAddr = (uint32_t)imm * 8u;
            const uint32_t instructionCount = (num == 0u) ? 256u : static_cast<uint32_t>(num);
            const uint32_t mpgBytes = instructionCount * 8u;]=] [=[            uint32_t destAddr = (uint32_t)imm * 8u;
            const uint32_t instructionCount = (num == 0u) ? 256u : static_cast<uint32_t>(num);
            const uint32_t mpgBytes = instructionCount * 8u;
            drakengard::terrainLineageInput(data,pos-4,pos,mpgBytes,cmd,destAddr,"MPG",m_vu1Code&&destAddr<PS2_VU1_CODE_SIZE&&mpgBytes<=PS2_VU1_CODE_SIZE-destAddr&&pos<=sizeBytes&&mpgBytes<=sizeBytes-pos);]=] "terrain lineage detailed MPG source")
    drakengard_replace_pinned(text [=[            const bool zeroExtend = (imm & 0x4000u) != 0u;

            if (drakengard::gsMetricPath()) { const bool complete=m_vu1Data && totalBytes>0 && pos+totalBytes<=sizeBytes; drakengard::observeVifUnpack(cmd,vif1_regs.cycle,vif1_regs.mode,complete,data+pos,complete?totalBytes:0u); }]=] [=[            const bool zeroExtend = (imm & 0x4000u) != 0u;

            if (drakengard::gsMetricPath()) { const bool complete=m_vu1Data && totalBytes>0 && pos+totalBytes<=sizeBytes; drakengard::observeVifUnpack(cmd,vif1_regs.cycle,vif1_regs.mode,complete,data+pos,complete?totalBytes:0u); }
            drakengard::terrainLineageInput(data,pos-4,pos,totalBytes,cmd,vuAddr,"UNPACK",m_vu1Data&&totalBytes&&pos<=sizeBytes&&totalBytes<=sizeBytes-pos);]=] "terrain lineage detailed UNPACK source")
    set(${variable} "#include \"native_terrain_lineage_runtime.h\"\n${text}" PARENT_SCOPE)
endfunction()

function(drakengard_prepare_terrain_lineage source_variable)
    set(prepared)
    set(matches 0)
    foreach(source IN LISTS ${source_variable})
        get_filename_component(name "${source}" NAME)
        set(use_unit TRUE)
        if(name STREQUAL "fn_0027F4C4_0x27f4c4.cpp")
            file(READ "${source}" text)
            drakengard_replace_pinned(text [=[    drakengard::traceNativeOtRootWrite(rdram,0x27f4f8u);]=] [=[    drakengard::traceNativeOtRootWrite(rdram,0x27f4f8u);
    drakengard::terrainLineageRoot(rdram);]=] "terrain lineage fn_0027F4C4_0x27f4c4.cpp 0")
        elseif(name STREQUAL "fn_00284DB8_0x284db8.cpp")
            file(READ "${source}" text)
            drakengard_replace_pinned(text [=[    drakengard::traceNativeOtRootWrite(rdram,0x284df4u);]=] [=[    drakengard::traceNativeOtRootWrite(rdram,0x284df4u);
    drakengard::terrainLineageRoot(rdram);]=] "terrain lineage fn_00284DB8_0x284db8.cpp 0")
        elseif(name STREQUAL "fn_001409E8_0x1409e8.cpp")
            file(READ "${source}" text)
            drakengard_replace_pinned(text [=[drakengard::traceNativeOtFrameBegin(rdram,id);]=] [=[drakengard::traceNativeOtFrameBegin(rdram,id);drakengard::terrainLineageBegin(rdram,id);]=] "terrain lineage fn_001409E8_0x1409e8.cpp 0")
            drakengard_replace_pinned(text [=[drakengard::traceNativeOtFrameCommit(rdram,end.id);]=] [=[drakengard::traceNativeOtFrameCommit(rdram,end.id);if(drakengard::terrainLineageEnabled()){auto f=drakengard::nativeFieldScenePublication.latestLive();drakengard::terrainLineageSeal(rdram,end.id,f.get());if(drakengard::currentWaterCaptureEnabled())drakengard::currentWaterBindTerrain(end.id,f,drakengard::terrain_lineage_runtime::ee().seal);}]=] "terrain lineage fn_001409E8_0x1409e8.cpp 1")
        elseif(name STREQUAL "fn_00251758_0x251758.cpp")
            file(READ "${source}" text)
            drakengard_replace_pinned(text [=[    ctx->pc = 0x251944u;]=] [=[    ctx->pc = 0x251944u;
    drakengard::terrainLineagePrelude(GPR_U32(ctx,4),GPR_U32(ctx,22),GPR_U32(ctx,19),GPR_U32(ctx,20),GPR_U32(ctx,18));]=] "terrain lineage fn_00251758_0x251758.cpp 0")
            drakengard_replace_pinned(text [=[    ctx->pc = 0x2519a4u;]=] [=[    ctx->pc = 0x2519a4u;
    drakengard::terrainLineageLink(GPR_U32(ctx,5),GPR_U32(ctx,2),GPR_U32(ctx,17));]=] "terrain lineage fn_00251758_0x251758.cpp 1")
            drakengard_replace_pinned(text [=[    WRITE32(ADD32(GPR_U32(ctx, 16), 4), GPR_U32(ctx, 6));
label_2519b8:]=] [=[    WRITE32(ADD32(GPR_U32(ctx, 16), 4), GPR_U32(ctx, 6));
    drakengard::terrainLineageCommit(rdram);
label_2519b8:]=] "terrain lineage fn_00251758_0x251758.cpp 2")
        elseif(name STREQUAL "fn_00251454_0x251454.cpp")
            file(READ "${source}" text)
            drakengard_replace_pinned(text [=[    drakengard::traceNativeTerrainDraw(rdram,GPR_U32(ctx,5),GPR_U32(ctx,6),GPR_U32(ctx,7),GPR_U32(ctx,8));]=] [=[    drakengard::traceNativeTerrainDraw(rdram,GPR_U32(ctx,5),GPR_U32(ctx,6),GPR_U32(ctx,7),GPR_U32(ctx,8));
    drakengard::terrainLineageSelected(rdram,GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),GPR_U32(ctx,7),GPR_U32(ctx,8));]=] "terrain lineage fn_00251454_0x251454.cpp 0")
        else()
            set(use_unit FALSE)
        endif()
        if(use_unit)
            set(path "${CMAKE_BINARY_DIR}/guest_terrain_lineage/${name}")
            file(CONFIGURE OUTPUT "${path}" CONTENT "#include \"${REPO_ROOT}/native/runner/native_terrain_lineage_runtime.h\"\n${text}" @ONLY)
            list(APPEND prepared "${path}")
            math(EXPR matches "${matches}+1")
        else()
            list(APPEND prepared "${source}")
        endif()
    endforeach()
    if(NOT matches EQUAL 5)
        message(FATAL_ERROR "Terrain lineage needs exactly five guest units, found ${matches}")
    endif()
    set(${source_variable} "${prepared}" PARENT_SCOPE)
endfunction()
