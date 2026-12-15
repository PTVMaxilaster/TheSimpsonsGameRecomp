#pragma once
#include <atomic>
#include <rex/ui/menu_item.h>
#include <rex/ui/window.h>

namespace rex::ui {

class PS4Window final : public Window {
 public:
  static constexpr uint32_t kDisplayWidth = 1920;
  static constexpr uint32_t kDisplayHeight = 1080;

  PS4Window(WindowedAppContext& app_context, std::string_view title,
            uint32_t desired_logical_width, uint32_t desired_logical_height);
  ~PS4Window() override;

 protected:
  float QueryDisplayRefreshHzImpl() const override { return 60.0f; }
  bool OpenImpl() override;
  void RequestCloseImpl() override;
  std::unique_ptr<Surface> CreateSurfaceImpl(Surface::TypeFlags allowed_types) override;
  void RequestPaintImpl() override;

 private:
  std::atomic<bool> paint_queued_{false};
};

class PS4MenuItem final : public MenuItem {
 public:
  PS4MenuItem(Type type, const std::string& text, const std::string& hotkey,
              std::function<void()> callback)
      : MenuItem(type, text, hotkey, std::move(callback)) {}
};

}  // namespace rex::ui
