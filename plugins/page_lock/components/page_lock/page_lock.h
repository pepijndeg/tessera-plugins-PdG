#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

#include "esphome/core/component.h"
#include "esphome/components/smart_display/plugin_api.h"

namespace esphome {
namespace page_lock {

static constexpr size_t MAX_PIN_LEN = 16;
static constexpr size_t MAX_LOCKOUT_SLOTS = 8;

struct PageLockConfig {
  std::string page;
  std::string code;
  std::string code_entity;
  bool auto_check{true};
  uint8_t max_attempts{3};
  uint32_t lockout_seconds{30};
};

struct Tries {
  std::string page;
  uint8_t failed_attempts{0};
  uint32_t lockout_until_ms{0};
  uint32_t last_used_ms{0};
};

class PageLock : public Component, public tessera::Plugin {
 public:
  void setup() override;
  void dump_config() override;

  bool is_ready_for_config(const PageLockConfig &cfg, std::string &reason_key) const;
  bool verify_code(const PageLockConfig &cfg, const char *typed, size_t typed_len) const;

  uint32_t remaining_lockout_seconds(const std::string &page, uint32_t now_ms) const;
  void record_failure(const PageLockConfig &cfg, uint32_t now_ms);
  void reset_failures(const std::string &page);

  bool open_target_page(const std::string &page);

 protected:
  Tries slots_[MAX_LOCKOUT_SLOTS]{};

  Tries *find_or_allocate_slot_(const std::string &page, uint32_t now_ms);
  const Tries *find_slot_(const std::string &page) const;
  static bool constant_time_equals_(const char *a, size_t a_len, const char *b, size_t b_len);
};

class PinCard {
 public:
  explicit PinCard(PageLock &owner, PageLockConfig config);

  void append_digit(char digit);
  void backspace();
  void clear_input();
  bool submit();

  const char *status_key() const { return status_key_; }
  size_t typed_length() const { return typed_len_; }

 private:
  PageLock &owner_;
  PageLockConfig config_;
  char typed_[MAX_PIN_LEN + 1]{};
  size_t typed_len_{0};
  const char *status_key_{"enter"};

  std::string active_code_() const;
};

}  // namespace page_lock
}  // namespace esphome
