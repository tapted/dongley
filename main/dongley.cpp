#include <algorithm>
#include <esp_log.h>
#include <soc/gpio_num.h>

#include "alarm_clock.hpp"
#include "dongley_clock.hpp"
#include "dongley_device.hpp"
#include "dongley_display.hpp"
#include "dongley_network.hpp"
#include "dongley_sensors.hpp"
#include "espbase/boot/check_crash_loop.hpp"
#include "espbase/boot/delayed_pm_enable.hpp"
#include "espbase/boot/network_logger.hpp"
#include "espbase/boot/ota_rollback_watchdog.hpp"
#include "espbase/main_loop.hpp"
#include "espbase/nvs_store.hpp"
#include "halpp/buzzer/passive.hpp"
#include "halpp/config.hpp"
#include "halpp/gpio/debounced_input.hpp"
#include "halpp/led_strip/led_strip.hpp"
#include "happy/entities/light.hpp"
#include "happy/entities/ota.hpp"

namespace {
static constexpr char TAG[] = "dongley";
static volatile bool ntp_is_ready = false;

halpp::RmtConfig make_led_strip_config() {
  return {
      .gpio_num = halpp::config::IndicatorLed::PIN_RGB,
      .max_leds = halpp::config::IndicatorLed::MAX_LEDS,
      .model = halpp::config::IndicatorLed::MODEL,
      .color_fmt = halpp::config::IndicatorLed::COLOR_FMT,
      .auto_refresh = false,
  };
}

void on_light_update(const HAPPY::Entities::Light& light) {
  auto& strip = halpp::LedStrip::default_instance();
  auto [r, g, b] = light.scaled_rgb();

  for (uint32_t i = 0; i < halpp::config::IndicatorLed::MAX_LEDS; ++i) {
    if constexpr (halpp::config::IndicatorLed::IS_RGBW) {
      // Offload neutral white component to the dedicated white emitter on SK6812 RGBW.
      uint8_t w = std::min({r, g, b});
      strip.set_pixel_rgbw(i, r - w, g - w, b - w, w);
    } else {
      strip.set_pixel(i, r, g, b);
    }
  }
  strip.refresh();
}

static constexpr HAPPY::Entities::Light::Config onboard_led_config = {
    .on_update = on_light_update,
    .supports_rgb = true,
};

#if defined(CONFIG_DONGLEY_BOARD_XIAO_ESP32C3)
HAPPY::Entities::Light onboard_led("nightlight", "Nightlight", onboard_led_config);
#else
HAPPY::Entities::Light onboard_led("status_led", "Onboard LED", onboard_led_config);
#endif

#if defined(CONFIG_DONGLEY_BOARD_XIAO_ESP32C3)
static constinit halpp::gpio::DebouncedInput touch_snooze(
    halpp::config::TouchButtons::PIN_SNOOZE);
static constinit halpp::gpio::DebouncedInput touch_action(
    halpp::config::TouchButtons::PIN_ACTION);

void handle_snooze_touch(void*) {
  ESP_LOGI(TAG, "Touch 1 (Snooze) pressed");
  if (halpp::Passive::default_instance().is_initialized()) {
    halpp::Passive::default_instance().stop();
  }
}

void handle_action_touch(void*) {
  ESP_LOGI(TAG, "Touch 2 (Nightlight) pressed");
  onboard_led.handle_command(onboard_led.is_on() ? R"({"state":"OFF"})" : R"({"state":"ON"})");
}

void init_touch_buttons() {
  touch_snooze
      .begin({
          .debounce_ms = 50,
          .pull_mode = GPIO_PULLDOWN_ONLY,
          .on_changed =
              [](bool state, void*) {
                if (state) main_loop.push_func(&handle_snooze_touch, nullptr);
              },
      })
      .log_error(TAG, "Failed to init snooze touch input");

  touch_action
      .begin({
          .debounce_ms = 50,
          .pull_mode = GPIO_PULLDOWN_ONLY,
          .on_changed =
              [](bool state, void*) {
                if (state) main_loop.push_func(&handle_action_touch, nullptr);
              },
      })
      .log_error(TAG, "Failed to init action touch input");
}
#endif

}  // namespace

static constinit AlarmClock<5> alarms;
static HAPPY::Entities::OtaController* ota_controller = nullptr;

static void on_crash_loop_threshold() {
  halpp::LedStrip::init_default(make_led_strip_config())
      .log_error(TAG, "Failed to init crash loop LED");
  halpp::LedStrip& led = halpp::LedStrip::default_instance();

  led.set_pixel_hsv(0, 0, 255, 20);  // Red color at low brightness
  led.refresh();
}

extern size_t system_diagnostic_free_iram_at_boot;

extern "C" void app_main(void) {
  check_crash_loop(on_crash_loop_threshold);
  system_diagnostic_free_iram_at_boot = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
  initialize_network_logger();
  delayed_pm_enable();

  // Start the 2-minute countdown (Does nothing if this isn't a fresh OTA)
  start_ota_rollback_watchdog(3, 120000);

  NvsStore::init_flash().log_error(TAG, "Failed to init NVS flash");
  init_dongley_display();
  halpp::LedStrip::init_default(make_led_strip_config()).log_error(TAG, "LED strip init");

  alarms.init();
  ota_controller = new HAPPY::Entities::OtaController("1.0.0");
  install_dongley_sensors();
#if defined(CONFIG_DONGLEY_BOARD_XIAO_ESP32C3)
  init_touch_buttons();
#endif
  dongley_device.load();  // Load all entities from NVS before starting the network

  network.time_sync_callback = [](struct timeval* /*tv*/) {
    ntp_is_ready = true;
    AlarmClockBase::on_time_synced();
    startup_gate_passed("NTP Time Synced");
    publish_dongley_sensors(true);

    network.time_sync_callback = [](struct timeval* /*tv*/) {
      publish_dongley_sensors(true);  // Re-publish sensors/diagnostics after each NTP sync.
    };
  };

  // Entities must be registered before the network is started so discovery messages are not missed.
  network.start();

  init_and_run_clock(&ntp_is_ready);

  ESP_LOGI(TAG, "Starting main loop...");
  main_loop.run_forever();
}
