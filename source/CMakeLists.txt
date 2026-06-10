cmake_minimum_required(VERSION 3.15)

option(${CMAKE_PROJECT_NAME}_EFFECT_CONSOLE "Build Console" on)

# ----------------- Add our cmake scripts to IDE

add_custom_target(cmakeScripts SOURCES 
	changelog.cmake
	exporttarget.cmake
	findvst2.cmake 
	juce.cmake 
	macsetup.cmake 
	macsetup.command.in 
	runAuValidation.cmake 
	skins.cmake
	skins.h.in
	../base.cmake)

# ----------------- Tools

add_subdirectory(changelogGenerator)

# ----------------- DSP56300 emulator

set(ASMJIT_STATIC TRUE)
set(ASMJIT_NO_INSTALL TRUE)
set(BUILD_SHARED_LIBS OFF)

add_subdirectory(dsp56300/source)

# ----------------- Common libraries used by all synths

add_subdirectory(baseLib)
add_subdirectory(synthLib)
add_subdirectory(libresample)

add_subdirectory(3rdparty)

include(macsetup.cmake)
include(skins.cmake)
include(exporttarget.cmake)
include(changelog.cmake)

# ----------------- network bridge

add_subdirectory(ptypes EXCLUDE_FROM_ALL)
add_subdirectory(networkLib EXCLUDE_FROM_ALL)
add_subdirectory(bridge)

# ----------------- MCP server

# MCP server is always built, but can be enabled/disabled at runtime via plugin settings

# ----------------- Try to install VST2 SDK

include(findvst2.cmake)

# ----------------- Juce based audio plugin dependencies

set_property(GLOBAL PROPERTY USE_FOLDERS YES)
if(${CMAKE_PROJECT_NAME}_BUILD_JUCEPLUGIN)
	set(JUCE_ENABLE_MODULE_SOURCE_GROUPS ON CACHE BOOL "" FORCE)
	add_subdirectory(JUCE EXCLUDE_FROM_ALL)
	if(${CMAKE_PROJECT_NAME}_BUILD_JUCEPLUGIN_CLAP)
		add_subdirectory(clap-juce-extensions)
	endif()
	add_subdirectory(jucePluginLib EXCLUDE_FROM_ALL)
	add_subdirectory(mcpServerLib EXCLUDE_FROM_ALL)
	add_subdirectory(juceRmlUi)
	add_subdirectory(juceRmlPlugin)
	add_subdirectory(juceUiLib EXCLUDE_FROM_ALL)
	add_subdirectory(jucePluginEditorLib EXCLUDE_FROM_ALL)
	add_subdirectory(jucePluginData EXCLUDE_FROM_ALL)
	add_subdirectory(pluginTester)
	add_subdirectory(midiLearnTest)
	include(juce.cmake)
endif()

# ----------------- all console effects

add_subdirectory(console)
