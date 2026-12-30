#include "page_lock.h"

#include <utility>

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome {
namespace page_lock {

static const char *const TAG = "page_lock";

void PageLock::setup() {
  for (auto &slot : slots_) {
    slot.page.clear();
    slot.failed_attempts = 0;
    slot.lockout_until_ms = 0;
    slot.last_used_ms = 0;
  }
}

void PageLock::dump_config() {
  ESP_LOGCONFIG(TAG, "Page Lock plugin initialized (lockout slots: %u)",
                static_cast<unsigned>(MAX_LOCKOUT_SLOTS));
}

bool PageLock::constant_time_equals_(const char *a, size_t a_len, const char *b, size_t b_len) {
  if (a_len == 0 || a_len != b_len || a_len > MAX_PIN_LEN) {
    return false;
  }
  uint8_t diff = 0;
  for (size_t i = 0; i < a_len; ++i) {
    diff |= static_cast<uint8_t>(a[i]) ^ static_cast<uint8_t>(b[i]);
  }
  return diff == 0;
}

bool PageLock::is_ready_for_config(const PageLockConfig &cfg, std::string &reason_key) const {
  if (cfg.page.empty()) {
    reason_key = "choose_page";
    return false;
  }
  const bool has_static_code = cfg.code.size() >= 4 && cfg.code.size() <= 8;
  const bool has_entity = !cfg.code_entity.empty();
  if (!has_static_code && !has_entity) {
    reason_key = "no_code";
    return false;
  }
  reason_key = "tap";
  return true;
}

bool PageLock::verify_code(const PageLockConfig &cfg, const char *typed, size_t typed_len) const {
  // In de volledige UI-koppeling wordt code_entity via de Tessera entity-cache gelezen;
  // hier valt de skeleton terug op de geconfigureerde lokale code.
  const std::string &expected = cfg.code;
  return constant_time_equals_(expected.data(), expected.size(), typed, typed_len);
}

const Tries *PageLock::find_slot_(const std::string &page) const {
  for (const auto &slot : slots_) {
    if (slot.page == page) {
      return &slot;
    }
  }
  return nullptr;
}

Tries *PageLock::find_or_allocate_slot_(const std::string &page, uint32_t now_ms) {
  Tries *oldest = &slots_[0];
  for (auto &slot : slots_) {
    if (slot.page == page) {
      slot.last_used_ms = now_ms;
      return &slot;
    }
    if (slot.page.empty()) {
      slot.page = page;
      slot.failed_attempts = 0;
      slot.lockout_until_ms = 0;
      slot.last_used_ms = now_ms;
      return &slot;
    }
    if (slot.last_used_ms < oldest->last_used_ms) {
      oldest = &slot;
    }
  }
  oldest->page = page;
  oldest->failed_attempts = 0;
  oldest->lockout_until_ms = 0;
  oldest->last_used_ms = now_ms;
  return oldest;
}

uint32_t PageLock::remaining_lockout_seconds(const std::string &page, uint32_t now_ms) const {
  const Tries *slot = find_slot_(page);
  if (slot == nullptr || slot->lockout_until_ms <= now_ms) {
    return 0;
  }
  const uint32_t diff_ms = slot->lockout_until_ms - now_ms;
  return (diff_ms + 999U) / 1000U;
}

void PageLock::record_failure(const PageLockConfig &cfg, uint32_t now_ms) {
  Tries *slot = find_or_allocate_slot_(cfg.page, now_ms);
  slot->failed_attempts++;
  if (slot->failed_attempts >= cfg.max_attempts) {
    slot->lockout_until_ms = now_ms + (cfg.lockout_seconds * 1000U);
    slot->failed_attempts = 0;
  }
  ESP_LOGW(TAG, "Wrong code for page '%s'", cfg.page.c_str());
}

void PageLock::reset_failures(const std::string &page) {
  Tries *slot = find_or_allocate_slot_(page, millis());
  slot->failed_attempts = 0;
  slot->lockout_until_ms = 0;
}

bool PageLock::open_target_page(const std::string &page) {
  if (page.empty()) {
    return false;
  }
#if defined(TESSERA_HAS_OPEN_PAGE)
  const bool ok = tessera::open_page(page);
  ESP_LOGI(TAG, "Page '%s' %s", page.c_str(), ok ? "opened" : "NOT opened");
  return ok;
#else
  ESP_LOGW(TAG, "tessera::open_page not available yet (API 0.38 fallback); page '%s' NOT opened",
           page.c_str());
  return false;
#endif
}

PinCard::PinCard(PageLock &owner, PageLockConfig config)
    : owner_(owner), config_(std::move(config)) {
  clear_input();
}

std::string PinCard::active_code_() const {
  // Zolang code_entity niet aan de Tessera entity-cache is gekoppeld,
  // gebruiken we de statische code als fallback.
  if (!config_.code.empty()) {
    return config_.code;
  }
  return {};
}

void PinCard::clear_input() {
  std::memset(typed_, 0, sizeof(typed_));
  typed_len_ = 0;
}

void PinCard::append_digit(char digit) {
  if (digit < '0' || digit > '9') {
    return;
  }
  const uint32_t now_ms = millis();
  if (owner_.remaining_lockout_seconds(config_.page, now_ms) > 0) {
    status_key_ = "blocked";
    return;
  }
  if (typed_len_ >= MAX_PIN_LEN) {
    return;
  }
  typed_[typed_len_++] = digit;
  typed_[typed_len_] = '\0';
  status_key_ = "enter";

  if (config_.auto_check && typed_len_ >= 4 && typed_len_ <= 8) {
    // Optioneel: trigger submit() zodra de vaste pincodelengte is bereikt.
  }
}

void PinCard::backspace() {
  if (typed_len_ == 0) {
    return;
  }
  typed_[--typed_len_] = '\0';
}

bool PinCard::submit() {
  const uint32_t now_ms = millis();
  if (owner_.remaining_lockout_seconds(config_.page, now_ms) > 0) {
    clear_input();
    status_key_ = "blocked";
    return false;
  }

  PageLockConfig effective_config = config_;
  const std::string active = active_code_();
  if (!active.empty()) {
    effective_config.code = active;
  }

  const bool valid = owner_.verify_code(effective_config, typed_, typed_len_);
  clear_input();

  if (!valid) {
    owner_.record_failure(config_, now_ms);
    status_key_ = owner_.remaining_lockout_seconds(config_.page, millis()) > 0 ? "blocked" : "wrong";
    return false;
  }

  owner_.reset_failures(config_.page);
  const bool opened = owner_.open_target_page(config_.page);
  status_key_ = opened ? "opened" : "failed";
  return opened;
}

}  // namespace page_lock
}  // namespace esphome
