set(tensorslow_antlr4_grammar_dir ${tensorslow_dir}/grammar)
set(ANTLR_SOURCE_DIR ${tensorslow_dir}/third_party/antlr-runtime/src)
set(tensorslow_antlr4_generated_dir ${tensorslow_dir}/third_party/antlr-runtime/generated)
set(ANTLR_JAR ${tensorslow_dir}/third_party/antlr-4.13.2-complete.jar)

add_subdirectory(${tensorslow_dir}/third_party/antlr-runtime ${CMAKE_BINARY_DIR}/antlr4_build)
include_directories(${tensorslow_antlr4_generated_dir})
include_directories(${tensorslow_dir}/third_party/antlr-runtime/src)

# -------------------------------
# 依赖检查：ANTLR 工具需要 JRE
# -------------------------------
find_program(TENSORSLOW_JAVA_EXECUTABLE NAMES java)
if (NOT TENSORSLOW_JAVA_EXECUTABLE)
    message(FATAL_ERROR
            "未找到 java 可执行文件，生成 ANTLR 词法/语法分析器需要 JRE 11+。\n"
            "请安装 JRE 或把 java 加入 PATH（也可以 -DTENSORSLOW_JAVA_EXECUTABLE=/path/to/java）。")
endif ()
if (NOT EXISTS ${ANTLR_JAR})
    message(FATAL_ERROR "缺少 ANTLR 工具包: ${ANTLR_JAR}")
endif ()

# -------------------------------
# 在 configure 阶段生成分析器
#
# 生成必须发生在 configure 阶段：下面的 file(GLOB_RECURSE) 只在 configure 时执行，
# 若把生成放到 build 阶段，首次 configure 会 glob 到空目录，导致生成的
# Python3Lexer.cpp / Python3Parser.cpp 进不了编译目标（首次构建必然链接失败）。
#
# 必须在 generated 目录内以“裸文件名”调用 ANTLR：parser 语法通过
# tokenVocab=Python3Lexer 查找同目录下的 Python3Lexer.tokens，而 ANTLR 只会
# 在语法文件所在目录 / -lib 目录里找，不会去 -o 指定的输出目录里找。
# -------------------------------
file(REMOVE_RECURSE ${tensorslow_antlr4_generated_dir})
file(MAKE_DIRECTORY ${tensorslow_antlr4_generated_dir})
file(COPY ${tensorslow_antlr4_grammar_dir}/ DESTINATION ${tensorslow_antlr4_generated_dir})

execute_process(
        COMMAND ${TENSORSLOW_JAVA_EXECUTABLE} -jar ${ANTLR_JAR}
        -Dlanguage=Cpp -visitor
        Python3Lexer.g4 Python3Parser.g4
        WORKING_DIRECTORY ${tensorslow_antlr4_generated_dir}
        RESULT_VARIABLE tensorslow_antlr4_result
        OUTPUT_VARIABLE tensorslow_antlr4_stdout
        ERROR_VARIABLE tensorslow_antlr4_stderr
)
if (NOT tensorslow_antlr4_result EQUAL 0)
    message(FATAL_ERROR "ANTLR 生成失败:\n${tensorslow_antlr4_stdout}\n${tensorslow_antlr4_stderr}")
endif ()

# 保留原目标名，兼容 CMakeLists 里的 add_dependencies(... antlr4_generate ...)
add_custom_target(antlr4_generate)

# 注意：这里同时会 glob 到 copy 进 generated 目录的 Python3LexerBase.cpp /
# Python3ParserBase.cpp（手写文件），它们必须被编译，否则 superClass 的符号缺失。
file(GLOB_RECURSE tensorslow_antlr4_generated_files
        ${tensorslow_antlr4_generated_dir}/*.cpp
        ${tensorslow_antlr4_generated_dir}/*.h)
set(tensorslow_frontend_files ${tensorslow_frontend_files} ${tensorslow_antlr4_generated_files})
