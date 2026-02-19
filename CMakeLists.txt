# HMS_StatusLED_DRIVER/CMakeLists.txt

set(HMS_StatusLED_DRIVER_VERSION 1.0.0)

# Check if we're building with Zephyr
if(DEFINED ZEPHYR_BASE)
    zephyr_include_directories(include)
    zephyr_library_sources(src/HMS_StatusLED_DRIVER.cpp)

# Check if we're building with ESP-IDF
elseif(DEFINED ESP_PLATFORM OR DEFINED IDF_VER OR DEFINED ENV{IDF_PATH})
    idf_component_register(
        SRCS "src/HMS_StatusLED_DRIVER.cpp"
        INCLUDE_DIRS "include"
        PRIV_REQUIRES "driver"
    )
    
# STM32 / generic CMake project
else()
    add_library(HMS_StatusLED_DRIVER INTERFACE)
    target_include_directories(HMS_StatusLED_DRIVER INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(HMS_StatusLED_DRIVER INTERFACE cxx_std_17)
endif()