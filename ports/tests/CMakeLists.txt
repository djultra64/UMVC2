if(TARGET test_net_delay)
    set_property(TARGET test_net_delay PROPERTY EXCLUDE_FROM_ALL FALSE)
    add_test(NAME L02_net_delay COMMAND test_net_delay 1)
    set_tests_properties(L02_net_delay PROPERTIES TIMEOUT 120)
endif()

if(LINUX_X86)
    add_test(NAME L02_linux_install
        COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/test_install.py
            ${CMAKE_COMMAND} ${CMAKE_BINARY_DIR} $<BOOL:${MVC2_NETPLAY}>)
    add_test(NAME L02_profile_upgrade
        COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/test_upgrade.py $<TARGET_FILE:umvc2>)
endif()

if(TARGET mvc2_update)
    add_executable(test_update test_update.c)
    target_include_directories(test_update PRIVATE ${PORT}/ext/monocypher)
    target_compile_definitions(test_update PRIVATE _FILE_OFFSET_BITS=64)
    target_compile_options(test_update PRIVATE -UNDEBUG)
    target_link_libraries(test_update PRIVATE mvc2_update)
    foreach(case version json signature tar interrupted_swap symlink)
        add_test(NAME update_${case} COMMAND test_update ${case})
    endforeach()
    file(COPY test_update_curl.sh DESTINATION ${CMAKE_CURRENT_BINARY_DIR}
        FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)
    add_executable(test_update_http test_update_http.c ${PORT}/sdl/update_fetch.c)
    target_include_directories(test_update_http PRIVATE ${PORT}/sdl)
    target_compile_definitions(test_update_http PRIVATE
        _FILE_OFFSET_BITS=64 UMVC2_SYSTEM_CURL="${CMAKE_CURRENT_BINARY_DIR}/test_update_curl.sh")
    target_compile_options(test_update_http PRIVATE -UNDEBUG)
    add_test(NAME update_http COMMAND test_update_http)
endif()

add_executable(test_session test_session.c ${PORT}/game/port_session.c)
target_include_directories(test_session PRIVATE ${PORT}/include ${GAME}/include)
add_test(NAME L04_session COMMAND test_session)

add_executable(test_menu test_menu.c ${PORT}/game/port_menu.c)
target_include_directories(test_menu PRIVATE ${PORT}/include ${GAME}/include)
add_test(NAME L06_menu COMMAND test_menu)

add_executable(test_menu_type test_menu_type.c ${PORT}/sdl/menu_type.c ${PORT}/sdl/disc_type.c)
target_include_directories(test_menu_type PRIVATE ${PORT}/include ${PORT}/render ${PORT}/nl)
target_link_libraries(test_menu_type PRIVATE m)
add_test(NAME L06_menu_type COMMAND test_menu_type)
add_executable(test_disc_type test_disc_type.c ${PORT}/sdl/disc_type.c)
target_include_directories(test_disc_type PRIVATE ${PORT}/include ${PORT}/render ${PORT}/nl)
target_link_libraries(test_disc_type PRIVATE m)
add_test(NAME L06_disc_type COMMAND test_disc_type)

add_executable(test_title_background test_title_background.c ${PORT}/render/rd.c)
target_include_directories(test_title_background PRIVATE ${PORT}/include ${PORT}/render)
target_link_libraries(test_title_background PRIVATE m)
add_test(NAME title_background COMMAND test_title_background)

add_executable(test_stage_pack test_stage_pack.c ${PORT}/sdl/stage_pack.c)
target_include_directories(test_stage_pack PRIVATE ${PORT}/include)
add_test(NAME stage_pack COMMAND test_stage_pack)

add_executable(test_stage_audio test_stage_audio.c ${PORT}/sdl/stage_audio.c ${PORT}/sdl/stage_audio_vfs.c ${PORT}/dc/dc_vfs.c vfs_no_image.c)
target_compile_definitions(test_stage_audio PRIVATE STAGE_AUDIO_NO_NLSND)
target_include_directories(test_stage_audio PRIVATE ${PORT}/include)
target_link_libraries(test_stage_audio PRIVATE m pthread)
target_compile_options(test_stage_audio PRIVATE -UNDEBUG)
add_test(NAME stage_audio COMMAND test_stage_audio)

add_executable(test_fighter_audio test_fighter_audio.c ${PORT}/sdl/fighter_audio.c)
target_compile_definitions(test_fighter_audio PRIVATE FIGHTER_AUDIO_NO_NLSND)
target_include_directories(test_fighter_audio PRIVATE ${PORT}/include)
target_compile_options(test_fighter_audio PRIVATE -UNDEBUG)
add_test(NAME fighter_audio COMMAND test_fighter_audio)

if(MVC2_SDL3 AND LINUX_X86)
    # The sound RAM's size and limits with added fighters; needs no disc data and makes no sound.
    add_executable(test_snd_room test_snd_room.c ${PORT}/sdl/fighter_audio.c ${PORT}/snd/snd_nl.c ${PORT}/snd/aica.c
        ${PORT}/snd/arm7.c ${PORT}/snd/aica_dsp_jit.c ${PORT}/snd/snd_drv.c)
    target_include_directories(test_snd_room PRIVATE ${PORT}/include ${PORT}/snd)
    target_compile_options(test_snd_room PRIVATE -ffunction-sections -fdata-sections -UNDEBUG)
    target_link_options(test_snd_room PRIVATE -Wl,--gc-sections)
    target_link_libraries(test_snd_room PRIVATE m)
    add_test(NAME snd_room COMMAND test_snd_room)
endif()

add_executable(test_setup_view test_setup_view.c ${PORT}/sdl/setup_view.c)
target_include_directories(test_setup_view PRIVATE ${PORT}/include ${PORT}/sdl ${PORT}/render)
target_link_libraries(test_setup_view PRIVATE m)
target_compile_options(test_setup_view PRIVATE -UNDEBUG)
add_test(NAME setup_view COMMAND test_setup_view)

if(NOT WIN32)       # mkdtemp, truncate
    add_executable(test_vfs test_vfs.c ${PORT}/dc/dc_vfs.c ${PORT}/dc/setup_discs.c)
    target_include_directories(test_vfs PRIVATE ${PORT}/include)
    add_test(NAME vfs COMMAND test_vfs)
endif()

add_executable(test_vega_charge test_vega_charge.c)
target_include_directories(test_vega_charge PRIVATE ${PORT}/include)
add_test(NAME vega_charge COMMAND test_vega_charge)

add_executable(test_fighter_roster test_fighter_roster.c ${PORT}/game/fighter_roster.c)
target_include_directories(test_fighter_roster PRIVATE ${PORT}/include)
target_compile_options(test_fighter_roster PRIVATE -UNDEBUG)
add_test(NAME fighter_roster COMMAND test_fighter_roster)

add_executable(test_sprite_grid test_sprite_grid.c)
target_include_directories(test_sprite_grid PRIVATE ${PORT}/render)
target_compile_options(test_sprite_grid PRIVATE -UNDEBUG)
target_link_libraries(test_sprite_grid PRIVATE m)
add_test(NAME sprite_grid COMMAND test_sprite_grid)

add_executable(test_fighter_cpu test_fighter_cpu.c ${PORT}/game/fighter_cpu.c)
target_include_directories(test_fighter_cpu PRIVATE ${PORT}/include)
target_compile_options(test_fighter_cpu PRIVATE -UNDEBUG)
add_test(NAME fighter_cpu COMMAND test_fighter_cpu)

add_executable(test_fighter_pack test_fighter_pack.c ${PORT}/sdl/fighter_pack.c)
target_include_directories(test_fighter_pack PRIVATE ${PORT}/include)
add_test(NAME fighter_pack COMMAND test_fighter_pack)

add_executable(test_vega_pack test_vega_pack.c ${PORT}/sdl/fighter_pack.c)
target_include_directories(test_vega_pack PRIVATE ${PORT}/include)
target_compile_options(test_vega_pack PRIVATE -UNDEBUG)
add_test(NAME vega_pack COMMAND test_vega_pack)

add_executable(test_training_moves test_training_moves.c)
target_include_directories(test_training_moves PRIVATE ${PORT}/include ${PORT}/sdl)
add_test(NAME training_moves COMMAND test_training_moves)
# The Linux builder mounts ports separately from the full source tree.
if(EXISTS "${GAME}/ports/port/tools/training_moves.py")
    add_test(NAME training_move_tables COMMAND Python3::Interpreter
        ${GAME}/ports/port/tools/training_moves.py --check)
endif()

add_executable(test_yun_command test_yun_command.c)
target_include_directories(test_yun_command PRIVATE ${PORT}/include)
target_compile_options(test_yun_command PRIVATE -UNDEBUG)
add_test(NAME yun_command COMMAND test_yun_command)

add_executable(test_yun_pack test_yun_pack.c ${PORT}/sdl/fighter_pack.c ${PORT}/sdl/yun.c)
target_compile_definitions(test_yun_pack PRIVATE MVC2_SDL3 MVC2_DC)
target_include_directories(test_yun_pack PRIVATE ${PORT}/include)
target_compile_options(test_yun_pack PRIVATE -UNDEBUG)
add_test(NAME yun_pack COMMAND test_yun_pack)

foreach(test IN ITEMS maki_command maki_cpu)
    add_executable(test_${test} test_${test}.c)
    target_include_directories(test_${test} PRIVATE ${PORT}/include)
    target_compile_options(test_${test} PRIVATE -UNDEBUG)
    add_test(NAME ${test} COMMAND test_${test})
endforeach()

target_sources(test_maki_cpu PRIVATE ${PORT}/game/fighter_cpu.c)

add_executable(test_maki_pack test_maki_pack.c ${PORT}/sdl/fighter_pack.c)
target_include_directories(test_maki_pack PRIVATE ${PORT}/include)
target_compile_options(test_maki_pack PRIVATE -UNDEBUG)
add_test(NAME maki_pack COMMAND test_maki_pack)

add_executable(test_roster test_roster.c ${PORT}/game/team_roster.c)
target_include_directories(test_roster PRIVATE ${PORT}/include ${GAME}/include)
add_test(NAME L10_roster COMMAND test_roster)

add_executable(test_team_rules test_team_rules.c ${PORT}/game/team_roster.c ${PORT}/game/team_rules.c)
target_include_directories(test_team_rules PRIVATE ${PORT}/include ${GAME}/include)
add_test(NAME L11_jwong COMMAND test_team_rules)

add_executable(test_ultimate test_ultimate.c ${PORT}/game/team_roster.c ${PORT}/game/team_rules.c)
target_include_directories(test_ultimate PRIVATE ${PORT}/include ${GAME}/include)
add_test(NAME L14_ultimate COMMAND test_ultimate)

add_executable(test_team_cpu test_team_cpu.c ${PORT}/game/team_cpu.c
    ${PORT}/game/team_roster.c ${PORT}/game/team_rules.c)
target_include_directories(test_team_cpu PRIVATE ${PORT}/include ${GAME}/include)
add_test(NAME L19_auto_pick COMMAND test_team_cpu)

add_executable(test_team_select test_team_select.c ${PORT}/game/team_select.c
    ${PORT}/game/team_roster.c ${PORT}/game/team_rules.c)
target_include_directories(test_team_select PRIVATE ${PORT}/include ${GAME}/include)
add_test(NAME L12_selection COMMAND test_team_select)

add_executable(test_team_match test_team_match.c ${PORT}/game/team_match.c ${PORT}/game/port_session.c
    ${PORT}/game/team_select.c ${PORT}/game/team_roster.c ${PORT}/game/team_rules.c)
target_include_directories(test_team_match PRIVATE ${PORT}/include ${GAME}/include)
add_test(NAME L15_teams COMMAND test_team_match)

if(LINUX_X86)
    add_executable(test_maki_cmd test_maki_cmd.c landing_no_moves.c ${GAME}/src/s_maki_cmd.c)
    target_include_directories(test_maki_cmd PRIVATE ${PORT}/include ${GAME}/include ${GAME}/src)
    target_compile_definitions(test_maki_cmd PRIVATE HOST_PORT TARGET_DC BUILD_DATE=20000529)
    target_compile_options(test_maki_cmd PRIVATE -std=gnu17 -fsigned-char -ffunction-sections -fdata-sections
        $<$<C_COMPILER_ID:GNU>:-Wno-return-mismatch>)
    target_link_options(test_maki_cmd PRIVATE -Wl,--gc-sections)
    add_test(NAME maki_cmd COMMAND test_maki_cmd)

    add_executable(test_team_commands test_team_commands.c team_delay_fixture.c landing_no_moves.c ${PORT}/game/team_match.c
        ${PORT}/game/port_session.c ${PORT}/game/team_roster.c ${PORT}/game/team_rules.c)
    target_include_directories(test_team_commands PRIVATE ${PORT}/include ${GAME}/include ${GAME}/src)
    target_compile_definitions(test_team_commands PRIVATE HOST_PORT TARGET_DC BUILD_DATE=20000529)
    target_compile_options(test_team_commands PRIVATE -std=gnu17 -ffunction-sections -fdata-sections
        $<$<C_COMPILER_ID:GNU>:-Wno-return-mismatch>)
    target_link_options(test_team_commands PRIVATE -Wl,--gc-sections)
    add_test(NAME L16_commands COMMAND test_team_commands)

    add_executable(test_team_score test_team_score.c ${GAME}/src/cpu_level.c)
    add_executable(test_fight_output test_fight_output.c ${PORT}/game/fight.c)
    add_executable(test_arcade test_arcade.c ${GAME}/src/sel_cpu.c ${GAME}/src/sel_decide.c
        ${GAME}/src/sel_tail.c ${PORT}/game/team_cpu.c)
    add_test(NAME L19_arcade COMMAND test_arcade)
    foreach(test IN ITEMS test_team_score test_fight_output test_arcade)
        target_sources(${test} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/fighter_stub.c ${PORT}/game/team_match.c ${PORT}/game/port_session.c
            ${PORT}/game/team_roster.c ${PORT}/game/team_rules.c)
        target_include_directories(${test} PRIVATE ${PORT}/include ${PORT}/sdl ${GAME}/include ${GAME}/src)
        target_compile_definitions(${test} PRIVATE HOST_PORT TARGET_DC BUILD_DATE=20000529)
        target_compile_options(${test} PRIVATE -std=gnu17 -ffunction-sections -fdata-sections)
        target_link_options(${test} PRIVATE -Wl,--gc-sections)
    endforeach()
    add_test(NAME L17_score COMMAND test_team_score)
    add_test(NAME L17_output COMMAND test_fight_output)
endif()

if(MVC2_SDL3 AND LINUX_X86)
    # Check the shipped profiles as well as the synthetic loader catalog below.
    add_executable(test_fighter_catalog test_fighter_catalog.c ${FIGHTER_PROFILES}
        ${PORT}/game/fighter_roster.c ${PORT}/sdl/fighter_pack.c ${PORT}/sdl/fighter_audio.c)
    target_include_directories(test_fighter_catalog PRIVATE ${GEN} ${PORT}/include)
    target_compile_definitions(test_fighter_catalog PRIVATE MVC2_SDL3 MVC2_DC FIGHTER_AUDIO_NO_NLSND)
    target_compile_options(test_fighter_catalog PRIVATE -UNDEBUG)
    add_test(NAME fighter_catalog COMMAND test_fighter_catalog)

    # This catalog belongs only to this executable, never to the game.
    file(GENERATE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/fighter_catalog.inc CONTENT "FIGHTER(first)\nFIGHTER(last)\n")
    add_executable(test_fighter_loader test_fighter_loader.c ${PORT}/sdl/fighter_mods.c ${PORT}/game/fighter_roster.c)
    target_include_directories(test_fighter_loader PRIVATE ${CMAKE_CURRENT_BINARY_DIR} ${PORT}/include ${PORT}/sdl)
    target_compile_definitions(test_fighter_loader PRIVATE MVC2_SDL3 MVC2_DC)
    target_compile_options(test_fighter_loader PRIVATE -UNDEBUG)
    target_link_libraries(test_fighter_loader PRIVATE SDL3::SDL3)
    add_test(NAME fighter_loader COMMAND test_fighter_loader)

    add_executable(test_training_hud test_training_hud.c ${PORT}/sdl/training_hud.c)
    target_include_directories(test_training_hud PRIVATE ${PORT}/include ${PORT}/sdl ${PORT}/render ${GAME}/include)
    add_test(NAME training_hud COMMAND test_training_hud)

    add_executable(test_team_hud test_team_hud.c ${PORT}/sdl/team_cursor.c ${PORT}/sdl/team_hud.c
        ${PORT}/sdl/menu_type.c ${PORT}/sdl/disc_type.c
        ${PORT}/game/team_select.c ${PORT}/game/team_roster.c ${PORT}/game/team_rules.c)
    target_include_directories(test_team_hud PRIVATE ${PORT}/include ${PORT}/sdl ${PORT}/render ${GAME}/include)
    target_compile_definitions(test_team_hud PRIVATE MVC2_SDL3 MVC2_DC RD_SDL3)
    target_link_libraries(test_team_hud PRIVATE SDL3::SDL3 m)
    add_test(NAME L13_readouts COMMAND test_team_hud)

    add_executable(test_input test_input.c test_option_inputs.c ${PORT}/sdl/input_sdl.c ${PORT}/sdl/menu_sdl.c)
    add_executable(test_config test_config.c ${PORT}/sdl/start.c ${PORT}/sdl/input_sdl.c ${PORT}/sys/save_replace.c
        ${PORT}/dc/dc_vfs.c ${PORT}/dc/setup_discs.c)
    foreach(target test_input test_config)
        target_include_directories(${target} PRIVATE ${PORT}/include ${PORT}/sdl ${PORT}/render ${PORT}/snd)
        target_compile_definitions(${target} PRIVATE MVC2_SDL3 MVC2_DC RD_SDL3)
        target_compile_options(${target} PRIVATE -ffunction-sections -fdata-sections)
        target_link_options(${target} PRIVATE -Wl,--gc-sections)
        target_link_libraries(${target} PRIVATE SDL3::SDL3)
    endforeach()
    add_test(NAME L05_input COMMAND test_input)
    set_tests_properties(L05_input PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
    add_test(NAME L05_config COMMAND Python3::Interpreter
        ${CMAKE_CURRENT_SOURCE_DIR}/test_config.py $<TARGET_FILE:test_config>)
endif()

if(LINUX_X86)
    add_executable(test_vmu test_vmu.c ${PORT}/sys/save_replace.c)
    target_include_directories(test_vmu PRIVATE ${PORT}/include ${GAME}/include)
    add_test(NAME L07_vmu COMMAND test_vmu)
    add_executable(test_export test_export.c ${PORT}/sys/save_replace.c)
    target_include_directories(test_export PRIVATE ${PORT}/include ${GAME}/include)
    add_test(NAME L09_export COMMAND test_export)
    add_executable(test_color_store test_color_store.c ${PORT}/sdl/color_store.c
        ${PORT}/sys/save_replace.c ${PORT}/game/team_roster.c)
    target_include_directories(test_color_store PRIVATE ${PORT}/include ${GAME}/include)
    add_test(NAME L27_color_store COMMAND test_color_store)

    add_executable(test_color_preview test_color_preview.c ${PORT}/sdl/color_preview.c
        ${PORT}/game/team_roster.c)
    target_include_directories(test_color_preview PRIVATE ${PORT}/include ${GAME}/include)
    add_test(NAME L28_preview COMMAND test_color_preview)
    add_executable(test_color_portrait test_color_portrait.c ${PORT}/sdl/color_portrait.c
        ${PORT}/game/team_roster.c)
    target_include_directories(test_color_portrait PRIVATE ${PORT}/include ${GAME}/include)
    add_test(NAME L28_portraits COMMAND test_color_portrait)

    add_executable(test_color_display test_color_display.c ${PORT}/sdl/color_display.c
        ${PORT}/game/team_roster.c)
    target_include_directories(test_color_display PRIVATE ${PORT}/include ${GAME}/include)
    add_test(NAME L26_combat_colors COMMAND test_color_display)

    add_executable(test_color_pick test_color_pick.c ${PORT}/sdl/color_pick.c
        ${PORT}/sdl/color_display.c ${PORT}/game/team_roster.c)
    target_include_directories(test_color_pick PRIVATE ${PORT}/include ${PORT}/render ${GAME}/include)
    add_test(NAME L29_color_pick COMMAND test_color_pick)

    add_executable(test_color_editor test_color_editor.c ${PORT}/sdl/color_editor.c
        ${PORT}/sdl/color_store.c ${PORT}/sys/save_replace.c ${PORT}/game/team_roster.c)
    target_include_directories(test_color_editor PRIVATE ${PORT}/include ${GAME}/include)
    add_test(NAME L28_color_editor COMMAND test_color_editor)

    add_executable(test_music_commands test_music_commands.c ${PORT}/sdl/stage_audio.c ${PORT}/sdl/stage_audio_vfs.c ${PORT}/dc/dc_vfs.c vfs_no_image.c)
    target_compile_definitions(test_music_commands PRIVATE STAGE_AUDIO_NO_NLSND)
    target_include_directories(test_music_commands PRIVATE ${PORT}/include ${GAME}/include ${PORT}/snd)
    target_link_libraries(test_music_commands PRIVATE m pthread)
    add_test(NAME L25_music_commands COMMAND test_music_commands)

    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        add_executable(test_stage_music test_stage_music.c ${PORT}/snd/stage_music.c ${PORT}/sdl/stage_audio.c
            ${PORT}/sdl/stage_audio_vfs.c ${PORT}/dc/dc_vfs.c vfs_no_image.c)
        target_compile_definitions(test_stage_music PRIVATE STAGE_AUDIO_NO_NLSND)
        target_include_directories(test_stage_music PRIVATE ${PORT}/include ${PORT}/snd)
        target_link_libraries(test_stage_music PRIVATE m pthread)
        target_compile_options(test_stage_music PRIVATE -UNDEBUG)
        if(MVC2_SDL3)
            target_sources(test_stage_music PRIVATE test_music_menu.c ${PORT}/sdl/music_menu.c)
            add_dependencies(test_stage_music mvc2_music_icons)
            target_compile_definitions(test_stage_music PRIVATE MVC2_SDL3)
            target_include_directories(test_stage_music PRIVATE ${PORT}/sdl ${PORT}/render ${GEN})
            target_link_libraries(test_stage_music PRIVATE SDL3::SDL3)
        endif()
        add_test(NAME stage_music COMMAND test_stage_music)
    endif()

    add_executable(test_save_replace test_save_replace.c ${PORT}/sys/save_replace.c)
    target_include_directories(test_save_replace PRIVATE ${PORT}/include)
    foreach(symbol mkstemp mkstemp64 fdopen fwrite fflush fsync fseek fread __fread_chk fclose rename)
        target_link_options(test_save_replace PRIVATE -Wl,--wrap=${symbol})
    endforeach()
    add_test(NAME L07_save_replace COMMAND test_save_replace)

    add_executable(test_progress test_progress.c ${PORT}/game/port_session.c
        ${GAME}/src/dc/system.c ${GAME}/src/vms.c ${GAME}/src/ranking.c)
    target_link_options(test_progress PRIVATE -Wl,--wrap=vms_profile_save)
    add_executable(test_access test_access.c ${PORT}/game/port_session.c fighter_stub.c)
    target_include_directories(test_access PRIVATE ${PORT}/include)
    target_include_directories(test_access PRIVATE ${GAME}/src)
    add_executable(test_secret_shop test_secret_shop.c)
    target_include_directories(test_secret_shop PRIVATE ${GAME}/src)
    foreach(target test_progress test_access test_secret_shop)
        target_include_directories(${target} PRIVATE ${PORT}/include ${GAME}/include)
        target_compile_definitions(${target} PRIVATE TARGET_DC BUILD_DATE=20000529)
        target_compile_options(${target} PRIVATE ${GAME_OPTIONS} -ffunction-sections -fdata-sections)
        target_link_options(${target} PRIVATE -Wl,--gc-sections)
    endforeach()
    add_test(NAME L08_progress COMMAND test_progress)
    add_test(NAME L08_access COMMAND test_access)
    add_test(NAME secret_shop COMMAND test_secret_shop)
endif()

if(MVC2_SDL3 AND LINUX_X86)
    add_executable(test_backup test_backup.c)
    target_include_directories(test_backup PRIVATE ${PORT}/include ${PORT}/sdl ${PORT}/render ${PORT}/snd)
    target_compile_definitions(test_backup PRIVATE MVC2_SDL3 MVC2_DC RD_SDL3)
    target_link_libraries(test_backup PRIVATE SDL3::SDL3)
    add_test(NAME L07_backup COMMAND test_backup)
    set_tests_properties(L07_backup PROPERTIES TIMEOUT 15)
endif()

# Run the native fighter code with the same 32-bit layouts and arithmetic as the game.
if(LINUX_X86)
    function(ultimate_test name)
        set(target test_ultimate_${name})
        add_executable(${target} ${ARGN})
        target_include_directories(${target} PRIVATE ${PORT}/include ${GAME}/include ${GAME}/src ${GAME}/data)
        target_compile_definitions(${target} PRIVATE TARGET_DC BUILD_DATE=20000529)
        target_compile_options(${target} PRIVATE ${GAME_OPTIONS} -std=gnu17 -ffunction-sections -fdata-sections -UNDEBUG)
        target_link_options(${target} PRIVATE -Wl,--gc-sections)
        target_link_libraries(${target} PRIVATE m)
        target_sources(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/fighter_stub.c
            ${PORT}/game/training_damage.c)
        add_test(NAME ultimate_${name} COMMAND ${target})
    endfunction()
    ultimate_test(training_inputs test_training_inputs.c ${PORT}/game/training_inputs.c
        ${PORT}/sdl/training_inputs_hud.c ${PORT}/sdl/menu_font.c)
    ultimate_test(training_replay test_training_replay.c ${PORT}/game/training_replay.c)
    ultimate_test(training_damage test_training_damage.c ${GAME}/src/combo.c)
    ultimate_test(powers ultimate_powers/fixture.c ultimate_powers/test_rogue.c
        ultimate_powers/test_sakura.c ultimate_powers/test_hayato.c ultimate_powers/test_thanos.c
        ${GAME}/src/pl_com.c ${GAME}/src/s_pl12.c ${GAME}/src/s_pl36.c ${GAME}/src/hit.c
        ${PORT}/game/port_session.c ${ULTIMATE_SOURCES})
    ultimate_test(combat test_ultimate_combat.c ${GAME}/src/chrdef.c ${GAME}/src/combo.c
        ${GAME}/src/pl_act.c ${GAME}/src/pl_sub.c ${PORT}/game/port_session.c ${ULTIMATE_SOURCES})
    ultimate_test(timing ultimate_timing/fixture.c ultimate_timing/boxes.c
        ultimate_timing/trajectory.c ultimate_timing/charging_star.c
        ultimate_timing/venom.c ultimate_timing/megaman.c ${GAME}/src/pl_data_tbl.c
        ultimate_timing/senretsu.c ${GAME}/src/pl_char.c ${GAME}/src/pl_act.c ${GAME}/src/pl_com.c
        ${GAME}/src/chrmove.c ${GAME}/src/shl0b_00.c ${PORT}/game/port_session.c ${ULTIMATE_SOURCES})
    target_link_options(test_ultimate_timing PRIVATE -Wl,--wrap=pl_stand_ret)
    set_tests_properties(ultimate_timing PROPERTIES SKIP_RETURN_CODE 77)
    ultimate_test(guard landing_no_moves.c ultimate_guard/test_ultimate_guard.c ultimate_guard/fixture.c
        ultimate_guard/native_input.c ultimate_guard/native_damage.c ultimate_guard/native_team.c
        ultimate_guard/native_air_guard.c ultimate_guard/native_sentinel.c ultimate_guard/native_collision.c
        ultimate_guard/test_fourth_starter.c ultimate_guard/native_chun.c ultimate_guard/native_reaction.c
        ${PORT}/game/ultimate_routes.c ${GAME}/src/lib/libnaomi/nlmath.c
        ${GAME}/data/char_1b.c ${GAME}/data/hit_dt1b.c ${GAME}/data/frame_box1b.c ${GAME}/data/hit_1b.c
        ${GAME}/src/shl34_03.c ${GAME}/src/hit_work.c ${GAME}/src/pl_char.c ${GAME}/src/pl_sub.c
        ${GAME}/src/combo.c ${GAME}/src/chrdef.c ${GAME}/src/chrmove.c ${GAME}/src/pl_com.c
        ${PORT}/game/ultimate_combat.c ${GAME}/data/char_34.c ${GAME}/data/hit_dt34.c
        ${GAME}/data/frame_box34.c ${GAME}/data/hit_34.c)
    ultimate_test(routes test_ultimate_routes.c ${PORT}/game/ultimate_routes.c)
    ultimate_test(projectiles test_ultimate_projectiles.c ${PORT}/game/ultimate_projectiles.c)
    ultimate_test(landing test_ultimate_landing.c ${PORT}/game/ultimate_landing.c
        ${GAME}/src/s_pl10.c ${GAME}/src/s_pl2d.c ${GAME}/src/pl_com.c)
    ultimate_test(motion landing_no_moves.c ${PORT}/game/ultimate_combat.c
        ultimate_motion/test_ultimate_motion.c ultimate_motion/um_stubs.c
        ultimate_motion/um_input.c ultimate_motion/um_zangief.c ultimate_motion/um_dhalsim.c
        ultimate_motion/um_venom.c ultimate_motion/um_megaman.c ultimate_motion/um_misc.c
        ${GAME}/src/pl_com.c ${GAME}/src/s_pl05.c ${GAME}/src/s_pl26.c ${GAME}/src/s_pl01.c
        ${GAME}/src/s_pl37.c ${GAME}/src/shl15_00.c ${PORT}/game/shl23_00_host.c)
endif()
