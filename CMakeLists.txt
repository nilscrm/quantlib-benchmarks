cmake_minimum_required(VERSION 3.16)
project(quantlib_benchmarks LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(QUANTLIB REQUIRED quantlib)
pkg_get_variable(QUANTLIB_INCLUDEDIR quantlib includedir)
pkg_get_variable(QUANTLIB_LIBDIR quantlib libdir)

add_executable(binomial_vanilla_benchmark
  benchmarks/binomial_vanilla_benchmark.cpp
)

add_executable(binomial_vanilla_reference_outputs
  benchmarks/binomial_vanilla_reference_outputs.cpp
)

target_include_directories(binomial_vanilla_benchmark PRIVATE ${QUANTLIB_INCLUDEDIR})
target_link_directories(binomial_vanilla_benchmark PRIVATE ${QUANTLIB_LIBDIR})
target_link_libraries(binomial_vanilla_benchmark PRIVATE QuantLib)

target_include_directories(binomial_vanilla_reference_outputs PRIVATE ${QUANTLIB_INCLUDEDIR})
target_link_directories(binomial_vanilla_reference_outputs PRIVATE ${QUANTLIB_LIBDIR})
target_link_libraries(binomial_vanilla_reference_outputs PRIVATE QuantLib)

install(TARGETS
  binomial_vanilla_benchmark
  binomial_vanilla_reference_outputs
  RUNTIME DESTINATION bin
)
