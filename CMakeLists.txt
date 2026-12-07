cmake_minimum_required(VERSION 3.10) # minimum CMake version
project(FaTA-G LANGUAGES CXX) # project name and language (CXX = C++)

set(CMAKE_CXX_STANDARD 17) #Use C++17.
set(CMAKE_CXX_STANDARD_REQUIRED ON) #Don't silently use an older standard
set(CMAKE_CXX_EXTENSIONS OFF) #Use standard C++17 rather than compiler-specific extensions

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release) #build configuration
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Every .cpp under src/ is compiled automatically (none exist yet in Stage 0).
file(GLOB_RECURSE FATAG_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)

add_executable(fata-g main.cpp ${FATAG_SOURCES}) #This tells CMake to compile: main.cpp and all .cpp files under src/ into an executable called fata-g.
target_include_directories(fata-g PRIVATE ${CMAKE_SOURCE_DIR}/include) #This tells the compiler where to find header files.