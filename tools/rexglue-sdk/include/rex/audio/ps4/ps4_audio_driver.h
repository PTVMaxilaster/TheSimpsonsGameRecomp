#pragma once

#include <array>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <thread>

#include <rex/audio/audio_driver.h>
#include <rex/thread.h>

namespace rex::audio::ps4 {

class PS4AudioDriver final : public AudioDriver {
 public:
  PS4AudioDriver(memory::Memory* memory, rex::thread::Semaphore* semaphore);
  ~PS4AudioDriver() override;

  bool Initialize(size_t port_index);
  void SubmitFrame(uint32_t frame_ptr) override;
  void Shutdown();

 private:
  static constexpr uint32_t kSampleRate = 48000;
  static constexpr uint32_t kSamplesPerFrame = 256;
  static constexpr size_t kInputSamples = 6 * kSamplesPerFrame;
  static constexpr size_t kOutputSamples = 2 * kSamplesPerFrame;
  static constexpr size_t kMaximumQueuedFrames = 8;

  using OutputFrame = std::array<float, kOutputSamples>;
  void OutputThreadMain();

  rex::thread::Semaphore* semaphore_ = nullptr;
  int32_t port_handle_ = -1;
  std::mutex mutex_;
  std::condition_variable available_;
  std::condition_variable space_available_;
  std::deque<OutputFrame> frames_;
  std::thread output_thread_;
  bool stopping_ = false;
};

}  // namespace rex::audio::ps4
