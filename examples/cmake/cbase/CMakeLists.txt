cmake_minimum_required(VERSION 3.15)
project(cbase LANGUAGES C)

file(GLOB sources CONFIGURE_DEPENDS "${CBASE_SOURCE_DIR}/src/*.c")
add_library(cbase STATIC ${sources})
target_include_directories(cbase PRIVATE "${CBASE_SOURCE_DIR}/include")
set_target_properties(cbase PROPERTIES PREFIX "")

if(NOT MSVC)
	target_compile_options(cbase PRIVATE -Wall -Wextra -Werror -pedantic)
	if(ARCH STREQUAL "x64")
		target_compile_options(cbase PRIVATE -m64)
	elseif(ARCH STREQUAL "x86")
		target_compile_options(cbase PRIVATE -m32)
	endif()
endif()

install(TARGETS cbase ARCHIVE DESTINATION .)
