set(test_name "TEST_UTF8BUILDER")

add_executable(
        ${test_name}
        ${tensorslow_dir}/test/unittest/Collections/Utf8StringBuilder.cpp
)
target_link_libraries(${test_name} tensorslow_testframework tensorslow_common)
add_test(NAME ${test_name} COMMAND ${test_name})
