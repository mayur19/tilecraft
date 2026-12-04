cmake_minimum_required(VERSION 3.20)
project(tilecraft CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Generated worlds must be byte-identical on every machine, so floating point
# expressions may not be fused into multiply-add instructions.
add_compile_options(-Wall -Wextra -Wpedantic -ffp-contract=off)

find_package(Threads REQUIRED)

add_library(tccore
  src/common/crc32.cpp
  src/common/png.cpp
  src/json/json.cpp
  src/feature/feature.cpp
  src/feature/codec.cpp
  src/gen/world.cpp
  src/gen/names.cpp
  src/raster/raster.cpp
  src/raster/compare.cpp
  src/check/geometry.cpp
  src/check/tilecheck.cpp
  src/check/labels.cpp
  src/engine/engine.cpp
  src/engine/baseline.cpp
  src/engine/gather.cpp
)
target_include_directories(tccore PUBLIC src)
target_link_libraries(tccore PUBLIC Threads::Threads)

foreach(tool tcgen tcraster tcconform tcbench)
  add_executable(${tool} tools/${tool}.cpp)
  target_link_libraries(${tool} PRIVATE tccore)
endforeach()

add_executable(tilecraftd tools/tilecraftd.cpp src/server/http.cpp)
target_link_libraries(tilecraftd PRIVATE tccore)

add_executable(tctest
  tests/test_main.cpp
  tests/test_codec.cpp
  tests/test_gen.cpp
  tests/test_raster.cpp
  tests/test_check.cpp
  tests/test_labels.cpp
  tests/test_stubs.cpp
  tests/test_json.cpp
  tests/test_tasks.cpp
)
target_link_libraries(tctest PRIVATE tccore)
target_compile_definitions(tctest PRIVATE TC_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
