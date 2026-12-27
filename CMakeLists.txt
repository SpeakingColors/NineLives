cmake_minimum_required(VERSION 3.22)
project(NineLives VERSION 0.2.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Engine tests (no JUCE needed): cmake --build build --target nl_core_test, or simply sh tests/run.sh
add_executable(nl_core_test tests/core_test.cpp)
target_include_directories(nl_core_test PRIVATE include)

# Plugin. Pass -DNL_JUCE_DIR=/path/to/JUCE to use a local JUCE, otherwise JUCE is fetched.
option(NL_BUILD_PLUGIN "Build the VST3 plugin and standalone" ON)
option(NL_BUILD_SNAPSHOT "Build the tool that renders the real window to PNG" OFF)
option(NL_BUILD_WINDOW_TEST "Build the window test (Linux)" OFF)
if(NL_BUILD_PLUGIN)
  if(NL_JUCE_DIR)
    add_subdirectory(${NL_JUCE_DIR} juce)
  else()
    include(FetchContent)
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.16-security GIT_SHALLOW ON)
    FetchContent_MakeAvailable(juce)
  endif()
  if(UNIX AND NOT APPLE)   # the DAW keeps the computer keyboard while this window is used
    include(cmake/HostKeys.cmake)
    if(NL_JUCE_DIR)
      s87_host_keys(${NL_JUCE_DIR})
    else()
      s87_host_keys(${juce_SOURCE_DIR})
    endif()
  endif()

  juce_add_binary_data(NineLivesAssets SOURCES assets/wood-left.jpg assets/wood-right.jpg assets/cathead.svg
    assets/fonts/BarlowCondensed-Regular.ttf assets/fonts/BarlowCondensed-Medium.ttf assets/fonts/JetBrainsMono-Regular.ttf assets/fonts/Anton-Regular.ttf)
  set_target_properties(NineLivesAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

  juce_add_plugin(NineLives
    COMPANY_NAME "Studio 87"
    BUNDLE_ID "com.studio87.ninelives"
    PLUGIN_MANUFACTURER_CODE Spkc
    PLUGIN_CODE Nin9
    FORMATS VST3 Standalone
    PRODUCT_NAME "Nine Lives"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Mastering Dynamics EQ
    COPY_PLUGIN_AFTER_BUILD FALSE)

  target_sources(NineLives PRIVATE src/PluginProcessor.cpp src/PluginEditor.cpp)
  target_include_directories(NineLives PRIVATE include src)
  target_compile_definitions(NineLives PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_USE_MP3AUDIOFORMAT=1 ${NL_EXTRA_DEFS})
  target_link_libraries(NineLives PRIVATE NineLivesAssets
    juce::juce_audio_utils juce::juce_gui_extra
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

  if(NL_BUILD_SNAPSHOT)
    juce_add_console_app(NineLivesSnapshot PRODUCT_NAME "NineLivesSnapshot")
    target_sources(NineLivesSnapshot PRIVATE tools/snapshot.cpp src/PluginProcessor.cpp src/PluginEditor.cpp)
    target_include_directories(NineLivesSnapshot PRIVATE include src)
    target_compile_definitions(NineLivesSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_USE_MP3AUDIOFORMAT=1 ${NL_EXTRA_DEFS}
      JucePlugin_Name="Nine Lives" JucePlugin_VersionString="${PROJECT_VERSION}" JucePlugin_VersionCode=0x1 JucePlugin_Manufacturer="Studio 87"
      JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_ManufacturerCode=0x53706b63 JucePlugin_PluginCode=0x4e696e39)
    target_link_libraries(NineLivesSnapshot PRIVATE NineLivesAssets juce::juce_audio_utils juce::juce_gui_extra PUBLIC juce::juce_recommended_config_flags)
  endif()
  if(NL_BUILD_WINDOW_TEST)   # Linux: xvfb-run NineLivesWindowTest
    juce_add_console_app(NineLivesWindowTest PRODUCT_NAME "NineLivesWindowTest")
    target_sources(NineLivesWindowTest PRIVATE tests/window_test.cpp src/PluginProcessor.cpp src/PluginEditor.cpp)
    target_include_directories(NineLivesWindowTest PRIVATE include src)
    target_compile_definitions(NineLivesWindowTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_USE_MP3AUDIOFORMAT=1 ${NL_EXTRA_DEFS}
      JucePlugin_Name="Nine Lives" JucePlugin_VersionString="${PROJECT_VERSION}" JucePlugin_VersionCode=0x1 JucePlugin_Manufacturer="Studio 87"
      JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_ManufacturerCode=0x53706b63 JucePlugin_PluginCode=0x4e696e39)
    target_link_libraries(NineLivesWindowTest PRIVATE NineLivesAssets X11 Xtst juce::juce_audio_utils juce::juce_gui_extra PUBLIC juce::juce_recommended_config_flags)
  endif()
endif()
