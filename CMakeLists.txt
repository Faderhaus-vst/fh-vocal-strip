cmake_minimum_required(VERSION 3.22)

# Statische MSVC-Runtime: das Plugin braucht kein extra VC++-Redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Versionsnummer kommt aus der Datei VERSION
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" APP_VERSION LIMIT_COUNT 1)
string(STRIP "${APP_VERSION}" APP_VERSION)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")

project(FhVocalStrip VERSION ${APP_VERSION})

add_subdirectory(libs/JUCE)
include(design/DesignSystem.cmake)
include(kit/PbKit.cmake)

# Modules = the module plugins (FH_MODULES_DIR, modules/ or the development folders), copied into the build folder while
# configuring (tools/import_modules.py). If a module changes, CMake reconfigures on the next build.
set(PBV_GEN "${CMAKE_BINARY_DIR}/pbv")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/import_modules.py" --dest "${PBV_GEN}/Modules"
                RESULT_VARIABLE pbv_import_result OUTPUT_VARIABLE pbv_import_out ERROR_VARIABLE pbv_import_err)
message(STATUS "${pbv_import_out}")
if(NOT pbv_import_result EQUAL 0)
    message(FATAL_ERROR "${pbv_import_err}")
endif()
include("${PBV_GEN}/Modules/sources.cmake")
include("${PBV_GEN}/Modules/depends.cmake")
include_directories("${PBV_GEN}")

set(PBV_ENGINE_SOURCES
    Source/Engine/Modules.cpp
    Source/Engine/Chain.cpp
    Source/Engine/Embedded.cpp
    Source/Engine/Params.cpp
    ${PBV_MODULE_SOURCES}
    ${PBV_EMBEDDED_SOURCES})

set(PBV_PLUGIN_SOURCES Source/Plugin.cpp Source/Presets.cpp Source/Ui/StripView.cpp)

pb_add_plugin(FhVocalStrip
    NAME        "FH Vocal Strip"
    CODE        Vstr
    CATEGORIES  Fx Dynamics
    CHAIN
    SOURCES     ${PBV_ENGINE_SOURCES} ${PBV_PLUGIN_SOURCES}
    DSP_SOURCES ${PBV_ENGINE_SOURCES} ${PBV_PLUGIN_SOURCES}
    TEST        Tests/VocalStripTest.cpp
    STRINGS     Source/Strings.cpp ${PBV_MODULE_STRINGS})

# Messprogramm: misst den ganzen StripProcessor (eingebettete Plugins mit Editoren) - dafür braucht der Test Kit,
# Wörterbuch, GUI und denselben Rahmen wie das Plugin
target_sources(FhVocalStripTest PRIVATE kit/PbPlugin.cpp kit/PbPresets.cpp kit/PbI18n.cpp kit/FhPro.cpp kit/FhChain.cpp
               Source/Strings.cpp ${PBV_MODULE_STRINGS})
target_link_libraries(FhVocalStripTest PRIVATE juce::juce_audio_utils)
target_compile_definitions(FhVocalStripTest PRIVATE JucePlugin_Name="FH Vocal Strip" PB_PRO=1 PB_CHAIN=1)
if(MSVC)
    target_compile_options(FhVocalStrip PRIVATE /bigobj)
    target_compile_options(FhVocalStripTest PRIVATE /bigobj)
endif()
design_system_add(FhVocalStripTest)

design_system_add_test()
