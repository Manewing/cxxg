function(add_cxxg_unittest)

set(options "")
set(oneValueArgs NAME RENAME PREFIX)
set(multiValueArgs SOURCES INCLUDES LIBRARIES)

cmake_parse_arguments(
  ARGS
  "${options}"
  "${oneValueArgs}"
  "${multiValueArgs}"
  ${ARGN}
)

# The prefix tells the kind of test, e.g. integrationtest; unittest by default
if(NOT ARGS_PREFIX)
  set(ARGS_PREFIX unittest)
endif()
set(TARGET ${ARGS_PREFIX}_${ARGS_NAME})

add_executable(${TARGET}
  ${ARGS_SOURCES}
)

add_test(${TARGET} ${TARGET})

target_link_libraries(${TARGET}
  gtest_main
  gmock
  ${ARGS_LIBRARIES}
)

target_include_directories(${TARGET}
  ${ARGS_INCLUDES}
  PUBLIC ${CMAKE_SOURCE_DIR}/test/common/
)

endfunction()
