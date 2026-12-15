#include <rex/input/ps4/ps4_input_driver.h>

#include <array>
#include <cstring>

#include <orbis/Pad.h>
#include <orbis/UserService.h>

#include <rex/logging.h>
#include <rex/ui/virtual_key.h>

namespace rex::input::ps4 {
namespace {

struct ButtonKey {
  uint16_t mask;
  rex::ui::VirtualKey key;
};

constexpr std::array<ButtonKey, 14> kButtonKeys{{
    {X_INPUT_GAMEPAD_DPAD_UP, rex::ui::VirtualKey::kXInputPadDpadUp},
    {X_INPUT_GAMEPAD_DPAD_DOWN, rex::ui::VirtualKey::kXInputPadDpadDown},
    {X_INPUT_GAMEPAD_DPAD_LEFT, rex::ui::VirtualKey::kXInputPadDpadLeft},
    {X_INPUT_GAMEPAD_DPAD_RIGHT, rex::ui::VirtualKey::kXInputPadDpadRight},
    {X_INPUT_GAMEPAD_START, rex::ui::VirtualKey::kXInputPadStart},
    {X_INPUT_GAMEPAD_BACK, rex::ui::VirtualKey::kXInputPadBack},
    {X_INPUT_GAMEPAD_LEFT_THUMB, rex::ui::VirtualKey::kXInputPadLThumbPress},
    {X_INPUT_GAMEPAD_RIGHT_THUMB, rex::ui::VirtualKey::kXInputPadRThumbPress},
    {X_INPUT_GAMEPAD_LEFT_SHOULDER, rex::ui::VirtualKey::kXInputPadLShoulder},
    {X_INPUT_GAMEPAD_RIGHT_SHOULDER, rex::ui::VirtualKey::kXInputPadRShoulder},
    {X_INPUT_GAMEPAD_A, rex::ui::VirtualKey::kXInputPadA},
    {X_INPUT_GAMEPAD_B, rex::ui::VirtualKey::kXInputPadB},
    {X_INPUT_GAMEPAD_X, rex::ui::VirtualKey::kXInputPadX},
    {X_INPUT_GAMEPAD_Y, rex::ui::VirtualKey::kXInputPadY},
}};

}  // namespace

PS4InputDriver::PS4InputDriver(rex::ui::Window* window, size_t window_z_order)
    : InputDriver(window, window_z_order) {}

PS4InputDriver::~PS4InputDriver() {
  if (handle_ >= 0) {
    scePadClose(handle_);
    handle_ = -1;
  }
  if (owns_user_service_) {
    sceUserServiceTerminate();
    owns_user_service_ = false;
  }
}

std::vector<InputDevice> PS4InputDriver::GetDevices() {
  if (handle_ < 0) return {};
  return {InputDevice{"ps4:0", "DualShock 4", DeviceKind::kGamepad,
                      PromptStyle::kPlayStation, 0, "OPTIONS", "TOUCHPAD"}};
}

X_STATUS PS4InputDriver::Setup() {
  // UserService must be initialized before querying the foreground user.
  // It may already belong to another runtime component; only terminate it
  // when this driver successfully initialized it.
  const int32_t user_init_result = sceUserServiceInitialize(nullptr);
  if (user_init_result == 0) {
    owns_user_service_ = true;
  } else if (static_cast<uint32_t>(user_init_result) !=
             ORBIS_USER_SERVICE_ERROR_ALREADY_INITIALIZED) {
    REXLOG_ERROR("PS4InputDriver: sceUserServiceInitialize failed: 0x{:08X}",
                 static_cast<uint32_t>(user_init_result));
    return X_STATUS_UNSUCCESSFUL;
  }

  int32_t user_id = -1;
  const int32_t user_result = sceUserServiceGetInitialUser(&user_id);
  if (user_result != 0 || user_id < 0) {
    REXLOG_ERROR("PS4InputDriver: no initial PS4 user (0x{:08X})",
                 static_cast<uint32_t>(user_result));
    if (owns_user_service_) {
      sceUserServiceTerminate();
      owns_user_service_ = false;
    }
    return X_STATUS_UNSUCCESSFUL;
  }

  const int32_t pad_init_result = scePadInit();
  if (pad_init_result != 0) {
    REXLOG_ERROR("PS4InputDriver: scePadInit failed: 0x{:08X}",
                 static_cast<uint32_t>(pad_init_result));
    if (owns_user_service_) {
      sceUserServiceTerminate();
      owns_user_service_ = false;
    }
    return X_STATUS_UNSUCCESSFUL;
  }

  handle_ = scePadOpen(user_id, ORBIS_PAD_PORT_TYPE_STANDARD, 0, nullptr);
  if (handle_ < 0) {
    REXLOG_ERROR("PS4InputDriver: scePadOpen failed: 0x{:08X}",
                 static_cast<uint32_t>(handle_));
    if (owns_user_service_) {
      sceUserServiceTerminate();
      owns_user_service_ = false;
    }
    return X_STATUS_UNSUCCESSFUL;
  }

  REXLOG_INFO("PS4InputDriver: DualShock 4 opened for user {}", user_id);
  return X_STATUS_SUCCESS;
}

int16_t PS4InputDriver::Axis(uint8_t value, bool invert) {
  const int32_t centered = static_cast<int32_t>(value) - 128;
  int32_t scaled = centered < 0 ? centered * 256 : centered * 32767 / 127;
  if (invert) scaled = -scaled - 1;
  if (scaled > 32767) scaled = 32767;
  if (scaled < -32768) scaled = -32768;
  return static_cast<int16_t>(scaled);
}

X_RESULT PS4InputDriver::ReadState(uint32_t user_index, X_INPUT_STATE* out_state) {
  if (user_index != 0 || handle_ < 0) return X_ERROR_DEVICE_NOT_CONNECTED;

  OrbisPadData pad{};
  if (scePadReadState(handle_, &pad) != 0 || !pad.connected)
    return X_ERROR_DEVICE_NOT_CONNECTED;

  uint16_t buttons = 0;
  if (pad.buttons & ORBIS_PAD_BUTTON_UP) buttons |= X_INPUT_GAMEPAD_DPAD_UP;
  if (pad.buttons & ORBIS_PAD_BUTTON_DOWN) buttons |= X_INPUT_GAMEPAD_DPAD_DOWN;
  if (pad.buttons & ORBIS_PAD_BUTTON_LEFT) buttons |= X_INPUT_GAMEPAD_DPAD_LEFT;
  if (pad.buttons & ORBIS_PAD_BUTTON_RIGHT) buttons |= X_INPUT_GAMEPAD_DPAD_RIGHT;
  if (pad.buttons & ORBIS_PAD_BUTTON_OPTIONS) buttons |= X_INPUT_GAMEPAD_START;
  if (pad.buttons & ORBIS_PAD_BUTTON_TOUCH_PAD) buttons |= X_INPUT_GAMEPAD_BACK;
  if (pad.buttons & ORBIS_PAD_BUTTON_L3) buttons |= X_INPUT_GAMEPAD_LEFT_THUMB;
  if (pad.buttons & ORBIS_PAD_BUTTON_R3) buttons |= X_INPUT_GAMEPAD_RIGHT_THUMB;
  if (pad.buttons & ORBIS_PAD_BUTTON_L1) buttons |= X_INPUT_GAMEPAD_LEFT_SHOULDER;
  if (pad.buttons & ORBIS_PAD_BUTTON_R1) buttons |= X_INPUT_GAMEPAD_RIGHT_SHOULDER;
  if (pad.buttons & ORBIS_PAD_BUTTON_CROSS) buttons |= X_INPUT_GAMEPAD_A;
  if (pad.buttons & ORBIS_PAD_BUTTON_CIRCLE) buttons |= X_INPUT_GAMEPAD_B;
  if (pad.buttons & ORBIS_PAD_BUTTON_SQUARE) buttons |= X_INPUT_GAMEPAD_X;
  if (pad.buttons & ORBIS_PAD_BUTTON_TRIANGLE) buttons |= X_INPUT_GAMEPAD_Y;

  X_INPUT_GAMEPAD gamepad{};
  gamepad.buttons = buttons;
  gamepad.left_trigger = pad.analogButtons.l2;
  gamepad.right_trigger = pad.analogButtons.r2;
  gamepad.thumb_lx = Axis(pad.leftStick.x, false);
  gamepad.thumb_ly = Axis(pad.leftStick.y, true);
  gamepad.thumb_rx = Axis(pad.rightStick.x, false);
  gamepad.thumb_ry = Axis(pad.rightStick.y, true);

  std::lock_guard<std::mutex> guard(lock_);
  if (std::memcmp(&gamepad, &last_state_, sizeof(gamepad)) != 0) {
    last_state_ = gamepad;
    ++packet_number_;
  }
  if (out_state) {
    out_state->packet_number = packet_number_;
    out_state->gamepad = gamepad;
  }
  return X_ERROR_SUCCESS;
}

X_RESULT PS4InputDriver::GetCapabilities(uint32_t user_index, uint32_t flags,
                                         X_INPUT_CAPABILITIES* out_caps) {
  (void)flags;
  if (user_index != 0 || handle_ < 0) return X_ERROR_DEVICE_NOT_CONNECTED;
  if (out_caps) {
    std::memset(out_caps, 0, sizeof(*out_caps));
    out_caps->type = 0x01;
    out_caps->sub_type = 0x01;
    out_caps->gamepad.buttons = 0xFFFF;
    out_caps->gamepad.left_trigger = 0xFF;
    out_caps->gamepad.right_trigger = 0xFF;
    out_caps->gamepad.thumb_lx = static_cast<int16_t>(0x7FFF);
    out_caps->gamepad.thumb_ly = static_cast<int16_t>(0x7FFF);
    out_caps->gamepad.thumb_rx = static_cast<int16_t>(0x7FFF);
    out_caps->gamepad.thumb_ry = static_cast<int16_t>(0x7FFF);
    out_caps->vibration.left_motor_speed = 0xFFFF;
    out_caps->vibration.right_motor_speed = 0xFFFF;
  }
  return X_ERROR_SUCCESS;
}

X_RESULT PS4InputDriver::GetState(uint32_t user_index, X_INPUT_STATE* out_state) {
  if (!is_active()) {
    if (user_index != 0 || handle_ < 0) return X_ERROR_DEVICE_NOT_CONNECTED;
    if (out_state) std::memset(out_state, 0, sizeof(*out_state));
    return X_ERROR_SUCCESS;
  }
  return ReadState(user_index, out_state);
}

X_RESULT PS4InputDriver::SetState(uint32_t user_index, X_INPUT_VIBRATION* vibration) {
  if (user_index != 0 || handle_ < 0) return X_ERROR_DEVICE_NOT_CONNECTED;
  if (vibration) {
    OrbisPadVibeParam param{};
    param.lgMotor = static_cast<uint8_t>(vibration->left_motor_speed >> 8);
    param.smMotor = static_cast<uint8_t>(vibration->right_motor_speed >> 8);
    const int32_t result = scePadSetVibration(handle_, &param);
    if (result != 0) {
      REXLOG_WARN("PS4InputDriver: scePadSetVibration failed: 0x{:08X}",
                  static_cast<uint32_t>(result));
    }
  }
  return X_ERROR_SUCCESS;
}

X_RESULT PS4InputDriver::GetKeystroke(uint32_t user_index, uint32_t flags,
                                      X_INPUT_KEYSTROKE* out_keystroke) {
  (void)flags;
  if (user_index != 0 && user_index != 0xFF) return X_ERROR_DEVICE_NOT_CONNECTED;
  if (!out_keystroke) return X_ERROR_BAD_ARGUMENTS;

  X_INPUT_STATE state{};
  const X_RESULT state_result = GetState(0, &state);
  if (state_result != X_ERROR_SUCCESS) return state_result;

  std::lock_guard<std::mutex> guard(lock_);
  const uint16_t current = state.gamepad.buttons;
  const uint16_t changed = current ^ keystroke_buttons_;
  if (!changed) return X_ERROR_EMPTY;

  for (const auto& mapping : kButtonKeys) {
    if (!(changed & mapping.mask)) continue;
    const bool pressed = (current & mapping.mask) != 0;
    out_keystroke->virtual_key = static_cast<uint16_t>(mapping.key);
    out_keystroke->unicode = 0;
    out_keystroke->user_index = 0;
    out_keystroke->hid_code = 0;
    out_keystroke->flags = pressed ? X_INPUT_KEYSTROKE_KEYDOWN : X_INPUT_KEYSTROKE_KEYUP;
    if (pressed) {
      keystroke_buttons_ |= mapping.mask;
    } else {
      keystroke_buttons_ &= static_cast<uint16_t>(~mapping.mask);
    }
    return X_ERROR_SUCCESS;
  }
  keystroke_buttons_ = current;
  return X_ERROR_EMPTY;
}

}  // namespace rex::input::ps4
