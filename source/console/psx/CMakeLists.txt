cmake_minimum_required(VERSION 3.15)

add_subdirectory(psxLib)
#add_subdirectory(psxTest)

if(${CMAKE_PROJECT_NAME}_BUILD_JUCEPLUGIN)
	add_subdirectory(psxJucePlugin)       # shared JUCE base lib (Processor / Controller / Editor / PatchManager)
endif()
