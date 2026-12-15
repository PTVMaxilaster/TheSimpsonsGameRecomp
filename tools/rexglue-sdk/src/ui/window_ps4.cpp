#include <rex/ui/window_ps4.h>
#include <mutex>
#include <rex/logging.h>
#include <rex/ui/surface_ps4.h>

namespace rex::ui {
namespace {
std::mutex g_live_window_mutex;
PS4Window* g_live_window = nullptr;
}  // namespace

std::unique_ptr<Window> Window::Create(WindowedAppContext& app_context,
                                       const std::string_view title,
                                       uint32_t desired_logical_width,
                                       uint32_t desired_logical_height) {
  return std::make_unique<PS4Window>(app_context, title, desired_logical_width,
                                     desired_logical_height);
}

PS4Window::PS4Window(WindowedAppContext& app_context, const std::string_view title,
                     uint32_t desired_logical_width, uint32_t desired_logical_height)
    : Window(app_context, title, desired_logical_width, desired_logical_height) {
  std::lock_guard<std::mutex> lock(g_live_window_mutex);
  g_live_window = this;
}

PS4Window::~PS4Window() {
  {
    std::lock_guard<std::mutex> lock(g_live_window_mutex);
    if (g_live_window == this) g_live_window = nullptr;
  }
  EnterDestructor();
}

bool PS4Window::OpenImpl() {
  WindowDestructionReceiver receiver(this);
  OnActualSizeUpdate(kDisplayWidth, kDisplayHeight, receiver);
  if (receiver.IsWindowDestroyedOrClosed()) return true;
  OnFocusUpdate(true, receiver);
  return true;
}

void PS4Window::RequestCloseImpl() {
  WindowDestructionReceiver receiver(this);
  OnBeforeClose(receiver);
  if (!receiver.IsWindowDestroyed()) OnAfterClose();
}

std::unique_ptr<Surface> PS4Window::CreateSurfaceImpl(Surface::TypeFlags allowed_types) {
  if (!(allowed_types & Surface::kTypeFlag_PS4Display)) {
    REXLOG_ERROR("PS4Window: Vulkan presenter does not support the PS4 display surface");
    return nullptr;
  }
  return std::make_unique<PS4DisplaySurface>(kDisplayWidth, kDisplayHeight);
}

void PS4Window::RequestPaintImpl() {
  bool expected = false;
  if (!paint_queued_.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) return;
  PS4Window* self = this;
  if (!app_context().CallInUIThread([self]() {
        {
          std::lock_guard<std::mutex> lock(g_live_window_mutex);
          if (g_live_window != self) return;
        }
        self->paint_queued_.store(false, std::memory_order_release);
        self->OnPaint();
      })) {
    paint_queued_.store(false, std::memory_order_release);
  }
}

std::unique_ptr<MenuItem> MenuItem::Create(Type type, const std::string& text,
                                           const std::string& hotkey,
                                           std::function<void()> callback) {
  return std::make_unique<PS4MenuItem>(type, text, hotkey, std::move(callback));
}

}  // namespace rex::ui
