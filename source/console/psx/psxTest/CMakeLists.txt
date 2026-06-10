cmake_minimum_required(VERSION 3.15)

project(psxTest)

#set(SDL_STATIC ON)
#set(SDL2_INCLUDE_DIR ${CMAKE_SOURCE_DIR}/source/3rdparty/SDL/include)
#set(SDL2_LIBRARY SDL2::SDL2-static)

add_executable(psxTest)

set_property(TARGET psxTest PROPERTY CXX_STANDARD 20)
set_property(TARGET psxTest PROPERTY FOLDER "psx")

target_sources(psxTest PRIVATE main.cpp)

target_include_directories(psxTest PUBLIC
	${CMAKE_CURRENT_SOURCE_DIR}/../..
	${CMAKE_CURRENT_SOURCE_DIR}/../psxStandaloneTest
	${CMAKE_SOURCE_DIR}/build
)

#target_link_libraries(psxTest PUBLIC ${SDL2_LIBRARY})
