#include <uix_core.hpp>

static_assert(GFX_VERSION_MAJOR == 3, "uix 2 needs gfx 3");

#ifdef UIX_MILLISECONDS
#elif defined(ARDUINO)
#include <Arduino.h>
#define UIX_MILLISECONDS() uint32_t(millis())
#elif defined(ESP_PLATFORM)
#include <esp_timer.h>
#define UIX_MILLISECONDS() uint32_t(esp_timer_get_time() / 1000)
#elif defined(__ZEPHYR__)
#include <zephyr/kernel.h>
#define UIX_MILLISECONDS() uint32_t(k_uptime_get_32())
#else
#include <chrono>
#define UIX_MILLISECONDS() uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count())
#endif

namespace uix {
uint32_t milliseconds() { return UIX_MILLISECONDS(); }
uix_version version() { return gfx::gfx_version{UIX_VERSION_MAJOR, UIX_VERSION_MINOR, UIX_VERSION_PATCH}; }
}  // namespace uix
