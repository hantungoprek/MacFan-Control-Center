# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "Release")
  file(REMOVE_RECURSE
  "CMakeFiles/MacBookFanControlCenter_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/MacBookFanControlCenter_autogen.dir/ParseCache.txt"
  "CMakeFiles/mbfcc_core_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/mbfcc_core_autogen.dir/ParseCache.txt"
  "CMakeFiles/mbfcc_core_tests_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/mbfcc_core_tests_autogen.dir/ParseCache.txt"
  "CMakeFiles/mbfcc_diag_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/mbfcc_diag_autogen.dir/ParseCache.txt"
  "CMakeFiles/mbfcc_hardware_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/mbfcc_hardware_autogen.dir/ParseCache.txt"
  "CMakeFiles/mbfcc_integration_tests_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/mbfcc_integration_tests_autogen.dir/ParseCache.txt"
  "MacBookFanControlCenter_autogen"
  "mbfcc_core_autogen"
  "mbfcc_core_tests_autogen"
  "mbfcc_diag_autogen"
  "mbfcc_hardware_autogen"
  "mbfcc_integration_tests_autogen"
  )
endif()
