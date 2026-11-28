cmake_minimum_required(VERSION 3.24)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(framedoubler_hdmi_bitstream_tests LANGUAGES CXX)
  enable_testing()
endif()

set(framedoubler_root "../..")
add_executable(framedoubler_hdmi_bitstream_tests
  ${framedoubler_root}/tests/unit/HdmiBitstreamTests.cpp
  ${framedoubler_root}/src/sink/HdmiBitstreamOutput.cpp
  ${framedoubler_root}/src/sink/Iec61937Burst.cpp)
target_compile_features(framedoubler_hdmi_bitstream_tests PRIVATE cxx_std_20)
target_compile_definitions(framedoubler_hdmi_bitstream_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(framedoubler_hdmi_bitstream_tests PRIVATE ${framedoubler_root}/include)
target_link_libraries(framedoubler_hdmi_bitstream_tests PRIVATE ole32 mmdevapi avrt)
foreach(case IN ITEMS ac3 dts underrun endpoint format-change missing-device)
  add_test(NAME framedoubler_hdmi_bitstream_${case} COMMAND framedoubler_hdmi_bitstream_tests ${case})
endforeach()
