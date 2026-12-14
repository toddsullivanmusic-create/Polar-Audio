polar_plugin(GainLock Gnl1 "GAINLOCK — Input gain compensation to a broadcast template" FALSE)
target_sources(GainLock PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(GainLock PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source ${CMAKE_CURRENT_SOURCE_DIR}/../Prism/Source)
target_link_libraries(GainLock PRIVATE PrismFonts)   # shared embedded typefaces
