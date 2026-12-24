cmake_minimum_required(VERSION 3.14)
project(fata-g CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_executable(fata-g
  main.cpp
  src/parser/Scanner.cpp
  src/parser/Parser.cpp
  src/circuit/circuit.cpp
  src/simulation/GateOperations.cpp
  src/simulation/LogicSimulator.cpp
  src/simulation/SimulationResult.cpp
  src/simulation/FaultSimulator.cpp
  src/fault/Line.cpp
  src/fault/FaultGenerator.cpp
  src/fault/FaultCollapser.cpp
  src/fault/FaultInjector.cpp
  src/fault/FaultResults.cpp
  src/atpg/Logic5.cpp
  src/atpg/PODEM.cpp
  src/atpg/ATPGValidator.cpp
  src/atpg/AtpgFlow.cpp
  src/patterns/PatternFiller.cpp
  src/patterns/PatternCompactor.cpp
  src/reporting/Coverage.cpp
  src/reporting/Reporter.cpp)
target_include_directories(fata-g PRIVATE include)