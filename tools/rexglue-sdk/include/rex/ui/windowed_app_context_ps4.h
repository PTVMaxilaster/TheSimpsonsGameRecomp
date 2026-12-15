#pragma once
#include <condition_variable>
#include <mutex>
#include <rex/ui/windowed_app_context.h>

namespace rex::ui {

class PS4WindowedAppContext final : public WindowedAppContext {
 public:
  PS4WindowedAppContext() = default;
  ~PS4WindowedAppContext() override = default;

  void NotifyUILoopOfPendingFunctions() override;
  void PlatformQuitFromUIThread() override;
  int RunMainLoop();

 private:
  std::mutex wake_mutex_;
  std::condition_variable wake_;
  bool pending_ = false;
  bool quit_ = false;
};

}  // namespace rex::ui
