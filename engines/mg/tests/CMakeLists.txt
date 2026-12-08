# Host (desktop Linux) build of the MangaGamer engine core, for tests:
#   cmake -S engines/mg/tests -B build/mg-tests && cmake --build build/mg-tests -j
#   ctest --test-dir build/mg-tests --output-on-failure
# The headless test needs the chapter-1 scripts: scripts/fetch-higurashi-testdata.sh
cmake_minimum_required(VERSION 3.16)
project(mg_tests CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/../src)
add_library(mgcore STATIC
  ${SRC}/script.cpp ${SRC}/memory.cpp ${SRC}/util.cpp ${SRC}/scene.cpp ${SRC}/text.cpp
  ${SRC}/assets.cpp ${SRC}/json.cpp ${SRC}/game.cpp ${SRC}/commands.cpp ${SRC}/save.cpp ${SRC}/mgfile.cpp ${SRC}/log_stderr.cpp)
target_include_directories(mgcore PUBLIC ${SRC})
target_compile_options(mgcore PRIVATE -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)

add_executable(mg_unit unit.cpp)
target_link_libraries(mg_unit mgcore)
add_executable(mg_headless headless.cpp)
target_link_libraries(mg_headless mgcore)

enable_testing()
add_test(NAME unit COMMAND mg_unit)
set(TESTDATA ${CMAKE_CURRENT_SOURCE_DIR}/../../../third_party/testdata/onikakushi)
if(EXISTS ${TESTDATA}/Update)
  add_test(NAME headless_onikakushi COMMAND mg_headless ${TESTDATA})
  set_tests_properties(headless_onikakushi PROPERTIES ENVIRONMENT "MG_QUIET=1")
  # The same chapter from compiled .mg scripts only (the Steam release layout).
  add_test(NAME headless_onikakushi_compiled COMMAND mg_headless ${TESTDATA} --compiled)
  set_tests_properties(headless_onikakushi_compiled PROPERTIES ENVIRONMENT "MG_QUIET=1")
  add_test(NAME mg_roundtrip COMMAND mg_unit --mg-roundtrip ${TESTDATA}/Update)
endif()
