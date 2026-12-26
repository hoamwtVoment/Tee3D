cmake_minimum_required(VERSION 3.20)
project(tee3d VERSION 0.2.4 LANGUAGES CXX)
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

if(UNIX OR BUILD_TESTING)
    add_library(tee_directory STATIC mastersrv/DirectoryRegistry.cpp)
    target_link_libraries(tee_directory PUBLIC tee_directory_protocol)
    target_include_directories(tee_directory PUBLIC mastersrv)
    add_library(tee_room STATIC server/Room.cpp server/Controller.cpp)
    target_link_libraries(tee_room PUBLIC tee_simulation)
endif()
if(UNIX)
    find_package(OpenSSL REQUIRED)
    find_package(Threads REQUIRED)
    add_executable(tee3d-master mastersrv/Master.cpp)
    target_link_libraries(tee3d-master PRIVATE tee_directory OpenSSL::Crypto)
    add_executable(tee3d-server server/main.cpp server/DatagramRoom.cpp shared/Datagram.cpp)
    target_link_libraries(tee3d-server PRIVATE tee_room tee_directory_protocol OpenSSL::SSL OpenSSL::Crypto Threads::Threads)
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
    if(UNIX)
        add_executable(browser_probe tests/BrowserProbe.cpp client/ServerBrowser.cpp)
        target_include_directories(browser_probe PRIVATE client)
        target_link_libraries(browser_probe PRIVATE tee_directory_protocol Threads::Threads)
        find_package(Python3 COMPONENTS Interpreter QUIET)
        find_program(OPENSSL_CLI openssl)
        if(Python3_Interpreter_FOUND AND OPENSSL_CLI)
            add_test(NAME directory_loopback COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/DirectoryLive.py"
                $<TARGET_FILE:tee3d-master> $<TARGET_FILE:tee3d-server> $<TARGET_FILE:browser_probe>)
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
if(NOT WIN32)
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
    client/Images.cpp
    client/Overlay.cpp
    client/EmoteAtlas.cpp
    client/assets/AssetPack.cpp
)
target_include_directories(tee_renderer PUBLIC client shared PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(tee_renderer PUBLIC d3d11 dxgi d3dcompiler windowscodecs ole32 gdi32 user32)
add_library(tee_audio STATIC client/Audio.cpp)
target_include_directories(tee_audio PUBLIC client shared)
target_link_libraries(tee_audio PUBLIC xaudio2 ole32)
add_library(tee_client STATIC
    client/Game.cpp
    client/Credits.cpp
    client/StartMenu.cpp
    client/Localization.cpp
    client/KillFeed.cpp
    client/Input.cpp
    client/Pause.cpp
    client/Console.cpp
    client/ConsoleCommands.cpp
    client/GraphicsCommands.cpp
    client/Emotes.cpp
    client/Vote.cpp
    client/Network.cpp
    client/ServerAddress.cpp
    client/ServerBrowser.cpp
    client/Prediction.cpp
    client/Profile.cpp
    client/Nameplates.cpp
    client/Transport.cpp
    client/RealtimeClient.cpp
    shared/Datagram.cpp
    client/Admin.cpp
    client/Settings.cpp
    client/Chat.cpp
    client/TextEntry.cpp
    client/Spectate.cpp
)
target_include_directories(tee_client PUBLIC client "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(tee_client PUBLIC tee_simulation tee_directory_protocol tee_renderer tee_audio ws2_32 secur32 crypt32 bcrypt comdlg32)
if(BUILD_TESTING)
    foreach(suite Pause Console Session Profile ServerAddress)
        string(TOLOWER "${suite}" name)
        add_executable(${name}_tests tests/${suite}Tests.cpp)
        target_link_libraries(${name}_tests PRIVATE tee_client)
        add_test(NAME ${name} COMMAND ${name}_tests)
    endforeach()
    add_executable(room_live EXCLUDE_FROM_ALL tests/RoomLive.cpp)
    target_link_libraries(room_live PRIVATE tee_client)
    add_executable(localization_tests tests/LocalizationTests.cpp)
    target_link_libraries(localization_tests PRIVATE tee_client)
    add_test(NAME localization COMMAND localization_tests "${CMAKE_CURRENT_SOURCE_DIR}/resources/languages/en.txt")
    add_executable(audio_tests tests/AudioTests.cpp)
    target_link_libraries(audio_tests PRIVATE tee_audio tee_simulation)
    add_test(NAME audio COMMAND audio_tests "${CMAKE_CURRENT_SOURCE_DIR}/resources/audio" 107)
endif()

add_executable(tee3d WIN32
    "${CMAKE_CURRENT_BINARY_DIR}/generated/Version.rc"
    client/main.cpp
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
    client/Preview.cpp
    client/Benchmark.cpp
    client/Showcase.cpp
    client/HUD.cpp
    client/KillFeedRenderer.cpp
)
target_link_libraries(tee3d PRIVATE tee_client shell32)

add_custom_command(TARGET tee3d POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/resources"
        "$<TARGET_FILE_DIR:tee3d>/resources"
    COMMENT "Copying texture and sound banks beside tee3d.exe"
    VERBATIM
)
