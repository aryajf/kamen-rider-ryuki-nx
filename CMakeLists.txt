cmake_minimum_required(VERSION 3.20)
set(PSXRECOMP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/psxrecomp" CACHE PATH
    "Path to psxrecomp")
if(NOT EXISTS "${PSXRECOMP_ROOT}/runtime/runtime.cmake")
    message(FATAL_ERROR
        "PSXRecomp runtime is missing: ${PSXRECOMP_ROOT}/runtime/runtime.cmake\n"
        "This project expects the psxrecomp framework checkout at ${PSXRECOMP_ROOT}.\n"
        "Run: git submodule update --init --recursive\n"
        "If psxrecomp/ is not a submodule, set -DPSXRECOMP_ROOT=<path-to-psxrecomp>.")
endif()

project(KamenRiderRyukiNX LANGUAGES C CXX)

# --- Opt-in product surfaces (OFF by default in the framework) -------------
# Scaffold prompts / flags fill these. Without recomp-ui, PSX_RECOMP_UI is OFF.
# The wizard (WIZARD_CMAKE_BLOCK / ENABLE_SETUP_WIZARD) is the first-run disc
# picker; releases are compiled from the committed generated/ C, so it never
# needs to generate or rebuild anything on a player's machine.
set(PSX_RECOMP_UI OFF CACHE BOOL
    "No recomp-ui submodule in this scaffold" FORCE)
# Full netplay UI — enable after adding recomp-ui + testing:
# if(EXISTS "${PSXRECOMP_ROOT}/lib/recomp-net/CMakeLists.txt")
#     set(PSX_NETPLAY ON CACHE BOOL "…" FORCE)
# endif()
# First-run setup wizard — enable after testing:
# set(PSX_SETUP_WIZARD ON CACHE BOOL "…" FORCE)
# Horizon has no dynamic loader (no libdl); overlays are linked statically.
if(NINTENDO_SWITCH)
    set(CMAKE_DL_LIBS "")
    # devkitPro's Switch.cmake makes Release "-g -O2". Full speed on the
    # console was measured with -O3, as on the other platforms.
    set(CMAKE_C_FLAGS_RELEASE "-O3 -DNDEBUG")
    set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")
endif()
include("${PSXRECOMP_ROOT}/runtime/runtime.cmake")

# This project's own mod catalog. The FRAMEWORK stages it -- together with its
# builtin psx.* packages -- into <exe-dir>/mods/bundled, and refuses to
# configure if a catalog exists here but is not declared. Never copy it by
# hand: five titles did, and framework 4cc04be3's rename of the staged
# directory broke all five silently (bead beads-eio.3.101).
set(PSX_PRELOADED_MODS "${CMAKE_CURRENT_SOURCE_DIR}/mods/preloaded")
if(NOT IS_DIRECTORY "${PSX_PRELOADED_MODS}")
    set(PSX_PRELOADED_MODS "NONE")
endif()
psxrecomp_add_game_runtime(psx-runtime
    PRELOADED_MODS_DIR "${PSX_PRELOADED_MODS}"
    # ENABLE_NETPLAY_IF_PRESENT
    # NETPLAY_LOBBY_URL "ws://netplay.retcomm.net:8765"
    # ENABLE_SETUP_WIZARD
    WINDOW_TITLE "Kamen Rider Ryuki"
    DEFAULT_GAME_CONFIG_PATH "game.toml"
    # AOT overlays from aot/overlays.json. Keep it
    # above GEN_FULL_GLOB: a list argument would swallow it as another source.
    GAME_OVERLAY_STATIC_C "${CMAKE_CURRENT_SOURCE_DIR}/generated/overlays_static.c"
    MAX_PLAYERS 2
    # LAUNCHER_BOXART "${CMAKE_CURRENT_SOURCE_DIR}/launcher_assets/img/boxart.tga"
    APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/psxrecomp.ico"
    # Committed game C (psxrecomp_cli.py generate; git add generated). Release
    # CI configures with -DPSXRECOMP_REQUIRE_GAME_C=ON so a checkout without
    # it fails instead of building a setup host.
    GEN_MARKER "generated/SLPS_034.95_dispatch.c"
    GEN_FULL_GLOB "generated/SLPS_034.95_full_*.c"
    # CODEGEN_SETUP_SOURCES — add with recomp-ui / wizard later
)

# One controller per multitap seat (sideways Joy-Cons on the Switch).
target_sources(psx-runtime PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/krr_input.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/krr_mods.c")
# The translated game code includes krr_fast.h (tools/fast_path.sh).
target_include_directories(psx-runtime PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

# The port's menus and updater, part of the deko3d build (the Switch, and the
# PC stand-in). Their picture and music are linked into the program, so an
# update is the one .nro.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" _KRR_VERSION)
string(STRIP "${_KRR_VERSION}" _KRR_VERSION)
set(KRR_UPDATE_REPO "aryajf/kamen-rider-ryuki-nx" CACHE STRING
    "GitHub repository the Update Game menu reads releases from")
function(krr_add_menu)
    set(_src "${CMAKE_CURRENT_SOURCE_DIR}/src/krr_menu.c" "${CMAKE_CURRENT_SOURCE_DIR}/src/krr_update.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/krr_hd.c" "${CMAKE_CURRENT_SOURCE_DIR}/src/krr_ws.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/krr_fmv.c" "${CMAKE_CURRENT_SOURCE_DIR}/src/krr_music.c")
    set(_art "${CMAKE_CURRENT_SOURCE_DIR}/assets/menu")
    target_sources(psx-runtime PRIVATE ${_src})
    set_source_files_properties(${_src} PROPERTIES
        COMPILE_DEFINITIONS "KRR_DEKO3D=1;KRR_VERSION=\"${_KRR_VERSION}\";KRR_UPDATE_REPO=\"${KRR_UPDATE_REPO}\""
        INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/switch/deko3d;${PSXRECOMP_ROOT}/runtime/include;${PSXRECOMP_ROOT}/runtime/third_party"
        COMPILE_OPTIONS "-Wa,-I${_art};-Wall")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/src/krr_menu.c" PROPERTIES
        OBJECT_DEPENDS "${_art}/background.jpg;${_art}/splash.jpg;${_art}/font.ttf;${_art}/btn0.png;${_art}/btn0s.png;${_art}/btn1.png;${_art}/btn1s.png;${_art}/btn2.png;${_art}/btn2s.png;${_art}/btn3.png;${_art}/btn3s.png")
    target_include_directories(psx-runtime PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    # Video pembuka HD: libavcodec dari devkitPro; di PC dari tools/get_ffmpeg.sh.
    set(_fmv "${CMAKE_CURRENT_SOURCE_DIR}/src/krr_fmv.c" "${CMAKE_CURRENT_SOURCE_DIR}/src/krr_music.c")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/src/krr_music.c" PROPERTIES OBJECT_DEPENDS "${_art}/music.mp3")
    if(NINTENDO_SWITCH)
        set_property(SOURCE ${_fmv} APPEND PROPERTY COMPILE_DEFINITIONS KRR_FMV=1)
        target_link_libraries(psx-runtime PRIVATE avcodec swresample avutil dav1d bz2 z)
    else()
        set_property(SOURCE ${_fmv} APPEND PROPERTY COMPILE_DEFINITIONS KRR_DEKO3D_SHIM=1)
        set(_ff "${CMAKE_CURRENT_SOURCE_DIR}/ffmpeg/root/usr")
        if(EXISTS "${_ff}/include/x86_64-linux-gnu/libavcodec/avcodec.h")
            set(_ffl "${_ff}/lib/x86_64-linux-gnu")
            set_property(SOURCE ${_fmv} APPEND PROPERTY COMPILE_DEFINITIONS KRR_FMV=1)
            set_property(SOURCE ${_fmv} APPEND PROPERTY INCLUDE_DIRECTORIES "${_ff}/include/x86_64-linux-gnu")
            target_link_libraries(psx-runtime PRIVATE "${_ffl}/libavcodec.so" "${_ffl}/libavutil.so")
            target_link_options(psx-runtime PRIVATE "-Wl,--allow-shlib-undefined" "-Wl,--disable-new-dtags"
                "-Wl,-rpath,${_ffl}:${_ffl}/blas:${_ffl}/lapack:${_ffl}/pulseaudio")
        endif()
    endif()
endfunction()

# Test only: the Switch's deko3d renderer on a PC, with its GPU library played
# by OpenGL (tests/dk_shim/dk_shim.c).
option(KRR_DEKO3D_SHIM "Run the deko3d renderer on this PC (testing)" OFF)
if(KRR_DEKO3D_SHIM AND NOT NINTENDO_SWITCH)
    set(_dk_out "${CMAKE_CURRENT_BINARY_DIR}/dksh")
    file(MAKE_DIRECTORY "${_dk_out}")
    foreach(_sh geo.vert geo.frag tex.vert tex.frag hd.frag blit.vert blit.frag pack.frag
                present.vert present.frag)
        string(REPLACE "." "_" _dk_name "${_sh}")
        configure_file("${CMAKE_CURRENT_SOURCE_DIR}/switch/deko3d/${_sh}" "${_dk_out}/${_dk_name}.dksh" COPYONLY)
    endforeach()
    target_sources(psx-runtime PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/switch/deko3d/gpu_dk_renderer.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/dk_shim/dk_shim.c")
    file(GLOB _dk_sh "${_dk_out}/*.dksh")
    # Per file, so that switching this on does not rebuild the whole game.
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/switch/deko3d/gpu_dk_renderer.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/dk_shim/dk_shim.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/krr_input.c" "${PSXRECOMP_ROOT}/runtime/src/main.cpp"
        "${PSXRECOMP_ROOT}/runtime/src/gpu_vk_renderer.c"
        PROPERTIES COMPILE_DEFINITIONS "KRR_DEKO3D=1;KRR_DEKO3D_SHIM=1"
        INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/switch/deko3d;${CMAKE_CURRENT_SOURCE_DIR}/tests/dk_shim/include;${PSXRECOMP_ROOT}/runtime/src")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/switch/deko3d/gpu_dk_renderer.c"
        PROPERTIES OBJECT_DEPENDS "${_dk_sh}" COMPILE_OPTIONS "-Wa,-I${_dk_out};-Wall")
    set_property(SOURCE "${PSXRECOMP_ROOT}/runtime/src/gpu.c" "${PSXRECOMP_ROOT}/runtime/src/gte.cpp"
        "${PSXRECOMP_ROOT}/runtime/src/dma.c" APPEND PROPERTY COMPILE_DEFINITIONS KRR_DEKO3D=1)
    krr_add_menu()
    target_link_libraries(psx-runtime PRIVATE GL curl)
endif()

# Nintendo Switch (devkitPro's Switch.cmake toolchain): Horizon platform layer
# and the .nro. See switch/switch_platform.c for what the wraps are for.
if(NINTENDO_SWITCH)
    target_sources(psx-runtime PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/switch/switch_platform.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/switch/switch_terminate.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/switch/deko3d/gpu_dk_renderer.c")
    # deko3d renderer: shaders through uam, then linked into the program.
    find_program(KRR_UAM uam HINTS "$ENV{DEVKITPRO}/tools/bin" /opt/devkitpro/tools/bin REQUIRED)
    set(_dk_out "${CMAKE_CURRENT_BINARY_DIR}/dksh")
    file(MAKE_DIRECTORY "${_dk_out}")
    set(_dk_shaders "")
    foreach(_sh geo.vert geo.frag tex.vert tex.frag hd.frag blit.vert blit.frag pack.frag
                present.vert present.frag)
        string(REPLACE "." "_" _dk_name "${_sh}")
        string(REGEX REPLACE ".*\\." "" _dk_stage "${_sh}")
        add_custom_command(OUTPUT "${_dk_out}/${_dk_name}.dksh"
            COMMAND "${KRR_UAM}" -s ${_dk_stage} -o "${_dk_out}/${_dk_name}.dksh"
                    "${CMAKE_CURRENT_SOURCE_DIR}/switch/deko3d/${_sh}"
            DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/switch/deko3d/${_sh}" VERBATIM)
        list(APPEND _dk_shaders "${_dk_out}/${_dk_name}.dksh")
    endforeach()
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/switch/deko3d/gpu_dk_renderer.c"
        PROPERTIES OBJECT_DEPENDS "${_dk_shaders}" COMPILE_OPTIONS "-Wa,-I${_dk_out};-Wall")
    target_compile_definitions(psx-runtime PRIVATE KRR_DEKO3D=1)
    target_include_directories(psx-runtime PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/switch/deko3d"
        "${PSXRECOMP_ROOT}/runtime/src")
    target_link_options(psx-runtime PRIVATE
        "-Wl,--wrap=main" "-Wl,--wrap=rename" "-Wl,--wrap=getcwd"
        "-Wl,--wrap=pthread_create" "-Wl,--wrap=abort"
        "-Wl,--wrap=SDL_CreateWindow" "-Wl,--wrap=SDL_SetWindowSize"
        "-Wl,--wrap=SDL_EGL_CreateSurface" "-Wl,--wrap=SDL_EGL_DestroySurface")
    # Direct GL calls resolve through libGLESv2's exports (Mesa dispatch).
    krr_add_menu()
    target_link_libraries(psx-runtime PRIVATE curl z GLESv2 glapi drm_nouveau deko3d nx)
    nx_generate_nacp(OUTPUT kamen-rider-ryuki-nx.nacp
        NAME "Kamen Rider Ryuki"
        AUTHOR "Javscode"
        VERSION "${_KRR_VERSION}")
    set(_krr_icon "${CMAKE_CURRENT_SOURCE_DIR}/switch/icon.jpg")
    if(EXISTS "${_krr_icon}")
        message(STATUS "Switch icon: ${_krr_icon}")
        set(_krr_icon_args ICON "${_krr_icon}")
    else()
        message(STATUS "Switch icon: libnx default")
        set(_krr_icon_args "")
    endif()
    nx_create_nro(psx-runtime
        OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/kamen-rider-ryuki-nx.nro"
        NACP kamen-rider-ryuki-nx.nacp
        ${_krr_icon_args})
endif()

# Stage runtime configs next to the exe for direct build/ launches. Only copy
# files that exist — never fail POST_BUILD when game_options.toml is absent.
foreach(_PSX_RUNTIME_CONFIG game.toml game_options.toml)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${_PSX_RUNTIME_CONFIG}")
        add_custom_command(TARGET psx-runtime POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_CURRENT_SOURCE_DIR}/${_PSX_RUNTIME_CONFIG}"
                "$<TARGET_FILE_DIR:psx-runtime>/${_PSX_RUNTIME_CONFIG}"
            COMMENT "Staging ${_PSX_RUNTIME_CONFIG}"
            VERBATIM)
    endif()
endforeach()
