#pragma once

#include <cstdint>
#include <mutex>

#include <rex/input/input_driver.h>

namespace rex::input::ps4 {

class PS4InputDriver final : public InputDriver {
 public:
  explicit PS4InputDriver(rex::ui::Window* window, size_t window_z_order);
  ~PS4InputDriver() override;

  X_STATUS Setup() override;
  std::vector<InputDevice> GetDevices() override;
  X_RESULT GetCapabilities(uint32_t user_index, uint32_t flags,
                           X_INPUT_CAPABILITIES* out_caps) override;
  X_RESULT GetState(uint32_t user_index, X_INPUT_STATE* out_state) override;
  X_RESULT SetState(uint32_t user_index, X_INPUT_VIBRATION* vibration) override;
  X_RESULT GetKeystroke(uint32_t user_index, uint32_t flags,
                        X_INPUT_KEYSTROKE* out_keystroke) override;

 private:
  X_RESULT ReadState(uint32_t user_index, X_INPUT_STATE* out_state);
  static int16_t Axis(uint8_t value, bool invert);

  std::mutex lock_;
  int32_t handle_ = -1;
  bool owns_user_service_ = false;
  uint32_t packet_number_ = 0;
  X_INPUT_GAMEPAD last_state_{};
  uint16_t keystroke_buttons_ = 0;
};

}  // namespace rex::input::ps4
