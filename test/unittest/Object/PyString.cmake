set(test_name "TEST_PYSTRING")

add_executable(
        ${test_name}
        ${tensorslow_dir}/test/unittest/Object/PyString.cpp
)
set_target_properties(${test_name} PROPERTIES COMPILE_FLAGS "")
# gtest
target_link_libraries(${test_name} tensorslow_testframework tensorslow_common)
add_test(NAME ${test_name} COMMAND ${test_name})
