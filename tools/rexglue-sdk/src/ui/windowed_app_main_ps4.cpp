#include <algorithm>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <utility>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/ui/windowed_app.h>
#include <rex/ui/windowed_app_context_ps4.h>

extern "C" int main(int argc, char** argv) {
  // PS4 home-screen launches generally provide no useful command line. Keep
  // the entry point deliberately small; launch-argument file support can be
  // added once the runtime's persistent-data layout is finalized.
  auto remaining = rex::cvar::Init(argc, argv);
  rex::cvar::ApplyEnvironment();
  rex::InitLoggingEarly();

  int result = EXIT_FAILURE;
  {
    rex::ui::PS4WindowedAppContext app_context;
    auto creator = rex::ui::GetWindowedAppCreator();
    std::unique_ptr<rex::ui::WindowedApp> app =
        creator ? creator(app_context) : nullptr;

    if (app) {
      const auto& option_names = app->GetPositionalOptions();
      std::map<std::string, std::string> parsed;
      const size_t count = std::min(remaining.size(), option_names.size());
      for (size_t i = 0; i < count; ++i) parsed[option_names[i]] = remaining[i];
      app->SetParsedArguments(std::move(parsed));

      if (app->OnInitialize()) {
        app_context.RunMainLoop();
        result = EXIT_SUCCESS;
      }
      app->InvokeOnDestroy();
    } else {
      REXLOG_ERROR("No PS4 windowed application creator was registered");
    }
  }

  rex::ShutdownLogging();
  return result;
}
