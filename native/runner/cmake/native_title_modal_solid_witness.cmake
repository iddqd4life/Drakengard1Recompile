include_guard(GLOBAL)
function(drakengard_apply_modal_solid_witness variable name header)
 set(text "${${variable}}")
 if(name STREQUAL "fn_002EEBD8_0x2eebd8.cpp")
  set(a [=[    ctx->pc = 0x2C1624u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C1624u, 0x2EEFD4u, 0x2EEFDCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
  drakengard_native_replace_unique(text "${a}" "    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().parent(rdram,drakengard::nativeMenuSolidFrameId,0x2eefd4u,GPR_U32(ctx,31),GPR_U32(ctx,29),GPR_U32(ctx,19),GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),reinterpret_cast<uintptr_t>(ctx));\n${a}")
  set(a [=[label_2eefdc:]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().resume(rdram,0x2eefdcu,GPR_U32(ctx,29),GPR_U32(ctx,31),GPR_U64(ctx,2),GPR_U32(ctx,19),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[label_2eefec:]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().continuation(rdram,0x2eefecu,GPR_U32(ctx,19),GPR_U32(ctx,16),false,reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[        // 0x2eefe8: 0xae700138  sw          $s0, 0x138($s3) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 19), 312), GPR_U32(ctx, 16));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n        if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().continuation(rdram,0x2eefe8u,GPR_U32(ctx,19),GPR_U32(ctx,16),true,reinterpret_cast<uintptr_t>(ctx));")
 elseif(name STREQUAL "fn_002EF0D0_0x2ef0d0.cpp")
  set(a [=[    ctx->pc = 0x2C1624u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C1624u, 0x2EF504u, 0x2EF50Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {]=])
  drakengard_native_replace_unique(text "${a}" "    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().parent(rdram,drakengard::nativeMenuSolidFrameId,0x2ef504u,GPR_U32(ctx,31),GPR_U32(ctx,29),GPR_U32(ctx,21),GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),reinterpret_cast<uintptr_t>(ctx));\n${a}")
  set(a [=[label_2ef50c:]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().resume(rdram,0x2ef50cu,GPR_U32(ctx,29),GPR_U32(ctx,31),GPR_U64(ctx,2),GPR_U32(ctx,21),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[label_2ef51c:]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().continuation(rdram,0x2ef51cu,GPR_U32(ctx,21),GPR_U32(ctx,16),false,reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[        // 0x2ef518: 0xaeb00138  sw          $s0, 0x138($s5) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 21), 312), GPR_U32(ctx, 16));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n        if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().continuation(rdram,0x2ef518u,GPR_U32(ctx,21),GPR_U32(ctx,16),true,reinterpret_cast<uintptr_t>(ctx));")
 elseif(name STREQUAL "fn_002C1624_0x2c1624.cpp")
  set(a [=[    // 0x2c1624: 0x27bdffe0  addiu       $sp, $sp, -0x20
    ctx->pc = 0x2c1624u;]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().entry(rdram,GPR_U32(ctx,31),GPR_U32(ctx,29),GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    // 0x2c1670: 0x3c190050  lui         $t9, 0x50
    ctx->pc = 0x2c1670u;]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().updated(rdram,GPR_U32(ctx,29),GPR_U32(ctx,31),GPR_U32(ctx,16),GPR_U32(ctx,17),GPR_U64(ctx,2),GPR_U64(ctx,15),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c18ecu;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[1], sizeof(bits)); SET_GPR_U32(ctx, 2, bits); }]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().fpu(0x2c18ecu,std::bit_cast<uint32_t>(ctx->f[0]),GPR_U32(ctx,2),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1910u;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[1], sizeof(bits)); SET_GPR_U32(ctx, 2, bits); }]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().fpu(0x2c1910u,std::bit_cast<uint32_t>(ctx->f[0]),GPR_U32(ctx,2),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1a60u;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[1], sizeof(bits)); SET_GPR_U32(ctx, 2, bits); }]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().fpu(0x2c1a60u,std::bit_cast<uint32_t>(ctx->f[0]),GPR_U32(ctx,2),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1a84u;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[1], sizeof(bits)); SET_GPR_U32(ctx, 2, bits); }]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().fpu(0x2c1a84u,std::bit_cast<uint32_t>(ctx->f[0]),GPR_U32(ctx,2),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1bf8u;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[1], sizeof(bits)); SET_GPR_U32(ctx, 2, bits); }]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().fpu(0x2c1bf8u,std::bit_cast<uint32_t>(ctx->f[0]),GPR_U32(ctx,2),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1c1cu;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[1], sizeof(bits)); SET_GPR_U32(ctx, 2, bits); }]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().fpu(0x2c1c1cu,std::bit_cast<uint32_t>(ctx->f[0]),GPR_U32(ctx,2),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1c64u;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[1], sizeof(bits)); SET_GPR_U32(ctx, 2, bits); }]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().fpu(0x2c1c64u,std::bit_cast<uint32_t>(ctx->f[0]),GPR_U32(ctx,2),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1c88u;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[1], sizeof(bits)); SET_GPR_U32(ctx, 2, bits); }]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().fpu(0x2c1c88u,std::bit_cast<uint32_t>(ctx->f[0]),GPR_U32(ctx,2),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1720u;
    WRITE64(ADD32(GPR_U32(ctx, 4), 4294967280), GPR_U64(ctx, 7));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().write64(rdram,0x2c1720u,ADD32(GPR_U32(ctx,4),4294967280u),GPR_U64(ctx,7),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c17b4u;
    WRITE64(ADD32(GPR_U32(ctx, 2), 4294967280), GPR_U64(ctx, 3));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().write64(rdram,0x2c17b4u,ADD32(GPR_U32(ctx,2),4294967280u),GPR_U64(ctx,3),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1848u;
    WRITE64(ADD32(GPR_U32(ctx, 2), 4294967280), GPR_U64(ctx, 3));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().write64(rdram,0x2c1848u,ADD32(GPR_U32(ctx,2),4294967280u),GPR_U64(ctx,3),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c18e0u;
    WRITE64(ADD32(GPR_U32(ctx, 7), 16), GPR_U64(ctx, 2));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().write64(rdram,0x2c18e0u,ADD32(GPR_U32(ctx,7),16u),GPR_U64(ctx,2),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1904u;
    WRITE64(ADD32(GPR_U32(ctx, 7), 24), GPR_U64(ctx, 2));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().write64(rdram,0x2c1904u,ADD32(GPR_U32(ctx,7),24u),GPR_U64(ctx,2),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1928u;
    WRITE64(ADD32(GPR_U32(ctx, 7), 32), GPR_U64(ctx, 5));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().write64(rdram,0x2c1928u,ADD32(GPR_U32(ctx,7),32u),GPR_U64(ctx,5),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c19c0u;
    WRITE64(ADD32(GPR_U32(ctx, 2), 4294967280), GPR_U64(ctx, 3));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().write64(rdram,0x2c19c0u,ADD32(GPR_U32(ctx,2),4294967280u),GPR_U64(ctx,3),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1a54u;
    WRITE64(ADD32(GPR_U32(ctx, 6), 16), GPR_U64(ctx, 3));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().write64(rdram,0x2c1a54u,ADD32(GPR_U32(ctx,6),16u),GPR_U64(ctx,3),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1a78u;
    WRITE64(ADD32(GPR_U32(ctx, 6), 24), GPR_U64(ctx, 2));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().write64(rdram,0x2c1a78u,ADD32(GPR_U32(ctx,6),24u),GPR_U64(ctx,2),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1a9cu;
    WRITE64(ADD32(GPR_U32(ctx, 6), 32), GPR_U64(ctx, 5));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().write64(rdram,0x2c1a9cu,ADD32(GPR_U32(ctx,6),32u),GPR_U64(ctx,5),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1b50u;
    WRITE64(ADD32(GPR_U32(ctx, 2), 4294967280), GPR_U64(ctx, 3));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().write64(rdram,0x2c1b50u,ADD32(GPR_U32(ctx,2),4294967280u),GPR_U64(ctx,3),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1becu;
    WRITE64(ADD32(GPR_U32(ctx, 7), 16), GPR_U64(ctx, 3));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().write64(rdram,0x2c1becu,ADD32(GPR_U32(ctx,7),16u),GPR_U64(ctx,3),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1c10u;
    WRITE64(ADD32(GPR_U32(ctx, 7), 24), GPR_U64(ctx, 2));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().write64(rdram,0x2c1c10u,ADD32(GPR_U32(ctx,7),24u),GPR_U64(ctx,2),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1c34u;
    WRITE64(ADD32(GPR_U32(ctx, 7), 32), GPR_U64(ctx, 2));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().write64(rdram,0x2c1c34u,ADD32(GPR_U32(ctx,7),32u),GPR_U64(ctx,2),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1c58u;
    WRITE64(ADD32(GPR_U32(ctx, 7), 40), GPR_U64(ctx, 3));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().write64(rdram,0x2c1c58u,ADD32(GPR_U32(ctx,7),40u),GPR_U64(ctx,3),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1c7cu;
    WRITE64(ADD32(GPR_U32(ctx, 7), 48), GPR_U64(ctx, 5));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().write64(rdram,0x2c1c7cu,ADD32(GPR_U32(ctx,7),48u),GPR_U64(ctx,5),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1ca0u;
    WRITE64(ADD32(GPR_U32(ctx, 7), 56), GPR_U64(ctx, 6));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().write64(rdram,0x2c1ca0u,ADD32(GPR_U32(ctx,7),56u),GPR_U64(ctx,6),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1cdcu;
    WRITE64(ADD32(GPR_U32(ctx, 6), 0), GPR_U64(ctx, 2));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().write64(rdram,0x2c1cdcu,ADD32(GPR_U32(ctx,6),0u),GPR_U64(ctx,2),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1ce4u;
    WRITE64(ADD32(GPR_U32(ctx, 2), 8), GPR_U64(ctx, 0));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().write64(rdram,0x2c1ce4u,ADD32(GPR_U32(ctx,2),8u),GPR_U64(ctx,0),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1ddcu;
    WRITE32(ADD32(GPR_U32(ctx, 5), 4294966632), GPR_U32(ctx, 4));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().pointer(rdram,0x2c1ddcu,ADD32(GPR_U32(ctx,5),4294966632u),GPR_U32(ctx,4),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    ctx->pc = 0x2c1de0u;
    WRITE32(ADD32(GPR_U32(ctx, 3), 4294966628), GPR_U32(ctx, 6));]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().pointer(rdram,0x2c1de0u,ADD32(GPR_U32(ctx,3),4294966628u),GPR_U32(ctx,6),reinterpret_cast<uintptr_t>(ctx));")
  set(a [=[    // 0x2c1de4: 0x3e00008  jr          $ra
    ctx->pc = 0x2C1DE4u;]=])
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleSolidWitnessEnabled())drakengard::nativeTitleSolidWitness().leafReturn(rdram,GPR_U32(ctx,29),GPR_U32(ctx,31),GPR_U64(ctx,2),reinterpret_cast<uintptr_t>(ctx));")
 else()
  return()
 endif()
 set(text "#include \"${header}\"\n${text}")
 set(${variable} "${text}" PARENT_SCOPE)
endfunction()
