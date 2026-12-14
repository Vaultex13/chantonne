cmake_minimum_required(VERSION 3.22)
project(Chantonne VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(MSVC)
    add_compile_options(/utf-8)
endif()

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

FetchContent_Declare(qrcodegen
    GIT_REPOSITORY https://github.com/nayuki/QR-Code-generator.git
    GIT_TAG v1.8.0
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(qrcodegen)

# Adresse du depot GitHub, pour le QR code de telechargement de l'appli.
set(CHANTONNE_REPO "$ENV{GITHUB_REPOSITORY}")

juce_add_plugin(Chantonne
    PLUGIN_MANUFACTURER_CODE Vltx
    PLUGIN_CODE Chnt
    FORMATS VST3 Standalone
    PRODUCT_NAME "Chantonne"
    MICROPHONE_PERMISSION_ENABLED TRUE)

target_sources(Chantonne PRIVATE Plugin.cpp ${qrcodegen_SOURCE_DIR}/cpp/qrcodegen.cpp)
target_include_directories(Chantonne PRIVATE ${qrcodegen_SOURCE_DIR}/cpp)
target_compile_definitions(Chantonne PUBLIC
    CHANTONNE_REPO="${CHANTONNE_REPO}" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(Chantonne
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
