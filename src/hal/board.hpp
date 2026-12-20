#pragma once

#include <hal/adc_types.h>
#include <led_strip_types.h>

#include "sdkconfig.h"
#include "hal/board_display.hpp"
#include "halpp/display/ssd1306.hpp"

#if defined(CONFIG_DONGLEY_BOARD_ESP32S3_DEVKITC)
#include "halpp/boards/esp32s3_devkitc.hpp"
#elif defined(CONFIG_DONGLEY_BOARD_XIAO_ESP32C3)
#include "halpp/boards/seeed_xiao_esp32c3.hpp"
#else
#error "No Dongley board selected in Kconfig (DONGLEY_BOARD)"
#endif

namespace halpp::board {

// App-wide display & 7-segment overrides shared across all Dongley boards.
template <typename Base>
struct DongleyBase : Base {
  struct Display : Base::Display {
    using DisplayType = halpp::Ssd1306;

    static constexpr uint8_t I2C_ADDRESS = 0x3C;  // SSD1306 default I2C address

    static constexpr auto NEW_PANEL_FUNC = esp_lcd_new_panel_ssd1306;
    static constexpr void* VENDOR_CONFIG = (void*)&ssd1306_vendor_config;

    static constexpr uint16_t WIDTH = 128;
    static constexpr uint16_t HEIGHT = 64;
    static constexpr uint8_t BITS_PER_PIXEL = 1;
    static constexpr bool INVERT_COLORS = true;
  };

  struct Display7Seg : Base::Display7Seg {
    static constexpr uint8_t I2C_ADDRESS = 0x70;
  };

  struct TouchButtons {
    static constexpr gpio_num_t PIN_SNOOZE = GPIO_NUM_NC;
    static constexpr gpio_num_t PIN_ACTION = GPIO_NUM_NC;
  };
};

#if defined(CONFIG_DONGLEY_BOARD_ESP32S3_DEVKITC)

struct config : DongleyBase<boards::Esp32S3DevKitC> {
  static constexpr const char* MODEL_NAME = "ESP32-S3 WROOM-1 DevKit";

  struct IndicatorLed : DongleyBase::IndicatorLed {
    static constexpr uint32_t MAX_LEDS = CONFIG_DONGLEY_LED_STRIP_COUNT;
    static constexpr led_model_t MODEL = LED_MODEL_WS2812;
    static constexpr led_color_component_format_t COLOR_FMT = LED_STRIP_COLOR_COMPONENT_FMT_GRB;
    static constexpr bool IS_RGBW = false;
  };

  struct TempDht11 {
    static constexpr gpio_num_t PIN_DATA = GPIO_NUM_16;
  };
  struct TempDht22 {
    static constexpr gpio_num_t PIN_DATA = GPIO_NUM_4;
  };
  struct AmbientLightSensor {
    static constexpr gpio_num_t PIN_DATA = GPIO_NUM_5;
    static constexpr bool IS_ANALOG = false;
    static constexpr adc_unit_t ADC_UNIT = ADC_UNIT_1;
    static constexpr adc_channel_t ADC_CHANNEL = ADC_CHANNEL_4;
  };
};  // struct config

static_assert(GPIO_NUM_0 == config::System::PIN_BOOT);
static_assert(GPIO_NUM_4 == config::TempDht22::PIN_DATA);           // DHT22 Data Pin
static_assert(GPIO_NUM_5 == config::AmbientLightSensor::PIN_DATA);  // Ambient Light Sensor Data Pin
static_assert(GPIO_NUM_8 == config::I2CConfig::PIN_SDA);
static_assert(GPIO_NUM_9 == config::I2CConfig::PIN_SCL);
static_assert(GPIO_NUM_13 == config::Buzzer::PIN_PWM);              // Passive Buzzer PWM output
static_assert(GPIO_NUM_16 == config::TempDht11::PIN_DATA);          // DHT11 Data Pin
static_assert(GPIO_NUM_19 == config::Usb::PIN_USB_DM);
static_assert(GPIO_NUM_20 == config::Usb::PIN_USB_DP);
static_assert(GPIO_NUM_43 == config::Usb::PIN_UART_TX);
static_assert(GPIO_NUM_44 == config::Usb::PIN_UART_RX);
static_assert(GPIO_NUM_45 == config::System::PIN_VSPI);             // VSPI
static_assert(GPIO_NUM_48 == config::IndicatorLed::PIN_RGB);        // Onboard Indicator LED

#elif defined(CONFIG_DONGLEY_BOARD_XIAO_ESP32C3)

struct config : DongleyBase<boards::SeeedXiaoEsp32C3> {
  static constexpr const char* MODEL_NAME = "Seeed XIAO ESP32-C3";

  struct Buzzer : DongleyBase::Buzzer {
    static constexpr gpio_num_t PIN_PWM = Headers::D10;  // GPIO10 (non-strapping PWM)
  };

  struct IndicatorLed : DongleyBase::IndicatorLed {
    static constexpr gpio_num_t PIN_RGB = Headers::D7;   // GPIO20 (UART0 RX, silent at boot)
    static constexpr uint32_t MAX_LEDS = CONFIG_DONGLEY_LED_STRIP_COUNT;
    static constexpr led_model_t MODEL = LED_MODEL_SK6812;
    static constexpr led_color_component_format_t COLOR_FMT = LED_STRIP_COLOR_COMPONENT_FMT_GRBW;
    static constexpr bool IS_RGBW = true;
  };

  struct TempDht11 {
    static constexpr gpio_num_t PIN_DATA = GPIO_NUM_NC;  // Removed on v2
  };

  struct TempDht22 {
    static constexpr gpio_num_t PIN_DATA = Headers::D0;  // GPIO2 (10k pull-up guarantees HIGH at boot)
  };

  struct AmbientLightSensor {
    static constexpr gpio_num_t PIN_DATA = Headers::D1;  // GPIO3 (ADC1_CH3, Wi-Fi safe)
    static constexpr bool IS_ANALOG = true;
    static constexpr adc_unit_t ADC_UNIT = ADC_UNIT_1;
    static constexpr adc_channel_t ADC_CHANNEL = ADC_CHANNEL_3;
  };

  struct TouchButtons : DongleyBase::TouchButtons {
    static constexpr gpio_num_t PIN_SNOOZE = Headers::D2;  // GPIO4 (TTP223 top-left)
    static constexpr gpio_num_t PIN_ACTION = Headers::D3;  // GPIO5 (TTP223 top-right)
  };
};  // struct config

static_assert(GPIO_NUM_2 == config::TempDht22::PIN_DATA);           // D0: DHT22 (pulled HIGH)
static_assert(GPIO_NUM_3 == config::AmbientLightSensor::PIN_DATA);  // D1: LDR ADC1_CH3
static_assert(GPIO_NUM_4 == config::TouchButtons::PIN_SNOOZE);      // D2: TTP223 Snooze
static_assert(GPIO_NUM_5 == config::TouchButtons::PIN_ACTION);      // D3: TTP223 Action/Light
static_assert(GPIO_NUM_6 == config::I2CConfig::PIN_SDA);            // D4: I2C SDA
static_assert(GPIO_NUM_7 == config::I2CConfig::PIN_SCL);            // D5: I2C SCL
static_assert(GPIO_NUM_9 == config::System::PIN_BOOT);              // D9: Onboard BOOT
static_assert(GPIO_NUM_10 == config::Buzzer::PIN_PWM);              // D10: Passive Buzzer PWM
static_assert(GPIO_NUM_18 == config::Usb::PIN_USB_DM);              // Native USB D-
static_assert(GPIO_NUM_19 == config::Usb::PIN_USB_DP);              // Native USB D+
static_assert(GPIO_NUM_20 == config::IndicatorLed::PIN_RGB);        // D7: SK6812 RGBW Data

#endif

}  // namespace halpp::board
