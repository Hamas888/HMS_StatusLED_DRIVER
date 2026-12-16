# HMS_StatusLED - nRF54L15 DK example

Demonstrates the Zephyr `led_strip` backend of HMS_StatusLED on the nRF54L15
DK. The module ships the WS2812 SPI overlay and the `led-strip` alias, so the
application only enables `CONFIG_HMS_STATUSLED`.

## Build and flash

```powershell
west build -b nrf54l15dk/nrf54l15/cpuapp --sysbuild --pristine
west flash --recover
```

Expected: the 3-pixel strip cycles red, green and blue every 500 ms.

## Which SPI and pins?

The module's `boards/nrf54l15dk_nrf54l15_cpuapp.overlay` uses:

- SPI instance: `spi30`
- SCK  = P0.03
- MOSI = P0.01
- `chain-length = <3>`

Change those pinctrl entries and `chain-length` for the product PCB. Keep
`CONFIG_HMS_STATUSLED_MAX_PIXELS` equal to `chain-length`.

For a different board or SPI instance, provide your own overlay with a
`worldsemi,ws2812-spi` node under the desired controller and the `led-strip`
alias. The library code does not change: `begin()` discovers the strip through
`DT_ALIAS(led_strip)`.

## Application usage

```cpp
HMS_StatusLED led(3);

if (led.begin() != HMS_STATUSLED_OK) {
    /* no led-strip alias or device not ready */
}

led.setPixelColor(HMS_STATUSLED_RGB888_GREEN, 0);
led.show();
```

`begin()` with no argument takes the device from the `led-strip` devicetree
alias. Pass a `const struct device *` to use a different strip.
