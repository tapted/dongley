#include "dongley_sensors.hpp"

#include <cstdio>

#include <esp_adc/adc_oneshot.h>
#include <esp_log.h>

#include "dongley_display.hpp"
#include "espbase/main_loop_task.hpp"
#include "halpp/config.hpp"
#include "halpp/gpio/debounced_input.hpp"
#include "happy/entities/lazy_sensor.hpp"
#include "happy/entities/system_diagnostics.hpp"
#include "happy/sensors/dht_sensor.hpp"
#include "stack_json/buffer.hpp"

using halpp::config;
using halpp::gpio::DebouncedInput;
using HAPPY::Entities::format_tenths;
using HAPPY::Entities::Sensor;
using HAPPY::Entities::StatefulSensor;
using HAPPY::Sensors::DhtSensorReader;
using HAPPY::Sensors::DHTType;

static constexpr char TAG[] = "dongley_sensors";

#if defined(CONFIG_DONGLEY_BOARD_ESP32S3_DEVKITC)
static constinit DhtSensorReader dht11_reader(config::TempDht11::PIN_DATA, DHTType::DHT11);
#endif
static constinit DhtSensorReader dht22_reader(config::TempDht22::PIN_DATA, DHTType::AM2301);

static void on_temperature_change(Sensor& sensor, std::string_view value) {
  ESP_LOGD("DHT22", "Temperature changed: %.*s %s", static_cast<int>(value.size()), value.data(),
           sensor.config().unit_of_measurement);
  if (value != "unknown") {
    set_display_temperature(value);
  }
}
static void on_humidity_change(Sensor& sensor, std::string_view value) {
  ESP_LOGD("DHT22", "Humidity changed: %.*s %s", static_cast<int>(value.size()), value.data(),
           sensor.config().unit_of_measurement);
  if (value != "unknown") {
    set_display_humidity(value);
  }
}

static std::string_view get_current_date_string(char (&buf)[32]) {
  time_t now;
  time(&now);  // Get current UNIX epoch time

  struct tm timeinfo;
  localtime_r(&now, &timeinfo);  // Convert to local time safely

  // %a = Abbr Weekday (Wed)
  // %e = Day of month (7). Note: single digits get a leading space (e.g. " 7")
  // %b = Abbr Month (Aug)
  // %Y = Year (2026)
  strftime(buf, 32, "%a %e %b %Y", &timeinfo);
  return buf;
}

#if defined(CONFIG_DONGLEY_BOARD_ESP32S3_DEVKITC)
static constexpr Sensor::Config temp11_config = {
    .device_class = "temperature",
    .unit_of_measurement = "°C",
};
static StatefulSensor<int16_t> temp11_entity(
    "dht11_temp", "DHT11 Temperature", temp11_config, dht11_reader,
    []() -> int16_t { return dht11_reader.get_temp(); }, format_tenths);

static constexpr Sensor::Config hum11_config = {
    .device_class = "humidity",
    .unit_of_measurement = "%",
};
static StatefulSensor<int16_t> hum11_entity(
    "dht11_hum", "DHT11 Humidity", hum11_config, dht11_reader,
    []() -> int16_t { return dht11_reader.get_humidity(); }, format_tenths);
#endif

static constexpr Sensor::Config temp22_config = {
    .device_class = "temperature",
    .unit_of_measurement = "°C",
    .on_state_publish = on_temperature_change,
};
static StatefulSensor<int16_t> temp22_entity(
    "dht22_temp", "DHT22 Temperature", temp22_config, dht22_reader,
    []() -> int16_t { return dht22_reader.get_temp(); }, format_tenths);

static constexpr Sensor::Config hum22_config = {
    .device_class = "humidity",
    .unit_of_measurement = "%",
    .on_state_publish = on_humidity_change,
};
static StatefulSensor<int16_t> hum22_entity(
    "dht22_hum", "DHT22 Humidity", hum22_config, dht22_reader,
    []() -> int16_t { return dht22_reader.get_humidity(); }, format_tenths);

#if defined(CONFIG_DONGLEY_BOARD_XIAO_ESP32C3)
static adc_oneshot_unit_handle_t light_adc_handle = nullptr;
static int last_light_pct = -1;

static int read_ambient_light_pct() {
  if (!light_adc_handle) return -1;
  int sum = 0;
  constexpr int kSamples = 8;
  for (int i = 0; i < kSamples; ++i) {
    int raw = 0;
    if (adc_oneshot_read(light_adc_handle, config::AmbientLightSensor::ADC_CHANNEL, &raw) !=
        ESP_OK) {
      return -1;
    }
    sum += raw;
  }
  int avg = sum / kSamples;
  if (avg < 0) avg = 0;
  if (avg > 4095) avg = 4095;
  return (avg * 100 + 2047) / 4095;
}

static constexpr Sensor::Config ambient_light_sensor_config = {
    .unit_of_measurement = "%",
    .icon = "mdi:brightness-6",
    .get_value = [](void*, sjson::Buffer& buf) -> size_t {
      if (last_light_pct < 0) return buf.write("unknown");
      char tmp[16];
      std::snprintf(tmp, sizeof(tmp), "%d", last_light_pct);
      return buf.write(tmp);
    },
};
#else
static constinit DebouncedInput light_hw_input(config::AmbientLightSensor::PIN_DATA);
static constexpr Sensor::Config ambient_light_sensor_config = {
    .icon = "mdi:theme-light-dark",
    .get_value = [](void*, sjson::Buffer& buf) -> size_t {
      return buf.write(light_hw_input.get_level() ? "dark" : "light");
    },
};
#endif

static Sensor ambient_light_sensor("ambient_light", "Ambient Light Level",
                                   ambient_light_sensor_config);

static HAPPY::Entities::SystemDiagnostics* diagnostics = nullptr;

static constinit MainLoopTask<void> publish_sensors_on_time_interval;

void install_dongley_sensors() {
  diagnostics = new HAPPY::Entities::SystemDiagnostics();

#if defined(CONFIG_DONGLEY_BOARD_XIAO_ESP32C3)
  adc_oneshot_unit_init_cfg_t unit_cfg = {};
  unit_cfg.unit_id = config::AmbientLightSensor::ADC_UNIT;
  if (esp_err_t err = adc_oneshot_new_unit(&unit_cfg, &light_adc_handle); err != ESP_OK) {
    ESP_LOGE(TAG, "Failed to init ambient light ADC unit: %s", esp_err_to_name(err));
  } else {
    adc_oneshot_chan_cfg_t chan_cfg = {};
    chan_cfg.atten = ADC_ATTEN_DB_12;
    chan_cfg.bitwidth = ADC_BITWIDTH_DEFAULT;
    if (esp_err_t err = adc_oneshot_config_channel(
            light_adc_handle, config::AmbientLightSensor::ADC_CHANNEL, &chan_cfg);
        err != ESP_OK) {
      ESP_LOGE(TAG, "Failed to config ambient light ADC channel: %s", esp_err_to_name(err));
    } else {
      last_light_pct = read_ambient_light_pct();
      ambient_light_sensor.request_publish();
    }
  }
#else
  light_hw_input.begin({
      .debounce_ms = 200,
      .on_changed = [](bool, void*) { ambient_light_sensor.request_publish(); },
  });
  ambient_light_sensor.request_publish();
#endif

  publish_sensors_on_time_interval.start({.name = "publish_sensors"}, nullptr,
                                         [](auto&) -> std::optional<uint32_t> {
                                           publish_dongley_sensors();
                                           return 60000;  // Re-run every 60 seconds
                                         });
}

void publish_dongley_sensors(bool time_sync) {
  static bool synced_once = false;

  diagnostics->publish_all_mutable(time_sync);

#if defined(CONFIG_DONGLEY_BOARD_ESP32S3_DEVKITC)
  if (synced_once) {
    // DHT11 takes longer to settle. Wait for second sync.
    temp11_entity.publish_if_changed();
    hum11_entity.publish_if_changed();
  }
#endif
  temp22_entity.publish_if_changed();
  hum22_entity.publish_if_changed();

#if defined(CONFIG_DONGLEY_BOARD_XIAO_ESP32C3)
  int pct = read_ambient_light_pct();
  if (pct >= 0 && (pct != last_light_pct || time_sync)) {
    last_light_pct = pct;
    ambient_light_sensor.request_publish();
  }
#endif

  if (time_sync || synced_once) {
    char buf[32];
    set_display_footer(get_current_date_string(buf));
  }
  if (time_sync) synced_once = true;
}
