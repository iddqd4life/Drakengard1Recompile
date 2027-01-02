include_guard(GLOBAL)
function(drakengard_apply_modal_solid_cut variable name)
 set(text "${${variable}}")
 if(name STREQUAL "fn_002C1624_0x2c1624.cpp")
  set(a [=[    // 0x2c1670: 0x3c190050  lui         $t9, 0x50
    ctx->pc = 0x2c1670u;]=])
  drakengard_native_replace_unique(text "${a}" [=[    // 0x2c1670: 0x3c190050  lui         $t9, 0x50
    ctx->pc = 0x2c1670u;
    if(drakengard::nativeTitleModalSolidSourceRequested()){
        std::array<uint32_t,32> g{};for(unsigned i=0;i<32;++i)g[i]=GPR_U32(ctx,i);
        if(drakengard::nativeTitleSolidTryDirect(rdram,g,GPR_U64(ctx,2),GPR_U64(ctx,15))){
            // Actual original scattered saved-register restores and V0=T7 only.
            ctx->pc=0x2c1dbcu;SET_GPR_U64(ctx,16,READ64(ADD32(GPR_U32(ctx,29),0)));
            ctx->pc=0x2c1dc4u;SET_GPR_U64(ctx,17,READ64(ADD32(GPR_U32(ctx,29),8)));
            ctx->pc=0x2c1dccu;SET_GPR_U64(ctx,2,GPR_U64(ctx,15));
            ctx->pc=0x2c1dd0u;SET_GPR_U64(ctx,31,READ64(ADD32(GPR_U32(ctx,29),16)));
            goto native_title_solid_original_return;
        }
    }]=])
  set(a [=[    // 0x2c1de4: 0x3e00008  jr          $ra
    ctx->pc = 0x2C1DE4u;]=])
  drakengard_native_replace_unique(text "${a}" "native_title_solid_original_return:\n${a}")
 elseif(name STREQUAL "fn_002EEBD8_0x2eebd8.cpp")
  set(a "label_2eefdc:")
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleModalSolidSourceRequested()){drakengard::nativeTitleSolidDirectResume(rdram,0x2eefdcu,GPR_U32(ctx,29),GPR_U32(ctx,31),GPR_U32(ctx,19),GPR_U64(ctx,2),GPR_U64(ctx,16),GPR_U64(ctx,17));drakengard::hardNativeRequireHealthy();}")
  set(a "label_2eefec:")
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleModalSolidSourceRequested()){drakengard::nativeTitleSolidDirectContinuation(rdram,0x2eefecu,GPR_U32(ctx,29),GPR_U32(ctx,19),GPR_U64(ctx,2));drakengard::hardNativeRequireHealthy();}")
  set(a "label_2ef048:")
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleModalSolidSourceRequested()){drakengard::nativeTitleSolidDirectContinuation(rdram,0x2ef048u,GPR_U32(ctx,29),GPR_U32(ctx,19),GPR_U64(ctx,2),GPR_U64(ctx,5),GPR_U64(ctx,16));drakengard::hardNativeRequireHealthy();}")
  set(a "label_2ef0ac:")
  drakengard_native_replace_unique(text "${a}" "${a}\n    if(drakengard::nativeTitleModalSolidSourceRequested()){drakengard::nativeTitleSolidDirectContinuation(rdram,0x2ef0acu,GPR_U32(ctx,29),GPR_U32(ctx,19),GPR_U64(ctx,2),GPR_U64(ctx,5));drakengard::hardNativeRequireHealthy();}")
 else()
  return()
 endif()
 set(${variable} "${text}" PARENT_SCOPE)
endfunction()
