# Headless DSP verification: instantiates each processor, drives it with test signals,
# checks for NaN/inf/silence/clipping and writes a short WAV render for listening.
function(polar_test NAME PLUGIN)
    juce_add_console_app(${NAME} PRODUCT_NAME "${NAME}")
    target_sources(${NAME} PRIVATE EngineTest.cpp ../Plugins/${PLUGIN}/Source/PluginProcessor.cpp ../Plugins/${PLUGIN}/Source/PluginEditor.cpp)
    target_include_directories(${NAME} PRIVATE ../Plugins/${PLUGIN}/Source ../Plugins/Aura/Source ../Shared)
    target_compile_definitions(${NAME} PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1 POLAR_TEST_${PLUGIN}=1
        JucePlugin_Name="${PLUGIN}" JucePlugin_ManufacturerCode=0x506f6c72 JucePlugin_PluginCode=0x41757231 JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_EditorRequiresKeyboardFocus=0 JucePlugin_Manufacturer="Polar" JucePlugin_VersionString="1.0.0" JucePlugin_VersionCode=0x10000 JucePlugin_Desc="t" JucePlugin_AUMainType=0)
    target_link_libraries(${NAME} PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats juce::juce_recommended_config_flags)
endfunction()
polar_test(TestAura Aura)
polar_test(TestGlow Glow)
polar_test(TestMcGee McGee)
polar_test(TestSanctuary Sanctuary)
polar_test(TestPrism Prism)
target_link_libraries(TestPrism PRIVATE PrismFonts)
polar_test(TestNavig8 Navig8)
target_include_directories(TestNavig8 PRIVATE ../Plugins/Prism/Source)
target_link_libraries(TestNavig8 PRIVATE PrismFonts)
# dev-only probe for NAVIG8's synthesis layers
juce_add_console_app(Navig8Probe PRODUCT_NAME "Navig8Probe")
target_sources(Navig8Probe PRIVATE Navig8Probe.cpp)
target_include_directories(Navig8Probe PRIVATE ../Plugins/Navig8/Source ../Plugins/Prism/Source ../Plugins/Aura/Source ../Shared)
target_compile_definitions(Navig8Probe PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
target_link_libraries(Navig8Probe PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats juce::juce_recommended_config_flags)
# TRIMADAPT has its own behavioural test (measurement, learn/ride decisions, role detection, linking)
juce_add_console_app(TestTrimAdapt PRODUCT_NAME "TestTrimAdapt")
target_sources(TestTrimAdapt PRIVATE TrimAdaptTest.cpp ../Plugins/TrimAdapt/Source/PluginProcessor.cpp ../Plugins/TrimAdapt/Source/PluginEditor.cpp)
target_include_directories(TestTrimAdapt PRIVATE ../Plugins/TrimAdapt/Source ../Plugins/Prism/Source ../Shared)
target_compile_definitions(TestTrimAdapt PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1
    JucePlugin_Name="TrimAdapt" JucePlugin_ManufacturerCode=0x506f6c72 JucePlugin_PluginCode=0x476e6c31 JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_EditorRequiresKeyboardFocus=0 JucePlugin_Manufacturer="Polar" JucePlugin_VersionString="1.0.0" JucePlugin_VersionCode=0x10000 JucePlugin_Desc="t" JucePlugin_AUMainType=0)
target_link_libraries(TestTrimAdapt PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats juce::juce_recommended_config_flags)
# dev-only: renders the TrimAdapt editor with live, linked demo data for docs/marketing screenshots
juce_add_console_app(TrimAdaptShots PRODUCT_NAME "TrimAdaptShots")
target_sources(TrimAdaptShots PRIVATE TrimAdaptShots.cpp ../Plugins/TrimAdapt/Source/PluginProcessor.cpp ../Plugins/TrimAdapt/Source/PluginEditor.cpp)
target_include_directories(TrimAdaptShots PRIVATE ../Plugins/TrimAdapt/Source ../Shared)
target_compile_definitions(TrimAdaptShots PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1
    JucePlugin_Name="TrimAdapt" JucePlugin_ManufacturerCode=0x506f6c72 JucePlugin_PluginCode=0x476e6c31 JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_EditorRequiresKeyboardFocus=0 JucePlugin_Manufacturer="Polar" JucePlugin_VersionString="1.0.0" JucePlugin_VersionCode=0x10000 JucePlugin_Desc="t" JucePlugin_AUMainType=0)
target_link_libraries(TrimAdaptShots PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
