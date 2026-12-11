polar_plugin(Navig8 Nvg8 "NAVIG8 — Bowed guitar-synth engine" TRUE)
target_sources(Navig8 PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(Navig8 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source ${CMAKE_CURRENT_SOURCE_DIR}/../Prism/Source ${CMAKE_CURRENT_SOURCE_DIR}/../Aura/Source)
target_link_libraries(Navig8 PRIVATE PrismFonts)   # shared embedded typefaces
