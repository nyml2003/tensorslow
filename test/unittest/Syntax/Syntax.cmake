set(test_name "TEST_LEXER")

add_executable(
        ${test_name}
        ${tensorslow_dir}/test/unittest/Syntax/Lexer.cpp
)
target_link_libraries(${test_name} tensorslow_testframework tensorslow_common)
add_test(NAME ${test_name} COMMAND ${test_name})

set(parser_test_name "TEST_PARSER")

add_executable(
        ${parser_test_name}
        ${tensorslow_dir}/test/unittest/Syntax/Parser.cpp
)
target_link_libraries(${parser_test_name} tensorslow_testframework tensorslow_common)
add_test(NAME ${parser_test_name} COMMAND ${parser_test_name})
