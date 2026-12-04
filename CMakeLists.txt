cmake_minimum_required(VERSION 3.16)
project(Filmax LANGUAGES CXX)

find_package(Threads REQUIRED)

add_library(film_engine
    src/film/bloom.cpp
    src/film/camera_profile.cpp
    src/film/color_head.cpp
    src/film/defringe.cpp
    src/film/film.cpp
    src/film/grain.cpp
    src/film/halation.cpp
    src/film/light_spread.cpp
    src/film/print_model.cpp
    src/film/stock_model.cpp
    src/film/vignette.cpp
)
target_include_directories(film_engine PUBLIC src/film)
target_link_libraries(film_engine PRIVATE Threads::Threads)
target_compile_features(film_engine PUBLIC cxx_std_17)

add_executable(film_preview tools/preview.cpp)
target_link_libraries(film_preview PRIVATE film_engine)

enable_testing()
add_test(NAME film_engine_smoke COMMAND film_preview --check)
