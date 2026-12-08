cmake_minimum_required(VERSION 3.20)
project(tensorslow)
include(cmake/Settings.cmake)
include(cmake/Test.cmake)
include(src/source.cmake)

message(STATUS "tensorslow_common_files: ${tensorslow_common_files}")
message(STATUS "tensorslow_backend_files: ${tensorslow_backend_files}")

add_library(tensorslow_common STATIC ${tensorslow_common_files})
target_compile_options(tensorslow_common PRIVATE ${tensorslow_cxx_flags})
target_link_directories(tensorslow_common PUBLIC ${tensorslow_include_directories})

# 解释执行 .pyc 的最小后端
add_executable(tensorslow_interpreter ${tensorslow_backend_files})
target_link_libraries(tensorslow_interpreter tensorslow_common)
add_dependencies(tensorslow_interpreter tensorslow_common copy_compile_commands)

# 唯一的前端入口：类 JS 源码 → 字节码 → 执行
add_executable(tensorslow_engine ${tensorslow_Engine_files})
target_link_libraries(tensorslow_engine tensorslow_common)
add_dependencies(tensorslow_engine tensorslow_common copy_compile_commands)

if (ipo_result)
    foreach(target tensorslow_interpreter tensorslow_engine)
        set_property(TARGET ${target} PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
    endforeach()
endif()

foreach(target tensorslow_interpreter tensorslow_engine)
    target_compile_options(${target} PRIVATE
        $<$<CXX_COMPILER_ID:GNU,Clang>:-ffunction-sections>
        $<$<CXX_COMPILER_ID:MSVC>:/Gy>
    )
    target_link_options(${target} PRIVATE
        $<$<AND:$<CXX_COMPILER_ID:GNU,Clang>,$<NOT:$<PLATFORM_ID:Windows>>>:-Wl,--gc-sections>
        $<$<CXX_COMPILER_ID:MSVC>:/OPT:REF>
    )
endforeach()
