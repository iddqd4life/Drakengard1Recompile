include_guard(GLOBAL)

function(drakengard_native_replace_unique variable anchor replacement)
    set(text "${${variable}}")
    string(FIND "${text}" "${anchor}" position)
    if(position LESS 0)
        message(FATAL_ERROR "Native scene diagnostic call-site anchor changed: ${anchor}")
    endif()
    math(EXPR next "${position}+1")
    string(SUBSTRING "${text}" ${next} -1 remainder)
    string(FIND "${remainder}" "${anchor}" duplicate)
    if(NOT duplicate LESS 0)
        message(FATAL_ERROR "Native scene diagnostic call-site anchor duplicated: ${anchor}")
    endif()
    string(REPLACE "${anchor}" "${replacement}" text "${text}")
    set(${variable} "${text}" PARENT_SCOPE)
endfunction()

function(drakengard_prepare_native_model source_variable)
    set(prepared)
    set(matches 0)
    foreach(source IN LISTS ${source_variable})
        get_filename_component(name "${source}" NAME)
        set(includes "")
        if(name STREQUAL "fn_0017C5F4_0x17c5f4.cpp")
            file(READ "${source}" text)
            # Read only actual player combo gate inputs; preserve all game state.
            foreach(combo_point IN ITEMS 17c5f4 17c9c8 17ced8 17cf48 17ce24 17ce90 17cf24)
                set(combo_actor "GPR_U32(ctx,18)")
                set(combo_candidate "0")
                set(combo_magic "0")
                set(combo_timing "GPR_U32(ctx,17)")
                if(combo_point STREQUAL "17c5f4")
                    set(combo_actor "GPR_U32(ctx,4)")
                    set(combo_candidate "GPR_U32(ctx,5)")
                    set(combo_timing "0")
                elseif(combo_point STREQUAL "17ced8")
                    set(combo_candidate "GPR_U32(ctx,16)")
                    set(combo_magic "GPR_U32(ctx,2)")
                elseif(combo_point STREQUAL "17cf48" OR combo_point STREQUAL "17ce24")
                    set(combo_candidate "GPR_U32(ctx,16)")
                endif()
                set(combo_hook "drakengard::observeEeComboWindow(rdram,0x${combo_point}u,${combo_actor},${combo_candidate},${combo_magic},${combo_timing});")
                drakengard_native_replace_unique(text "    // 0x${combo_point}:" "    ${combo_hook}\n    // 0x${combo_point}:")
            endforeach()
            set(includes "#include \"${REPO_ROOT}/native/runner/ee_finisher_probe.h\"\n")
        elseif(name STREQUAL "fn_0029DC28_0x29dc28.cpp")
            file(READ "${source}" text)
            set(anchor "    ctx->pc = 0x29dd4cu;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    drakengard::nativeActorSceneBridge.parentPreflightAuditBegin(rdram,drakengard::nativeGameRenderFrameCaptureId(),GPR_U32(ctx,29),GPR_U32(ctx,17),GPR_U32(ctx,28));\n    if(drakengard::nativeActorSceneBridge.parentPreflightTryRetire(drakengard::nativeGameRenderFrameCaptureId(),GPR_U32(ctx,29),GPR_U32(ctx,17))){if(drakengard::nativeActorSlot8ClosureAuditEnabled())drakengard::nativeActorSlot8ClosureAudit.retire(drakengard::nativeActorSlot8Ram(rdram),drakengard::nativeGameRenderFrameCaptureId(),GPR_U32(ctx,29),GPR_U32(ctx,17),GPR_U32(ctx,28));goto native_actor_parent_prelude_resume;}")
            set(anchor "    ctx->pc = 0x29e05cu;")
            drakengard_native_replace_unique(text "${anchor}" "native_actor_parent_prelude_resume:\n${anchor}")
            set(anchor "    ctx->pc = 0x29e244u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    drakengard::nativeActorSceneBridge.parentPreludeVerifyTail(GPR_U32(ctx,29),READ32(ADD32(GPR_U32(ctx,29),404)));")
            foreach(slot8_pc IN ITEMS 29e054 29e46c)
                set(slot8_hook "    ctx->pc = 0x${slot8_pc}u;")
                drakengard_native_replace_unique(text "${slot8_hook}" "${slot8_hook}\n    if(drakengard::nativeActorSlot8ClosureAuditEnabled())drakengard::nativeActorSlot8ClosureAudit.link(drakengard::nativeActorSlot8Ram(rdram),drakengard::nativeGameRenderFrameCaptureId(),ctx->pc,GPR_U32(ctx,29),GPR_U32(ctx,17),GPR_U32(ctx,28),ADD32(GPR_U32(ctx,2),8u),GPR_U32(ctx,4));")
            endforeach()
            drakengard_native_replace_unique(text "    ctx->pc = 0x29E49Cu;" "    ctx->pc = 0x29E49Cu;\n    drakengard::nativeActorSceneBridge.parentPreflightAuditEnd(rdram,drakengard::nativeGameRenderFrameCaptureId(),GPR_U32(ctx,29),GPR_U32(ctx,31));\n    if(drakengard::nativeActorSlot8ClosureAuditEnabled())drakengard::nativeActorSlot8ClosureAudit.leave(drakengard::nativeActorSlot8Ram(rdram),drakengard::nativeGameRenderFrameCaptureId(),GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    ctx->pc = 0x29E214u;\n    SET_GPR_U32(ctx, 31, 0x29E21Cu);")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x29E214u;\n    drakengard::nativeGameRenderTraceDraw(drakengard::NativeGameRenderDrawKind::Actor);\n    drakengard::traceNativeEngineCall(drakengard::nativeGameRenderFrameId(),ctx->pc,\"actor_draw\",GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),GPR_U32(ctx,7),GPR_U32(ctx,29),GPR_U32(ctx,31));\n    drakengard::captureNativeModelFeed(rdram,{ctx->pc,GPR_U32(ctx,29),GPR_U32(ctx,17),GPR_U32(ctx,22),GPR_U32(ctx,20)});\n    drakengard::traceNativeActorDraw(rdram,{ctx->pc,GPR_U32(ctx,29),GPR_U32(ctx,17),GPR_U32(ctx,18),GPR_U32(ctx,22),GPR_U32(ctx,20)});\n    { bool nativeActorDirect=false; uint32_t nativeActorDirectModelFlags=0; bool nativeActorDirectRect=false; drakengard::NativeActorOffscreenOmission nativeActorDirectOffscreen{};\n    if(drakengard::nativeGameRenderFrameCaptureId()) drakengard::nativeActorSceneBridge.capture(rdram,{ctx->pc,GPR_U32(ctx,29),GPR_U32(ctx,17),GPR_U32(ctx,18),GPR_U32(ctx,22),GPR_U32(ctx,20)},GPR_U32(ctx,28),&nativeActorDirect,&nativeActorDirectModelFlags,&nativeActorDirectRect,&nativeActorDirectOffscreen);\n    SET_GPR_U32(ctx, 31, 0x29E21Cu);")
            set(anchor [=[    ctx->pc = 0x2983E8u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2983E8u, 0x29E214u, 0x29E21Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x29E21Cu;]=])
            drakengard_native_replace_unique(text "${anchor}" [=[    if(drakengard::nativeActorSlot8ClosureAuditEnabled())drakengard::nativeActorSlot8ClosureAudit.group(drakengard::nativeActorSlot8Ram(rdram),drakengard::nativeGameRenderFrameCaptureId(),GPR_U32(ctx,29),GPR_U32(ctx,17),GPR_U32(ctx,18),GPR_U32(ctx,22),GPR_U32(ctx,20),nativeActorDirect);
    drakengard::nativeActorSceneBridge.parentPreludeRequireGroup(drakengard::nativeGameRenderFrameCaptureId(),GPR_U32(ctx,29),GPR_U32(ctx,17),nativeActorDirect);
    if(nativeActorDirect) {
        // fn2a0ac0's authored RAM bias remains visible to later original
        // setup; native special shader consumes the exact scalar instead of
        // executing its VU-memory copy or original graphics generation.
        if(nativeActorDirectModelFlags==0x1800u) WRITE32(drakengard::NativeActorSpecialProjectionBiasAddress,drakengard::NativeActorSpecialProjectionBiasBits);
        if(nativeActorDirectOffscreen) drakengard::noteNativeActorOffscreenDirect(drakengard::nativeGameRenderFrameCaptureId(),nativeActorDirectOffscreen);
        else drakengard::noteNativeActorDirect(drakengard::nativeGameRenderFrameCaptureId(),nativeActorDirectModelFlags,nativeActorDirectRect);
        // Call ABI: the JAL link and delay slot already executed; no guest
        // draw/packet allocation/SPR DMA is started, so no fake completion.
        ctx->pc = 0x29E21Cu;
    } else {
        ctx->pc = 0x2983E8u;
        if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2983E8u, 0x29E214u, 0x29E21Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
            return;
        }
        ctx->pc = 0x29E21Cu;
    }
    }]=])
            set(includes "#include \"${REPO_ROOT}/native/runner/native_model_feed.h\"\n#include \"${REPO_ROOT}/native/runner/native_actor_trace.h\"\n#include \"${REPO_ROOT}/native/runner/native_actor_scene_bridge.h\"\n#include \"${REPO_ROOT}/native/runner/native_actor_slot8_source.h\"\n")
        elseif(name STREQUAL "fn_001A0154_0x1a0154.cpp" OR name STREQUAL "fn_001F51A0_0x1f51a0.cpp")
            file(READ "${source}" text)
            if(name STREQUAL "fn_001A0154_0x1a0154.cpp")
                set(pc "1a0154")
            else()
                set(pc "1f51a0")
            endif()
            set(anchor "    ctx->pc = 0x${pc}u;\n    SET_GPR_S32(ctx, 29,")
            drakengard_native_replace_unique(text "${anchor}" "    ctx->pc = 0x${pc}u;\n    drakengard::nativeHitAuthoredCall(0x${pc}u,GPR_U32(ctx,31),GPR_U32(ctx,5),GPR_U32(ctx,6),GPR_U32(ctx,7));\n    SET_GPR_S32(ctx, 29,")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_hit_source_receipt.h\"\n")
        elseif(name STREQUAL "fn_002473EC_0x2473ec.cpp")
            file(READ "${source}" text)
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x247610u;
    SET_GPR_S32(ctx, 20, (int32_t)ADD32(GPR_U32(ctx, 20), 1));]=] [=[    ctx->pc = 0x247610u;
    drakengard::nativeHitSourceReceipt(rdram,GPR_U32(ctx,17),GPR_U32(ctx,18),GPR_U32(ctx,21),GPR_U32(ctx,16),GPR_U32(ctx,20));
    SET_GPR_S32(ctx, 20, (int32_t)ADD32(GPR_U32(ctx, 20), 1));]=])
            set(includes "#include \"${REPO_ROOT}/native/runner/native_hit_source_receipt.h\"\n")
        elseif(name STREQUAL "fn_0021CE34_0x21ce34.cpp")
            file(READ "${source}" text)
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x21ce34u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967168));]=] [=[    ctx->pc = 0x21ce34u;
    if(drakengard::nativeParticleLinesEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeParticleLineCollector.spriteInput(id,rdram?std::span<const uint8_t>(rdram,0x2000000):std::span<const uint8_t>{},GPR_U32(ctx,4),GPR_U32(ctx,28));
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967168));]=])
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x21d3ccu;
    WRITE64(ADD32(GPR_U32(ctx, 3), 0), GPR_U64(ctx, 2));]=] [=[    ctx->pc = 0x21d3ccu;
    if(drakengard::nativeParticleLinesEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())if(auto ordinal=drakengard::nativeParticleLineCollector.spriteSeal(id,GPR_U32(ctx,20)))drakengard::nativeHudOtLive.appendParticle(*ordinal,ctx->pc);
    WRITE64(ADD32(GPR_U32(ctx, 3), 0), GPR_U64(ctx, 2));]=])
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x21D4E0u;
    {]=] [=[    ctx->pc = 0x21D4E0u;
    if(drakengard::nativeParticleLinesEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeParticleLineCollector.spriteLeave(id);
    {]=])
            set(includes "#include \"${REPO_ROOT}/native/runner/native_game_render_trace.h\"\n#include \"${REPO_ROOT}/native/runner/native_particle_lines.h\"\n")
        elseif(name STREQUAL "fn_0033F4EC_0x33f4ec.cpp")
            file(READ "${source}" text)
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x33F704u;
    SET_GPR_U32(ctx, 31, 0x33F70Cu);]=] [=[    ctx->pc = 0x33F704u;
    if(drakengard::nativeLineProofEnabled()||drakengard::nativeBillboardDirectProofEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeParticleLineCollector.lineQueueBegin(id,READ32(GPR_U32(ctx,16)+0xa8c),READ32(GPR_U32(ctx,16)+0xa94));
    SET_GPR_U32(ctx, 31, 0x33F70Cu);]=])
            set(includes "#include \"${REPO_ROOT}/native/runner/native_game_render_trace.h\"\n#include \"${REPO_ROOT}/native/runner/native_particle_lines.h\"\n")
        elseif(name STREQUAL "fn_0023E4C4_0x23e4c4.cpp")
            file(READ "${source}" text)
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x23e52cu;
    SET_GPR_S32(ctx, 7, (int32_t)((uint32_t)80 << 16));]=] [=[    ctx->pc = 0x23e52cu;
    if(drakengard::nativeParticleLinesEnabled()&&drakengard::nativeLineProofEnabled()&&rdram&&READ32(GPR_U32(ctx,29)+24)==0x23e4acu)if(auto id=drakengard::nativeGameRenderFrameCaptureId()){
        const auto queue=GPR_U32(ctx,18),emitter=GPR_U32(ctx,16),points=READ32(GPR_U32(ctx,28)-0x21a0u)+0xc80u;
        std::array<float,32> axes{};for(unsigned i=0;i<8;i++)_mm_storeu_ps(axes.data()+4*i,ctx->vu0_vf[12+i]);
        const auto key=READ32(GPR_U32(ctx,17)+0xec);if(auto ordinal=drakengard::nativeParticleLineCollector.lineDirectPrepare(id,std::span<const uint8_t>(rdram,0x2000000),emitter,points,queue,GPR_U32(ctx,2),std::bit_cast<float>(key),axes.data())){
            // Typed sidecar reserves real ordinal/sort key only. No DMA address/tag or packet cursor.
            const auto row=READ32(queue+12)+*ordinal*16;WRITE64(row,0);WRITE32(row+8,key);WRITE16(queue+8,*ordinal+1);SET_GPR_S32(ctx,2,1);ctx->pc=0x23E6D0u;goto label_23e6d0;
        }
    }
    SET_GPR_S32(ctx, 7, (int32_t)((uint32_t)80 << 16));]=])
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x23e590u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 8) + (uint64_t)GPR_U64(ctx, 0));]=] [=[    ctx->pc = 0x23e590u;
    if(drakengard::nativeParticleLinesEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId()) {
        const auto emitter=GPR_U32(ctx,16),material=READ32(emitter+0x28u);
        std::array<float,32> axes{};for(unsigned i=0;i<8;i++)_mm_storeu_ps(axes.data()+4*i,ctx->vu0_vf[12+i]);
        drakengard::nativeParticleLineCollector.input(id,emitter,GPR_U32(ctx,11),GPR_U32(ctx,18),GPR_U32(ctx,8),READ32(emitter+0x1cu),material<256u?READ64(0x46a3a0u+material*8u):~uint64_t(0),axes.data(),[&](uint32_t a){return READ64(a);});
    }
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 8) + (uint64_t)GPR_U64(ctx, 0));]=])
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x23E6C8u;
    SET_GPR_U32(ctx, 31, 0x23E6D0u);]=] [=[    ctx->pc = 0x23E6C8u;
    if(drakengard::nativeParticleLinesEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId()){
        const auto queue=GPR_U32(ctx,4);const auto ordinal=READ16(queue+8u);const auto qwc=GPR_U32(ctx,6);
        drakengard::nativeParticleLineCollector.commit(id,queue,ordinal,GPR_U32(ctx,13),READ32(queue+12u)!=0 && uint32_t(ordinal)+(qwc>>16)<READ16(queue+10u));
    }
    SET_GPR_U32(ctx, 31, 0x23E6D0u);]=])
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x23E6E0u;
    {]=] [=[    ctx->pc = 0x23E6E0u;
    if(drakengard::nativeParticleLinesEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeParticleLineCollector.leafEnd(id);
    {]=])
            set(includes "#include \"${REPO_ROOT}/native/runner/native_game_render_trace.h\"\n#include \"${REPO_ROOT}/native/runner/native_particle_lines.h\"\n")
        elseif(name STREQUAL "fn_00235D28_0x235d28.cpp")
            file(READ "${source}" text)
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x235e00u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 17), 12)));]=] [=[    ctx->pc = 0x235e00u;
    if(drakengard::nativeParticleLinesEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())if(drakengard::nativeParticleLineCollector.sorted(id,GPR_U32(ctx,17),GPR_U32(ctx,2),GPR_U32(ctx,20))){
        // Metadata-only native record consumed in exact original order. Do not read its tag, write a tag or advance DMA output.
        SET_GPR_S32(ctx,4,(int32_t)ADD32(GPR_U32(ctx,4),4294967295));if(GPR_U64(ctx,4)){ctx->pc=0x235DF8u;if(runtime->eeCheckpointDue())return;goto label_235df8;}ctx->pc=0x235E2Cu;goto label_235e2c;
    }
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 17), 12)));]=])
            set(includes "#include \"${REPO_ROOT}/native/runner/native_game_render_trace.h\"\n#include \"${REPO_ROOT}/native/runner/native_particle_lines.h\"\n")
        elseif(name STREQUAL "fn_002A78AC_0x2a78ac.cpp")
            file(READ "${source}" text)
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x2a78acu;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967280));]=] [=[    ctx->pc = 0x2a78acu;
    if(drakengard::nativeBillboardParticlesEnabled()&&rdram)drakengard::nativeGroundBloodRegistry.registerSource(std::span<const uint8_t>(rdram,0x2000000),GPR_U32(ctx,5));
    if(drakengard::nativeBillboardParticlesEnabled()&&drakengard::nativeEnvironmentFireProofEnabled()&&rdram)drakengard::nativeEnvironmentFireAtlas.registerSource(std::span<const uint8_t>(rdram,0x2000000),GPR_U32(ctx,5));
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967280));]=])
            set(includes "#include \"${REPO_ROOT}/native/runner/native_particle_lines.h\"\n")
        elseif(name STREQUAL "fn_0022DBC4_0x22dbc4.cpp")
            file(READ "${source}" text)
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x234D94u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x234D94u, 0x22DC50u, 0x22DC58u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x22DC58u;]=] [=[    {bool nativeGroundDirect=false;
    if(drakengard::nativeBillboardParticlesEnabled()&&rdram&&(drakengard::nativeGroundBloodDirectRequested()||drakengard::nativeGroundBloodDirectProofEnabled()))if(auto id=drakengard::nativeGameRenderFrameCaptureId())nativeGroundDirect=drakengard::nativeParticleLineCollector.groundDirectPrepare(id,std::span<const uint8_t>(rdram,0x2000000),GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),ctx->f[12]);
    if(!nativeGroundDirect){ctx->pc = 0x234D94u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x234D94u, 0x22DC50u, 0x22DC58u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }}}
    ctx->pc = 0x22DC58u;]=])
            set(includes "#include \"${REPO_ROOT}/native/runner/native_game_render_trace.h\"\n#include \"${REPO_ROOT}/native/runner/native_particle_lines.h\"\n")
        elseif(name STREQUAL "fn_00234D94_0x234d94.cpp")
            file(READ "${source}" text)
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x234df8u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)80 << 16));]=] [=[    ctx->pc = 0x234df8u;
    if(drakengard::nativeBillboardParticlesEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId()){std::array<float,16> camera{};for(unsigned i=0;i<4;i++)_mm_storeu_ps(camera.data()+4*i,ctx->vu0_vf[20+i]);drakengard::nativeParticleLineCollector.groundBegin(id,GPR_U32(ctx,30),camera);}
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)80 << 16));]=])
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x234f24u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));]=] [=[    ctx->pc = 0x234f24u;
    if(drakengard::nativeBillboardParticlesEnabled()&&rdram)if(auto id=drakengard::nativeGameRenderFrameCaptureId()){
        drakengard::NativeGroundBloodReference ref{};const bool proof=drakengard::nativeGroundBloodProofEnabled();
        if(proof)for(unsigned j=0;j<4;j++){ref.xyz[j]=READ64(0x70000070u+j*24u);ref.q[j]=std::bit_cast<float>(READ32(0x7000006cu+j*24u));}
        drakengard::nativeParticleLineCollector.groundAccept(id,std::span<const uint8_t>(rdram,0x2000000),GPR_U32(ctx,17),GPR_U32(ctx,2),GPR_U64(ctx,19),proof?&ref:nullptr);
    }
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));]=])
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x234f6cu;
    SET_GPR_U64(ctx, 18, (uint64_t)GPR_U64(ctx, 2) + (uint64_t)GPR_U64(ctx, 0));]=] [=[    ctx->pc = 0x234f6cu;
    if(drakengard::nativeBillboardParticlesEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeParticleLineCollector.groundType2(id,GPR_U32(ctx,2)!=GPR_U32(ctx,16));
    SET_GPR_U64(ctx, 18, (uint64_t)GPR_U64(ctx, 2) + (uint64_t)GPR_U64(ctx, 0));]=])
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x234FD0u;
    SET_GPR_U32(ctx, 31, 0x234FD8u);]=] [=[    ctx->pc = 0x234FD0u;
    if(drakengard::nativeBillboardParticlesEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId()){const auto q=GPR_U32(ctx,4),n=GPR_U32(ctx,6);const auto o=READ16(q+8u);drakengard::nativeParticleLineCollector.groundPreflight(id,q,o,n,READ32(q+12u)!=0&&uint32_t(o)+(n>>16)<READ16(q+10u));}
    SET_GPR_U32(ctx, 31, 0x234FD8u);]=])
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x234fd8u;
    SET_GPR_U64(ctx, 3, READ64(ADD32(GPR_U32(ctx, 29), 8)));]=] [=[    ctx->pc = 0x234fd8u;
    if(drakengard::nativeBillboardParticlesEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId()){const auto q=GPR_U32(ctx,30);drakengard::nativeParticleLineCollector.groundCommit(id,q,READ16(q+8u),GPR_U32(ctx,2)==1);}
    SET_GPR_U64(ctx, 3, READ64(ADD32(GPR_U32(ctx, 29), 8)));]=])
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x235010u;
    SET_GPR_U64(ctx, 16, READ64(ADD32(GPR_U32(ctx, 29), 16)));]=] [=[    ctx->pc = 0x235010u;
    if(drakengard::nativeBillboardParticlesEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeParticleLineCollector.groundLeave(id);
    SET_GPR_U64(ctx, 16, READ64(ADD32(GPR_U32(ctx, 29), 16)));]=])
            set(includes "#include \"${REPO_ROOT}/native/runner/native_game_render_trace.h\"\n#include \"${REPO_ROOT}/native/runner/native_particle_lines.h\"\n")
        elseif(name STREQUAL "fn_0023AE38_0x23ae38.cpp")
            file(READ "${source}" text)
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x23ae38u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967168));]=] [=[    ctx->pc = 0x23ae38u;
    if(drakengard::nativeBillboardParticlesEnabled())drakengard::nativeBillboardAtlasRegistry.registerSource(rdram?std::span<const uint8_t>(rdram,0x2000000):std::span<const uint8_t>{},GPR_U32(ctx,4),GPR_U32(ctx,6),GPR_U32(ctx,5));
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967168));]=])
            set(includes "#include \"${REPO_ROOT}/native/runner/native_game_render_trace.h\"\n#include \"${REPO_ROOT}/native/runner/native_particle_lines.h\"\n")
        elseif(name STREQUAL "fn_00238B34_0x238b34.cpp")
            file(READ "${source}" text)
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x238b34u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967232));]=] [=[    ctx->pc = 0x238b34u;
    if(drakengard::nativeBillboardParticlesEnabled()&&drakengard::nativeEnvironmentFireProofEnabled()&&GPR_U32(ctx,31)==0x22dc10u)if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeParticleLineCollector.environmentFireQueueBegin(id,GPR_U32(ctx,4),GPR_U32(ctx,5));
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967232));]=])
            set(includes "#include \"${REPO_ROOT}/native/runner/native_game_render_trace.h\"\n#include \"${REPO_ROOT}/native/runner/native_particle_lines.h\"\n")
        elseif(name STREQUAL "fn_002381F8_0x2381f8.cpp")
            file(READ "${source}" text)
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x238234u;
    SET_GPR_U32(ctx, 31, 0x23823Cu);]=] [=[    ctx->pc = 0x238234u;
    if(drakengard::nativeBillboardParticlesEnabled()&&drakengard::nativeEnvironmentFireProofEnabled()&&rdram&&(READ32(GPR_U32(ctx,29)+0x30)==0x238c04u||READ32(GPR_U32(ctx,29)+0x30)==0x238c20u))if(auto id=drakengard::nativeGameRenderFrameCaptureId()){
        const auto queue=GPR_U32(ctx,20);if(auto direct=drakengard::nativeParticleLineCollector.environmentFirePrepare(id,std::span<const uint8_t>(rdram,0x2000000),queue,GPR_U32(ctx,18),GPR_U64(ctx,21))){
            const auto row=READ32(queue+12)+direct->first*16;WRITE64(row,0);WRITE32(row+8,std::bit_cast<uint32_t>(direct->second));WRITE16(queue+8,direct->first+1);WRITE32(GPR_U32(ctx,29)+0x38,std::bit_cast<uint32_t>(ctx->f[20]));ctx->pc=0x23836Cu;goto label_23836c;
        }
    }
    SET_GPR_U32(ctx, 31, 0x23823Cu);]=])
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x238364u;
    SET_GPR_U32(ctx, 31, 0x23836Cu);]=] [=[    ctx->pc = 0x238364u;
    if(drakengard::nativeBillboardParticlesEnabled()&&drakengard::nativeEnvironmentFireProofEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId()){
        const auto queue=GPR_U32(ctx,20),record=GPR_U32(ctx,18),scratch=GPR_U32(ctx,17),vertices=GPR_U32(ctx,19);std::array<uint64_t,4> xyz{};for(unsigned i=0;i<4;i++)xyz[i]=READ64(vertices+i*8);
        drakengard::nativeParticleLineCollector.environmentFireReference(id,queue,READ16(queue+8),record,GPR_U64(ctx,21),READ32(record+0x30),ctx->f[12],READ64(scratch+0x80),READ64(scratch+0x88),xyz);
    }
    SET_GPR_U32(ctx, 31, 0x23836Cu);]=])
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x2383A0u;
    {]=] [=[    ctx->pc = 0x2383A0u;
    if(drakengard::nativeBillboardParticlesEnabled()&&drakengard::nativeEnvironmentFireProofEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeParticleLineCollector.environmentFireLeave(id);
    {]=])
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x23836cu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 20) + (uint64_t)GPR_U64(ctx, 0));]=] [=[    ctx->pc = 0x23836cu;
    if(drakengard::nativeBillboardParticlesEnabled()&&drakengard::nativeEnvironmentFireProofEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeParticleLineCollector.environmentFireCommit(id,GPR_U32(ctx,20),READ16(GPR_U32(ctx,20)+8));
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 20) + (uint64_t)GPR_U64(ctx, 0));]=])
            set(includes "#include \"${REPO_ROOT}/native/runner/native_game_render_trace.h\"\n#include \"${REPO_ROOT}/native/runner/native_particle_lines.h\"\n")
        elseif(name STREQUAL "fn_0023E984_0x23e984.cpp")
            file(READ "${source}" text)
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x23ead4u;
    SET_GPR_S32(ctx, 7, (int32_t)((uint32_t)80 << 16));]=] [=[    ctx->pc = 0x23ead4u;
    if(drakengard::nativeBillboardParticlesEnabled()&&drakengard::nativeBillboardDirectProofEnabled()&&rdram&&READ32(GPR_U32(ctx,29)+0x28)==0x23e4acu)if(auto id=drakengard::nativeGameRenderFrameCaptureId()){
        const auto queue=GPR_U32(ctx,18),emitter=GPR_U32(ctx,16),points=READ32(GPR_U32(ctx,28)-0x21a0u)+0xc80u;
        std::array<float,16> axes{};for(unsigned i=0;i<4;i++)_mm_storeu_ps(axes.data()+4*i,ctx->vu0_vf[12+i]);
        const auto key=READ32(GPR_U32(ctx,17)+0xec);const float cameraScale=std::bit_cast<float>(READ32(GPR_U32(ctx,17)+0x40));
        if(auto ordinal=drakengard::nativeParticleLineCollector.billboardDirectPrepare(id,std::span<const uint8_t>(rdram,0x2000000),emitter,points,queue,GPR_U32(ctx,2),std::bit_cast<float>(key),axes.data(),cameraScale,ctx->f[20],ctx->f[22])){
            // Same typed queue metadata as direct line. Retain the real atlas-use epilogue at 23EDE8..23EE20.
            const auto row=READ32(queue+12)+*ordinal*16;WRITE64(row,0);WRITE32(row+8,key);WRITE16(queue+8,*ordinal+1);ctx->pc=0x23EDE8u;goto label_23ede8;
        }
    }
    SET_GPR_S32(ctx, 7, (int32_t)((uint32_t)80 << 16));]=])
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x23eb5cu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 8) + (uint64_t)GPR_U64(ctx, 0));]=] [=[    ctx->pc = 0x23eb5cu;
    if(drakengard::nativeBillboardParticlesEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId()){
        std::array<float,16> axes{};for(unsigned i=0;i<4;++i)_mm_storeu_ps(axes.data()+4*i,ctx->vu0_vf[12+i]);
        drakengard::nativeParticleLineCollector.billboardInput(id,rdram?std::span<const uint8_t>(rdram,0x2000000):std::span<const uint8_t>{},GPR_U32(ctx,16),_mm_cvtss_f32(ctx->vu0_vf[29]),GPR_U32(ctx,18),GPR_U32(ctx,14),GPR_U32(ctx,8),axes.data(),[&](uint32_t a){return READ64(a);});
    }
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 8) + (uint64_t)GPR_U64(ctx, 0));]=])
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x23eca4u;
    SET_GPR_ZE32(ctx, 2, READ32(ADD32(GPR_U32(ctx, 16), 28)));]=] [=[    ctx->pc = 0x23eca4u;
    if(drakengard::nativeBillboardParticlesEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId()){
        std::array<std::array<int32_t,4>,4> corners{};
        const std::array<int,4> regs{9,8,5,10};for(unsigned i=0;i<4;++i)_mm_storeu_si128(reinterpret_cast<__m128i*>(corners[i].data()),GPR_VEC(ctx,regs[i]));
        drakengard::nativeParticleLineCollector.billboardAccept(id,GPR_U32(ctx,14),corners);
    }
    SET_GPR_ZE32(ctx, 2, READ32(ADD32(GPR_U32(ctx, 16), 28)));]=])
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x23EE40u;
    {]=] [=[    ctx->pc = 0x23EE40u;
    if(drakengard::nativeBillboardParticlesEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeParticleLineCollector.billboardLeave(id);
    {]=])
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x23EDE0u;
    SET_GPR_U32(ctx, 31, 0x23EDE8u);]=] [=[    ctx->pc = 0x23EDE0u;
    if(drakengard::nativeBillboardParticlesEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId()){
        const auto queue=GPR_U32(ctx,4);const auto ordinal=READ16(queue+8u);const auto qwc=GPR_U32(ctx,6);
        drakengard::nativeParticleLineCollector.billboardCommit(id,queue,ordinal,GPR_U32(ctx,24),READ32(queue+12u)!=0&&uint32_t(ordinal)+(qwc>>16)<READ16(queue+10u));
    }
    SET_GPR_U32(ctx, 31, 0x23EDE8u);]=])
            set(includes "#include \"${REPO_ROOT}/native/runner/native_game_render_trace.h\"\n#include \"${REPO_ROOT}/native/runner/native_particle_lines.h\"\n")
        elseif(name STREQUAL "fn_0022BCB4_0x22bcb4.cpp")
            file(READ "${source}" text)
            set(anchor "    // 0x22bcb4: 0x27bdffe0  addiu       $sp, $sp, -0x20\n    ctx->pc = 0x22bcb4u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeSkyRuntimeAssetsEnabled()&&rdram)drakengard::nativeSkyLiveSlot.prepare(std::span<const uint8_t>(rdram,0x2000000),GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,31));")
            set(anchor "    // 0x22bcf8: 0xdfb00010  ld          $s0, 0x10($sp)\n    ctx->pc = 0x22bcf8u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeSkyRuntimeAssetsEnabled()&&rdram)drakengard::nativeSkyLiveSlot.commit(std::span<const uint8_t>(rdram,0x2000000),GPR_U32(ctx,16),GPR_U32(ctx,2));")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_sky_assets.h\"\n")
        elseif(name STREQUAL "fn_001A10A8_0x1a10a8.cpp")
            file(READ "${source}" text)
            set(anchor "    // 0x1a10a8: 0x27bdfff0  addiu       $sp, $sp, -0x10\n    ctx->pc = 0x1a10a8u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeTerrainRuntimeSourceEnabled()&&rdram){const uint32_t base=GPR_U32(ctx,4); if(!drakengard::nativeTerrainSceneBridge.registerRuntimeSource(std::span<const uint8_t>(rdram,0x2000000),base))std::fprintf(stderr,\"[native-terrain-resource-reject] pc=1a10a8 base=%x\\n\",base);}")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_terrain_scene_bridge.h\"\n")
        elseif(name STREQUAL "fn_001409E8_0x1409e8.cpp" OR name STREQUAL "fn_0027F118_0x27f118.cpp")
            file(READ "${source}" text)
            if(name STREQUAL "fn_001409E8_0x1409e8.cpp")
                set(pc "1409e8")
                set(decrement "4294966880")
                set(endpc "1419D8")
                set(begin "if(auto id=drakengard::nativeGameRenderTraceBegin(ctx->pc,GPR_U32(ctx,29),GPR_U32(ctx,31))){drakengard::nativeActorSceneBridge.begin(id);drakengard::nativeFieldSceneCapture.notePrimaryScene(rdram,id,GPR_U32(ctx,4));}")
                set(finish "drakengard::nativeFieldSceneCapture.confirmTerrainlessClear(rdram);if(auto end=drakengard::nativeGameRenderTraceEnd(ctx->pc,GPR_U32(ctx,29),jumpTarget);end.id){auto& b=drakengard::nativeActorSceneBridge;const bool ok=end.matched && b.end(end.id,end.actors);if(!ok)b.abort(end.id);const auto stats=b.stats();std::fprintf(stderr,\"[native-actor-scene] frame=%llu published=%u attempted=%zu captured=%zu rejected=%zu diagnostic=%zu\\n\",(unsigned long long)end.id,unsigned(ok),stats.attempted,stats.captured,stats.rejectedCount(),stats.diagnostic);for(size_t i=0;i<stats.rejected.size();++i)if(stats.rejected[i])std::fprintf(stderr,\"[native-actor-scene] reject_reason=%zu count=%zu\\n\",i,stats.rejected[i]);}")
                set(bypass_anchor [=[label_1411d8:
    // 0x1411d8: 0x10400063  beqz        $v0, . + 4 + (0x63 << 2)
    ctx->pc = 0x1411D8u;]=])
                drakengard_native_replace_unique(text "${bypass_anchor}" "${bypass_anchor}\n    if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeFieldSceneCapture.cinematicMapBypass(rdram,id,ctx->pc,GPR_U32(ctx,31),GPR_U32(ctx,22),GPR_U32(ctx,28),GPR_U64(ctx,2));")
                set(includes "#include \"${REPO_ROOT}/native/runner/native_actor_scene_bridge.h\"\n")
            else()
                set(pc "27f118")
                set(decrement "4294967264")
                set(endpc "27F2F0")
                set(begin "drakengard::nativeGameRenderTraceBegin(ctx->pc,GPR_U32(ctx,29),GPR_U32(ctx,31));")
                set(finish "drakengard::nativeGameRenderTraceEnd(ctx->pc,GPR_U32(ctx,29),jumpTarget);")
                set(includes "#include \"${REPO_ROOT}/native/runner/native_game_render_trace.h\"\n")
            endif()
            set(anchor "    ctx->pc = 0x${pc}u;\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), ${decrement}));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x${pc}u;\n    ${begin}\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), ${decrement}));")
            set(anchor "    ctx->pc = 0x${endpc}u;\n    {\n        const uint32_t jumpTarget = GPR_U32(ctx, 31);")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n        ${finish}")
        elseif(name STREQUAL "fn_0019DE80_0x19de80.cpp")
            file(READ "${source}" text)
            set(anchor "    ctx->pc = 0x19E20Cu;\n    SET_GPR_U32(ctx, 31, 0x19E214u);")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x19E20Cu;\n    if(drakengard::nativeActorImpostorEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeActorImpostorProducer256Hook(id,GPR_U32(ctx,9),GPR_U32(ctx,10),GPR_U32(ctx,11));\n    SET_GPR_U32(ctx, 31, 0x19E214u);")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_actor_impostor_trace.h\"\n")
        elseif(name STREQUAL "fn_0019E6D8_0x19e6d8.cpp")
            file(READ "${source}" text)
            set(anchor "    ctx->pc = 0x19E994u;\n    SET_GPR_U32(ctx, 31, 0x19E99Cu);")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x19E994u;\n    if(drakengard::nativeActorImpostorEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeActorImpostorProducerHook(id,GPR_U32(ctx,9),GPR_U32(ctx,10),GPR_U32(ctx,11));\n    SET_GPR_U32(ctx, 31, 0x19E99Cu);")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_actor_impostor_trace.h\"\n")
        elseif(name STREQUAL "fn_0028F9C4_0x28f9c4.cpp")
            file(READ "${source}" text)
            set(anchor "    // 0x28f9c4: 0x27bdfde0  addiu       $sp, $sp, -0x220\n    ctx->pc = 0x28f9c4u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeActorImpostorEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeActorImpostor192ProducerHook(id,GPR_U32(ctx,31),GPR_U32(ctx,9),GPR_U32(ctx,10),GPR_U32(ctx,11));")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_actor_impostor_trace.h\"\n")
        elseif(name STREQUAL "fn_00290760_0x290760.cpp")
            file(READ "${source}" text)
            set(anchor "    // 0x290760: 0x27bdff80  addiu       $sp, $sp, -0x80\n    ctx->pc = 0x290760u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeActorImpostorEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i)regs[i]=GPR_U32(ctx,i);drakengard::nativeActorImpostor192Hook(id,rdram,0x2000000u,ctx->pc,GPR_U32(ctx,29),GPR_U32(ctx,31),regs,(false));}")
            set(anchor "    // 0x290898: 0x5440012a  bnel        $v0, $zero, . + 4 + (0x12A << 2)\n    ctx->pc = 0x290898u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeActorImpostorEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i)regs[i]=GPR_U32(ctx,i);drakengard::nativeActorImpostor192Hook(id,rdram,0x2000000u,ctx->pc,GPR_U32(ctx,29),GPR_U32(ctx,31),regs,(GPR_U64(ctx,2)!=0));}")
            set(anchor "    // 0x2908a4: 0x58400127  blezl       $v0, . + 4 + (0x127 << 2)\n    ctx->pc = 0x2908A4u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeActorImpostorEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i)regs[i]=GPR_U32(ctx,i);drakengard::nativeActorImpostor192Hook(id,rdram,0x2000000u,ctx->pc,GPR_U32(ctx,29),GPR_U32(ctx,31),regs,(GPR_S32(ctx,2)<=0));}")
            set(anchor "    // 0x290900: 0x1040010f  beqz        $v0, . + 4 + (0x10F << 2)\n    ctx->pc = 0x290900u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeActorImpostorEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i)regs[i]=GPR_U32(ctx,i);drakengard::nativeActorImpostor192Hook(id,rdram,0x2000000u,ctx->pc,GPR_U32(ctx,29),GPR_U32(ctx,31),regs,(GPR_U64(ctx,2)==0));}")
            set(anchor "    // 0x29090c: 0x5040010d  beql        $v0, $zero, . + 4 + (0x10D << 2)\n    ctx->pc = 0x29090Cu;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeActorImpostorEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i)regs[i]=GPR_U32(ctx,i);drakengard::nativeActorImpostor192Hook(id,rdram,0x2000000u,ctx->pc,GPR_U32(ctx,29),GPR_U32(ctx,31),regs,(GPR_U64(ctx,2)==0));}")
            set(anchor "    // 0x290b84: 0xdfad0020  ld          $t5, 0x20($sp)\n    ctx->pc = 0x290b84u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeActorImpostorEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i)regs[i]=GPR_U32(ctx,i);drakengard::nativeActorImpostor192Hook(id,rdram,0x2000000u,ctx->pc,GPR_U32(ctx,29),GPR_U32(ctx,31),regs,(false));}")
            set(anchor "    // 0x290d64: 0x3e00008  jr          $ra\n    ctx->pc = 0x290D64u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeActorImpostorEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i)regs[i]=GPR_U32(ctx,i);drakengard::nativeActorImpostor192Hook(id,rdram,0x2000000u,ctx->pc,GPR_U32(ctx,29),GPR_U32(ctx,31),regs,(false));}")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_actor_impostor_trace.h\"\n")
        elseif(name STREQUAL "fn_002A08A0_0x2a08a0.cpp")
            file(READ "${source}" text)
            set(anchor [=[label_2a0980:
    // 0x2a0980: 0x24638fc0  addiu       $v1, $v1, -0x7040
    ctx->pc = 0x2a0980u;]=])
            drakengard_native_replace_unique(text "${anchor}" [=[label_2a0980:
    // 0x2a0980: 0x24638fc0  addiu       $v1, $v1, -0x7040
    ctx->pc = 0x2a0980u;
    if(drakengard::nativeActorRestore256Direct(drakengard::nativeGameRenderFrameCaptureId(),rdram,GPR_U32(ctx,29),GPR_U32(ctx,31),GPR_U32(ctx,28),GPR_U32(ctx,20),GPR_U32(ctx,23),ctx->f[12],ctx->f[13])){
        ctx->pc=0x2A0A4Cu;goto label_2a0a4c;
    }]=])
            set(includes "#include \"${REPO_ROOT}/native/runner/native_actor_restore256_direct.h\"\n")
        elseif(name STREQUAL "fn_0028EF18_0x28ef18.cpp")
            file(READ "${source}" text)
            set(anchor "    ctx->pc = 0x28EFA0u;\n    SET_GPR_U32(ctx, 31, 0x28EFA8u);")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x28EFA0u;\n    if(drakengard::nativeActorImpostorEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeActorImpostorSourceHook(id,rdram,0x2000000,GPR_U32(ctx,19),GPR_U32(ctx,17),GPR_U32(ctx,16),std::bit_cast<uint32_t>(ctx->f[12]),std::bit_cast<uint32_t>(ctx->f[13]),GPR_U32(ctx,18),GPR_U32(ctx,31));\n    SET_GPR_U32(ctx, 31, 0x28EFA8u);")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_actor_impostor_trace.h\"\n")
        elseif(name STREQUAL "fn_0019EA90_0x19ea90.cpp")
            file(READ "${source}" text)
            set(anchor "    ctx->pc = 0x19EF64u;\n    {\n        const bool branch_taken_0x19ef64 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x19EF64u;\n    if(drakengard::nativeActorImpostorEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeActorImpostorAlphaGateHook(id,rdram,0x2000000,GPR_U32(ctx,28),GPR_U32(ctx,2));\n    {\n        const bool branch_taken_0x19ef64 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_actor_impostor_trace.h\"\n")
        elseif(name STREQUAL "fn_0028FEE0_0x28fee0.cpp")
            file(READ "${source}" text)
            set(anchor "    ctx->pc = 0x2900f8u;\n    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)80 << 16));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x2900f8u;\n    if(drakengard::nativeImpostorConsumerDirectEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i)regs[i]=GPR_U32(ctx,i);if(drakengard::tryNativeImpostorConsumerDirect(drakengard::nativeActorImpostorCollector,id,rdram,0x2000000u,regs)){ctx->pc=0x290730u;goto label_290730;}}\n    if(drakengard::nativeActorImpostorEnabled()&&drakengard::nativeImpostorEarlyAuditEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i)regs[i]=GPR_U32(ctx,i);drakengard::nativeImpostorEarlyAuditBegin(id,rdram,0x2000000u,regs);}\n    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)80 << 16));")
            set(anchor "    ctx->pc = 0x29072cu;\n    WRITE32(ADD32(GPR_U32(ctx, 2), 4294966628), GPR_U32(ctx, 5));")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeImpostorConsumerDirectEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::noteNativeImpostorLegacy128Closed(drakengard::nativeActorImpostorCollector,id,rdram,0x2000000u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    ctx->pc = 0x290754u;\n    {")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x290754u;\n    if(drakengard::nativeActorImpostorEnabled()&&drakengard::nativeImpostorEarlyAuditEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeImpostorEarlyAuditEnd(id,rdram,0x2000000u,GPR_U32(ctx,31),GPR_U32(ctx,29));\n    {")
            set(anchor "    ctx->pc = 0x290240u;\n    SET_GPR_U64(ctx, 3, READ64(ADD32(GPR_U32(ctx, 14), 0)));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x290240u;\n    if(drakengard::nativeActorImpostorEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeActorImpostorTextureHook(drakengard::nativeActorImpostorCollector,id,rdram,0x2000000,GPR_U32(ctx,14),GPR_U32(ctx,31));\n    SET_GPR_U64(ctx, 3, READ64(ADD32(GPR_U32(ctx, 14), 0)));")
            set(anchor "    ctx->pc = 0x29051cu;\n    SET_GPR_U64(ctx, 12, (uint64_t)GPR_U64(ctx, 6) + (uint64_t)GPR_U64(ctx, 0));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x29051cu;\n    if(drakengard::nativeActorImpostorEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeActorImpostorSpriteHook(drakengard::nativeActorImpostorCollector,id,rdram,0x2000000,GPR_U32(ctx,29),GPR_U32(ctx,30),GPR_U32(ctx,22),GPR_U32(ctx,17),GPR_U32(ctx,21),GPR_U32(ctx,18),GPR_U32(ctx,23),GPR_U32(ctx,14),GPR_U32(ctx,19),GPR_U32(ctx,20),GPR_U32(ctx,31));\n    SET_GPR_U64(ctx, 12, (uint64_t)GPR_U64(ctx, 6) + (uint64_t)GPR_U64(ctx, 0));")
            set(anchor "    ctx->pc = 0x29001Cu;\n    {\n        const bool branch_taken_0x29001c = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x29001Cu;\n    if(drakengard::nativeActorImpostorEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeActorImpostorClipGateHook(id,GPR_U32(ctx,31),0,(GPR_U64(ctx, 2) != GPR_U64(ctx, 0)),GPR_U32(ctx,2),rdram,0x02000000u,GPR_U32(ctx,29));\n    {\n        const bool branch_taken_0x29001c = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));")
            set(anchor "    ctx->pc = 0x290028u;\n    {\n        const bool branch_taken_0x290028 = (GPR_S32(ctx, 2) <= 0);")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x290028u;\n    if(drakengard::nativeActorImpostorEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeActorImpostorClipGateHook(id,GPR_U32(ctx,31),1,(GPR_S32(ctx, 2) <= 0),GPR_U32(ctx,2),rdram,0x02000000u,GPR_U32(ctx,29));\n    {\n        const bool branch_taken_0x290028 = (GPR_S32(ctx, 2) <= 0);")
            set(anchor "    ctx->pc = 0x2900ACu;\n    {\n        const bool branch_taken_0x2900ac = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x2900ACu;\n    if(drakengard::nativeActorImpostorEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeActorImpostorClipGateHook(id,GPR_U32(ctx,31),2,(GPR_U64(ctx, 2) == GPR_U64(ctx, 0)),GPR_U32(ctx,2),rdram,0x02000000u,GPR_U32(ctx,29));\n    {\n        const bool branch_taken_0x2900ac = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));")
            set(anchor "    ctx->pc = 0x2900B8u;\n    {\n        const bool branch_taken_0x2900b8 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x2900B8u;\n    if(drakengard::nativeActorImpostorEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeActorImpostorClipGateHook(id,GPR_U32(ctx,31),3,(GPR_U64(ctx, 2) == GPR_U64(ctx, 0)),GPR_U32(ctx,2),rdram,0x02000000u,GPR_U32(ctx,29));\n    {\n        const bool branch_taken_0x2900b8 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));")
            set(anchor "    ctx->pc = 0x290514u;\n    {\n        const bool branch_taken_0x290514 = (GPR_S32(ctx, 14) <= 0);")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x290514u;\n    if(drakengard::nativeActorImpostorEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeActorImpostorClipGateHook(id,GPR_U32(ctx,31),4,(GPR_S32(ctx, 14) <= 0),GPR_U32(ctx,14),rdram,0x02000000u,GPR_U32(ctx,29));\n    {\n        const bool branch_taken_0x290514 = (GPR_S32(ctx, 14) <= 0);")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_actor_impostor_trace.h\"\n")
        elseif(name STREQUAL "fn_0025279C_0x25279c.cpp" OR name STREQUAL "fn_00252DC4_0x252dc4.cpp")
            file(READ "${source}" text)
            if(name STREQUAL "fn_0025279C_0x25279c.cpp")
                set(pc "25279c")
                set(sp "-0x70")
                set(decrement "4294967184")
            else()
                set(pc "252dc4")
                set(sp "-0x20")
                set(decrement "4294967264")
            endif()
            set(anchor "    ctx->pc = 0x${pc}u;\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), ${decrement}));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x${pc}u;\n    drakengard::traceNativeTerrainCamera(rdram,ctx->pc);\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), ${decrement}));")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_terrain_trace.h\"\n")
        elseif(name STREQUAL "fn_001A1448_0x1a1448.cpp")
            file(READ "${source}" text)
            set(anchor [=[label_1a15a0:
    // 0x1a15a0: 0x1240000c  beqz        $s2, . + 4 + (0xC << 2)
    ctx->pc = 0x1A15A0u;]=])
            drakengard_native_replace_unique(text "${anchor}" [=[label_1a15a0:
    // 0x1a15a0: 0x1240000c  beqz        $s2, . + 4 + (0xC << 2)
    ctx->pc = 0x1A15A0u;
    if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeFieldSceneCapture.terrainSelection(rdram,id,ctx->pc,GPR_U32(ctx,29),GPR_U64(ctx,18));]=])
            set(includes "#include \"${REPO_ROOT}/native/runner/native_field_scene_capture.h\"\n")
        elseif(name STREQUAL "fn_00251454_0x251454.cpp")
            file(READ "${source}" text)
            set(anchor "    ctx->pc = 0x251454u;\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967216));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x251454u;\n    drakengard::nativeGameRenderTraceDraw(drakengard::NativeGameRenderDrawKind::Terrain);\n    drakengard::traceNativeEngineCall(drakengard::nativeGameRenderFrameId(),ctx->pc,\"terrain_draw\",GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),GPR_U32(ctx,7),GPR_U32(ctx,29),GPR_U32(ctx,31));\n    drakengard::traceNativeTerrainDraw(rdram,GPR_U32(ctx,5),GPR_U32(ctx,6),GPR_U32(ctx,7),GPR_U32(ctx,8));\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967216));")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_terrain_trace.h\"\n")
        elseif(name STREQUAL "fn_002A931C_0x2a931c.cpp" OR name STREQUAL "fn_002A9754_0x2a9754.cpp" OR name STREQUAL "fn_002C04C8_0x2c04c8.cpp" OR name STREQUAL "fn_002C0C28_0x2c0c28.cpp")
            file(READ "${source}" text)
            if(name STREQUAL "fn_002A931C_0x2a931c.cpp")
                set(pc "2a931c")
                set(decrement "4294967168")
                set(extra "")
            elseif(name STREQUAL "fn_002A9754_0x2a9754.cpp")
                set(pc "2a9754")
                set(decrement "4294967136")
                set(extra ",ctx->f[12],ctx->f[13]")
            elseif(name STREQUAL "fn_002C04C8_0x2c04c8.cpp")
                set(pc "2c04c8")
                set(decrement "4294967136")
                set(extra ",ctx->f[12],ctx->f[13]")
            else()
                set(pc "2c0c28")
                set(decrement "4294967152")
                set(extra ",ctx->f[12],ctx->f[13]")
            endif()
            set(anchor "    ctx->pc = 0x${pc}u;\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), ${decrement}));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x${pc}u;\n    drakengard::nativeGameRenderTraceDraw(drakengard::NativeGameRenderDrawKind::Hud);\n    drakengard::traceNativeEngineCall(drakengard::nativeGameRenderFrameId(),ctx->pc,\"hud_draw\",GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),GPR_U32(ctx,7),GPR_U32(ctx,29),GPR_U32(ctx,31));\n    if(drakengard::nativeHudTraceEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);if(drakengard::nativeSpriteDirectEnabled()&&drakengard::nativeRenderExclusive()&&rdram&&drakengard::nativeHudOtEnabled()&&drakengard::nativeGameRenderFrameCaptureId()){\n          const bool minimapGroup=drakengard::nativeHudOtLive.nativeMinimapActive();\n          auto plan=drakengard::prepareNativeSpriteDirect({rdram,0x2000000},ctx->pc,regs,ctx->pc==0x2a931cu?0.f:ctx->f[12],ctx->pc==0x2a931cu?1.f:ctx->f[13],minimapGroup);\n          if(minimapGroup&&(!plan||plan->owner!=0x2b7220u))throw std::runtime_error(\"native minimap group source rejected\");\n          if(plan&&plan->owner==drakengard::nativeHudOtLive.activeProducer()&&(plan->caller!=0x2b12f0u||drakengard::nativeFieldSceneCapture.enemyBarMarkerSourceReady(rdram,regs))){\n            if(!drakengard::nativeFieldSceneCapture.hud(rdram,ctx->pc,regs,ctx->pc==0x2a931cu?0.f:ctx->f[12],ctx->pc==0x2a931cu?1.f:ctx->f[13]))throw std::runtime_error(\"native direct sprite capture rejected\");\n            static unsigned n{};if(n++<16||n%120==0)std::fprintf(stderr,\"[native-sprite-direct] frame=%llu pc=%x owner=%x caller=%x mode=field legacy_sprite_packets=0\\n\",(unsigned long long)drakengard::nativeGameRenderFrameCaptureId(),ctx->pc,plan->owner,plan->caller);\n            if(!plan->returnRegistersUnused){SET_GPR_U64(ctx,2,plan->v0);SET_GPR_U64(ctx,3,plan->v1);}\n            const uint32_t target=GPR_U32(ctx,31);ctx->branch_pc=plan->returnPc;ctx->in_delay_slot=false;ctx->pc=target;\n            #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS\n            (void)runtime->dispatchGuestBranch(rdram,ctx,target,plan->returnPc,0u,PS2Runtime::GuestBranchKind::Return,\"JR $ra\");\n            #endif\n            return;\n          }\n        }\n        drakengard::traceNativeHudDraw(rdram,ctx->pc,regs${extra});}\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), ${decrement}));")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_hud_trace.h\"\n#include \"${REPO_ROOT}/native/runner/native_sprite_direct.h\"\n")
        elseif(name STREQUAL "fn_002A6708_0x2a6708.cpp")
            file(READ "${source}" text)
            set(anchor "    ctx->pc = 0x2a6708u;\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967216));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x2a6708u;\n    if(drakengard::nativeHudGlyphTraceEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);if(drakengard::nativeGlyphDirectEnabled()&&drakengard::nativeRenderExclusive()&&rdram&&drakengard::nativeHudOtEnabled()&&drakengard::nativeGameRenderFrameCaptureId()){\n          auto plan=drakengard::prepareNativeGlyphDirect({rdram,0x2000000},regs);\n          if(plan&&plan->owner==drakengard::nativeHudOtLive.activeProducer()&&(plan->owner==0x2bf9c8u||plan->owner==0x166530u)){\n            if(!drakengard::nativeFieldSceneCapture.directGlyphMatchesFont({rdram,0x2000000},regs)||!drakengard::nativeFieldSceneCapture.glyph(rdram,regs))throw std::runtime_error(\"native direct glyph capture rejected\");\n            static unsigned n{};if(n++<16||n%120==0)std::fprintf(stderr,\"[native-glyph-direct] frame=%llu owner=%x caller=%x mode=field legacy_glyph_packets=0\\n\",(unsigned long long)drakengard::nativeGameRenderFrameCaptureId(),plan->owner,plan->caller);\n            SET_GPR_S32(ctx,2,int32_t(plan->result));ctx->lo=plan->quotient;ctx->hi=plan->remainder;\n            const uint32_t target=GPR_U32(ctx,31);ctx->branch_pc=0x2a6becu;ctx->in_delay_slot=false;ctx->pc=target;\n            #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS\n            (void)runtime->dispatchGuestBranch(rdram,ctx,target,0x2a6becu,0u,PS2Runtime::GuestBranchKind::Return,\"JR $ra\");\n            #endif\n            return;\n          }\n        }\n        drakengard::traceNativeHudGlyph(rdram,regs);}\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967216));")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_hud_glyph_trace.h\"\n#include \"${REPO_ROOT}/native/runner/native_glyph_direct.h\"\n")
        elseif(name STREQUAL "fn_002B0CE8_0x2b0ce8.cpp")
            file(READ "${source}" text)
            set(anchor "    ctx->pc = 0x2b10f4u;\n    SET_GPR_S32(ctx, 2, (int32_t)SLL32(GPR_U32(ctx, 6), 16));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x2b10f4u;\n    if(drakengard::nativeHudEnemyBarTraceEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::traceNativeHudEnemyBar(rdram,regs);}\n    SET_GPR_S32(ctx, 2, (int32_t)SLL32(GPR_U32(ctx, 6), 16));")
            set(anchor "label_2b12f0:")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeEnemyBarSolidDirectEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i)regs[i]=GPR_U32(ctx,i);if(drakengard::nativeFieldSceneCapture.retireEnemyBarSolids(rdram,regs)){ctx->pc=0x2B1658u;goto label_2b1658;}}")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_hud_enemy_bar_trace.h\"\n")
        elseif(name STREQUAL "fn_002BAB40_0x2bab40.cpp")
            file(READ "${source}" text)
            set(anchor "    ctx->pc = 0x2bb1c0u;\n    WRITE64(ADD32(GPR_U32(ctx, 3), 24), GPR_U64(ctx, 5));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x2bb1c0u;\n    if(drakengard::nativeGameRenderFrameCaptureId()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeFieldSceneCapture.playerHealth(rdram,regs);}\n    WRITE64(ADD32(GPR_U32(ctx, 3), 24), GPR_U64(ctx, 5));")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_game_render_trace.h\"\n")
        elseif(name STREQUAL "fn_0019FE90_0x19fe90.cpp")
            file(READ "${source}" text)
            set(anchor "label_19ffd0:\n    // 0x19ffd0: 0x10400004  beqz        $v0, . + 4 + (0x4 << 2)")
            drakengard_native_replace_unique(text "${anchor}"
                "label_19ffd0:\n    if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeFieldGradientSceneCollector.gate(id,0x19ffd0u,GPR_U32(ctx,2));\n    // 0x19ffd0: 0x10400004  beqz        $v0, . + 4 + (0x4 << 2)")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_field_gradient_scene.h\"\n")
        elseif(name STREQUAL "fn_00269608_0x269608.cpp")
            file(READ "${source}" text)
            set(anchor "    ctx->pc = 0x269608u;\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967056));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x269608u;\n    if(drakengard::nativeGradientDirectEnabled() && drakengard::nativeGameRenderFrameCaptureId() && GPR_U32(ctx,31)==0x19ffe4u && GPR_U32(ctx,4)==0x486910u && GPR_U32(ctx,5)==1u && GPR_U32(ctx,28)==0x572c70u) {\n        const auto frame=drakengard::nativeGameRenderFrameCaptureId();\n        const auto ram=rdram?std::span<const uint8_t>(rdram,0x2000000):std::span<const uint8_t>{};\n        const auto plan=drakengard::prepareNativeGradientRetirement(ram,frame,ctx->pc,GPR_U32(ctx,31),GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,28));\n        if(!plan || !drakengard::nativeHudOtEnabled()) throw std::runtime_error(\"native gradient producer preflight rejected\");\n        if(!drakengard::nativeFieldGradientSceneCollector.capture(frame,ram,ctx->pc,GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,28),GPR_U32(ctx,31)) || !drakengard::nativeHudOtLive.appendNativeGradient(ctx->pc,GPR_U32(ctx,31))) throw std::runtime_error(\"native gradient semantic submission rejected\");\n        drakengard::commitNativeGradientRetirement(*plan,[&](uint32_t a,uint32_t v){WRITE32(a,v);},[&](uint32_t a,uint64_t v){WRITE64(a,v);});\n        SET_GPR_S32(ctx,2,0); SET_GPR_S32(ctx,3,10);\n        const int64_t product=int64_t(plan->finalAlphaStep)*4; ctx->lo=uint64_t(int64_t(int32_t(product)));ctx->hi=uint64_t(product>>32);ctx->f[0]=std::bit_cast<float>(uint32_t(plan->finalAlphaStep));\n        static unsigned samples{};if(samples<4u || (samples%60u)==0u) std::fprintf(stderr,\"[native-gradient-direct] frame=%llu root=%x cursor=%x next=%x slot=152 quads=40 legacy_packets=0\\n\",(unsigned long long)frame,plan->root,plan->cursor,plan->end);++samples;\n        const uint32_t target=GPR_U32(ctx,31);ctx->branch_pc=0x269890u;ctx->in_delay_slot=false;ctx->pc=target;\n        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS\n        (void)runtime->dispatchGuestBranch(rdram,ctx,target,0x269890u,0u,PS2Runtime::GuestBranchKind::Return,\"JR $ra\");\n        #endif\n        return;\n    }\n    if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeFieldGradientSceneCollector.capture(id,rdram?std::span<const uint8_t>(rdram,0x2000000):std::span<const uint8_t>{},ctx->pc,GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,28),GPR_U32(ctx,31));\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967056));")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_field_gradient_scene.h\"\n#include \"${REPO_ROOT}/native/runner/native_gradient_cutover.h\"\n#include \"${REPO_ROOT}/native/runner/native_hud_ot_live.h\"\n")
        elseif(name STREQUAL "fn_001A09E4_0x1a09e4.cpp")
            file(READ "${source}" text)
            set(anchor "    ctx->pc = 0x1a09e4u;\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967200));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x1a09e4u;\n    if(drakengard::nativeFieldBlurEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeFieldBlurCollector.gate(id,rdram?std::span<const uint8_t>(rdram,0x2000000):std::span<const uint8_t>{},ctx->pc,GPR_U32(ctx,31));\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967200));")
            set(anchor "label_1a0b74:\n    // 0x1a0b74: 0x1000000e  b           . + 4 + (0xE << 2)")
            drakengard_native_replace_unique(text "${anchor}"
                "label_1a0b74:\n    if(drakengard::nativeFieldBlurEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeFieldBlurCollector.seal(id,rdram?std::span<const uint8_t>(rdram,0x2000000):std::span<const uint8_t>{},0x1a0b74u);\n    // 0x1a0b74: 0x1000000e  b           . + 4 + (0xE << 2)")
            set(anchor "label_1a0b48:\n    // 0x1a0b48: 0x10000019  b           . + 4 + (0x19 << 2)")
            drakengard_native_replace_unique(text "${anchor}"
                "label_1a0b48:\n    if(drakengard::nativeFieldBlurEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeFieldBlurCollector.overlayReceipt(id,rdram?std::span<const uint8_t>(rdram,0x2000000):std::span<const uint8_t>{},0x1a0b48u);\n    // 0x1a0b48: 0x10000019  b           . + 4 + (0x19 << 2)")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_field_blur_scene.h\"\n")
        elseif(name STREQUAL "fn_0012D688_0x12d688.cpp")
            file(READ "${source}" text)
            set(anchor "label_12d76c:\n    // 0x12d76c: 0xc7808134  lwc1        $f0, -0x7ECC($gp)")
            drakengard_native_replace_unique(text "${anchor}"
                "label_12d76c:\n    if(drakengard::nativeFieldBlurEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeFieldBlurCollector.seal(id,rdram?std::span<const uint8_t>(rdram,0x2000000):std::span<const uint8_t>{},0x12d76cu);\n    // 0x12d76c: 0xc7808134  lwc1        $f0, -0x7ECC($gp)")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_field_blur_scene.h\"\n")
        elseif(name STREQUAL "fn_001A3754_0x1a3754.cpp")
            file(READ "${source}" text)
            set(anchor "label_1a378c:\n    // 0x1a378c: 0xc6000004  lwc1        $f0, 0x4($s0)")
            drakengard_native_replace_unique(text "${anchor}"
                "label_1a378c:\n    if(drakengard::nativeFieldBlurEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeFieldBlurCollector.seal(id,rdram?std::span<const uint8_t>(rdram,0x2000000):std::span<const uint8_t>{},0x1a378cu);\n    // 0x1a378c: 0xc6000004  lwc1        $f0, 0x4($s0)")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_field_blur_scene.h\"\n")
        elseif(name STREQUAL "fn_00233178_0x233178.cpp")
            file(READ "${source}" text)
            set(anchor "    ctx->pc = 0x233178u;\n    { uint32_t bits = GPR_U32(ctx, 0); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x233178u;\n    if(drakengard::nativeFieldBlurEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeFieldBlurCollector.wrapper(id,rdram?std::span<const uint8_t>(rdram,0x2000000):std::span<const uint8_t>{},ctx->pc,GPR_U32(ctx,31),GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),ctx->f[12]);\n    { uint32_t bits = GPR_U32(ctx, 0); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }")
            set(directAnchor [=[    ctx->pc = 0x233178u;
    if(drakengard::nativeFieldBlurEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeFieldBlurCollector.wrapper(id,rdram?std::span<const uint8_t>(rdram,0x2000000):std::span<const uint8_t>{},ctx->pc,GPR_U32(ctx,31),GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),ctx->f[12]);]=])
            drakengard_native_replace_unique(text "${directAnchor}" [=[    ctx->pc = 0x233178u;
    if(drakengard::nativeFieldBlurEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId()) {
        const auto ram=rdram?std::span<const uint8_t>(rdram,0x2000000):std::span<const uint8_t>{};const auto ra=GPR_U32(ctx,31);
        const bool ok=drakengard::nativeFieldBlurCollector.wrapper(id,ram,ctx->pc,ra,GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),ctx->f[12]);
        if(drakengard::nativeBlurDirectEnabled()&&ctx->f[12]>0.f&&GPR_U32(ctx,4)==151u&&((GPR_U32(ctx,5)<=1u&&ra==0x1a0b74u)||(GPR_U32(ctx,5)==0u&&(ra==0x12d76cu||ra==0x1a378cu)))) {
            uint32_t next{};if(!ok||!drakengard::nativeFieldBlurCollector.directLevelZero(id,ram,GPR_U32(ctx,6),next))throw std::runtime_error("native level0/level1 blur producer preflight rejected");
            WRITE32(0x4f9254u,next);
            ctx->branch_pc=0x233234u;ctx->in_delay_slot=false;ctx->pc=ra;
            #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
            (void)runtime->dispatchGuestBranch(rdram,ctx,ra,0x233234u,0u,PS2Runtime::GuestBranchKind::Return,"JR $ra");
            #endif
            return;
        }
    }]=])
            set(includes "#include \"${REPO_ROOT}/native/runner/native_field_blur_scene.h\"\n")
        elseif(name STREQUAL "fn_00231EF8_0x231ef8.cpp")
            file(READ "${source}" text)
            set(anchor "    ctx->pc = 0x231ef8u;\n    SET_GPR_U64(ctx, 12, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x231ef8u;\n    if(drakengard::nativeFieldBlurEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeFieldBlurCollector.composite(id,ctx->pc,GPR_U32(ctx,31),GPR_U64(ctx,5),GPR_U32(ctx,6),GPR_U64(ctx,7),GPR_U32(ctx,10),GPR_U32(ctx,11),GPR_U64(ctx,8),GPR_U64(ctx,9));\n    SET_GPR_U64(ctx, 12, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_field_blur_scene.h\"\n")
        elseif(name STREQUAL "fn_002328A4_0x2328a4.cpp")
            file(READ "${source}" text)
            set(anchor "    ctx->pc = 0x2328a4u;\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967216));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x2328a4u;\n    if(drakengard::nativeFieldBlurEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeFieldBlurCollector.overlayArguments(id,rdram?std::span<const uint8_t>(rdram,0x2000000):std::span<const uint8_t>{},ctx->pc,GPR_U32(ctx,31),GPR_U32(ctx,18),GPR_U32(ctx,5),GPR_U32(ctx,6));\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967216));")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_field_blur_scene.h\"\n")
        elseif(name STREQUAL "fn_00219274_0x219274.cpp")
            file(READ "${source}" text)
            set(anchor [=[    ctx->pc = 0x219274u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967280));]=])
            drakengard_native_replace_unique(text "${anchor}" [=[    ctx->pc = 0x219274u;
    if(drakengard::nativeGlareDirectEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())if(!drakengard::nativeFieldBlurCollector.glareEnter(id,std::span<const uint8_t>(rdram,0x2000000),ctx->pc,GPR_U32(ctx,4),GPR_U32(ctx,29),GPR_U32(ctx,31)))throw std::runtime_error("native glare source rejected");
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967280));]=])
            set(anchor [=[label_2192d4:
    // 0x2192d4: 0xdfbf0000  ld          $ra, 0x0($sp)]=])
            drakengard_native_replace_unique(text "${anchor}" [=[label_2192d4:
    if(drakengard::nativeGlareDirectEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())if(!drakengard::nativeFieldBlurCollector.glareReceipt(id,std::span<const uint8_t>(rdram,0x2000000),0x2192d4u,GPR_U32(ctx,29),GPR_U32(ctx,2)))throw std::runtime_error("native glare receipt rejected");
    // 0x2192d4: 0xdfbf0000  ld          $ra, 0x0($sp)]=])
            set(includes "#include \"${REPO_ROOT}/native/runner/native_field_blur_scene.h\"\n")
        elseif(name STREQUAL "fn_00232C40_0x232c40.cpp" OR name STREQUAL "fn_00232D08_0x232d08.cpp" OR name STREQUAL "fn_00231068_0x231068.cpp")
            file(READ "${source}" text)
            if(name STREQUAL "fn_00232C40_0x232c40.cpp")
                set(pc "232c40")
                set(decrement "4294967264")
            elseif(name STREQUAL "fn_00232D08_0x232d08.cpp")
                set(pc "232d08")
                set(decrement "4294967248")
            else()
                set(pc "231068")
                set(decrement "4294967152")
            endif()
            set(anchor "    ctx->pc = 0x${pc}u;\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), ${decrement}));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x${pc}u;\n    if(drakengard::nativeFieldBlurEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeFieldBlurCollector.unsupported(id);\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), ${decrement}));")
            if(name STREQUAL "fn_00232C40_0x232c40.cpp")
                set(directAnchor [=[    ctx->pc = 0x232c40u;
    if(drakengard::nativeFieldBlurEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeFieldBlurCollector.unsupported(id);]=])
                drakengard_native_replace_unique(text "${directAnchor}" [=[    ctx->pc = 0x232c40u;
    if(drakengard::nativeFieldBlurEnabled()&&drakengard::nativeGlareDirectEnabled()&&drakengard::nativeGameRenderFrameCaptureId()&&GPR_U32(ctx,31)==0x2192d4u&&GPR_U32(ctx,4)==151u) {
        const auto frame=drakengard::nativeGameRenderFrameCaptureId();const auto ram=std::span<const uint8_t>(rdram,0x2000000);uint32_t next{},v0{};
        if(!drakengard::nativeFieldBlurCollector.glarePrepare(frame,ram,ctx->pc,GPR_U32(ctx,31),GPR_U32(ctx,29),GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),GPR_U32(ctx,3),next,v0))throw std::runtime_error("native glare direct rejected");
        WRITE32(0x4f9254u,next);SET_GPR_S32(ctx,2,int32_t(v0));
        const auto target=GPR_U32(ctx,31);ctx->branch_pc=0x232cfcu;ctx->in_delay_slot=false;ctx->pc=target;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram,ctx,target,0x232cfcu,0u,PS2Runtime::GuestBranchKind::Return,"JR $ra");
        #endif
        return;
    }
    if(drakengard::nativeFieldBlurEnabled()&&drakengard::nativeOverlayDirectEnabled()&&drakengard::nativeGameRenderFrameCaptureId()&&GPR_U32(ctx,31)==0x1a0b48u&&GPR_U32(ctx,4)==151u) {
        const auto frame=drakengard::nativeGameRenderFrameCaptureId();
        const auto ram=rdram?std::span<const uint8_t>(rdram,0x2000000):std::span<const uint8_t>{};uint32_t next{};
        if(!drakengard::nativeFieldBlurCollector.directOverlay(frame,ram,ctx->pc,GPR_U32(ctx,31),GPR_U32(ctx,4),GPR_U32(ctx,5),GPR_U32(ctx,6),next))throw std::runtime_error("native type2 producer preflight rejected");
        WRITE32(0x4f9254u,next);
        const auto target=GPR_U32(ctx,31);ctx->branch_pc=0x232cfcu;ctx->in_delay_slot=false;ctx->pc=target;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram,ctx,target,0x232cfcu,0u,PS2Runtime::GuestBranchKind::Return,"JR $ra");
        #endif
        return;
    }
    if(drakengard::nativeFieldBlurEnabled())if(auto id=drakengard::nativeGameRenderFrameCaptureId())drakengard::nativeFieldBlurCollector.unsupported(id);]=])
            endif()
            set(includes "#include \"${REPO_ROOT}/native/runner/native_field_blur_scene.h\"\n")
        elseif(name STREQUAL "fn_0022CE9C_0x22ce9c.cpp")
            file(READ "${source}" text)
            set(anchor "    ctx->pc = 0x22ce9cu;\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967184));")
            drakengard_native_replace_unique(text "${anchor}"
                "    ctx->pc = 0x22ce9cu;\n    if(auto id=drakengard::nativeGameRenderFrameCaptureId()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::traceNativeSkyCapture(id,ctx->pc,rdram,regs);}\n    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967184));")
            set(includes "#include \"${REPO_ROOT}/native/runner/native_sky_trace.h\"\n")
        endif()
        # Opt-in native HUD semantic ordering, not a GS replay path.
        if(name STREQUAL "fn_002B0CE8_0x2b0ce8.cpp")
            if(NOT includes)
                file(READ "${source}" text)
            endif()
            set(anchor "    // 0x2b0ce8: 0x27bdff10  addiu       $sp, $sp, -0xF0\n    ctx->pc = 0x2b0ce8u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.enterGuest(0x2b0ce8u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    // 0x2b17b0: 0x3e00008  jr          $ra\n    ctx->pc = 0x2B17B0u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.leaveGuest(0x2b0ce8u,0x2b17b0u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    ctx->pc = 0x2b16bcu;")
            drakengard_native_replace_unique(text "${anchor}" "    ctx->pc = 0x2b16bcu;\n    if(drakengard::nativeHudOtEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeHudOtLive.seal(0x2b0ce8u,0x2b16bcu,regs);}")
            string(APPEND includes "#include \"${REPO_ROOT}/native/runner/native_hud_ot_live.h\"\n")
        elseif(name STREQUAL "fn_002B7220_0x2b7220.cpp")
            if(NOT includes)
                file(READ "${source}" text)
            endif()
            set(anchor "    // 0x2b7220: 0x27bdff70  addiu       $sp, $sp, -0x90\n    ctx->pc = 0x2b7220u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.enterGuest(0x2b7220u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    // 0x2b7a50: 0x3e00008  jr          $ra\n    ctx->pc = 0x2B7A50u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.leaveGuest(0x2b7220u,0x2b7a50u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    ctx->pc = 0x2b7968u;")
            drakengard_native_replace_unique(text "${anchor}" "    ctx->pc = 0x2b7968u;\n    if(drakengard::nativeHudOtEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeHudOtLive.seal(0x2b7220u,0x2b7968u,regs);}")
            # Source group 2B7220: preserve original animation/game state and descriptor wrapper; no packet setup or OT write.
            set(anchor [=[label_2b72d0:
    // 0x2b72d0: 0x26c59250  addiu       $a1, $s6, -0x6DB0
    ctx->pc = 0x2b72d0u;]=])
            drakengard_native_replace_unique(text "${anchor}" [=[label_2b72d0:
    // 0x2b72d0: 0x26c59250  addiu       $a1, $s6, -0x6DB0
    ctx->pc = 0x2b72d0u;
    if(drakengard::nativeMinimapGroupEnabled()&&drakengard::nativeRenderExclusive()&&rdram&&drakengard::nativeGameRenderFrameCaptureId()&&drakengard::nativeHudOtEnabled()&&drakengard::nativeHudOtLive.activeProducer()==0x2b7220u&&GPR_U32(ctx,22)==0x500000u){
        if(!drakengard::nativeHudOtLive.beginNativeMinimap(GPR_U32(ctx,29)))throw std::runtime_error("native minimap group begin rejected");
        SET_GPR_U32(ctx,18,0x4f94f0u);SET_GPR_U32(ctx,5,0x4f94f0u);SET_GPR_U32(ctx,6,0x230u);SET_GPR_U32(ctx,7,0x50u);SET_GPR_U32(ctx,8,0xffffu);SET_GPR_U32(ctx,9,0);SET_GPR_U32(ctx,10,0);SET_GPR_S32(ctx,12,-1);SET_GPR_U32(ctx,19,0);ctx->f[12]=0.f;ctx->f[13]=1.f;
        ctx->pc=0x2b743cu;goto label_native_minimap_sources;
    }]=])
            set(anchor [=[    // 0x2b743c: 0x8e820000  lw          $v0, 0x0($s4)]=])
            drakengard_native_replace_unique(text "${anchor}" [=[label_native_minimap_sources:
    // 0x2b743c: 0x8e820000  lw          $v0, 0x0($s4)]=])
            set(anchor [=[label_2b7914:
    // 0x2b7914: 0x26c49250  addiu       $a0, $s6, -0x6DB0]=])
            drakengard_native_replace_unique(text "${anchor}" [=[label_2b7914:
    if(drakengard::nativeHudOtLive.nativeMinimapActive()){
        if(!drakengard::nativeHudOtLive.sealNativeMinimap(GPR_U32(ctx,29)))throw std::runtime_error("native minimap group seal rejected");
        static unsigned samples{};if(samples<16||samples%120==0)std::fprintf(stderr,"[native-minimap-group-direct] frame=%llu source=2b7220 slot=154 setup=0 packet=0 seal=0 allocator_advance=0\n",(unsigned long long)drakengard::nativeGameRenderFrameCaptureId());++samples;
        ctx->pc=0x2b7a30u;goto label_2b7a30;
    }
    // 0x2b7914: 0x26c49250  addiu       $a0, $s6, -0x6DB0]=])
            string(APPEND includes "#include \"${REPO_ROOT}/native/runner/native_sprite_direct.h\"\n#include \"${REPO_ROOT}/native/runner/native_game_render_trace.h\"\n")
            string(APPEND includes "#include \"${REPO_ROOT}/native/runner/native_hud_ot_live.h\"\n")
        elseif(name STREQUAL "fn_002BAB40_0x2bab40.cpp")
            if(NOT includes)
                file(READ "${source}" text)
            endif()
            set(anchor "    // 0x2bab40: 0x27bdff50  addiu       $sp, $sp, -0xB0\n    ctx->pc = 0x2bab40u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.enterGuest(0x2bab40u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    // 0x2bb9c0: 0x3e00008  jr          $ra\n    ctx->pc = 0x2BB9C0u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.leaveGuest(0x2bab40u,0x2bb9c0u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    ctx->pc = 0x2bb8ccu;")
            drakengard_native_replace_unique(text "${anchor}" "    ctx->pc = 0x2bb8ccu;\n    if(drakengard::nativeHudOtEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeHudOtLive.seal(0x2bab40u,0x2bb8ccu,regs);}")
            string(APPEND includes "#include \"${REPO_ROOT}/native/runner/native_hud_ot_live.h\"\n")
        elseif(name STREQUAL "fn_002BBB18_0x2bbb18.cpp")
            if(NOT includes)
                file(READ "${source}" text)
            endif()
            set(anchor "    // 0x2bbb18: 0x27bdff40  addiu       $sp, $sp, -0xC0\n    ctx->pc = 0x2bbb18u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.enterGuest(0x2bbb18u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    // 0x2bd2bc: 0x3e00008  jr          $ra\n    ctx->pc = 0x2BD2BCu;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.leaveGuest(0x2bbb18u,0x2bd2bcu,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    ctx->pc = 0x2bd09cu;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeGameRenderFrameCaptureId()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeFieldSceneCapture.magicCharge(regs);}")
            string(APPEND includes "#include \"${REPO_ROOT}/native/runner/native_field_scene_capture.h\"\n")
            set(anchor "    ctx->pc = 0x2bd1c4u;")
            drakengard_native_replace_unique(text "${anchor}" "    ctx->pc = 0x2bd1c4u;\n    if(drakengard::nativeHudOtEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeHudOtLive.seal(0x2bbb18u,0x2bd1c4u,regs);}")
            string(APPEND includes "#include \"${REPO_ROOT}/native/runner/native_hud_ot_live.h\"\n")
        elseif(name STREQUAL "fn_002BDEC0_0x2bdec0.cpp")
            if(NOT includes)
                file(READ "${source}" text)
            endif()
            set(anchor "    // 0x2bdec0: 0x27bdff50  addiu       $sp, $sp, -0xB0\n    ctx->pc = 0x2bdec0u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.enterGuest(0x2bdec0u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    // 0x2beae8: 0x3e00008  jr          $ra\n    ctx->pc = 0x2BEAE8u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.leaveGuest(0x2bdec0u,0x2beae8u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    ctx->pc = 0x2be9f4u;")
            drakengard_native_replace_unique(text "${anchor}" "    ctx->pc = 0x2be9f4u;\n    if(drakengard::nativeHudOtEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeHudOtLive.seal(0x2bdec0u,0x2be9f4u,regs);}")
            string(APPEND includes "#include \"${REPO_ROOT}/native/runner/native_hud_ot_live.h\"\n")
        elseif(name STREQUAL "fn_002B95DC_0x2b95dc.cpp")
            if(NOT includes)
                file(READ "${source}" text)
            endif()
            set(anchor "    // 0x2b95dc: 0x27bdff70  addiu       $sp, $sp, -0x90\n    ctx->pc = 0x2b95dcu;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.enterGuest(0x2b95dcu,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    // 0x2b9d20: 0x3e00008  jr          $ra\n    ctx->pc = 0x2B9D20u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.leaveGuest(0x2b95dcu,0x2b9d20u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    ctx->pc = 0x2b9c2cu;")
            drakengard_native_replace_unique(text "${anchor}" "    ctx->pc = 0x2b9c2cu;\n    if(drakengard::nativeHudOtEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeHudOtLive.seal(0x2b95dcu,0x2b9c2cu,regs);}")
            string(APPEND includes "#include \"${REPO_ROOT}/native/runner/native_hud_ot_live.h\"\n")
        elseif(name STREQUAL "fn_00260CC4_0x260cc4.cpp")
            if(NOT includes)
                file(READ "${source}" text)
            endif()
            set(anchor "    // 0x260cc4: 0x27bdffd0  addiu       $sp, $sp, -0x30\n    ctx->pc = 0x260cc4u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.enterGuest(0x260cc4u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    // 0x260ef8: 0x3e00008  jr          $ra\n    ctx->pc = 0x260EF8u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.leaveGuest(0x260cc4u,0x260ef8u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    ctx->pc = 0x260decu;")
            drakengard_native_replace_unique(text "${anchor}" "    ctx->pc = 0x260decu;\n    if(drakengard::nativeHudOtEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeHudOtLive.seal(0x260cc4u,0x260decu,regs);}")
            string(APPEND includes "#include \"${REPO_ROOT}/native/runner/native_hud_ot_live.h\"\n")
        elseif(name STREQUAL "fn_002BF9C8_0x2bf9c8.cpp")
            if(NOT includes)
                file(READ "${source}" text)
            endif()
            set(anchor "    // 0x2bf9c8: 0x27bdff00  addiu       $sp, $sp, -0x100\n    ctx->pc = 0x2bf9c8u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.enterGuest(0x2bf9c8u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    // 0x2c0170: 0x3e00008  jr          $ra\n    ctx->pc = 0x2C0170u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.leaveGuest(0x2bf9c8u,0x2c0170u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    ctx->pc = 0x2bfdf0u;")
            drakengard_native_replace_unique(text "${anchor}" "    ctx->pc = 0x2bfdf0u;\n    if(drakengard::nativeHudOtEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeHudOtLive.seal(0x2bf9c8u,0x2bfdf0u,regs);}")
            set(anchor "    ctx->pc = 0x2bfe8cu;")
            drakengard_native_replace_unique(text "${anchor}" "    ctx->pc = 0x2bfe8cu;\n    if(drakengard::nativeHudOtEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeHudOtLive.seal(0x2bf9c8u,0x2bfe8cu,regs);}")
            set(anchor "    ctx->pc = 0x2bff48u;")
            drakengard_native_replace_unique(text "${anchor}" "    ctx->pc = 0x2bff48u;\n    if(drakengard::nativeHudOtEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeHudOtLive.seal(0x2bf9c8u,0x2bff48u,regs);}")
            string(APPEND includes "#include \"${REPO_ROOT}/native/runner/native_hud_ot_live.h\"\n")
        elseif(name STREQUAL "fn_002B60BC_0x2b60bc.cpp")
            if(NOT includes)
                file(READ "${source}" text)
            endif()
            set(anchor "    // 0x2b60bc: 0x27bdff30  addiu       $sp, $sp, -0xD0\n    ctx->pc = 0x2b60bcu;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.enterGuest(0x2b60bcu,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    // 0x2b6cd8: 0x3e00008  jr          $ra\n    ctx->pc = 0x2B6CD8u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.leaveGuest(0x2b60bcu,0x2b6cd8u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    // 0x2b6ca0: 0xac43ffd0  sw          $v1, -0x30($v0)\n    ctx->pc = 0x2b6ca0u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeHudOtLive.seal(0x2b60bcu,0x2b6ca0u,regs);}")
            string(APPEND includes "#include \"${REPO_ROOT}/native/runner/native_hud_ot_live.h\"\n")
        elseif(name STREQUAL "fn_002140A0_0x2140a0.cpp" OR name STREQUAL "fn_00212C5C_0x212c5c.cpp")
            if(NOT includes)
                file(READ "${source}" text)
            endif()
            if(name STREQUAL "fn_002140A0_0x2140a0.cpp")
                set(entry "2140a0")
                set(entryInst "27bdfee0  addiu       $sp, $sp, -0x120")
                set(leave "214c00")
                set(leaveUpper "214C00")
                set(seal "214984")
                set(sealInst "ac44ffcc  sw          $a0, -0x34($v0)")
            else()
                set(entry "212c5c")
                set(entryInst "27bdff30  addiu       $sp, $sp, -0xD0")
                set(leave "212ff4")
                set(leaveUpper "212FF4")
                set(seal "212fc0")
                set(sealInst "ac43ffcc  sw          $v1, -0x34($v0)")
            endif()
            set(anchor "    // 0x${entry}: 0x${entryInst}\n    ctx->pc = 0x${entry}u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.enterGuest(0x${entry}u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    // 0x${leave}: 0x3e00008  jr          $ra\n    ctx->pc = 0x${leaveUpper}u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.leaveGuest(0x${entry}u,0x${leave}u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    // 0x${seal}: 0x${sealInst}\n    ctx->pc = 0x${seal}u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeHudOtLive.seal(0x${entry}u,0x${seal}u,regs);}")
            string(APPEND includes "#include \"${REPO_ROOT}/native/runner/native_hud_ot_live.h\"\n")
        elseif(name STREQUAL "fn_001CBB94_0x1cbb94.cpp")
            if(NOT includes)
                file(READ "${source}" text)
            endif()
            set(anchor "    // 0x1cbb94: 0x27bdfe90  addiu       $sp, $sp, -0x170\n    ctx->pc = 0x1cbb94u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()&&drakengard::nativeHudAerialEffectCaptureEnabled()) drakengard::nativeHudOtLive.enterGuest(0x1cbb94u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    // 0x1cd9a4: 0x3e00008  jr          $ra\n    ctx->pc = 0x1CD9A4u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()&&drakengard::nativeHudAerialEffectCaptureEnabled()) drakengard::nativeHudOtLive.leaveGuest(0x1cbb94u,0x1cd9a4u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    // 0x1cd96c: 0xac43ffa4  sw          $v1, -0x5C($v0)\n    ctx->pc = 0x1cd96cu;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()&&drakengard::nativeHudAerialEffectCaptureEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeHudOtLive.seal(0x1cbb94u,0x1cd96cu,regs);}")
            drakengard_native_replace_unique(text "    ctx->pc = 0x1cc050u;" "    ctx->pc = 0x1cc050u;\n    if(drakengard::nativeHudOtEnabled()&&drakengard::nativeHudAerialEffectDirectEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeFieldSceneCapture.aerialSource(rdram,ctx->pc,regs);}")
            drakengard_native_replace_unique(text "    ctx->pc = 0x1cc560u;" "    ctx->pc = 0x1cc560u;\n    if(drakengard::nativeHudOtEnabled()&&drakengard::nativeHudAerialEffectDirectEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeFieldSceneCapture.aerialSource(rdram,ctx->pc,regs);}")
            drakengard_native_replace_unique(text "    ctx->pc = 0x1cc840u;" "    ctx->pc = 0x1cc840u;\n    if(drakengard::nativeHudOtEnabled()&&drakengard::nativeHudAerialEffectDirectEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeFieldSceneCapture.aerialSource(rdram,ctx->pc,regs);}")
            drakengard_native_replace_unique(text "    ctx->pc = 0x1ccc68u;" "    ctx->pc = 0x1ccc68u;\n    if(drakengard::nativeHudOtEnabled()&&drakengard::nativeHudAerialEffectDirectEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeFieldSceneCapture.aerialSource(rdram,ctx->pc,regs);}")
            drakengard_native_replace_unique(text "    ctx->pc = 0x1cce28u;" "    ctx->pc = 0x1cce28u;\n    if(drakengard::nativeHudOtEnabled()&&drakengard::nativeHudAerialEffectDirectEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeFieldSceneCapture.aerialSource(rdram,ctx->pc,regs);}")
            drakengard_native_replace_unique(text "    ctx->pc = 0x1cd0dcu;" "    ctx->pc = 0x1cd0dcu;\n    if(drakengard::nativeHudOtEnabled()&&drakengard::nativeHudAerialEffectDirectEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeFieldSceneCapture.aerialSource(rdram,ctx->pc,regs);}")
            drakengard_native_replace_unique(text "    ctx->pc = 0x1CD324u;" "    ctx->pc = 0x1CD324u;\n    if(drakengard::nativeHudOtEnabled()&&drakengard::nativeHudAerialEffectDirectEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeFieldSceneCapture.aerialSource(rdram,ctx->pc,regs);}")
            drakengard_native_replace_unique(text "    ctx->pc = 0x1cd6acu;" "    ctx->pc = 0x1cd6acu;\n    if(drakengard::nativeHudOtEnabled()&&drakengard::nativeHudAerialEffectDirectEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeFieldSceneCapture.aerialSource(rdram,ctx->pc,regs);}")
            # Entire packet producer after original projection/culling, typed live inputs only.
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x1cbe40u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 4294967295));]=] [=[    ctx->pc = 0x1cbe40u;
    if(drakengard::nativeHudOtEnabled()&&drakengard::nativeHudAerialEffectDirectEnabled()&&drakengard::nativeAerialTransportRetireEnabled()&&drakengard::nativeGameRenderFrameCaptureId()&&(drakengard::nativeAerialFullSourceEnabled()||drakengard::nativeAerialFullReferenceEnabled())) {
        const auto frame=drakengard::nativeGameRenderFrameCaptureId();auto plan=drakengard::prepareNativeAerialFullSource({rdram,0x2000000},frame,ctx->pc,GPR_U32(ctx,29),GPR_U32(ctx,16),GPR_S32(ctx,23),GPR_S32(ctx,22),ctx->f[21]);
        if(!plan)throw std::runtime_error("native aerial full source preflight rejected");
        if(drakengard::nativeHudOtLive.activeProducer()!=0x1cbb94u){std::fprintf(stderr,"[native-aerial-full-preflight-owner] frame=%llu owner=%x expected=1cbb94\n",(unsigned long long)frame,drakengard::nativeHudOtLive.activeProducer());throw std::runtime_error("native aerial full source producer rejected");}
        if(drakengard::nativeAerialFullSourceEnabled()){
            if(!drakengard::nativeFieldSceneCapture.aerialFullSource(rdram,*plan))throw std::runtime_error("native aerial full typed source rejected");
            // Exactly one original 2A9754 sprite occurrence is now supplied
            // by the typed full source. Account for that source at the same
            // trace boundary used by the original guest leaf, not presentation.
            drakengard::nativeGameRenderTraceDraw(drakengard::NativeGameRenderDrawKind::Hud);
            drakengard::commitNativeAerialFullSource(*plan,[&](uint32_t a,uint32_t v){WRITE32(a,v);},[&](uint32_t a,uint64_t v){WRITE64(a,v);});
            ctx->f[0]=ctx->f[1]=plan->returnF0;ctx->f[2]=std::bit_cast<float>(plan->alpha);ctx->f[12]=plan->distanceSquared;ctx->f[13]=1.f;ctx->lo=plan->lo;ctx->hi=0;ctx->fcr31=(ctx->fcr31&~0x800000u)|(plan->condition?0x800000u:0u);
            SET_GPR_S32(ctx,2,0x4f94f0u);SET_GPR_S32(ctx,3,plan->cursor);SET_GPR_S32(ctx,4,plan->end);
            std::fprintf(stderr,"[native-aerial-full-source] frame=%llu source=1cbe40 slot=143 ops=43 texture=%016llx f0_bits=%08x legacy_packets=0\n",(unsigned long long)frame,(unsigned long long)plan->plan->textureId,std::bit_cast<uint32_t>(ctx->f[0]));
            SET_GPR_U64(ctx,16,READ64(ADD32(GPR_U32(ctx,29),272)));ctx->pc=0x1cd978u;goto label_1cd978;
        }
        drakengard::nativeAerialFullAudit={std::move(plan),false,false};
    }
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 4294967295));]=])
            # Keep original arithmetic, scratch builder and return value; never link its complete chain when direct source proves ownership.
            set(aerialLinkCondition "drakengard::nativeAerialTransportRetireEnabled()&&drakengard::nativeHudAerialEffectDirectEnabled()&&drakengard::nativeHudOtEnabled()&&drakengard::nativeGameRenderFrameCaptureId()")
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x1cd87cu;
    WRITE64(ADD32(GPR_U32(ctx, 3), 0), GPR_U64(ctx, 2));]=] "    ctx->pc = 0x1cd87cu;\n    if(${aerialLinkCondition}){if(drakengard::nativeHudOtLive.activeProducer()!=0x1cbb94u||!drakengard::nativeAerialTransportRetirement.begin({rdram,0x2000000},drakengard::nativeGameRenderFrameCaptureId(),GPR_U32(ctx,29),GPR_U32(ctx,7),GPR_U32(ctx,3),GPR_U64(ctx,2)))throw std::runtime_error(\"native aerial slot143 link preflight rejected\");}else WRITE64(ADD32(GPR_U32(ctx, 3), 0), GPR_U64(ctx, 2));")
            drakengard_native_replace_unique(text [=[    ctx->pc = 0x1cd884u;
    WRITE64(ADD32(GPR_U32(ctx, 2), 8), GPR_U64(ctx, 0));]=] "    ctx->pc = 0x1cd884u;\n    if(${aerialLinkCondition}){if(!drakengard::nativeAerialTransportRetirement.second({rdram,0x2000000},drakengard::nativeGameRenderFrameCaptureId(),GPR_U32(ctx,29),GPR_U32(ctx,2)))throw std::runtime_error(\"native aerial slot143 second link rejected\");}else WRITE64(ADD32(GPR_U32(ctx, 2), 8), GPR_U64(ctx, 0));")
            set(aerialSealWrite "    WRITE32(ADD32(GPR_U32(ctx, 2), 4294967204), GPR_U32(ctx, 3));")
            drakengard_native_replace_unique(text "${aerialSealWrite}" "    {bool aerialNativeAccepted=false;if(drakengard::nativeHudOtEnabled()&&drakengard::nativeHudAerialEffectDirectEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);aerialNativeAccepted=drakengard::nativeFieldSceneCapture.aerialSource(rdram,ctx->pc,regs);if(drakengard::nativeAerialFullReferenceEnabled()){auto& a=drakengard::nativeAerialFullAudit;const bool same=a.candidate&&a.candidate->frame==drakengard::nativeGameRenderFrameCaptureId()&&a.planMatch&&a.spriteMatch&&std::bit_cast<uint32_t>(ctx->f[0])==std::bit_cast<uint32_t>(a.candidate->returnF0)&&ctx->lo==a.candidate->lo&&ctx->hi==0&&std::bit_cast<uint32_t>(ctx->f[2])==a.candidate->alpha&&std::bit_cast<uint32_t>(ctx->f[12])==std::bit_cast<uint32_t>(a.candidate->distanceSquared)&&bool(ctx->fcr31&0x800000u)==a.candidate->condition&&READ16(a.candidate->assetMeta+4)==a.candidate->assetMetaHalf&&READ64(a.candidate->assetMeta+0x18)==a.candidate->binding;std::fprintf(stderr,\"[native-aerial-full-reference] frame=%llu match=%u sprite=%u plan=%u actual_f0=%08x expected_f0=%08x\\n\",(unsigned long long)drakengard::nativeGameRenderFrameCaptureId(),unsigned(same),unsigned(a.spriteMatch),unsigned(a.planMatch),std::bit_cast<uint32_t>(ctx->f[0]),a.candidate?std::bit_cast<uint32_t>(a.candidate->returnF0):0u);if(!same&&a.candidate){const auto& q=*a.candidate;std::fprintf(stderr,\"[native-aerial-full-scalar-difference] frame=%llu distance=%08x/%08x alpha=%08x/%08x condition=%u/%u lo=%016llx/%08x hi=%016llx/0000000000000000 metadata=%04x/%04x binding=%016llx/%016llx\\n\",(unsigned long long)q.frame,std::bit_cast<uint32_t>(ctx->f[12]),std::bit_cast<uint32_t>(q.distanceSquared),std::bit_cast<uint32_t>(ctx->f[2]),q.alpha,unsigned(bool(ctx->fcr31&0x800000u)),unsigned(q.condition),(unsigned long long)ctx->lo,q.lo,(unsigned long long)ctx->hi,unsigned(READ16(q.assetMeta+4)),unsigned(q.assetMetaHalf),(unsigned long long)READ64(q.assetMeta+0x18),(unsigned long long)q.binding);}a={};if(!same)throw std::runtime_error(\"native aerial full reference mismatch\");}}\n    if(${aerialLinkCondition}){if(!drakengard::nativeAerialTransportRetirement.finish({rdram,0x2000000},drakengard::nativeGameRenderFrameCaptureId(),GPR_U32(ctx,29),GPR_U32(ctx,2),GPR_U32(ctx,3),GPR_U32(ctx,4),aerialNativeAccepted&&drakengard::nativeHudOtLive.activeProducer()==0x1cbb94u))throw std::runtime_error(\"native aerial slot143 final transport retirement rejected\");std::fprintf(stderr,\"[native-aerial-slot143-retired] frame=%llu source=1cbb94 linked=0 scratch_generated=1\\n\",(unsigned long long)drakengard::nativeGameRenderFrameCaptureId());}else{${aerialSealWrite}}}")
            string(APPEND includes "#include \"${REPO_ROOT}/native/runner/native_hud_ot_live.h\"\n#include \"${REPO_ROOT}/native/runner/native_hud_scene.h\"\n#include \"${REPO_ROOT}/native/runner/native_field_scene_capture.h\"\n#include \"${REPO_ROOT}/native/runner/native_aerial_transport_retirement.h\"\n#include \"${REPO_ROOT}/native/runner/native_game_render_trace.h\"\n")
        elseif(name STREQUAL "fn_00166530_0x166530.cpp")
            if(NOT includes)
                file(READ "${source}" text)
            endif()
            set(anchor "    // 0x166530: 0x27bdfe80  addiu       $sp, $sp, -0x180\n    ctx->pc = 0x166530u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.enterGuest(0x166530u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    // 0x166dd0: 0x3e00008  jr          $ra\n    ctx->pc = 0x166DD0u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.leaveGuest(0x166530u,0x166dd0u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    // 0x166d90: 0xac64fd68  sw          $a0, -0x298($v1)\n    ctx->pc = 0x166d90u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeHudOtLive.seal(0x166530u,0x166d90u,regs);}")
            string(APPEND includes "#include \"${REPO_ROOT}/native/runner/native_hud_ot_live.h\"\n")
        elseif(name STREQUAL "fn_00269898_0x269898.cpp")
            if(NOT includes)
                file(READ "${source}" text)
            endif()
            set(anchor "    // 0x269898: 0x3c0e0050  lui         $t6, 0x50\n    ctx->pc = 0x269898u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.enterGuest(0x269898u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    // 0x269d94: 0x3e00008  jr          $ra\n    ctx->pc = 0x269D94u;")
            drakengard_native_replace_unique(text "${anchor}" "${anchor}\n    if(drakengard::nativeHudOtEnabled()) drakengard::nativeHudOtLive.leaveGuest(0x269898u,0x269d94u,GPR_U32(ctx,29),GPR_U32(ctx,31));")
            set(anchor "    ctx->pc = 0x269cccu;")
            drakengard_native_replace_unique(text "${anchor}" "    ctx->pc = 0x269cccu;\n    if(drakengard::nativeHudOtEnabled()){std::array<uint32_t,32> regs{};for(unsigned i=0;i<32;++i) regs[i]=GPR_U32(ctx,i);drakengard::nativeHudOtLive.gradientSeal(regs);}")
            string(APPEND includes "#include \"${REPO_ROOT}/native/runner/native_hud_ot_live.h\"\n")
        endif()
        if(includes)
            set(path "${CMAKE_BINARY_DIR}/guest_native_model/${name}")
            file(CONFIGURE OUTPUT "${path}" CONTENT "#include \"${REPO_ROOT}/native/runner/native_game_render_trace.h\"\n${includes}${text}" @ONLY)
            list(APPEND prepared "${path}")
            math(EXPR matches "${matches}+1")
        else()
            list(APPEND prepared "${source}")
        endif()
    endforeach()
    if(NOT matches EQUAL 64)
        message(FATAL_ERROR "Native scene diagnostics need exactly the expected number of verified guest units, found ${matches}")
    endif()
    set(${source_variable} "${prepared}" PARENT_SCOPE)
endfunction()

