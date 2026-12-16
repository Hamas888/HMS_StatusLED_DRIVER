/**
 ============================================================================================================================================
 * @file         main.cpp
 * @author       Hamas Saeed | AMS-IoT
 * @version      Rev_1.0.0
 * @date         16 Nov 2026
 * @brief        HMS_StatusLED WS2812 example for the nRF54L15 DK
 ============================================================================================================================================
 *
 * ## Responsibilities
 *   - Initialise the status LED from the "led-strip" devicetree alias.
 *   - Cycle a few colours so the SPI WS2812 output can be verified.
 *
 ============================================================================================================================================
 * COPYRIGHT 2026 AMS-IoT Pvt Ltd.
 * Licensed under the AMS-IoT Internal License.
 ============================================================================================================================================
 */

/* ===========================================================================
 *  INCLUDES
 * =========================================================================== */

#include <zephyr/kernel.h>

#include "HMS_StatusLED_DRIVER.h"

/* ===========================================================================
 *  PUBLIC API
 * =========================================================================== */

int main(void)
{
    HMS_StatusLED statusLed(3);   /* chain-length in the board overlay */

    if (statusLed.begin() != HMS_STATUSLED_OK) {
        return 0;
    }

    static const uint32_t colors[] = {
        HMS_STATUSLED_RGB888_RED,
        HMS_STATUSLED_RGB888_GREEN,
        HMS_STATUSLED_RGB888_BLUE,
    };

    for (;;) {
        for (size_t c = 0; c < (sizeof(colors) / sizeof(colors[0])); c++) {
            for (uint16_t i = 0; i < 3; i++) {
                (void)statusLed.setPixelColor(colors[c], i);
            }
            (void)statusLed.show();
            k_msleep(500);
        }
    }
}
