#include <algorithm>
#include <cstdlib>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <utility>

#include <orbis/libkernel.h>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/ui/windowed_app.h>
#include <rex/ui/windowed_app_context_ps4.h>

namespace {
void WritePS4StartupMarker(const char* phase) {
  // Match the known-good OpenOrbis probe: use open/write directly in /data,
  // with no directory creation or stdio buffering before the runtime starts.
  const int fd = ::open("/data/simpsons-early-startup.txt",
                        O_WRONLY | O_CREAT | O_APPEND, 0666);
  if (fd < 0) return;
  (void)::write(fd, phase, std::strlen(phase));
  (void)::write(fd, "\n", 1);
  (void)::close(fd);
}
}  // namespace

extern "C" int main(int argc, char** argv) {
  WritePS4StartupMarker("main-entered");
  // PS4 home-screen launches generally provide no useful command line. Keep
  // the entry point deliberately small; launch-argument file support can be
  // added once the runtime's persistent-data layout is finalized.
  auto remaining = rex::cvar::Init(argc, argv);
  WritePS4StartupMarker("cvars-initialized");
  rex::cvar::ApplyEnvironment();
  rex::InitLoggingEarly();
  WritePS4StartupMarker("early-logging-initialized");

  {
    rex::ui::PS4WindowedAppContext app_context;
    WritePS4StartupMarker("app-context-created");
    auto creator = rex::ui::GetWindowedAppCreator();
    WritePS4StartupMarker(creator ? "app-creator-found" : "app-creator-missing");
    std::unique_ptr<rex::ui::WindowedApp> app =
        creator ? creator(app_context) : nullptr;

    if (app) {
      WritePS4StartupMarker("app-instance-created");
      const auto& option_names = app->GetPositionalOptions();
      std::map<std::string, std::string> parsed;
      const size_t count = std::min(remaining.size(), option_names.size());
      for (size_t i = 0; i < count; ++i) parsed[option_names[i]] = remaining[i];
      app->SetParsedArguments(std::move(parsed));

      WritePS4StartupMarker("oninitialize-begin");
      if (app->OnInitialize()) {
        WritePS4StartupMarker("oninitialize-success-entering-main-loop");
        app_context.RunMainLoop();
        WritePS4StartupMarker("main-loop-returned");
      } else {
        WritePS4StartupMarker("oninitialize-failed");
      }
      app->InvokeOnDestroy();
    } else {
      WritePS4StartupMarker("app-instance-missing");
      REXLOG_ERROR("No PS4 windowed application creator was registered");
    }
  }

  WritePS4StartupMarker("before-logging-shutdown");
  rex::ShutdownLogging();

  // Returning from main() is reported by the PS4 runtime as CE-34878-0.
  // Keep the title alive after orderly shutdown; the user closes it with
  // the PS button, matching the Orbis platform's normal title lifecycle.
  for (;;) {
    sceKernelUsleep(5 * 1000 * 1000);
  }

}
