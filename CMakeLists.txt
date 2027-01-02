# The D4WN - a desktop app built on Tracktion Engine (GPL-3.0) and JUCE 8.
# Tracktion Engine (with its JUCE) comes from GitHub, or -DDAW_TE_DIR=/path/to/tracktion_engine.
cmake_minimum_required(VERSION 3.22)

file(READ VERSION DAW_VERSION)
string(STRIP "${DAW_VERSION}" DAW_VERSION)
project(SwtdDaw VERSION ${DAW_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Windows: build the MSVC runtime into the plugin (no MSVCP140.dll needed). Must be set before project(),
# and MSVC is not known yet there, so check WIN32. Otherwise hosts with an older runtime DLL fail to scan it.
if(WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
if(APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "" FORCE)
endif()

set(DAW_APP_NAME "D4WN" CACHE STRING "the app name")
set(DAW_BUG_RELAY "https://d4wn-bugs.swtdr34mz.workers.dev" CACHE STRING "address of the bug-report relay (tools/bug-relay)")
set(DAW_TE_DIR "" CACHE PATH "a tracktion_engine checkout with modules/juce (empty: from GitHub)")
set(TE_ADD_EXAMPLES OFF CACHE BOOL "" FORCE)

if(NOT DAW_TE_DIR)
    include(FetchContent)
    FetchContent_Declare(tracktion
        GIT_REPOSITORY https://github.com/Tracktion/tracktion_engine.git
        GIT_TAG a0d03c5d7f2c6c24c7c25f6e8ead39e7cccf2d99   # Tracktion Engine 3.5.0 (tools/get_engine.sh pins the same)
        GIT_SUBMODULES modules/juce
        SOURCE_SUBDIR do_not_add)
    FetchContent_MakeAvailable(tracktion)
    set(DAW_TE_DIR ${tracktion_SOURCE_DIR})
endif()
include(tools/engine_patch.cmake)     # soft switching of inserts
add_subdirectory(${DAW_TE_DIR}/modules/juce juce)
add_subdirectory(${DAW_TE_DIR}/modules tracktion)

if(WIN32)
    set(D4WN_ICONS "")
else()
    set(D4WN_ICONS
        ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/resources/d4wn-icon.png"
        ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/resources/d4wn-icon.png")
endif()

juce_add_gui_app(SwtdDaw
    PRODUCT_NAME "${DAW_APP_NAME}"
    COMPANY_NAME "swtdr34mz"
    BUNDLE_ID "io.github.swtdr34mz.d4wn"
    VERSION ${DAW_VERSION}
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Recording audio"
    # the Mac ends a program that asks for one of these without a text (the Bluetooth MIDI button in SETUP; the camera: plugins of other makers)
    BLUETOOTH_PERMISSION_ENABLED TRUE
    BLUETOOTH_PERMISSION_TEXT "D4WN uses Bluetooth to connect Bluetooth MIDI keyboards and controllers."
    CAMERA_PERMISSION_ENABLED TRUE
    CAMERA_PERMISSION_TEXT "A plugin in your song wants to use the camera."
    NEEDS_CURL TRUE      # (only counts on Linux: without libcurl JUCE knows no https there; Windows and Mac bring their own)
    NEEDS_WEB_BROWSER FALSE
    PLUGINHOST_AU TRUE
    ${D4WN_ICONS})

# Windows: our own icon file with all sizes (resources/d4wn-icon.rc), so a pinned D4WN keeps its full-size logo
if(WIN32)
    target_sources(SwtdDaw PRIVATE resources/d4wn-icon.rc)
endif()

juce_add_binary_data(D4wnData SOURCES
    fonts/ChakraPetch-SemiBold.ttf
    fonts/ChakraPetch-Medium.ttf
    fonts/ChakraPetch-Bold.ttf
    fonts/Anton-Regular.ttf
    res/swtdr34mz-tag.png
    res/hologram.png
    res/hologram_glow.png
    res/city.bin
    res/devices.json
    res/phone.html
    res/phoneicon.png
    res/mark.png
    res/awake.mp4)

# Dawn's dance clips (AV1 video, more than half of a download, and they hardly ever change) are a file of their own next
# to the program, dance-<start of its SHA-256>.pack, so an update can leave them out: P0RT4L keeps the installed file when
# the new version wants the same one. New clips = a new name = the whole download once.
set(DANCE_SRC ${CMAKE_CURRENT_SOURCE_DIR}/res/dawn_clips.bin)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${DANCE_SRC})
set(DANCE_DIR ${CMAKE_CURRENT_BINARY_DIR}/dance)
file(REMOVE_RECURSE ${DANCE_DIR})
file(MAKE_DIRECTORY ${DANCE_DIR})
file(SHA256 ${DANCE_SRC} DANCE_SHA)
string(SUBSTRING ${DANCE_SHA} 0 8 DANCE_SHA)
set(DANCE_PACK dance-${DANCE_SHA}.pack)
configure_file(${DANCE_SRC} ${DANCE_DIR}/${DANCE_PACK} COPYONLY)
target_compile_definitions(SwtdDaw PRIVATE D4WN_DANCE_PACK="${DANCE_PACK}")
if(APPLE)
    set(DANCE_TO "$<TARGET_BUNDLE_CONTENT_DIR:SwtdDaw>/Resources")
else()
    set(DANCE_TO "$<TARGET_FILE_DIR:SwtdDaw>")
endif()
add_custom_command(TARGET SwtdDaw POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${DANCE_TO}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${DANCE_DIR}/${DANCE_PACK}" "${DANCE_TO}/${DANCE_PACK}"
    VERBATIM)

# the demo film: D4WN films itself (src/Film.cpp). Never on in a release
option(D4WN_FILM "Linux: --film, D4WN plays a song and is filmed" OFF)
if(D4WN_FILM)
    target_sources(SwtdDaw PRIVATE src/Film.cpp src/FilmX.cpp)
    set_source_files_properties(src/Film.cpp src/FilmX.cpp src/Main.cpp PROPERTIES COMPILE_DEFINITIONS D4WN_FILM=1)
    target_link_libraries(SwtdDaw PRIVATE X11 Xtst)
endif()

target_sources(SwtdDaw PRIVATE
    src/Main.cpp
    src/WinGpu.cpp
    src/WinStart.cpp
    src/Session.cpp
    src/External.cpp
    src/Copycat.cpp
    src/Card.cpp
    src/SongPack.cpp src/MixMap.cpp
    src/Assist.cpp
    src/GainStager.cpp
    src/Match.cpp
    src/Print.cpp
    src/Merge.cpp
    src/SongFinish.cpp
    third_party/h4nd/src/LinkServer.cpp
    third_party/qrcodegen/qrcodegen.cpp
    src/PhoneAddress.cpp
    src/PhoneLink.cpp src/Crate.cpp src/Warp.cpp src/Stretch.cpp
    src/Ideas.cpp
    src/Say.cpp
    src/SayDo.cpp
    src/WinKeys.cpp
    src/micro/Tuning.cpp
    src/ui/Theme.cpp
    src/ui/Hologram.cpp
    src/ui/CityWindow.cpp
    src/ui/Tour.cpp
    src/ui/TopBar.cpp
    src/ui/SetupWindow.cpp
    src/ui/BeatView.cpp
    src/ui/BeatGrid.cpp
    src/ui/BeatHands.cpp
    src/ui/TrackView.cpp src/ui/NoteEditor.cpp src/ui/NoteHands.cpp src/ui/NoteLanes.cpp src/ui/ArrangeScroll.cpp src/ui/ArrangeGlow.cpp
    src/ui/MixView.cpp
    src/ui/MainView.cpp
    src/ui/PanelPics.cpp src/ui/PluginPhotos.cpp src/XGrab.cpp $<$<PLATFORM_ID:Darwin>:src/MacGrab.mm>
    src/ui/RigView.cpp
    src/ui/LiveView.cpp
    src/ui/LiveStage.cpp src/ui/StageRows.cpp
    src/ui/LiveRec.cpp
    src/ui/MasterPage.cpp
    src/ui/ChordBar.cpp
    src/ui/ModView.cpp
    src/ui/AssistCard.cpp)

target_compile_definitions(SwtdDaw PRIVATE
    DAW_APP_NAME="${DAW_APP_NAME}"
    DAW_VERSION="${DAW_VERSION}"
    DAW_BUG_RELAY="${DAW_BUG_RELAY}"
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_AU=1
    $<$<PLATFORM_ID:Linux>:JUCE_PLUGINHOST_LV2=1>
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    $<$<NOT:$<PLATFORM_ID:Linux>>:JUCE_USE_CURL=0>
    $<$<PLATFORM_ID:Linux>:JUCE_LOAD_CURL_SYMBOLS_LAZILY=1>   # looked for when the first page is asked for: D4WN starts without it
    JUCE_WEB_BROWSER=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    TRACKTION_ENABLE_TIMESTRETCH_SOUNDTOUCH=1
    $<$<PLATFORM_ID:Windows>:JUCE_ASIO=1>
    $<$<PLATFORM_ID:Windows>:JUCE_ASIO_DEBUGGING=1>)   # every ASIO open/close step goes to d4wn.log (driver crashes)
# ASIO on Windows: small buffers with any audio interface (Steinberg ASIO SDK headers, GPLv3 option)
if(WIN32)
    target_include_directories(SwtdDaw PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/asiosdk)
endif()

# ERROR KIT: the drum voices of the open-source LXR-02 firmware (GPL-3.0-only, see third_party/lxr/README.md)
file(GLOB LXR_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/third_party/lxr/src/*.c ${CMAKE_CURRENT_SOURCE_DIR}/third_party/lxr/d4wn/*.c)
add_library(D4wnLxr STATIC ${LXR_SOURCES})
set_target_properties(D4wnLxr PROPERTIES C_STANDARD 11 POSITION_INDEPENDENT_CODE ON)
target_include_directories(D4wnLxr PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/lxr/shim ${CMAKE_CURRENT_SOURCE_DIR}/third_party/lxr/inc
                           PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/third_party/lxr/d4wn)
if(MSVC)
    target_compile_options(D4wnLxr PRIVATE /W0)
else()
    target_compile_options(D4wnLxr PRIVATE -w -O2)
endif()

add_subdirectory(third_party/dav1d)   # reads Dawn's clips
target_link_libraries(SwtdDaw PRIVATE
    tracktion::tracktion_core
    tracktion::tracktion_engine
    tracktion::tracktion_graph
    juce::juce_audio_devices
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_opengl
    juce::juce_recommended_config_flags
    D4wnData
    D4wnLxr
    D4wnAv1)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU")
    target_compile_options(SwtdDaw PRIVATE -Wno-unknown-pragmas)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(SwtdDaw PRIVATE "-latomic")
endif()
if(APPLE)
    target_compile_options(SwtdDaw PRIVATE "-fno-aligned-allocation")
    # D4WN and most plugins are made with JUCE, each with its own version. What the program exports, macOS gives to the plugins too (one
    # "weak" function for everybody): a plugin then runs D4WN's juce::var on its own data and dies (#541). So nothing is exported
    target_link_options(SwtdDaw PRIVATE "-Wl,-no_exported_symbols")
endif()

# tests: plain C++, no engine needed
enable_testing()
add_executable(SafetyTest tests/safety_test.cpp)
target_compile_features(SafetyTest PRIVATE cxx_std_20)
add_test(NAME safety COMMAND SafetyTest)
add_executable(VoiceDuckTest tests/voiceduck_test.cpp)      # VOICE DUCK: who talks, and the way down and back
target_compile_features(VoiceDuckTest PRIVATE cxx_std_20)
add_test(NAME voiceduck COMMAND VoiceDuckTest)
add_executable(PlugFitTest tests/plugfit_test.cpp)      # a plugin's panel in the zone: whole pixels only
target_compile_features(PlugFitTest PRIVATE cxx_std_20)
add_test(NAME plugfit COMMAND PlugFitTest)
add_executable(PhotoTest tests/photo_test.cpp)      # the photo of a plugin's panel: smaller, empty, still loading?
target_compile_features(PhotoTest PRIVATE cxx_std_20)
add_test(NAME photo COMMAND PhotoTest)
add_executable(KitMasterTest tests/kitmaster_test.cpp)      # K1T's MASTER: filter and compressor
target_compile_features(KitMasterTest PRIVATE cxx_std_20)
add_test(NAME kitmaster COMMAND KitMasterTest)
add_executable(MasterTest tests/master_test.cpp)
target_compile_features(MasterTest PRIVATE cxx_std_20)
add_test(NAME master COMMAND MasterTest)
find_package(Threads REQUIRED)
add_executable(MindTest tests/mind_test.cpp)
target_compile_features(MindTest PRIVATE cxx_std_20)
target_link_libraries(MindTest PRIVATE Threads::Threads)
add_test(NAME mind COMMAND MindTest)
add_executable(HoloTest tests/holo_test.cpp)
target_compile_features(HoloTest PRIVATE cxx_std_20)
add_test(NAME holo COMMAND HoloTest)
add_executable(EarsTest tests/ears_test.cpp)
target_compile_features(EarsTest PRIVATE cxx_std_20)
add_test(NAME ears COMMAND EarsTest)
add_executable(StretchTest tests/stretch_test.cpp)
target_compile_features(StretchTest PRIVATE cxx_std_20)
add_test(NAME stretch COMMAND StretchTest)
add_executable(ClipsTest tests/clips_test.cpp)
target_compile_features(ClipsTest PRIVATE cxx_std_20)
target_link_libraries(ClipsTest PRIVATE D4wnAv1)
add_test(NAME clips COMMAND ClipsTest ${CMAKE_CURRENT_SOURCE_DIR}/res/dawn_clips.bin)
add_executable(ChordTest tests/chord_test.cpp)
target_compile_features(ChordTest PRIVATE cxx_std_20)
add_test(NAME chordmode COMMAND ChordTest)
add_executable(OneChannelTest tests/onechannel_test.cpp)
target_compile_features(OneChannelTest PRIVATE cxx_std_20)
add_test(NAME onechannel COMMAND OneChannelTest)
add_executable(CrashTextTest tests/crashtext_test.cpp)
target_compile_features(CrashTextTest PRIVATE cxx_std_20)
add_test(NAME crashtext COMMAND CrashTextTest)
add_executable(CaptureTest tests/capture_test.cpp)
target_compile_features(CaptureTest PRIVATE cxx_std_20)
add_test(NAME capture COMMAND CaptureTest)
add_executable(PerformTest tests/perform_test.cpp)
target_compile_features(PerformTest PRIVATE cxx_std_20)
target_compile_definitions(PerformTest PRIVATE _GLIBCXX_ASSERTIONS _MSVC_STL_HARDENING=1)   # an index behind the end stops it
add_test(NAME perform COMMAND PerformTest)
add_executable(FourAmTest tests/fouram_test.cpp)
target_compile_features(FourAmTest PRIVATE cxx_std_20)
add_test(NAME fouram COMMAND FourAmTest)
add_executable(PumpTest tests/pump_test.cpp)
target_compile_features(PumpTest PRIVATE cxx_std_20)
add_test(NAME pump COMMAND PumpTest)
add_executable(SurfaceTest tests/surface_test.cpp)
target_compile_features(SurfaceTest PRIVATE cxx_std_20)
add_test(NAME surface COMMAND SurfaceTest)
add_executable(KitTest tests/kit_test.cpp)
target_compile_features(KitTest PRIVATE cxx_std_20)
target_link_libraries(KitTest PRIVATE juce::juce_audio_basics D4wnLxr)
target_compile_definitions(KitTest PRIVATE JUCE_STANDALONE_APPLICATION=1 JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
add_test(NAME kit COMMAND KitTest)
add_executable(BridgeTest tests/statebridge_test.cpp)
target_compile_features(BridgeTest PRIVATE cxx_std_20)
target_link_libraries(BridgeTest PRIVATE juce::juce_core)
target_compile_definitions(BridgeTest PRIVATE JUCE_STANDALONE_APPLICATION=1 JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
add_test(NAME statebridge COMMAND BridgeTest)
add_executable(LinkStopTest tests/link_stop_test.cpp third_party/h4nd/src/LinkServer.cpp)   # the line to H4ND, 3Y3 and T1LT, closed 60 times
target_compile_features(LinkStopTest PRIVATE cxx_std_20)
target_include_directories(LinkStopTest PRIVATE third_party/h4nd/src third_party/h4nd/core)
target_link_libraries(LinkStopTest PRIVATE juce::juce_core)
target_compile_definitions(LinkStopTest PRIVATE JUCE_STANDALONE_APPLICATION=1 JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
add_test(NAME linkstop COMMAND LinkStopTest)

add_executable(LightTest tests/light_test.cpp)
target_compile_features(LightTest PRIVATE cxx_std_17)
add_test(NAME light COMMAND LightTest)
add_executable(VoiceTest tests/voice_test.cpp)
target_compile_features(VoiceTest PRIVATE cxx_std_20)
add_test(NAME voice COMMAND VoiceTest)
add_executable(FollowTest tests/follow_test.cpp)
target_compile_features(FollowTest PRIVATE cxx_std_20)
add_test(NAME follow COMMAND FollowTest)
add_executable(NoteFxTest tests/notefx_test.cpp)
target_compile_features(NoteFxTest PRIVATE cxx_std_20)
add_test(NAME notefx COMMAND NoteFxTest)
add_executable(MicroTuneTest tests/microtune_test.cpp src/micro/Tuning.cpp)
target_compile_features(MicroTuneTest PRIVATE cxx_std_20)
add_test(NAME microtune COMMAND MicroTuneTest)
add_executable(BodyTest tests/body_test.cpp)
target_compile_features(BodyTest PRIVATE cxx_std_20)
add_test(NAME body COMMAND BodyTest)
add_executable(FinishTest tests/finish_test.cpp)
target_compile_features(FinishTest PRIVATE cxx_std_20)
add_test(NAME finish COMMAND FinishTest)
add_executable(BlindTest tests/blind_test.cpp)
target_compile_features(BlindTest PRIVATE cxx_std_20)
add_test(NAME blind COMMAND BlindTest)
add_executable(SampleMatchTest tests/samplematch_test.cpp)
target_compile_features(SampleMatchTest PRIVATE cxx_std_20)
add_test(NAME samplematch COMMAND SampleMatchTest)
add_executable(AssistTest tests/assist_test.cpp)
target_compile_features(AssistTest PRIVATE cxx_std_20)
add_test(NAME assist COMMAND AssistTest)
add_executable(GainTest tests/gain_test.cpp)
target_compile_features(GainTest PRIVATE cxx_std_20)
add_test(NAME gain COMMAND GainTest)
add_executable(MatchTest tests/match_test.cpp)
target_compile_features(MatchTest PRIVATE cxx_std_20)
add_test(NAME match COMMAND MatchTest)
add_executable(SayTest tests/say_test.cpp src/Say.cpp)
target_compile_features(SayTest PRIVATE cxx_std_20)
target_link_libraries(SayTest PRIVATE juce::juce_core)
target_compile_definitions(SayTest PRIVATE JUCE_STANDALONE_APPLICATION=1 JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
add_test(NAME say COMMAND SayTest)
add_executable(LoudnessTest tests/loudness_test.cpp)
target_compile_features(LoudnessTest PRIVATE cxx_std_20)
target_link_libraries(LoudnessTest PRIVATE juce::juce_audio_basics)
target_compile_definitions(LoudnessTest PRIVATE JUCE_STANDALONE_APPLICATION=1 JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
add_test(NAME loudness COMMAND LoudnessTest)
# the whole app, headless: slice a loop, save, open again, undo; LEARN a controller knob (Linux, with xvfb)
find_program (XVFB_RUN xvfb-run)
if (XVFB_RUN AND UNIX AND NOT APPLE)
    add_test(NAME app_roundtrip COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 0 1200 800 x slice WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_learn COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1200 800 x learn WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_mixroom COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 2 1400 900 x abmix arranger WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_assist COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1400 1000 x assist autogain matching WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_bars COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1600 960 x bars WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_print COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1400 1000 x print printrec WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_merge COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1400 1000 x merge WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_finish COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1500 950 x finish WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_blind COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 2 1500 950 x blind WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_digger COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1400 1000 x digger WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_rows COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1400 1000 x rows WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_follow COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 2 1400 1000 x follow mixer2 city duel WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_plocks COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1400 1000 x plocks WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_voicetune COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1400 1000 x voicetune WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_dropfx COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1400 1000 x dropfx WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_notefx COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1400 1000 x notefx WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_tools COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1200 800 x tools WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_glide COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1200 800 x glide WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_repeat COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1200 800 x repeatsteps uisize startpic sololamp WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_say COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1200 800 x sayit WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_listen COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1200 800 x listen WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_groups COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1200 800 x groups WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_racks COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1200 800 x racks WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_presets COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1200 800 x presets WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_fold COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1200 800 x fold WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_ideas COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1200 800 x ideas samplevol freshsong po16 winsize midimulti keyfit masteroff panelgone livegrid beatgrid scrollbars focustest WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_clickall COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1400 900 x clickall delcheck recarm steps128 tour synthtip setup routing autorec autooverride snaptake newwhilerec keysdev floatpanel WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_hands COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1200 900 x hands holostand WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_crackle COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1580 900 x crackle WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_templates COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1500 900 x templates WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_notes COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1500 900 x notetools WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_4am COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1500 900 x fouramtest WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_audiorec COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1200 800 x audiorec WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_handtools COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1536 864 x handtools WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_crate COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1500 900 x crate WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_ears COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1200 800 x dawnhears WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_kitmaster COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1500 900 x kitpanel kitmaster WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_faders COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1500 900 x mixfaders WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    # notes lie where they were played. Linux only: ALSA's null device is a sound card that runs without one
    if (UNIX AND NOT APPLE)
        file(WRITE ${CMAKE_BINARY_DIR}/nullcard/.asoundrc "pcm.!default { type null }\nctl.!default { type null }\n")
        add_test(NAME app_miditake COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1500 900 x miditake WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
        set_tests_properties(app_audiorec PROPERTIES RUN_SERIAL TRUE TIMEOUT 1200)
        set_tests_properties(app_miditake PROPERTIES ENVIRONMENT "HOME=${CMAKE_BINARY_DIR}/nullcard" RUN_SERIAL TRUE TIMEOUT 300)
        # PHONE LINK with a stand-in phone on a real socket: clips have to run for it, so the same card (and a home of its own)
        file(WRITE ${CMAKE_BINARY_DIR}/phonecard/.asoundrc "pcm.!default { type null }\nctl.!default { type null }\n")
        add_test(NAME app_phone COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1200 800 x phonelink WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
        set_tests_properties(app_phone PROPERTIES ENVIRONMENT "HOME=${CMAKE_BINARY_DIR}/phonecard" RUN_SERIAL TRUE TIMEOUT 300)
    endif()
    add_test(NAME app_phoneglide COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1200 800 x phoneglide WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    set_tests_properties(app_phoneglide PROPERTIES RUN_SERIAL TRUE TIMEOUT 400)      # (it listens in real time)
    add_test(NAME app_zoomcost COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1580 900 x zoomcost WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_takes COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1200 800 x takes touchlane shelves secondlook onestep goneknob WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_panels COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 0 1600 960 x panels WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_cards COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 0 1600 960 x cards twokeys midiuse WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_external COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1600 1000 x external WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_inputs COMMAND ${XVFB_RUN} -a $<TARGET_FILE:SwtdDaw> --shot selftest.png 1 1600 1000 x inputs WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    set_tests_properties(app_inputs PROPERTIES RUN_SERIAL TRUE)      # (it listens in real time)
elseif(WIN32)      # the plugins' cards: files, paths and dates are another thing on Windows
    add_test(NAME app_cards COMMAND SwtdDaw --shot selftest.png 0 1600 960 x cards midiuse startpic WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_external COMMAND SwtdDaw --shot selftest.png 1 1600 1000 x external WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    add_test(NAME app_panels COMMAND SwtdDaw --shot selftest.png 0 1600 960 x panels WORKING_DIRECTORY ${CMAKE_BINARY_DIR})   # Direct2D: the pictures beside the menus
endif()

# D4WN keeps a PDB on Windows (not shipped): a crash report's offsets become file and line with it
# (a quick build, pull requests only: the same lines inside the objects, ccache cannot keep /Zi)
if(MSVC)
    if(SWTD_QUICK)
        target_compile_options(SwtdDaw PRIVATE /Z7)
    else()
        target_compile_options(SwtdDaw PRIVATE /Zi)
    endif()
    target_link_options(SwtdDaw PRIVATE /DEBUG /OPT:REF /OPT:ICF)
endif()
