#include <rex/assert.h>
#include <rex/audio/ps4/ps4_audio_driver.h>
#include <rex/audio/ps4/ps4_audio_system.h>

namespace rex::audio::ps4 {

PS4AudioSystem::PS4AudioSystem(runtime::FunctionDispatcher* function_dispatcher)
    : AudioSystem(function_dispatcher) {}

PS4AudioSystem::~PS4AudioSystem() = default;

std::unique_ptr<AudioSystem> PS4AudioSystem::Create(
    runtime::FunctionDispatcher* function_dispatcher) {
  return std::make_unique<PS4AudioSystem>(function_dispatcher);
}

X_STATUS PS4AudioSystem::CreateDriver(size_t index, rex::thread::Semaphore* semaphore,
                                      AudioDriver** out_driver) {
  assert_not_null(out_driver);
  *out_driver = nullptr;

  auto* driver = new PS4AudioDriver(memory_, semaphore);
  if (!driver->Initialize(index)) {
    driver->Shutdown();
    delete driver;
    return X_STATUS_UNSUCCESSFUL;
  }

  *out_driver = driver;
  return X_STATUS_SUCCESS;
}

void PS4AudioSystem::DestroyDriver(AudioDriver* driver) {
  assert_not_null(driver);
  auto* ps4_driver = dynamic_cast<PS4AudioDriver*>(driver);
  assert_not_null(ps4_driver);
  ps4_driver->Shutdown();
  delete ps4_driver;
}

}  // namespace rex::audio::ps4
