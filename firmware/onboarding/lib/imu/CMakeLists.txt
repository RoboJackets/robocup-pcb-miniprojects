add_library(imu imu.cpp)
target_include_directories(imu PUBLIC ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(imu pico_stdlib hardware_i2c)