#pragma once

#include <rex/audio/audio_system.h>

namespace rex::audio::ps4 {

class PS4AudioSystem final : public AudioSystem {
 public:
  explicit PS4AudioSystem(runtime::FunctionDispatcher* function_dispatcher);
  ~PS4AudioSystem() override;

  static bool IsAvailable() { return true; }
  static std::unique_ptr<AudioSystem> Create(runtime::FunctionDispatcher* function_dispatcher);

  X_STATUS CreateDriver(size_t index, rex::thread::Semaphore* semaphore,
                        AudioDriver** out_driver) override;
  void DestroyDriver(AudioDriver* driver) override;
};

}  // namespace rex::audio::ps4
