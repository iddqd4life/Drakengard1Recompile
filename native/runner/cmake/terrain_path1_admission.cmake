include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/pinned_patch.cmake")
function(drakengard_path1_admission_core variable)
    set(text "${${variable}}")
    drakengard_replace_pinned(text [=[    if(m_unit==Unit::VU1)drakengard::terrainLineageKickFinish(this,m_xgkick.issueCycle,m_xgkick.sourceAddress,m_xgkick.packet.data(),m_xgkick.totalBytes);]=] [=[    if(m_unit==Unit::VU1)drakengard::terrainLineageKickFinish(this,m_xgkick.issueCycle,m_xgkick.sourceAddress,m_xgkick.packet.data(),m_xgkick.totalBytes);
    const uint64_t terrainPath1Token=m_unit==Unit::VU1&&drakengard::terrainPath1AdmissionEnabled()?drakengard::terrain_path1::finish(drakengard::terrain_path1::registry(),this,m_xgkick.issueCycle,m_cycle,m_state.pc,m_xgkick.sourceAddress,{m_xgkick.packet.data(),m_xgkick.totalBytes}):0;]=] "terrain PATH1 core 0")
    drakengard_replace_pinned(text [=[{true,m_state.pc,m_xgkick.sourceAddress,m_xgkick.totalBytes,m_xgkick.issueCycle,m_cycle});]=] [=[{true,m_state.pc,m_xgkick.sourceAddress,m_xgkick.totalBytes,m_xgkick.issueCycle,m_cycle,terrainPath1Token});]=] "terrain PATH1 core 1")
    set(${variable} "#include \"native_terrain_path1_runtime.h\"\n${text}" PARENT_SCOPE)
endfunction()
function(drakengard_path1_admission_frontend variable)
    set(text "${${variable}}")
    drakengard_replace_pinned(text [=[    drakengard::BlurBackendParserScope blurBackendReceipt(data,sizeBytes);]=] [=[    drakengard::BlurBackendParserScope blurBackendReceipt(data,sizeBytes);
    drakengard::terrain_path1::ParserScope terrainPath1Receipt(data,sizeBytes,m_vtxCount,m_vtxIndex);]=] "terrain PATH1 frontend 0")
    drakengard_replace_pinned(text [=[        if (drakengard::gsGeometryCapture.active()||drakengard::gsOrderedGeometryEnabled()) drakengard::gsGeometryCapture.packet(data,sizeBytes,false);]=] [=[        if (drakengard::gsGeometryCapture.active()||drakengard::gsOrderedGeometryEnabled()) drakengard::gsGeometryCapture.packet(data,sizeBytes,false);
        terrainPath1Receipt.record(drakengard::gsCapturePacketMetadata.data==data&&drakengard::gsCapturePacketMetadata.bytes==sizeBytes?drakengard::gsCapturePacketMetadata.issue:0,drakengard::gsOrderedGeometryEnabled()?drakengard::gsGeometryCapture.orderedPacketRecords():0);]=] "terrain PATH1 frontend 1")
    drakengard_replace_pinned(text [=[        if (tryProcessNativeImageUploadPacket(data, sizeBytes))
            return;]=] [=[        if (tryProcessNativeImageUploadPacket(data, sizeBytes)){terrainPath1Receipt.finish(true);return;}]=] "terrain PATH1 frontend 2")
    drakengard_replace_pinned(text [=[    blurBackendReceipt.finish(offset);]=] [=[    blurBackendReceipt.finish(offset);
    terrainPath1Receipt.finish(offset==sizeBytes);]=] "terrain PATH1 frontend 3")
    drakengard_replace_pinned(text [=[    const drakengard::GsCpuPhaseScope cpuVertex(drakengard::GsCpuPhase::VertexKick);]=] [=[    const drakengard::GsCpuPhaseScope cpuVertex(drakengard::GsCpuPhase::VertexKick);
    drakengard::terrain_path1::vertex(m_vtxCount,drawing);]=] "terrain PATH1 frontend 4")
    drakengard_replace_pinned(text [=[        { const drakengard::GsFeTimeScope feSubmit(drakengard::GsFeCat::BackendSubmit); m_backend->Submit(batch); }]=] [=[        { const drakengard::GsFeTimeScope feSubmit(drakengard::GsFeCat::BackendSubmit); m_backend->Submit(batch); }
        drakengard::terrain_path1::draw(batch);]=] "terrain PATH1 frontend 5")
    set(${variable} "#include \"native_terrain_path1_runtime.h\"\n${text}" PARENT_SCOPE)
endfunction()
