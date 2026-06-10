cmake_minimum_required(VERSION 3.15)

project(psxJucePlugin VERSION ${CMAKE_PROJECT_VERSION})

set(SOURCES
	psxController.cpp psxController.h
	psxEditor.cpp psxEditor.h
	psxPatchManager.cpp psxPatchManager.h
	psxPluginEditorState.cpp psxPluginEditorState.h
	psxPluginProcessor.cpp psxPluginProcessor.h
)

add_library(psxJucePlugin STATIC)

target_sources(psxJucePlugin PRIVATE ${SOURCES})
source_group("source" FILES ${SOURCES})

target_link_libraries(psxJucePlugin PUBLIC jucePluginEditorLib psxLib)

target_include_directories(psxJucePlugin PUBLIC ../../../JUCE/modules)

target_compile_definitions(psxJucePlugin PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)

set_property(TARGET psxJucePlugin PROPERTY FOLDER "Ronaldo")

target_include_directories(psxJucePlugin PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../../..)
