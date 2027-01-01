# Private hard-native render target. Strip source bodies in the build-local
# backend after existing pinned transforms. Do not edit upstream or remove
# transport/register/memory/DMAC/VU state until the native source boundary is
# proven. This is a compilation guarantee for the obsolete CPU raster only.
function(drakengard_hard_native_erase_range variable first last replacement)
    string(FIND "${${variable}}" "${first}" begin)
    string(FIND "${${variable}}" "${last}" end)
    if(begin LESS 0 OR end LESS_EQUAL begin)
        message(FATAL_ERROR "Hard native GS source boundary changed: ${first} -> ${last}")
    endif()
    string(SUBSTRING "${${variable}}" 0 ${begin} before)
    string(SUBSTRING "${${variable}}" ${end} -1 after)
    set(${variable} "${before}${replacement}${after}" PARENT_SCOPE)
endfunction()
function(drakengard_strip_legacy_cpu_raster variable)
    set(src "${${variable}}")
    drakengard_hard_native_erase_range(src
        "bool GSCpuBackend::CanQueueCpuCommand() const"
        "void GSCpuBackend::ExecuteCpuCommand(" [=[bool GSCpuBackend::CanQueueCpuCommand() const { return false; }
]=])
    drakengard_hard_native_erase_range(src
        "void GSCpuBackend::SubmitImmediate(const GSPrimitiveBatch &batch,bool callerHooks)"
        "void GSCpuBackend::LoadClut(const GSTex0Reg &tex0, const GSTexClutReg &texclut)" [=[void GSCpuBackend::SubmitImmediate(const GSPrimitiveBatch &batch,bool callerHooks)
{
    (void)callerHooks;
    drakengard::nativeBackendRecord(drakengard::NativeBackendOp::Draw);
    drakengard::hardNativeLegacyIngress("backend",unsigned(batch.state.prim.type),batch.vertexCount);
}
]=])
    drakengard_hard_native_erase_range(src
        "void GSCpuBackend::DrawPrimitive(const GSPrimitiveBatch &batch)"
        "uint32_t GSCpuBackend::LookupCLUT(" "")
    drakengard_hard_native_erase_range(src
        "uint32_t GSCpuBackend::SampleTexture("
        "#include \"gs_cpu_tiny_transfer.h\"" "")
    # The injected header defines the public transfer wrappers and history
    # synchronization; these are transport state, never CPU raster.
    string(FIND "${src}" "#include \"gs_cpu_tiny_transfer.h\"" transfer_wrappers)
    if(transfer_wrappers LESS 0)
        message(FATAL_ERROR "Hard native GS lost non-raster transfer wrappers")
    endif()
    foreach(removed IN ITEMS "GSCpuBackend::DrawPrimitive(" "GSCpuBackend::DrawSprite(" "GSCpuBackend::DrawTriangle(" "GSCpuBackend::DrawLine(" "GSCpuBackend::WritePixel(" "GSCpuBackend::SampleTexture(")
        string(FIND "${src}" "${removed}" leftover)
        if(NOT leftover LESS 0)
            message(FATAL_ERROR "Hard native GS still contains obsolete raster definition ${removed}")
        endif()
    endforeach()
    set(${variable} "${src}" PARENT_SCOPE)
endfunction()
