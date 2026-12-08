set(test_name "TEST_INLINEARRAY")

add_executable(
        ${test_name}
        ${tensorslow_dir}/test/unittest/Collections/InlineArray.cpp
)
target_link_libraries(${test_name} tensorslow_testframework tensorslow_common)
add_test(NAME ${test_name} COMMAND ${test_name})
