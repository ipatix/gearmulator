cmake_minimum_required(VERSION 3.10)

project(psxLib)

add_library(psxLib STATIC)

set(SOURCES
	device.cpp device.h
	miditypes.h
	patch.cpp patch.h
	state.cpp state.h
	sysexRemoteControl.cpp sysexRemoteControl.h
	types.h
)

target_sources(psxLib PRIVATE ${SOURCES})
source_group("source" FILES ${SOURCES})

set_property(TARGET psxLib PROPERTY FOLDER "psx")

target_link_libraries(psxLib PUBLIC synthLib)

target_include_directories(psxLib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
