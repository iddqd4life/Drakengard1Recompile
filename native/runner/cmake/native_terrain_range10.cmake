include_guard(GLOBAL)
function(drakengard_prepare_native_terrain_range10 source_variable header)
 set(prepared)
 set(matches 0)
 foreach(source IN LISTS ${source_variable})
  get_filename_component(name "${source}" NAME)
  set(use_unit TRUE)
  if(name STREQUAL "fn_0027F4C4_0x27f4c4.cpp")
   file(READ "${source}" text)
   set(a "    drakengard::traceNativeOtRootWrite(rdram,0x27f4f8u);")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativeRange10Root(rdram,0x27f4f8u,GPR_U32(ctx,4));")
  elseif(name STREQUAL "fn_00284DB8_0x284db8.cpp")
   file(READ "${source}" text)
   set(a "    drakengard::traceNativeOtRootWrite(rdram,0x284df4u);")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativeRange10Root(rdram,0x284df4u,0u);")
  elseif(name STREQUAL "fn_001409E8_0x1409e8.cpp")
   file(READ "${source}" text)
   set(a "drakengard::traceNativeOtFrameBegin(rdram,id);")
   drakengard_native_replace_unique(text "${a}" "${a}drakengard::nativeRange10Begin(id);")
   set(a "drakengard::traceNativeOtFrameCommit(rdram,end.id);")
   drakengard_native_replace_unique(text "${a}" "${a}if(drakengard::nativeTerrainRange10DirectEnabled())drakengard::nativeRange10SourceSeal(rdram,end.id,drakengard::nativeFieldScenePublication.latestLive());")
  elseif(name STREQUAL "fn_0024FEC4_0x24fec4.cpp")
   file(READ "${source}" text)
   set(a "    ctx->pc = 0x24fec4u;\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967264));")
   drakengard_native_replace_unique(text "${a}" "    ctx->pc = 0x24fec4u;\n    drakengard::nativePairMaterial(rdram,GPR_U32(ctx,31),GPR_U32(ctx,4),GPR_U32(ctx,3),GPR_U64(ctx,5),GPR_U64(ctx,6));\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967264));")
  elseif(name STREQUAL "fn_00251758_0x251758.cpp")
   file(READ "${source}" text)
   set(a "drakengard::terrainLineagePrelude(GPR_U32(ctx,4),GPR_U32(ctx,22),GPR_U32(ctx,19),GPR_U32(ctx,20),GPR_U32(ctx,18));")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativeRange10Prelude(GPR_U32(ctx,4),GPR_U32(ctx,22),GPR_U32(ctx,19),GPR_U32(ctx,20),GPR_U32(ctx,18));")
   set(a "drakengard::terrainLineageLink(GPR_U32(ctx,5),GPR_U32(ctx,2),GPR_U32(ctx,17));")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativeRange10Link(GPR_U32(ctx,5),GPR_U32(ctx,2),GPR_U32(ctx,17));")
   set(a "drakengard::terrainLineageCommit(rdram);")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativeRange10Commit(rdram);")
  elseif(name STREQUAL "fn_00251454_0x251454.cpp")
   file(READ "${source}" text)
   set(a "drakengard::terrainLineageSelected(rdram,GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),GPR_U32(ctx,7),GPR_U32(ctx,8));")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativeRange10Selected(rdram,GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),GPR_U32(ctx,7),GPR_U32(ctx,8));")
   set(a "    ctx->pc = 0x251558u;")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativePairGeometryBoundary(GPR_U32(ctx,31),GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),GPR_U32(ctx,7));")
  elseif(name STREQUAL "fn_0024E14C_0x24e14c.cpp")
   file(READ "${source}" text)
   set(a "    ctx->pc = 0x24e258u;\n    WRITE32(ADD32(GPR_U32(ctx, 2), 0), GPR_U32(ctx, 20));")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativeRange10Flush(rdram,GPR_U32(ctx,2),GPR_U32(ctx,4),GPR_U32(ctx,20));")
   set(a "    ctx->pc = 0x24e2f0u;\n    WRITE32(ADD32(GPR_U32(ctx, 2), 0), GPR_U32(ctx, 20));")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativeRange10RefreshLink(rdram,GPR_U32(ctx,2),GPR_U32(ctx,5),GPR_U32(ctx,20));")
  elseif(name STREQUAL "fn_00252DC4_0x252dc4.cpp")
   file(READ "${source}" text)
   set(a "    ctx->pc = 0x252fc8u;")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativeRange10RefreshMatrix(rdram,GPR_U32(ctx,17),GPR_U32(ctx,2),GPR_U32(ctx,16));")
  elseif(name STREQUAL "fn_002477C8_0x2477c8.cpp" OR name STREQUAL "fn_002CCB80_0x2ccb80.cpp" OR name STREQUAL "fn_002CF52C_0x2cf52c.cpp")
   file(READ "${source}" text)
   if(name STREQUAL "fn_002477C8_0x2477c8.cpp")
    set(entry "2477c8")
    set(entry_text "0x27bdff90  addiu       $sp, $sp, -0x70")
    set(commit "247be0")
   elseif(name STREQUAL "fn_002CCB80_0x2ccb80.cpp")
    set(entry "2ccb80")
    set(entry_text "0x27bdff70  addiu       $sp, $sp, -0x90")
    set(commit "2cd5dc")
   else()
    set(entry "2cf52c")
    set(entry_text "0x27bdffa0  addiu       $sp, $sp, -0x60")
    set(commit "2cf800")
   endif()
   set(a "    // 0x${entry}: ${entry_text}\n    ctx->pc = 0x${entry}u;")
   drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeSlot8WriterAuditEnabled())drakengard::nativeSlot8WriterEnter(rdram,ctx->pc,GPR_U32(ctx,4),GPR_U32(ctx,29),GPR_U32(ctx,31));")
   set(a "    ctx->pc = 0x${commit}u;")
   drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeSlot8WriterAuditEnabled())drakengard::nativeSlot8WriterLink(rdram,ctx->pc,GPR_U32(ctx,2),GPR_U32(ctx,3),GPR_U32(ctx,29),GPR_U32(ctx,31));")
  elseif(name STREQUAL "fn_001271D4_0x1271d4.cpp")
   file(READ "${source}" text)
   set(a [=[    ctx->pc = 0x2A7634u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2A7634u, 0x1271F8u, 0x127200u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
   drakengard_native_replace_unique(text "${a}" [=[    drakengard::nativeRemainingRangeBefore(rdram,GPR_U32(ctx,17),GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),0x1271f8u);
    drakengard::nativePairEmpty02Prepare(rdram,GPR_U32(ctx,17),GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6));
    ctx->pc = 0x2A7634u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2A7634u, 0x1271F8u, 0x127200u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
   set(a "label_127200:")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativeRemainingRangeAfter(rdram,GPR_U32(ctx,17),GPR_U32(ctx,2),0x1271f8u);\n    drakengard::nativePairEmpty02Close(rdram,GPR_U32(ctx,17),GPR_U32(ctx,2));")
   set(a [=[    ctx->pc = 0x2A7634u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2A7634u, 0x127220u, 0x127228u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
   drakengard_native_replace_unique(text "${a}" [=[    drakengard::nativeRemainingRangeBefore(rdram,GPR_U32(ctx,17),GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),0x127220u);
    ctx->pc = 0x2A7634u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2A7634u, 0x127220u, 0x127228u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
   set(a "label_127228:")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativeRemainingRangeAfter(rdram,GPR_U32(ctx,17),GPR_U32(ctx,2),0x127220u);")
   set(a [=[    ctx->pc = 0x2A7634u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2A7634u, 0x1273F4u, 0x1273FCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
   drakengard_native_replace_unique(text "${a}" [=[    drakengard::nativeRemainingRangeBefore(rdram,GPR_U32(ctx,17),GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),0x1273f4u);
    ctx->pc = 0x2A7634u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2A7634u, 0x1273F4u, 0x1273FCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
   set(a "label_1273fc:")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativeRemainingRangeAfter(rdram,GPR_U32(ctx,17),GPR_U32(ctx,2),0x1273f4u);")
   set(a [=[    ctx->pc = 0x2A7634u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2A7634u, 0x127408u, 0x127410u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
   drakengard_native_replace_unique(text "${a}" [=[    drakengard::nativeRemainingRangeBefore(rdram,GPR_U32(ctx,17),GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),0x127408u);
    ctx->pc = 0x2A7634u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2A7634u, 0x127408u, 0x127410u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
   set(a "label_127410:")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativeRemainingRangeAfter(rdram,GPR_U32(ctx,17),GPR_U32(ctx,2),0x127408u);")
   set(a "    ctx->pc = 0x12720Cu;")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativePairFirstPrepare(rdram,GPR_U32(ctx,17),GPR_U32(ctx,4),GPR_U32(ctx,5));")
   set(a "label_127214:\n    // 0x127214: 0x200202d  daddu       $a0, $s0, $zero\n    ctx->pc = 0x127214u;")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativePairFirstBuilt(rdram,GPR_U32(ctx,17),GPR_U32(ctx,2));")
   set(a "    ctx->pc = 0x127230u;")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativeRange10FinishBegin(rdram,GPR_U32(ctx,17));")
   set(a "    ctx->pc = 0x1273E0u;")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativeRange10FinishClose(rdram,GPR_U32(ctx,17),GPR_U32(ctx,7),GPR_U32(ctx,3));")
   set(a [=[    ctx->pc = 0x2A7634u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2A7634u, 0x1273F4u, 0x1273FCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
   drakengard_native_replace_unique(text "${a}" [=[    drakengard::nativePairEmpty12Prepare(rdram,GPR_U32(ctx,17),GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6));
    ctx->pc = 0x2A7634u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2A7634u, 0x1273F4u, 0x1273FCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
   set(a "label_1273fc:")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativePairEmpty12Close(rdram,GPR_U32(ctx,17),GPR_U32(ctx,2));")
   set(a "    ctx->pc = 0x1273e8u;")
   drakengard_native_replace_unique(text "${a}" "${a}\n    drakengard::nativeRange10FinishEnd(rdram,GPR_U32(ctx,17),GPR_U32(ctx,2));")
  elseif(name STREQUAL "fn_00127070_0x127070.cpp")
   file(READ "${source}" text)
   set(a [=[    ctx->pc = 0x2FDCB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2FDCB0u, 0x1270B8u, 0x1270C0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
   drakengard_native_replace_unique(text "${a}" [=[    if(drakengard::nativeEmptyRange02Enabled()&&GPR_U32(ctx,4)==0x1000a000u&&!(READ32(0x1000a000u)&0x100u)&&!(READ32(0x10009000u)&0x100u)&&!(READ32(0x10003c00u)&0x1f000003u)&&!(drakengard::vif1ReadVpuStat(ctx->vu0_vpu_stat)&0x100u)&&drakengard::nativePairTryEmpty02(rdram,GPR_U32(ctx,16),GPR_U32(ctx,5))){WRITE32(ADD32(GPR_U32(ctx,16),0x19cu),1u);ctx->pc=0x1270C8u;goto label_1270c8;}
    ctx->pc = 0x2FDCB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2FDCB0u, 0x1270B8u, 0x1270C0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
   set(a [=[    ctx->pc = 0x2FDCB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2FDCB0u, 0x1270D4u, 0x1270DCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
   drakengard_native_replace_unique(text "${a}" [=[    if(drakengard::nativeTerrainPairedDirectEnabled()&&GPR_U32(ctx,4)==0x10009000u&&!(READ32(0x10009000u)&0x100u)&&!(READ32(0x10003c00u)&0x1f000003u)&&!(drakengard::vif1ReadVpuStat(ctx->vu0_vpu_stat)&0x100u)&&drakengard::nativePairTryFirst(rdram,GPR_U32(ctx,16),GPR_U32(ctx,5))){ctx->pc=0x1270DCu;goto label_1270dc;}
    if(drakengard::nativeEmptyRange02Enabled()&&drakengard::nativeTerrainPairedTicket.requiresFirstAfterEmpty02())throw std::runtime_error("empty range0 continuation lost paired native first");
    ctx->pc = 0x2FDCB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2FDCB0u, 0x1270D4u, 0x1270DCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
   set(a [=[    ctx->pc = 0x2FDCB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2FDCB0u, 0x1270E0u, 0x1270E8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
   drakengard_native_replace_unique(text "${a}" [=[    if(drakengard::nativeActorSlot79Enabled()&&GPR_U32(ctx,4)==0x1000a000u&&!(READ32(0x1000a000u)&0x100u)&&!(READ32(0x10009000u)&0x100u)&&!(READ32(0x10003c00u)&0x1f000003u)&&!(drakengard::vif1ReadVpuStat(ctx->vu0_vpu_stat)&0x100u)&&drakengard::nativePairTrySlot79(rdram,GPR_U32(ctx,16),GPR_U32(ctx,5))){WRITE32(ADD32(GPR_U32(ctx,16),0x19cu),3u);ctx->pc=0x1270F0u;goto label_1270f0;}
    ctx->pc = 0x2FDCB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2FDCB0u, 0x1270E0u, 0x1270E8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
   set(a [=[    ctx->pc = 0x2FDCB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2FDCB0u, 0x12710Cu, 0x127114u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
   drakengard_native_replace_unique(text "${a}" [=[    if(drakengard::nativeTerrainRange10DirectEnabled()&&GPR_U32(ctx,4)==0x10009000u&&!(READ32(0x10009000u)&0x100u)&&!(READ32(0x10003c00u)&0x1f000003u)&&!(drakengard::vif1ReadVpuStat(ctx->vu0_vpu_stat)&0x100u)&&drakengard::nativeRange10TryOmit(rdram,GPR_U32(ctx,16),GPR_U32(ctx,5))){ctx->pc=0x127114u;goto label_127114;}
    if(drakengard::nativeTerrainPairedDirectEnabled()&&drakengard::nativeTerrainPairedTicket.mandatory())throw std::runtime_error("paired terrain source lost before second native completion");
    ctx->pc = 0x2FDCB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2FDCB0u, 0x12710Cu, 0x127114u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
   set(a "label_127114:")
   drakengard_native_replace_unique(text "${a}" [=[label_127114:
    if(!(READ32(0x1000a000u)&0x100u)&&drakengard::nativePairTryEmpty12(rdram,GPR_U32(ctx,16))){WRITE32(ADD32(GPR_U32(ctx,16),0x19cu),6u);ctx->pc=0x127120u;goto label_127120;}]=])
   set(a "    ctx->pc = 0x12714cu;\n    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), 1));")
   drakengard_native_replace_unique(text "${a}" "    ctx->pc = 0x12714cu;\n    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), drakengard::nativeRange10StageIncrement(rdram,GPR_U32(ctx,16),GPR_U32(ctx,2))));")
  else()
   set(use_unit FALSE)
  endif()
  if(use_unit)
   set(path "${CMAKE_BINARY_DIR}/guest_native_terrain_range10/${name}")
   file(CONFIGURE OUTPUT "${path}" CONTENT "#include \"${header}\"\n${text}" @ONLY)
   list(APPEND prepared "${path}")
   math(EXPR matches "${matches}+1")
  else()
   list(APPEND prepared "${source}")
  endif()
 endforeach()
 if(NOT matches EQUAL 13)
  message(FATAL_ERROR "Native terrain range10 requires 13 exact source units, found ${matches}")
 endif()
 set(${source_variable} "${prepared}" PARENT_SCOPE)
endfunction()



