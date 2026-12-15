#include <algorithm>

#include <orbis/AudioOut.h>

#include <rex/assert.h>
#include <rex/audio/conversion.h>
#include <rex/audio/flags.h>
#include <rex/cvar.h>
#include <rex/audio/ps4/ps4_audio_driver.h>
#include <rex/logging.h>

REXCVAR_DEFINE_BOOL(audio_mute, false, "Audio", "Mute audio output");
REXCVAR_DEFINE_DOUBLE(audio_dialogue_level, 1.0, "Audio",
                      "Level of the centre channel in the stereo downmix")
    .range(0.5, 2.0)
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

namespace rex::audio::ps4 {

PS4AudioDriver::PS4AudioDriver(memory::Memory* memory, rex::thread::Semaphore* semaphore)
    : AudioDriver(memory), semaphore_(semaphore) {}

PS4AudioDriver::~PS4AudioDriver() {
  assert_true(frames_.empty());
}

bool PS4AudioDriver::Initialize(size_t port_index) {
  static std::mutex init_mutex;
  static bool initialized = false;
  {
    std::lock_guard<std::mutex> lock(init_mutex);
    if (!initialized) {
      const int32_t result = sceAudioOutInit();
      if (result != ORBIS_OK && static_cast<uint32_t>(result) != ORBIS_AUDIO_OUT_ERROR_ALREADY_INIT) {
        REXAPU_ERROR("sceAudioOutInit failed: {:#x}", uint32_t(result));
        return false;
      }
      initialized = true;
    }
  }

  // Each guest audio client receives a distinct main-port index. If the
  // platform rejects an index, fail registration rather than sharing a
  // handle unsafely between independent guest clients.
  port_handle_ = sceAudioOutOpen(
      ORBIS_USER_SERVICE_USER_ID_SYSTEM, ORBIS_AUDIO_OUT_PORT_TYPE_MAIN,
      static_cast<int32_t>(port_index), kSamplesPerFrame, kSampleRate,
      ORBIS_AUDIO_OUT_PARAM_FORMAT_FLOAT_STEREO);
  if (port_handle_ < 0) {
    REXAPU_ERROR("sceAudioOutOpen failed for client {}: {:#x}", port_index,
                 uint32_t(port_handle_));
    port_handle_ = -1;
    return false;
  }

  stopping_ = false;
  output_thread_ = std::thread(&PS4AudioDriver::OutputThreadMain, this);
  return true;
}

void PS4AudioDriver::SubmitFrame(uint32_t frame_ptr) {
  const auto* input = memory_->TranslateVirtual<const float*>(frame_ptr);
  if (!input)
    return;

  OutputFrame output{};
  const float center_gain =
      conversion::kStereoCenterGain *
      float(std::clamp(REXCVAR_GET(audio_dialogue_level), 0.5, 2.0));
  conversion::sequential_6_BE_to_interleaved_2_LE(output.data(), input,
                                                  kSamplesPerFrame, center_gain);
  if (REXCVAR_QUERY(bool, audio_mute))
    output.fill(0.0f);

  std::unique_lock<std::mutex> lock(mutex_);
  space_available_.wait(lock, [this] {
    return stopping_ || frames_.size() < kMaximumQueuedFrames;
  });
  if (stopping_)
    return;
  frames_.push_back(std::move(output));
  lock.unlock();
  available_.notify_one();
}

void PS4AudioDriver::OutputThreadMain() {
  for (;;) {
    OutputFrame frame{};
    {
      std::unique_lock<std::mutex> lock(mutex_);
      available_.wait(lock, [this] { return stopping_ || !frames_.empty(); });
      if (frames_.empty() && stopping_)
        break;
      frame = std::move(frames_.front());
      frames_.pop_front();
    }
    space_available_.notify_one();

    // sceAudioOutOutput is synchronous for a submitted buffer. Return the
    // guest queue credit after the call completes, even on an output error,
    // so a failed device call cannot permanently deadlock the guest mixer.
    const int32_t result = sceAudioOutOutput(port_handle_, frame.data());
    if (result < 0) {
      REXAPU_ERROR("sceAudioOutOutput failed: {:#x}", uint32_t(result));
    }
    const bool released = semaphore_ && semaphore_->Release(1, nullptr);
    assert_true(released);
  }
}

void PS4AudioDriver::Shutdown() {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    stopping_ = true;
  }
  available_.notify_all();
  space_available_.notify_all();

  if (output_thread_.joinable())
    output_thread_.join();

  {
    std::lock_guard<std::mutex> lock(mutex_);
    frames_.clear();
  }

  if (port_handle_ >= 0) {
    const int32_t drain_result = sceAudioOutOutput(port_handle_, nullptr);
    if (drain_result < 0)
      REXAPU_WARN("sceAudioOutOutput drain failed: {:#x}", uint32_t(drain_result));
    const int32_t result = sceAudioOutClose(port_handle_);
    if (result < 0)
      REXAPU_WARN("sceAudioOutClose failed: {:#x}", uint32_t(result));
    port_handle_ = -1;
  }
}

}  // namespace rex::audio::ps4
