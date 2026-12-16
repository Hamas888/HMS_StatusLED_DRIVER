#ifndef HMS_STATUSLED_DRIVER_H
#define HMS_STATUSLED_DRIVER_H

#if defined(ARDUINO)                                                                                       // Platform detection
  #define HMS_STATUSLED_PLATFORM_ARDUINO
  #if defined(ESP32)
    #define HMS_STATUSLED_PLATFORM_ARDUINO_ESP32
  #endif
#elif defined(ESP_PLATFORM)
  #define HMS_STATUSLED_PLATFORM_ESP_IDF
#elif defined(__ZEPHYR__)
  #define HMS_STATUSLED_PLATFORM_ZEPHYR
#elif defined(__arm__) && (defined(USE_HAL_DRIVER) || defined(USE_FULL_LL_DRIVER))
  #define HMS_STATUSLED_PLATFORM_STM32_HAL
#endif

#if defined(HMS_STATUSLED_PLATFORM_ARDUINO)
  #include <vector>
  #include <stdio.h>
  #include <stdint.h>
  #include <Arduino.h>
  #if defined(HMS_STATUSLED_PLATFORM_ARDUINO_ESP32)
    #include <driver/rmt.h>
  #endif
#elif defined(HMS_STATUSLED_PLATFORM_ESP_IDF)
  #include <stdio.h>
  #include <stdint.h>
  #include <vector>
  #include "driver/rmt.h"
#elif defined(HMS_STATUSLED_PLATFORM_ZEPHYR)
  #include <vector>
  #include <stdio.h>
  #include <stdint.h>
  #include <zephyr/device.h>
  #include <zephyr/devicetree.h>
  #include <zephyr/drivers/led_strip.h>
#elif defined(HMS_STATUSLED_PLATFORM_STM32_HAL)
  #include "main.h"
  #include <vector>
  #include <stdio.h>
  #include <stdint.h>
#endif

#include "HMS_StatusLED_Config.h"

#if defined(HMS_STATUSLED_DEBUG_ENABLED) && (HMS_STATUSLED_DEBUG_ENABLED == 1)
  #define HMS_STATUSLED_LOGGER_ENABLED
#endif

typedef enum {
  HMS_STATUSLED_TYPE_WS281XX = 0
} HMS_StatusLED_Type;

typedef enum {
  HMS_STATUSLED_OK       = 0x00,
  HMS_STATUSLED_ERROR    = 0x01,
} HMS_StatusLED_StatusTypeDef;

typedef enum {
  HMS_STATUSLED_ORDER_RGB = 0,
  HMS_STATUSLED_ORDER_BGR = 1,
  HMS_STATUSLED_ORDER_GRB = 2,
} HMS_StatusLED_OrderType;

typedef enum {
  HMS_STATUSLED_COLOR_RGB565 = 0,
  HMS_STATUSLED_COLOR_RGB888 = 1,
} HMS_StatusLED_ColorFormat;

class HMS_StatusLED {
  public:
    HMS_StatusLED(
      uint16_t maxPixels = HMS_STATUSLED_MAX_PIXEL_COUNT,
      HMS_StatusLED_Type type = HMS_STATUSLED_TYPE_WS281XX, 
      HMS_StatusLED_OrderType colorOrder = HMS_STATUSLED_DEFAULT_COLOR_ORDER
    );
    ~HMS_StatusLED();

    #if defined(HMS_STATUSLED_PLATFORM_ARDUINO) && !defined(HMS_STATUSLED_PLATFORM_ARDUINO_ESP32)
      HMS_StatusLED_StatusTypeDef begin(uint8_t pin);
    #elif defined(HMS_STATUSLED_PLATFORM_ARDUINO_ESP32) || defined(HMS_STATUSLED_PLATFORM_ESP_IDF)
      HMS_StatusLED_StatusTypeDef begin(uint8_t pin, rmt_channel_t channel = RMT_CHANNEL_0);      
    #elif defined(HMS_STATUSLED_PLATFORM_ZEPHYR)
      HMS_StatusLED_StatusTypeDef begin(const struct device *strip = nullptr);
    #elif defined(HMS_STATUSLED_PLATFORM_STM32_HAL)
      HMS_StatusLED_StatusTypeDef begin(TIM_HandleTypeDef *hTim, uint16_t timerBusFrequencyMHz, uint8_t channel, bool useComplementary = false);
    #endif

    void clear();
    void turnOn();
    void turnOff();
    void setBrightness(uint8_t brightness);
    void setColorCorrection(uint8_t r, uint8_t g, uint8_t b);
    void setColorCorrection(uint32_t correction888);
    void setColorTemperature(uint8_t r, uint8_t g, uint8_t b);
    void setColorTemperature(uint32_t temperature888);
    void setColorOrder(HMS_StatusLED_OrderType order);

    HMS_StatusLED_StatusTypeDef show();
    HMS_StatusLED_StatusTypeDef setPixelColor(uint32_t color, uint16_t pixelIndex, HMS_StatusLED_ColorFormat format = HMS_STATUSLED_COLOR_RGB888);
    HMS_StatusLED_StatusTypeDef setPixelColor(uint32_t color, uint16_t pixelIndex, HMS_StatusLED_OrderType colorOrder, HMS_StatusLED_ColorFormat format = HMS_STATUSLED_COLOR_RGB888);

  private:
    #if defined(HMS_STATUSLED_PLATFORM_ARDUINO)
      #if defined(HMS_STATUSLED_PLATFORM_ARDUINO_ESP32) || defined(HMS_STATUSLED_PLATFORM_ESP_IDF)
        rmt_channel_t                   rmtChannel;
        uint8_t                         outputPin;
        rmt_item32_t*                   rmtItems;
      #else
        uint8_t                         outputPin;
      #endif
    #elif defined(HMS_STATUSLED_PLATFORM_ESP_IDF)
        rmt_channel_t                   rmtChannel;
        uint8_t                         outputPin;
        rmt_item32_t*                   rmtItems;
    #elif defined(HMS_STATUSLED_PLATFORM_ZEPHYR)
        const struct device             *ledStrip;
    #elif defined(HMS_STATUSLED_PLATFORM_STM32_HAL)
      bool                              useComplementaryChannel = false;
      uint8_t                           timerChannel            = 0;
      uint16_t                          pulse0                  = 0;
      uint16_t                          pulse1                  = 0;
      uint32_t                          autoReloadValue         = 0;
      static TIM_HandleTypeDef          *statusLED_hTim;
    #endif

    uint16_t                            maxPixel;
    HMS_StatusLED_Type                  ledType;
    HMS_StatusLED_OrderType             colorOrder;
    #if defined(HMS_STATUSLED_PLATFORM_STM32_HAL) && (HMS_STATUSLED_TIMER_CCR_WIDTH == 32)
      std::vector<uint32_t>               buffer;             // DMA buffer for 32-bit timer CCR (word DMA)
    #else
      std::vector<uint8_t>                buffer;             // DMA buffer for byte-based DMA (16-bit timer)
    #endif
    std::vector<std::vector<uint8_t>>   pixel;              // Current display values (with brightness applied)
    std::vector<std::vector<uint8_t>>   originalPixel;      // Original color values (before brightness)
    std::vector<std::vector<uint8_t>>   lastState;          // Store last LED state for turnOn/turnOff
    uint8_t                             brightness;         // Global brightness (0-255)
    uint8_t                             colorCorrection[3]; // Per-channel LED correction factors R,G,B
    uint8_t                             colorTemperature[3];// Per-channel white point R,G,B
    uint16_t                            adjR;               // Pre-computed R adjustment (corr * temp * bri)
    uint16_t                            adjG;               // Pre-computed G adjustment
    uint16_t                            adjB;               // Pre-computed B adjustment
    bool                                isOn;               // Current on/off state

    #if defined(HMS_STATUSLED_PLATFORM_ARDUINO_ESP32) || defined(HMS_STATUSLED_PLATFORM_ESP_IDF)
      void updateRMTBuffer();                                                                                                     // Convert pixel data to RMT format
    #elif defined(HMS_STATUSLED_PLATFORM_STM32_HAL)
      void updateDMABuffer();                                                                                                     // Convert pixel data to DMA buffer format
    #endif
    
    void applyColorAdjustmentToAllPixels();                                                                                      // Apply correction + temp + brightness + gamma to all pixels
    void updateAdjustmentFactors();                                                                                               // Recompute adjR/adjG/adjB from correction, temp, brightness
};

#endif // HMS_STATUSLED_DRIVER_H