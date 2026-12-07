add_library(IMU IMU.cpp)
target_include_directories(IMU PUBLIC ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(IMU pico_stdlib hardware_i2c)