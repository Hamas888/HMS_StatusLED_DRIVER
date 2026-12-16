# HMS_StatusLED_DRIVER/CMakeLists.txt

set(HMS_StatusLED_DRIVER_VERSION 1.0.0)

set(HMS_STATUSLED_IS_STM32 FALSE)
if(CMAKE_SYSTEM_NAME STREQUAL "Generic" OR
   CMAKE_C_COMPILER_TARGET MATCHES "arm-none-eabi" OR
   CMAKE_CXX_COMPILER_TARGET MATCHES "arm-none-eabi" OR
   CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm|ARM|armv)")
  set(HMS_STATUSLED_IS_STM32 TRUE)
endif()

# Check if we're building with Zephyr
if(DEFINED ZEPHYR_BASE)
    zephyr_include_directories(include)
    if(CONFIG_HMS_STATUSLED)
        zephyr_library_sources(src/HMS_StatusLED_DRIVER.cpp)
    endif()

# Check if we're building with ESP-IDF
elseif(DEFINED ESP_PLATFORM OR DEFINED IDF_VER OR DEFINED ENV{IDF_PATH})
    idf_component_register(
        SRCS "src/HMS_StatusLED_DRIVER.cpp"
        INCLUDE_DIRS "include"
        PRIV_REQUIRES "driver"
    )

# STM32 / generic embedded CMake project
elseif(HMS_STATUSLED_IS_STM32)
    add_library(HMS_StatusLED_DRIVER STATIC
        src/HMS_StatusLED_DRIVER.cpp
    )
    target_include_directories(HMS_StatusLED_DRIVER PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(HMS_StatusLED_DRIVER PUBLIC cxx_std_17)

# Desktop / other CMake project
else()
    add_library(HMS_StatusLED_DRIVER INTERFACE)
    target_include_directories(HMS_StatusLED_DRIVER INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(HMS_StatusLED_DRIVER INTERFACE cxx_std_17)
endif()