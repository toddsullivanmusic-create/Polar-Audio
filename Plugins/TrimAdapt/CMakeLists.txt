polar_plugin(TrimAdapt Gnl1 "TRIMADAPT — Input gain compensation to a broadcast template" FALSE)
target_sources(TrimAdapt PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(TrimAdapt PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
