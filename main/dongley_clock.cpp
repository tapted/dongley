#include "dongley_clock.hpp"

#include <cstdint>

#include "espbase/main_loop.hpp"
#include "halpp/buzzer/beeps.hpp"
#include "halpp/buzzer/passive.hpp"
#include "halpp/config.hpp"
#include "halpp/segmented/i2c_7seg.hpp"

namespace {

constexpr char const TAG[] = "dongley_clock";

    struct BootStopwatchState {
      volatile bool* exit_stopwatch = nullptr;
      uint32_t i = 0;
      uint32_t divisor = 1;
      uint32_t delay_ms = 10;
      uint32_t next_threshold = 10000;
    };

    BootStopwatchState s_stopwatch;

    void boot_stopwatch_step(void* arg) {
      auto* state = static_cast<BootStopwatchState*>(arg);
      if (state->exit_stopwatch && *state->exit_stopwatch) {
        return;
      }

      // When we cross the threshold, scale our units by 10
      if (state->i >= state->next_threshold) {
        state->divisor *= 10;
        state->delay_ms *= 10;
        state->next_threshold *= 10;

          halpp::Passive::default_instance().play(halpp::beeps::success);
          ESP_LOGI(TAG, "Scale shifted! Divisor: %lu, Delay: %lu ms", state->divisor,
                   state->delay_ms);
        }

        halpp::I2C7Seg& display = halpp::I2C7Seg::default_instance();
        // Print the scaled value (drops the least significant digits)
        display.print_number(state->i / state->divisor);

        if (EspError err = display.write_display()) {
          err.log(TAG, "Failed to write 7-segment display");
          return;
        }

            // Increment `i` by the divisor.
            // This ensures `i` always represents the total elapsed time in 10ms ticks,
            // and the display visibly updates on every single loop iteration.
            state->i += state->divisor;

          main_loop.post_delayed_func(state->delay_ms, &boot_stopwatch_step, state);
        }

      }  // namespace

      EspResult<> init_and_run_clock(volatile bool* exit_stopwatch) {
        halpp::Passive::Config buzzer_config({.gpio_num = halpp::config::Buzzer::PIN_PWM});
        if (EspError err = halpp::Passive::init_default(buzzer_config)) {
          return err.log(TAG, "Failed to initialize passive buzzer");
        }

        // disable during development - it's too annoying :P.
        // halpp::Passive::default_instance().play(halpp::beeps::startup);

        if (EspError err = halpp::I2C7Seg::init_default()) {
          return err.log(TAG, "Failed to initialize 7-segment display");
        }

        s_stopwatch = {
            .exit_stopwatch = exit_stopwatch,
            .i = 0,
            .divisor = 1,
            .delay_ms = 10,
            .next_threshold = 10000,
        };
        main_loop.push_func(&boot_stopwatch_step, &s_stopwatch);
        return ESP_OK;
      }