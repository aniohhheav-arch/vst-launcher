juce_add_gui_app(MIDIOX
    PRODUCT_NAME "MIDIOX"
    COMPANY_NAME "aniohhheav"
    VERSION      0.1.0
    ICON_BIG     "${CMAKE_CURRENT_SOURCE_DIR}/../Resources/icon.png")

target_sources(MIDIOX PRIVATE Source/Main.cpp)

juce_add_binary_data(MidioxData SOURCES
    Resources/Poppins-Regular.ttf
    Resources/Poppins-Medium.ttf
    Resources/Poppins-SemiBold.ttf
    Resources/hero.jpg
    Resources/backdrop.jpg
    Resources/cat/keyboards.jpg
    Resources/cat/orchestral.jpg
    Resources/cat/synthesizers.jpg
    Resources/cat/drums.jpg
    Resources/cat/bass.jpg
    Resources/cat/guitars.jpg
    Resources/cat/vocals.jpg
    Resources/cat/world.jpg
    Resources/cat/sounddesign.jpg
    Resources/cat/mixing.jpg
    Resources/cat/samplers.jpg
    Resources/cat/uncategorized.jpg
    Resources/cat/favorites.jpg
    Resources/cat/recent.jpg
    Resources/cat/collections.jpg)

# melatonin_blur: fast blurred shadows for the glass panels
include(FetchContent)
FetchContent_Declare(melatonin_blur
    GIT_REPOSITORY https://github.com/sudara/melatonin_blur.git
    GIT_TAG        main
    GIT_SHALLOW    ON
    SOURCE_DIR     "${CMAKE_BINARY_DIR}/melatonin_blur") # JUCE modules must sit in a folder named after the module
FetchContent_MakeAvailable(melatonin_blur)
set_target_properties(MIDIOX PROPERTIES CXX_STANDARD 20)

target_compile_definitions(MIDIOX PRIVATE
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_VST=0
    JUCE_PLUGINHOST_LV2=0
    JUCE_PLUGINHOST_LADSPA=0
    JUCE_PLUGINHOST_AU=0
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(MIDIOX
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_extra
        juce::juce_dsp
        MidioxData
        melatonin_blur
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
