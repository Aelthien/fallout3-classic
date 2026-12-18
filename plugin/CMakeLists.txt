cmake_minimum_required(VERSION 3.20)
project(isometric CXX)

# FOSE source copied from the game folder by Phase 0 (see PLAN.md); not in git.
set(FOSE_ROOT ${CMAKE_SOURCE_DIR}/../extern/fose_src)

# Only the FOSE files the plugin links against. Add one when the linker asks for it.
set(FOSE_SRC
    ${FOSE_ROOT}/fose/fose/GameInterface.cpp
    ${FOSE_ROOT}/fose/fose/GameTiles.cpp
    ${FOSE_ROOT}/fose/fose/Utilities.cpp
    ${FOSE_ROOT}/fose/fose/GameAPI.cpp
    ${FOSE_ROOT}/fose/fose/GameRTTI.cpp
    ${FOSE_ROOT}/fose/fose/GameTypes.cpp
    ${FOSE_ROOT}/fose/fose/GameForms.cpp
    ${FOSE_ROOT}/fose/fose/GameObjects.cpp
    ${FOSE_ROOT}/fose/fose/GameData.cpp
    ${FOSE_ROOT}/fose/fose/GameExtraData.cpp
    ${FOSE_ROOT}/fose/fose/GameBSExtraData.cpp
    ${FOSE_ROOT}/fose/fose/GameSettings.cpp
    ${FOSE_ROOT}/fose/fose/GameOSDepend.cpp
    ${FOSE_ROOT}/fose/fose_common/SafeWrite.cpp
    ${FOSE_ROOT}/common/IDebugLog.cpp
    ${FOSE_ROOT}/common/IErrors.cpp
    ${FOSE_ROOT}/common/IFileStream.cpp
    ${FOSE_ROOT}/common/IDataStream.cpp
)

# Pure-logic self-check: built first and run; a failed check fails the build.
add_executable(turns_test test/turns_test.cpp test/nav_test.cpp)
add_custom_command(TARGET turns_test POST_BUILD COMMAND turns_test)

add_library(isometric SHARED src/main.cpp src/minimap.cpp src/watch.cpp src/combat.cpp src/explore.cpp src/ray.cpp src/skin.cpp src/hud.cpp src/outline.cpp src/talk.cpp ${FOSE_SRC})
add_dependencies(isometric turns_test)
target_include_directories(isometric PRIVATE src ${FOSE_ROOT} ${FOSE_ROOT}/fose ${FOSE_ROOT}/fose/fose)
target_compile_definitions(isometric PRIVATE
    RUNTIME
    FALLOUT_VERSION=0x01070030   # 1.7.0.3, the only build FOSE supports ("1_7ng" is the German no-gore exe, not 1.7.0.4)
    _CRT_SECURE_NO_WARNINGS
    NOMINMAX)
target_compile_options(isometric PRIVATE /FIprefix.h /W3 /wd4996)
# Static CRT: players need no VC++ redistributable.
set_property(TARGET isometric PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
