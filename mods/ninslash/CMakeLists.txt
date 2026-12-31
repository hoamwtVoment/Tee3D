add_library(ns_simulation STATIC
    shared/RoomList.cpp
    shared/Arena.cpp
    shared/MapGenerator.cpp
    shared/Mechanisms.cpp
    shared/Terrain.cpp
    shared/Tuning.cpp
    shared/Camera.cpp
    shared/Hook.cpp
    shared/Impacts.cpp
    shared/TargetPhysics.cpp
    shared/Movement.cpp
    shared/BotAI.cpp
    shared/Motion.cpp
    shared/PlayerText.cpp
    shared/Simulation.cpp
    shared/SimulationCombat.cpp
)
target_include_directories(ns_simulation PUBLIC shared)

if(UNIX OR BUILD_TESTING)
    add_library(ns_room STATIC server/Room.cpp server/Controller.cpp server/Lobby.cpp)
    target_link_libraries(ns_room PUBLIC ns_simulation)
endif()
if(UNIX AND TEE_BUILD_SERVER)
    find_package(OpenSSL REQUIRED)
    find_package(Threads REQUIRED)
    add_executable(tee3d-ninslash-server server/main.cpp server/DatagramRoom.cpp shared/Datagram.cpp
        ../../server/RoomIdentity.cpp)
    if(BUILD_TESTING AND Python3_Interpreter_FOUND)
        add_test(NAME ns_first_run COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/FirstRun.py" $<TARGET_FILE:tee3d-ninslash-server>)
        set_tests_properties(ns_first_run PROPERTIES TIMEOUT 25)
    endif()
    target_link_libraries(tee3d-ninslash-server PRIVATE ns_room OpenSSL::SSL OpenSSL::Crypto Threads::Threads)
endif()
if(BUILD_TESTING)
    foreach(suite Simulation Impact Motion Arena Room Controller Lobby)
        string(TOLOWER "${suite}" name)
        add_executable(ns_${name}_tests tests/${suite}Tests.cpp)
        target_link_libraries(ns_${name}_tests PRIVATE ns_room)
        add_test(NAME ns_${name} COMMAND ns_${name}_tests)
    endforeach()
endif()
if(NOT WIN32 OR NOT TEE_BUILD_CLIENT)
    return()
endif()

# Collect non-ASCII UI text without a script runtime or a bundled font.
# Reconfigure on changes, but only rebuild the atlas code when text changes.
set(UI_TEXT "")
foreach(source Pause.cpp Vote.cpp Game.cpp HUD.cpp Emotes.cpp Console.cpp Network.h Network.cpp Chat.cpp Profile.cpp Nameplates.cpp Spectate.cpp Transport.cpp Showcase.cpp ../shared/Arena.cpp ../shared/Vote.h ../shared/GameTypes.h ../shared/Modules.h)
    set(path "${CMAKE_CURRENT_SOURCE_DIR}/client/${source}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
    file(READ "${path}" content)
    string(REGEX REPLACE "[ -~\t\r\n]" "" non_ascii "${content}")
    string(APPEND UI_TEXT "${non_ascii}")
endforeach()
configure_file(client/GlyphSet.h.in generated/GlyphSet.h @ONLY)
configure_file(client/Version.h.in generated/Version.h @ONLY)


add_library(ns_renderer STATIC
    client/Renderer.cpp
    client/Geometry.cpp
    client/HookGeometry.cpp
    client/Images.cpp
    client/Overlay.cpp
    client/EmoteAtlas.cpp
    client/assets/AssetPack.cpp
)
target_include_directories(ns_renderer PUBLIC client shared PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(ns_renderer PUBLIC d3d11 dxgi d3dcompiler windowscodecs ole32 gdi32 user32)
add_library(ns_audio STATIC client/Audio.cpp)
target_include_directories(ns_audio PUBLIC client shared)
target_link_libraries(ns_audio PUBLIC xaudio2 ole32)
add_library(ns_client STATIC
    client/Game.cpp
    client/Input.cpp
    client/Pause.cpp
    client/Console.cpp
    client/Emotes.cpp
    client/Vote.cpp
    client/Network.cpp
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
target_include_directories(ns_client PUBLIC client "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(ns_client PUBLIC ns_simulation ns_renderer ns_audio ws2_32 secur32 crypt32 bcrypt comdlg32 PRIVATE tee_transport)
if(BUILD_TESTING)
    foreach(suite Pause Console Session Profile ServerAddress)
        string(TOLOWER "${suite}" name)
        add_executable(ns_${name}_tests tests/${suite}Tests.cpp)
        target_link_libraries(ns_${name}_tests PRIVATE ns_client)
        add_test(NAME ns_${name} COMMAND ns_${name}_tests)
    endforeach()


    add_executable(ns_audio_tests tests/AudioTests.cpp)
    target_link_libraries(ns_audio_tests PRIVATE ns_audio ns_simulation)
    add_test(NAME ns_audio COMMAND ns_audio_tests "${PROJECT_SOURCE_DIR}/resources/audio" 110)
endif()

add_library(ns_game STATIC
    client/Session.cpp
    client/Landscape.cpp
    client/Mechanisms.cpp
    client/Scene.cpp
    client/TeeRenderer.cpp
    client/Props.cpp
    client/Armory.cpp
    client/Mallet.cpp
    client/Effects.cpp
    client/Blast.cpp
    client/Beam.cpp
    client/HookRenderer.cpp
    client/Showcase.cpp
    client/HUD.cpp
)
target_link_libraries(ns_game PRIVATE ns_client shell32)
