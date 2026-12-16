#include "HMS_StatusLED_DRIVER.h"

#ifdef HMS_STATUSLED_LOGGER_ENABLED
  #include "ChronoLog.h"
  ChronoLoger statusLEDLogger("HMS_StatusLED", HMS_STATUSLED_DEBUG_ENABLED);
#endif

#if defined(HMS_STATUSLED_PLATFORM_STM32_HAL)
  TIM_HandleTypeDef* HMS_StatusLED::statusLED_hTim = nullptr;
#endif

#if (HMS_STATUSLED_GAMMA == true)
const uint8_t gammaLut[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2,
    2, 2, 2, 3, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5,
    6, 6, 6, 7, 7, 7, 8, 8, 8, 9, 9, 9, 10, 10, 11, 11,
    11, 12, 12, 13, 13, 13, 14, 14, 15, 15, 16, 16, 17, 17, 18, 18,
    19, 19, 20, 21, 21, 22, 22, 23, 23, 24, 25, 25, 26, 27, 27, 28,
    29, 29, 30, 31, 31, 32, 33, 34, 34, 35, 36, 37, 37, 38, 39, 40,
    40, 41, 42, 43, 44, 45, 46, 46, 47, 48, 49, 50, 51, 52, 53, 54,
    55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70,
    71, 72, 73, 74, 76, 77, 78, 79, 80, 81, 83, 84, 85, 86, 88, 89,
    90, 91, 93, 94, 95, 96, 98, 99,100,102,103,104,106,107,109,110,
    111,113,114,116,117,119,120,121,123,124,126,128,129,131,132,134,
    135,137,138,140,142,143,145,146,148,150,151,153,155,157,158,160,
    162,163,165,167,169,170,172,174,176,178,179,181,183,185,187,189,
    191,193,194,196,198,200,202,204,206,208,210,212,214,216,218,220,
    222,224,227,229,231,233,235,237,239,241,244,246,248,250,252,255
};

#endif

HMS_StatusLED::HMS_StatusLED(uint16_t maxPixels, HMS_StatusLED_Type type, HMS_StatusLED_OrderType colorOrder) 
  : maxPixel(maxPixels), ledType(type), colorOrder(colorOrder), brightness(255), isOn(true) {
  #ifdef HMS_STATUSLED_LOGGER_ENABLED
    statusLEDLogger.debug("HMS_StatusLED Driver Instance created");
  #endif
    // Default color correction: TypicalSMD5050 (green ~30% dimmer, blue ~6% dimmer)
    colorCorrection[0] = HMS_STATUSLED_GET_RED_888(HMS_STATUSLED_CORRECTION_TYPICAL_SMD5050);
    colorCorrection[1] = HMS_STATUSLED_GET_GREEN_888(HMS_STATUSLED_CORRECTION_TYPICAL_SMD5050);
    colorCorrection[2] = HMS_STATUSLED_GET_BLUE_888(HMS_STATUSLED_CORRECTION_TYPICAL_SMD5050);
    // Default color temperature: no adjustment (pure white point)
    colorTemperature[0] = HMS_STATUSLED_GET_RED_888(HMS_STATUSLED_TEMPERATURE_UNCHANGED);
    colorTemperature[1] = HMS_STATUSLED_GET_GREEN_888(HMS_STATUSLED_TEMPERATURE_UNCHANGED);
    colorTemperature[2] = HMS_STATUSLED_GET_BLUE_888(HMS_STATUSLED_TEMPERATURE_UNCHANGED);
    // Compute initial adjustment factors
    updateAdjustmentFactors();
    #if defined(HMS_STATUSLED_PLATFORM_ZEPHYR)
        ledStrip = nullptr;                                                                                         // Set by begin() from the led-strip DT alias
    #endif
    if (type == HMS_STATUSLED_TYPE_WS281XX) {
        #if defined(HMS_STATUSLED_PLATFORM_ARDUINO_ESP32) || defined(HMS_STATUSLED_PLATFORM_ESP_IDF)
            rmtItems = (rmt_item32_t*)malloc((maxPixel * 24 + 1) * sizeof(rmt_item32_t));                           // For ESP32, we'll use RMT items for efficient transmission (+1 for reset pulse)
        #elif defined(HMS_STATUSLED_PLATFORM_STM32_HAL)
            buffer.resize((maxPixel * 24) + 50, 0);                                                                 // For STM32 HAL, we'll use a buffer for DMA transmission
        #endif
        pixel.resize(maxPixel, std::vector<uint8_t>(3, 0));
        originalPixel.resize(maxPixel, std::vector<uint8_t>(3, 0));                                                 // Initialize original pixel storage
        lastState.resize(maxPixel, std::vector<uint8_t>(3, 0));                                                     // Initialize lastState storage
    }
}

HMS_StatusLED::~HMS_StatusLED() {
    #ifdef HMS_STATUSLED_LOGGER_ENABLED
      statusLEDLogger.debug("HMS_StatusLED Driver Instance destroyed");
    #endif
    
    #if defined(HMS_STATUSLED_PLATFORM_ARDUINO_ESP32) || defined(HMS_STATUSLED_PLATFORM_ESP_IDF)
        if (rmtItems) {
            free(rmtItems);
            rmtItems = nullptr;
        }
        rmt_driver_uninstall(rmtChannel);                                                                           // Deinitialize RMT channel
    #else
        buffer.clear();
    #endif
    pixel.clear();
    originalPixel.clear();
    lastState.clear();
}

#if defined(HMS_STATUSLED_PLATFORM_ARDUINO) && !defined(HMS_STATUSLED_PLATFORM_ARDUINO_ESP32)
#elif defined(HMS_STATUSLED_PLATFORM_ARDUINO_ESP32) || defined(HMS_STATUSLED_PLATFORM_ESP_IDF)
HMS_StatusLED_StatusTypeDef HMS_StatusLED::begin(uint8_t pin, rmt_channel_t channel) {
    outputPin = pin;
    rmtChannel = channel;

    rmt_config_t rmtConfig = {};                                                                                    // Configure RMT for WS2812B timing
    rmtConfig.rmt_mode = RMT_MODE_TX;
    rmtConfig.channel = rmtChannel;
    rmtConfig.gpio_num = (gpio_num_t)pin;
    rmtConfig.clk_div = 2;                                                                                          // 40MHz (80MHz / 2)
    rmtConfig.mem_block_num = 1;
    rmtConfig.flags = 0;
    
    rmtConfig.tx_config.carrier_en = false;
    rmtConfig.tx_config.loop_en = false;
    rmtConfig.tx_config.idle_level = RMT_IDLE_LEVEL_LOW;
    rmtConfig.tx_config.idle_output_en = true;
    
    esp_err_t result = rmt_config(&rmtConfig);                                                                      // Configure RMT
    if (result != ESP_OK) {
        #ifdef HMS_STATUSLED_LOGGER_ENABLED
            statusLEDLogger.debug("Error: RMT configuration failed");
        #endif
        return HMS_STATUSLED_ERROR;
    }
    
    result = rmt_driver_install(rmtChannel, 0, 0);                                                                  // Install RMT driver
    if (result != ESP_OK) {
        #ifdef HMS_STATUSLED_LOGGER_ENABLED
            statusLEDLogger.debug("Error: RMT driver installation failed");
        #endif
        return HMS_STATUSLED_ERROR;
    }
    
    clear();                                                                                                        // Clear pixels
    
    #ifdef HMS_STATUSLED_LOGGER_ENABLED
        statusLEDLogger.debug("ESP32 RMT Driver Started on pin %d, channel %d", pin, rmtChannel);
    #endif
    
    return HMS_STATUSLED_OK;
}

void HMS_StatusLED::updateRMTBuffer() {
    if (!rmtItems) return;
    
    uint32_t itemIndex = 0;
    
    for (uint16_t pixelIdx = 0; pixelIdx < maxPixel; pixelIdx++) {                                                  // Convert pixel data to RMT items
        for (uint8_t colorComponent = 0; colorComponent < 3; colorComponent++) {
            uint8_t colorValue = pixel[pixelIdx][colorComponent];
            
            for (int8_t bit = 7; bit >= 0; bit--) {                                                                 // Convert each bit to RMT item (WS2812B timing)
                if (colorValue & (1 << bit)) {
                    rmtItems[itemIndex].level0 = 1;                                                                 // High bit: T1H=0.8µs, T1L=0.45µs (32 ticks, 18 ticks at 40MHz)
                    rmtItems[itemIndex].duration0 = 32;                                                             // 0.8µs
                    rmtItems[itemIndex].level1 = 0;
                    rmtItems[itemIndex].duration1 = 18;                                                             // 0.45µs
                } else {
                    rmtItems[itemIndex].level0 = 1;                                                                 // Low bit: T0H=0.4µs, T0L=0.85µs (16 ticks, 34 ticks at 40MHz)
                    rmtItems[itemIndex].duration0 = 16;                                                             // 0.4µs
                    rmtItems[itemIndex].level1 = 0;
                    rmtItems[itemIndex].duration1 = 34;                                                             // 0.85µs
                }
                itemIndex++;
            }
        }
    }
    
    /*
        Add reset pulse (>50µs low) - WS2812B needs this to latch data properly
        At 40MHz, 50µs = 2000 ticks, but RMT max duration is 32767 ticks
        So we'll add reset pulse to achieve >50µs total
    */
    rmtItems[itemIndex].level0 = 0;
    rmtItems[itemIndex].duration0 = 2000;                                                                           // 50µs low
    rmtItems[itemIndex].level1 = 0;
    rmtItems[itemIndex].duration1 = 0;
}

HMS_StatusLED_StatusTypeDef HMS_StatusLED::show() {
    updateRMTBuffer();                                                                                              // Update RMT buffer with current pixel data
    
    esp_err_t result = rmt_write_items(rmtChannel, rmtItems, maxPixel * 24 + 1, true);                            // Send data via RMT (+1 for reset pulse)
    if (result != ESP_OK) {
        #ifdef HMS_STATUSLED_LOGGER_ENABLED
            statusLEDLogger.debug("Error: RMT transmission failed");
        #endif
        return HMS_STATUSLED_ERROR;
    }
    
    #ifdef HMS_STATUSLED_LOGGER_ENABLED
        statusLEDLogger.debug("LED data sent via RMT");
    #endif
    
    return HMS_STATUSLED_OK;
}


#elif defined(HMS_STATUSLED_PLATFORM_ZEPHYR)

HMS_StatusLED_StatusTypeDef HMS_StatusLED::begin(const struct device *strip) {
    #if DT_HAS_ALIAS(led_strip)
        if (strip == nullptr) {
            strip = DEVICE_DT_GET_OR_NULL(DT_ALIAS(led_strip));
        }
    #endif

    if ((strip == nullptr) || !device_is_ready(strip)) {
        return HMS_STATUSLED_ERROR;
    }

    ledStrip = strip;
    return HMS_STATUSLED_OK;
}

HMS_StatusLED_StatusTypeDef HMS_StatusLED::show() {
    if (ledStrip == nullptr) {
        return HMS_STATUSLED_ERROR;
    }

    std::vector<struct led_rgb> pixels(maxPixel);
    for (uint16_t i = 0; i < maxPixel; i++) {
        pixels[i].r = pixel[i][0];
        pixels[i].g = pixel[i][1];
        pixels[i].b = pixel[i][2];
    }

    return (led_strip_update_rgb(ledStrip, pixels.data(), maxPixel) == 0)
               ? HMS_STATUSLED_OK
               : HMS_STATUSLED_ERROR;
}

#elif defined(HMS_STATUSLED_PLATFORM_STM32_HAL)
void HMS_StatusLED::updateDMABuffer() {
    uint32_t bufferIndex = 0;
    
    for (uint16_t i = 0; i < maxPixel; i++) {                                                                       // Convert pixel data to PWM duty cycles for DMA
        for (uint8_t colorComponent = 0; colorComponent < 3; colorComponent++) {
            uint8_t colorValue = pixel[i][colorComponent];

            for (int8_t bit = 7; bit >= 0; bit--) {                                                                 // Convert each bit of the color value to PWM duty cycle
                if (colorValue & (1 << bit)) {
                    buffer[bufferIndex] = pulse1;                                                                   // High bit (T1H)
                } else {
                    buffer[bufferIndex] = pulse0;                                                                   // Low bit (T0H)
                }
                bufferIndex++;
            }
        }
    }
    
    for (uint16_t i = 0; i < 50; i++) {                                                                             // Add reset pulse (50µs of low) - WS2812B needs >50µs reset time
        if (bufferIndex < buffer.size()) {
            buffer[bufferIndex++] = 0;
        }
    }
}

HMS_StatusLED_StatusTypeDef HMS_StatusLED::show() {
    if (!statusLED_hTim) {
        #ifdef HMS_STATUSLED_LOGGER_ENABLED
          statusLEDLogger.debug("Error: Timer not initialized. Call begin() first.");
        #endif
        return HMS_STATUSLED_ERROR;
    }

    updateDMABuffer();                                                                                              // Update DMA buffer with current pixel data

    // Stop any previous DMA/PWM transfer first to avoid stale or overlapping frames.
    if (useComplementaryChannel) {
        HAL_TIMEx_PWMN_Stop_DMA(statusLED_hTim, timerChannel);
        HAL_TIMEx_PWMN_Stop(statusLED_hTim, timerChannel);
    } else {
        HAL_TIM_PWM_Stop_DMA(statusLED_hTim, timerChannel);
        HAL_TIM_PWM_Stop(statusLED_hTim, timerChannel);
    }


    HAL_StatusTypeDef halStatus = useComplementaryChannel
        ?   HAL_TIMEx_PWMN_Start_DMA(
                statusLED_hTim, 
                timerChannel, 
                (uint32_t*)buffer.data(), 
                buffer.size()
            )
        :   HAL_TIM_PWM_Start_DMA(                                                            // Start DMA transfer
                statusLED_hTim, 
                timerChannel, 
                (uint32_t*)buffer.data(), 
                buffer.size()
            );
        
    if (halStatus != HAL_OK) {
        #ifdef HMS_STATUSLED_LOGGER_ENABLED
          statusLEDLogger.debug("Error: Failed to start DMA transfer");
        #endif
        return HMS_STATUSLED_ERROR;
    }
    
    #ifdef HMS_STATUSLED_LOGGER_ENABLED
      statusLEDLogger.debug("LED data sent via DMA");
    #endif
    
    return HMS_STATUSLED_OK;
}

HMS_StatusLED_StatusTypeDef HMS_StatusLED::begin(TIM_HandleTypeDef *hTim, uint16_t timerBusFrequencyMHz, uint8_t channel, bool useComplementary) {
    if(!hTim) {
        #ifdef HMS_STATUSLED_LOGGER_ENABLED
          statusLEDLogger.debug("Error: Invalid Timer Handle");
        #endif
        return HMS_STATUSLED_ERROR;
    }

    if(channel != TIM_CHANNEL_1 && channel != TIM_CHANNEL_2 &&                                                      // Validate channel (STM32 HAL uses TIM_CHANNEL_x constants)
       channel != TIM_CHANNEL_3 && channel != TIM_CHANNEL_4) {
        #ifdef HMS_STATUSLED_LOGGER_ENABLED
          statusLEDLogger.debug("Error: Invalid Timer Channel");
        #endif
        return HMS_STATUSLED_ERROR;
    }

    statusLED_hTim = hTim;
    timerChannel = channel;
    useComplementaryChannel = useComplementary;

    // Stop any previous PWM/DMA activity before reconfiguring the timer.
    if (useComplementaryChannel) {
        HAL_TIMEx_PWMN_Stop_DMA(hTim, channel);
        HAL_TIMEx_PWMN_Stop(hTim, channel);
    } else {
        HAL_TIM_PWM_Stop_DMA(hTim, channel);
        HAL_TIM_PWM_Stop(hTim, channel);
    }

    // Stop any previous PWM/DMA activity before reconfiguring the timer.
    HAL_TIM_PWM_Stop_DMA(hTim, channel);
    HAL_TIM_PWM_Stop(hTim, channel);

    float timerFrequencyMHz = (float)timerBusFrequencyMHz;                                                          // Calculate timer values based on frequency and WS2812B timing requirements
    autoReloadValue = (uint32_t)((timerFrequencyMHz * HMS_STATUSLED_PULSE_LENGTH_NS) / 1000.0f) - 1;                // WS2812B timing: T0H=0.4µs, T0L=0.85µs, T1H=0.8µs, T1L=0.45µs, Period=1.25µs
    
    pulse0 = (uint16_t)((timerFrequencyMHz * HMS_STATUSLED_PULSE_0_NS) / 1000.0f);                                  // Calculate pulse widths
    pulse1 = (uint16_t)((timerFrequencyMHz * HMS_STATUSLED_PULSE_1_NS) / 1000.0f);

    __HAL_TIM_SET_AUTORELOAD(hTim, autoReloadValue);                                                                // Configure timer
    __HAL_TIM_SET_PRESCALER(hTim, 0);

    if (buffer.size() < (size_t)((maxPixel * 24) + 50)) {
        buffer.resize((maxPixel * 24) + 50, 0);
    }

    std::fill(buffer.begin(), buffer.end(), 0);                                                                     // Clear buffers
    for(auto& pixelData : pixel) {
        std::fill(pixelData.begin(), pixelData.end(), 0);
    }

    updateDMABuffer();                                                                                              // Initialize DMA buffer with reset values (low for reset pulse)

    #ifdef HMS_STATUSLED_LOGGER_ENABLED
      statusLEDLogger.debug("Timer configured: ARR=%lu, Pulse0=%d, Pulse1=%d", autoReloadValue, pulse0, pulse1);
      statusLEDLogger.debug("HMS_StatusLED Driver Started");
    #endif

    return HMS_STATUSLED_OK;
}
#endif 

HMS_StatusLED_StatusTypeDef HMS_StatusLED::setPixelColor(uint32_t color, uint16_t pixelIndex, HMS_StatusLED_ColorFormat format) {
    return setPixelColor(color, pixelIndex, colorOrder, format);
}

HMS_StatusLED_StatusTypeDef HMS_StatusLED::setPixelColor(uint32_t color, uint16_t pixelIndex, HMS_StatusLED_OrderType colorOrder, HMS_StatusLED_ColorFormat format) {
    if (pixelIndex >= maxPixel) {                                                                                   // Validate pixel index
        #ifdef HMS_STATUSLED_LOGGER_ENABLED
          statusLEDLogger.debug("Error: Pixel index out of range");
        #endif
        return HMS_STATUSLED_ERROR;
    }

    uint8_t r, g, b;                                                                                                // Auto-detect color format based on value range

    if (format == HMS_STATUSLED_COLOR_RGB565) {                                                                                          // Detected format RGB565: max value is 0xFFFF (65535)    
        r = HMS_STATUSLED_GET_RED_565(color);
        g = HMS_STATUSLED_GET_GREEN_565(color);
        b = HMS_STATUSLED_GET_BLUE_565(color);
        
        #ifdef HMS_STATUSLED_LOGGER_ENABLED
          statusLEDLogger.debug("RGB565 color detected");
        #endif
    } else if (format == HMS_STATUSLED_COLOR_RGB888) {                                                                                                        // Detected format RGB888: max value is 0xFFFFFF (16777215)
        r = HMS_STATUSLED_GET_RED_888(color);
        g = HMS_STATUSLED_GET_GREEN_888(color);
        b = HMS_STATUSLED_GET_BLUE_888(color);
        
        #ifdef HMS_STATUSLED_LOGGER_ENABLED
          statusLEDLogger.debug("RGB888 color detected");
        #endif
    }

    // Store raw values in originalPixel (no gamma, no correction, no brightness yet)
    switch (colorOrder) {
        case HMS_STATUSLED_ORDER_RGB:
            originalPixel[pixelIndex][0] = r;   originalPixel[pixelIndex][1] = g;   originalPixel[pixelIndex][2] = b;   break;  
        case HMS_STATUSLED_ORDER_BGR:
            originalPixel[pixelIndex][0] = b;   originalPixel[pixelIndex][1] = g;   originalPixel[pixelIndex][2] = r;   break;    
        case HMS_STATUSLED_ORDER_GRB:
            originalPixel[pixelIndex][0] = g;   originalPixel[pixelIndex][1] = r;   originalPixel[pixelIndex][2] = b;   break;    
        default:
            originalPixel[pixelIndex][0] = r;   originalPixel[pixelIndex][1] = g;   originalPixel[pixelIndex][2] = b;   break;
    }

    // Apply color correction + temperature + brightness (combined)
    // adj = ((corr+1) * (temp+1) * brightness) / 65536  (pre-computed)
    // output = (raw * adj) >> 8
    uint8_t outR = (r * adjR) >> 8;
    uint8_t outG = (g * adjG) >> 8;
    uint8_t outB = (b * adjB) >> 8;

    #if (HMS_STATUSLED_GAMMA == true)                                                                               // Apply gamma correction LAST
        outR = gammaLut[outR];    outG = gammaLut[outG];    outB = gammaLut[outB];
    #endif

    // Store final output in pixel vector according to selected color order
    switch (colorOrder) {
        case HMS_STATUSLED_ORDER_RGB:
            pixel[pixelIndex][0] = outR;   pixel[pixelIndex][1] = outG;   pixel[pixelIndex][2] = outB;   break;  
        case HMS_STATUSLED_ORDER_BGR:
            pixel[pixelIndex][0] = outB;   pixel[pixelIndex][1] = outG;   pixel[pixelIndex][2] = outR;   break;    
        case HMS_STATUSLED_ORDER_GRB:
            pixel[pixelIndex][0] = outG;   pixel[pixelIndex][1] = outR;   pixel[pixelIndex][2] = outB;   break;    
        default:
            pixel[pixelIndex][0] = outR;   pixel[pixelIndex][1] = outG;   pixel[pixelIndex][2] = outB;   break;
    }

    #ifdef HMS_STATUSLED_LOGGER_ENABLED
        statusLEDLogger.debug("Pixel %d set to R:%d G:%d B:%d (Order: %d)", pixelIndex, outR, outG, outB, colorOrder);
    #endif

    return HMS_STATUSLED_OK;
}

void HMS_StatusLED::setColorOrder(HMS_StatusLED_OrderType order) {
    colorOrder = order;
    
    #ifdef HMS_STATUSLED_LOGGER_ENABLED
      char logMessage[50];
      sprintf(logMessage, "Color order set to: %d", order);
      statusLEDLogger.debug(logMessage);
    #endif
}

void HMS_StatusLED::clear() {
    for (auto& pixelData : pixel) {                                                                                // Clear all pixel data
        std::fill(pixelData.begin(), pixelData.end(), 0);
    }
    for (auto& pixelData : originalPixel) {                                                                        // Clear original pixel data too
        std::fill(pixelData.begin(), pixelData.end(), 0);
    }
    
    #ifdef HMS_STATUSLED_LOGGER_ENABLED
      statusLEDLogger.debug("All pixels cleared");
    #endif
}

void HMS_StatusLED::turnOff() {
    if (isOn) {
        // Save current original state before turning off
        for (uint16_t i = 0; i < maxPixel; i++) {
            for (uint8_t j = 0; j < 3; j++) {
                lastState[i][j] = originalPixel[i][j];
            }
        }
        
        // Clear all pixels (both display and original)
        clear();
        for (auto& pixelData : originalPixel) {
            std::fill(pixelData.begin(), pixelData.end(), 0);
        }
        
        isOn = false;
        
        #ifdef HMS_STATUSLED_LOGGER_ENABLED
          statusLEDLogger.debug("LEDs turned off, state saved");
        #endif
    }
}

void HMS_StatusLED::turnOn() {
    if (!isOn) {
        // Restore last saved state to original pixels
        for (uint16_t i = 0; i < maxPixel; i++) {
            for (uint8_t j = 0; j < 3; j++) {
                originalPixel[i][j] = lastState[i][j];
            }
        }
        
        // Apply current color adjustment to restored state
        applyColorAdjustmentToAllPixels();
        
        isOn = true;
        
        #ifdef HMS_STATUSLED_LOGGER_ENABLED
          statusLEDLogger.debug("LEDs turned on, state restored");
        #endif
    }
}

void HMS_StatusLED::updateAdjustmentFactors() {
    // Combined per-channel adjustment:
    // adj = ((correction + 1) * (temperature + 1) * brightness) / 65536
    // The +1 ensures zero correction doesn't kill the channel entirely.
    uint32_t work;
    work = ((uint32_t)colorCorrection[0] + 1) * ((uint32_t)colorTemperature[0] + 1) * brightness;
    adjR = (work / 65536) & 0xFF;
    work = ((uint32_t)colorCorrection[1] + 1) * ((uint32_t)colorTemperature[1] + 1) * brightness;
    adjG = (work / 65536) & 0xFF;
    work = ((uint32_t)colorCorrection[2] + 1) * ((uint32_t)colorTemperature[2] + 1) * brightness;
    adjB = (work / 65536) & 0xFF;
}

void HMS_StatusLED::setBrightness(uint8_t newBrightness) {
    brightness = newBrightness;
    updateAdjustmentFactors();
    
    #ifdef HMS_STATUSLED_LOGGER_ENABLED
      char logMessage[50];
      sprintf(logMessage, "Brightness set to: %d", brightness);
      statusLEDLogger.debug(logMessage);
    #endif
    
    // Apply new adjustment to all pixels using stored original values
    applyColorAdjustmentToAllPixels();
}

void HMS_StatusLED::setColorCorrection(uint32_t correction888) {
    setColorCorrection(
        HMS_STATUSLED_GET_RED_888(correction888),
        HMS_STATUSLED_GET_GREEN_888(correction888),
        HMS_STATUSLED_GET_BLUE_888(correction888)
    );
}

void HMS_StatusLED::setColorCorrection(uint8_t r, uint8_t g, uint8_t b) {
    colorCorrection[0] = r;
    colorCorrection[1] = g;
    colorCorrection[2] = b;
    updateAdjustmentFactors();
    
    #ifdef HMS_STATUSLED_LOGGER_ENABLED
      statusLEDLogger.debug("Color correction set to R:%d G:%d B:%d", r, g, b);
    #endif
    
    applyColorAdjustmentToAllPixels();
}

void HMS_StatusLED::setColorTemperature(uint32_t temperature888) {
    setColorTemperature(
        HMS_STATUSLED_GET_RED_888(temperature888),
        HMS_STATUSLED_GET_GREEN_888(temperature888),
        HMS_STATUSLED_GET_BLUE_888(temperature888)
    );
}

void HMS_StatusLED::setColorTemperature(uint8_t r, uint8_t g, uint8_t b) {
    colorTemperature[0] = r;
    colorTemperature[1] = g;
    colorTemperature[2] = b;
    updateAdjustmentFactors();
    
    #ifdef HMS_STATUSLED_LOGGER_ENABLED
      statusLEDLogger.debug("Color temperature set to R:%d G:%d B:%d", r, g, b);
    #endif
    
    applyColorAdjustmentToAllPixels();
}

void HMS_StatusLED::applyColorAdjustmentToAllPixels() {
    // Pipeline: raw → correction × temp × brightness → gamma → output
    for (uint16_t i = 0; i < maxPixel; i++) {
        uint8_t raw0 = (originalPixel[i][0] * adjR) >> 8;
        uint8_t raw1 = (originalPixel[i][1] * adjG) >> 8;
        uint8_t raw2 = (originalPixel[i][2] * adjB) >> 8;
        #if (HMS_STATUSLED_GAMMA == true)
            pixel[i][0] = gammaLut[raw0];
            pixel[i][1] = gammaLut[raw1];
            pixel[i][2] = gammaLut[raw2];
        #else
            pixel[i][0] = raw0;
            pixel[i][1] = raw1;
            pixel[i][2] = raw2;
        #endif
    }
}