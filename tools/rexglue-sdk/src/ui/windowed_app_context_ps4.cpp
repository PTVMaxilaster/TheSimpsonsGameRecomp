#include <rex/ui/windowed_app_context_ps4.h>
#include <cstdlib>

namespace rex::ui {

void PS4WindowedAppContext::NotifyUILoopOfPendingFunctions() {
  {
    std::lock_guard<std::mutex> lock(wake_mutex_);
    pending_ = true;
  }
  wake_.notify_one();
}

void PS4WindowedAppContext::PlatformQuitFromUIThread() {
  {
    std::lock_guard<std::mutex> lock(wake_mutex_);
    quit_ = true;
  }
  wake_.notify_one();
}

int PS4WindowedAppContext::RunMainLoop() {
  while (!HasQuitFromUIThread()) {
    {
      std::unique_lock<std::mutex> lock(wake_mutex_);
      wake_.wait(lock, [this] { return pending_ || quit_; });
      pending_ = false;
      if (quit_) break;
    }
    ExecutePendingFunctionsFromUIThread();
  }
  if (!HasQuitFromUIThread()) QuitFromUIThread();
  return EXIT_SUCCESS;
}

}  // namespace rex::ui
