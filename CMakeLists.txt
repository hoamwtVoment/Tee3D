cmake_minimum_required(VERSION 3.20)
project(tee3d VERSION 0.2.5 LANGUAGES CXX)
include(CTest)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    add_compile_options(/W4 /permissive- /EHsc /utf-8 /MP3)
    add_compile_definitions(UNICODE _UNICODE)
endif()

# The standalone directory needs only the directory protocol and name validation.
add_library(tee_player_text STATIC shared/PlayerText.cpp)
target_include_directories(tee_player_text PUBLIC shared)
add_library(tee_directory_protocol STATIC shared/Directory.cpp)
target_link_libraries(tee_directory_protocol PUBLIC tee_player_text)

add_library(tee_simulation STATIC
    shared/Arena.cpp
    shared/map/DataFile.cpp
    shared/map/MapLoader.cpp
    shared/map/Legacy.cpp
    shared/Terrain.cpp
    shared/Tuning.cpp
    shared/Camera.cpp
    shared/Hook.cpp
    shared/Impacts.cpp
    shared/TargetPhysics.cpp
    shared/Movement.cpp
    shared/Ninja.cpp
    shared/Motion.cpp
    shared/SystemNotice.cpp
    shared/Simulation.cpp
    shared/SimulationCombat.cpp
)
target_link_libraries(tee_simulation PUBLIC tee_player_text)
# Tests, the room server and the client all resolve maps beside their executable.
add_custom_target(tee_maps
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/maps"
        "$<TARGET_FILE_DIR:tee_simulation>/resources/maps"
    VERBATIM)
add_dependencies(tee_simulation tee_maps)
add_executable(tee3d-mapcheck tools/MapCheck.cpp)
target_link_libraries(tee3d-mapcheck PRIVATE tee_simulation)

option(TEE_BUILD_SERVER "Build the room and directory servers (requires OpenSSL)" ${UNIX})
option(TEE_BUILD_CLIENT "Build the game client" ${WIN32})
if(TEE_BUILD_CLIENT OR (TEE_BUILD_SERVER AND BUILD_TESTING))
    add_library(tee_transport STATIC client/Transport.cpp client/RealtimeClient.cpp
        client/ServerAddress.cpp shared/Datagram.cpp)
    target_include_directories(tee_transport PUBLIC client shared)
    if(WIN32)
        target_link_libraries(tee_transport PRIVATE ws2_32 secur32 crypt32 bcrypt)
    else()
        find_package(OpenSSL REQUIRED)
        target_link_libraries(tee_transport PRIVATE OpenSSL::SSL OpenSSL::Crypto)
    endif()
endif()
if(TEE_BUILD_SERVER OR BUILD_TESTING)
    add_library(tee_directory STATIC mastersrv/DirectoryRegistry.cpp)
    target_link_libraries(tee_directory PUBLIC tee_directory_protocol)
    target_include_directories(tee_directory PUBLIC mastersrv)
    add_library(tee_room STATIC server/Room.cpp server/Controller.cpp)
    target_link_libraries(tee_room PUBLIC tee_simulation)
endif()
if(TEE_BUILD_SERVER)
    find_package(OpenSSL REQUIRED)
    find_package(Threads REQUIRED)
    add_executable(tee3d-master mastersrv/Master.cpp)
    target_link_libraries(tee3d-master PRIVATE tee_directory OpenSSL::Crypto)
    add_executable(tee3d-server server/main.cpp server/RoomIdentity.cpp server/DatagramRoom.cpp shared/Datagram.cpp)
    target_link_libraries(tee3d-server PRIVATE tee_room tee_directory_protocol OpenSSL::SSL OpenSSL::Crypto Threads::Threads)
    if(WIN32)
        configure_file(server/Icon.rc.in generated/ServerIcon.rc @ONLY)
        target_sources(tee3d-server PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/ServerIcon.rc")
        target_link_libraries(tee3d-server PRIVATE advapi32)
        target_compile_definitions(tee3d-master PRIVATE NOMINMAX)
        foreach(target tee3d-master tee3d-server)
            target_link_libraries(${target} PRIVATE ws2_32 bcrypt crypt32)
        endforeach()
    endif()
endif()
if(BUILD_TESTING)
    find_package(Python3 3.9 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        add_test(NAME map_format COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/MapTests.py" $<TARGET_FILE:tee3d-mapcheck>)
    endif()
    add_executable(killfeed_tests tests/KillFeedTests.cpp client/KillFeed.cpp client/Localization.cpp)
    target_include_directories(killfeed_tests PRIVATE client)
    target_link_libraries(killfeed_tests PRIVATE tee_room)
    add_test(NAME killfeed COMMAND killfeed_tests)
    add_executable(visibility_tests tests/VisibilityTests.cpp)
    target_include_directories(visibility_tests PRIVATE client shared)
    add_test(NAME visibility COMMAND visibility_tests)
    add_executable(directory_tests tests/DirectoryTests.cpp)
    target_link_libraries(directory_tests PRIVATE tee_directory)
    add_test(NAME directory COMMAND directory_tests)
    add_executable(serveraddress_tests tests/ServerAddressTests.cpp client/ServerAddress.cpp)
    target_include_directories(serveraddress_tests PRIVATE client shared)
    add_test(NAME serveraddress COMMAND serveraddress_tests)
    if(TEE_BUILD_SERVER)
        add_executable(transport_probe tests/TransportProbe.cpp)
        target_link_libraries(transport_probe PRIVATE tee_transport tee_simulation)
        add_executable(browser_probe tests/BrowserProbe.cpp client/ServerBrowser.cpp)
        target_include_directories(browser_probe PRIVATE client)
        target_link_libraries(browser_probe PRIVATE tee_directory_protocol Threads::Threads)
        find_package(Python3 COMPONENTS Interpreter QUIET)
        if(WIN32)
            target_link_libraries(browser_probe PRIVATE ws2_32)
        endif()
        find_program(OPENSSL_CLI openssl)
        if(Python3_Interpreter_FOUND AND OPENSSL_CLI)
            add_test(NAME directory_loopback COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/DirectoryLive.py"
                $<TARGET_FILE:tee3d-master> $<TARGET_FILE:tee3d-server> $<TARGET_FILE:browser_probe>
                "${OPENSSL_CLI}" $<TARGET_FILE:transport_probe>)
            set_tests_properties(directory_loopback PROPERTIES TIMEOUT 110 RUN_SERIAL TRUE)
        endif()
    endif()
    foreach(suite Simulation Impact Motion Arena Room Controller Aim Ninja)
        string(TOLOWER "${suite}" name)
        add_executable(${name}_tests tests/${suite}Tests.cpp)
        target_link_libraries(${name}_tests PRIVATE tee_room)
        add_test(NAME ${name} COMMAND ${name}_tests)
    endforeach()
endif()
if(UNIX AND BUILD_TESTING AND NOT TEE_BUILD_CLIENT)
    find_package(SDL2 QUIET CONFIG)
endif()
if(TEE_BUILD_CLIENT OR (BUILD_TESTING AND TARGET SDL2::SDL2))
    add_library(tee_audio STATIC client/AudioBank.cpp)
    target_include_directories(tee_audio PUBLIC client shared)
    if(WIN32)
        target_sources(tee_audio PRIVATE client/Audio.cpp)
        target_link_libraries(tee_audio PUBLIC xaudio2 ole32)
    else()
        find_package(SDL2 REQUIRED CONFIG)
        target_sources(tee_audio PRIVATE client/AudioSDL.cpp)
        target_link_libraries(tee_audio PRIVATE SDL2::SDL2)
    endif()
    if(BUILD_TESTING)
        add_executable(audio_tests tests/AudioTests.cpp)
        target_link_libraries(audio_tests PRIVATE tee_audio tee_simulation)
        add_test(NAME audio COMMAND audio_tests "${CMAKE_CURRENT_SOURCE_DIR}/resources/audio" 107)
        if(NOT WIN32)
            add_executable(input_sdl_tests tests/InputSDLTests.cpp client/InputSDL.cpp)
            target_include_directories(input_sdl_tests PRIVATE client shared)
            target_link_libraries(input_sdl_tests PRIVATE SDL2::SDL2)
            # SDL's dummy video driver cannot capture relative mouse motion.
            find_program(XVFB_RUN xvfb-run)
            if(XVFB_RUN)
                add_test(NAME input_sdl COMMAND "${XVFB_RUN}" -a $<TARGET_FILE:input_sdl_tests>)
                # Xvfb can still probe a host GPU through GLX (notably WSL).
                # Keep the input test independent of hardware and vendor driver lifetimes.
                set_tests_properties(input_sdl PROPERTIES ENVIRONMENT
                    "SDL_VIDEODRIVER=x11;LIBGL_ALWAYS_SOFTWARE=1;LP_NUM_THREADS=1")
            elseif(DEFINED ENV{DISPLAY} OR DEFINED ENV{WAYLAND_DISPLAY})
                add_test(NAME input_sdl COMMAND input_sdl_tests)
            endif()
            add_test(NAME audio_device COMMAND audio_tests "${CMAKE_CURRENT_SOURCE_DIR}/resources/audio" 107 --device)
            set_tests_properties(audio_device PROPERTIES ENVIRONMENT "SDL_AUDIODRIVER=disk;SDL_DISKAUDIOFILE=tee3d-audio.raw")
        endif()
    endif()
endif()
add_subdirectory(mods/ninslash)
if(NOT TEE_BUILD_CLIENT)
    return()
endif()

# Collect non-ASCII UI text without a script runtime or a bundled font.
# Reconfigure on changes, but only rebuild the atlas code when text changes.
set(UI_TEXT "")
foreach(source Pause.cpp StartMenu.cpp Credits.cpp CreditsRenderer.cpp Vote.cpp Game.cpp HUD.cpp KillFeed.cpp KillFeedRenderer.cpp Emotes.cpp Console.cpp Network.h Network.cpp Chat.cpp Profile.cpp Nameplates.cpp Spectate.cpp Transport.cpp Showcase.cpp Localization.cpp ../resources/languages/en.txt ../shared/Vote.h ../shared/SystemNotice.cpp ../server/Controller.cpp)
    set(path "${CMAKE_CURRENT_SOURCE_DIR}/client/${source}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
    file(READ "${path}" content)
    string(REGEX REPLACE "[ -~\t\r\n]" "" non_ascii "${content}")
    string(APPEND UI_TEXT "${non_ascii}")
endforeach()
configure_file(client/GlyphSet.h.in generated/GlyphSet.h @ONLY)
configure_file(client/Version.h.in generated/Version.h @ONLY)
configure_file(client/Version.rc.in generated/Version.rc @ONLY)

add_library(tee_renderer STATIC
    client/Renderer.cpp
    client/Geometry.cpp
    client/HookGeometry.cpp
    client/Overlay.cpp
    client/EmoteAtlas.cpp
    client/assets/AssetPack.cpp
)
target_include_directories(tee_renderer PUBLIC client shared PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
if(WIN32)
    target_sources(tee_renderer PRIVATE client/Images.cpp)
    target_link_libraries(tee_renderer PUBLIC d3d11 dxgi d3dcompiler windowscodecs ole32 gdi32 user32)
else()
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    find_package(OpenGL REQUIRED)
    find_package(GLEW REQUIRED)
    find_package(PNG REQUIRED)
    find_package(Freetype REQUIRED)
    find_program(GLSLANG glslangValidator REQUIRED)
    find_program(SPIRV_CROSS spirv-cross REQUIRED)
    set(glsl "${CMAKE_CURRENT_BINARY_DIR}/generated/GLShaders.h")
    add_custom_command(OUTPUT "${glsl}"
        COMMAND "${Python3_EXECUTABLE}" tools/compile_glsl.py "${GLSLANG}" "${SPIRV_CROSS}"
                "${glsl}" client/Shaders.h client/Backdrop.h
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        DEPENDS tools/compile_glsl.py client/Shaders.h client/Backdrop.h VERBATIM)
    target_sources(tee_renderer PRIVATE client/RendererGL.cpp "${glsl}")
    target_link_libraries(tee_renderer PRIVATE OpenGL::GL GLEW::GLEW PNG::PNG Freetype::Freetype SDL2::SDL2)
endif()
add_library(tee_client STATIC
    client/Game.cpp
    client/Credits.cpp
    client/StartMenu.cpp
    client/Localization.cpp
    client/KillFeed.cpp
    client/Pause.cpp
    client/Console.cpp
    client/ConsoleCommands.cpp
    client/GraphicsCommands.cpp
    client/Emotes.cpp
    client/Vote.cpp
    client/Network.cpp
    client/ServerBrowser.cpp
    client/Prediction.cpp
    client/Profile.cpp
    client/Nameplates.cpp
    client/Admin.cpp
    client/Settings.cpp
    client/Chat.cpp
    client/TextEntry.cpp
    client/Spectate.cpp
)
target_include_directories(tee_client PUBLIC client "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(tee_client PUBLIC tee_simulation tee_directory_protocol tee_renderer tee_audio tee_transport)
if(WIN32)
    target_sources(tee_client PRIVATE client/Input.cpp)
    target_link_libraries(tee_client PUBLIC ws2_32 bcrypt comdlg32)
else()
    find_package(Threads REQUIRED)
    target_sources(tee_client PRIVATE client/InputSDL.cpp)
    target_link_libraries(tee_client PUBLIC SDL2::SDL2 OpenSSL::Crypto Threads::Threads)
endif()
if(BUILD_TESTING)
    foreach(suite Pause Console Session Profile)
        string(TOLOWER "${suite}" name)
        add_executable(${name}_tests tests/${suite}Tests.cpp)
        target_link_libraries(${name}_tests PRIVATE tee_client)
        add_test(NAME ${name} COMMAND ${name}_tests)
    endforeach()
    if(TEE_BUILD_SERVER AND Python3_Interpreter_FOUND)
        add_executable(first_join tests/FirstJoin.cpp)
        target_link_libraries(first_join PRIVATE tee_client)
        add_test(NAME first_run COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/FirstRun.py"
            $<TARGET_FILE:tee3d-server> $<TARGET_FILE:first_join>
            "${CMAKE_CURRENT_SOURCE_DIR}/server/server.cfg.example")
        set_tests_properties(first_run PROPERTIES TIMEOUT 75 RUN_SERIAL TRUE)
    endif()
    if(WIN32)
        add_executable(room_live EXCLUDE_FROM_ALL tests/RoomLive.cpp)
        target_link_libraries(room_live PRIVATE tee_client)
    endif()
    add_executable(localization_tests tests/LocalizationTests.cpp)
    target_link_libraries(localization_tests PRIVATE tee_client)
    add_test(NAME localization COMMAND localization_tests "${CMAKE_CURRENT_SOURCE_DIR}/resources/languages/en.txt")
endif()

add_executable(tee3d WIN32
    client/Landscape.cpp
    client/Scene.cpp
    client/CreditsRenderer.cpp
    client/CreditModels.cpp
    client/TeeRenderer.cpp
    client/Props.cpp
    client/Mallet.cpp
    client/Effects.cpp
    client/Blast.cpp
    client/Beam.cpp
    client/HookRenderer.cpp
    client/HUD.cpp
    client/KillFeedRenderer.cpp
)
target_link_libraries(tee3d PRIVATE tee_client)
if(WIN32)
    target_sources(tee3d PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/Version.rc"
        client/main.cpp client/Preview.cpp client/Benchmark.cpp client/Showcase.cpp)
    target_link_libraries(tee3d PRIVATE shell32 ns_game)
    if(BUILD_TESTING)
        add_test(NAME switch_modes COMMAND tee3d --smoke-modes)
        set_tests_properties(switch_modes PROPERTIES TIMEOUT 45)
        if(Python3_Interpreter_FOUND)
            add_test(NAME switch_fallback COMMAND "${Python3_EXECUTABLE}" -B
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/ModeFallback.py" $<TARGET_FILE:tee3d>)
            set_tests_properties(switch_fallback PROPERTIES TIMEOUT 45)
        endif()
    endif()
else()
    target_sources(tee3d PRIVATE client/MainSDL.cpp)
    if(BUILD_TESTING AND XVFB_RUN)
        add_test(NAME render_sdl COMMAND "${XVFB_RUN}" -a -s "-screen 0 1280x720x24"
            "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/RenderSDL.py"
            $<TARGET_FILE:tee3d> "${CMAKE_CURRENT_BINARY_DIR}/frames")
        set_tests_properties(render_sdl PROPERTIES TIMEOUT 90
            ENVIRONMENT "SDL_VIDEODRIVER=x11;SDL_AUDIODRIVER=dummy;LIBGL_ALWAYS_SOFTWARE=1;LP_NUM_THREADS=1")
    endif()
endif()

add_custom_command(TARGET tee3d POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/resources"
        "$<TARGET_FILE_DIR:tee3d>/resources"
    COMMENT "Copying texture and sound banks beside the game"
    VERBATIM
)
