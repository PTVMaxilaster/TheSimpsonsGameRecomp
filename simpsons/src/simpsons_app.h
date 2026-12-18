// simpsons - ReXGlue Recompiled Project
//
// Customize your app by overriding virtual hooks from rex::ReXApp.

#pragma once


#include <rex/rex_app.h>
#include <rex/runtime.h>
#include <rex/logging.h>
#include <cstdio>
#include <cerrno>
#include <cstring>
#include "achievements.h"
#include "game_menu.h"
#include "game_prompts.h"
#include "game_canvas.h"
#include "game_thread.h"
#include "host_memory.h"
#include "debug_menu.h"
#include "saves.h"
#include "snapshot.h"
#include "game_ui.h"
#include "overlay.h"
#include "pause_menu.h"
#include "spawner.h"
#include "modkit_game.h"
#include "cutscene_skip.h"

namespace rex::memory {
class Memory;
}

// ink_outlines.cpp: patches the ink outline constants into the loaded image.
void ApplyInkOutlineOptions(rex::memory::Memory* memory);

namespace rex::ui {
class Window;
}

// freecam.cpp: the free camera's key binds and keyboard listener.
void InitFreecam(rex::ui::Window* window);
void ShutdownFreecam(rex::ui::Window* window);

// eye_shading.cpp: patches the characters' eye shading into the loaded image.
void ApplyEyeShadingOptions(rex::memory::Memory* memory);

// physics_step.cpp: sets the Havok step threshold in the loaded image.
void ApplyPhysicsStepOptions(rex::memory::Memory* memory);

class SimpsonsApp : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(
      rex::ui::WindowedAppContext& ctx) {
    return std::unique_ptr<SimpsonsApp>(new SimpsonsApp(ctx, "simpsons",
        PPCImageConfig));
  }

  void OnPostInitLogging() override {
    REXLOG_INFO("[PS4-STARTUP] phase=logging-ready");
    REXLOG_INFO("[PS4-STARTUP] path-probe: {}", path_setup_status_);
  }
  void OnPreSetup(rex::RuntimeConfig& config) override {
    (void)config;
    REXLOG_INFO("[PS4-STARTUP] phase=before-graphics-presentation");
  }
  void OnConfigurePaths(rex::PathConfig& paths) override {
#if REX_PLATFORM_ORBIS
    // /app0 is read-only on PS4. Keep imported game content and editable
    // configuration in the title's writable /data area instead.
    if (paths.user_data_root.empty())
      paths.user_data_root = "/data/simpsons";
    if (paths.game_data_root.empty())
      paths.game_data_root = paths.user_data_root / "game";
    paths.config_path = paths.user_data_root / "simpsons.toml";

    // Probe writable title storage before graphics/runtime initialization.
    // Keep a plain-text report in /data so a failed log-directory setup is
    // still diagnosable over FTP.
    std::error_code user_ec;
    std::filesystem::create_directories(paths.user_data_root, user_ec);
    std::error_code game_ec;
    if (!user_ec)
      std::filesystem::create_directories(paths.game_data_root, game_ec);
    std::error_code logs_ec;
    if (!user_ec)
      std::filesystem::create_directories(paths.user_data_root / "logs", logs_ec);

    path_setup_status_ = fmt::format(
        "user_root={} user_error={} game_root={} game_error={} logs_root={} logs_error={}",
        paths.user_data_root.string(), user_ec ? user_ec.message() : "none",
        paths.game_data_root.string(), game_ec ? game_ec.message() : "none",
        (paths.user_data_root / "logs").string(), logs_ec ? logs_ec.message() : "none");

    if (FILE* probe = std::fopen("/data/simpsons-path-probe.txt", "w")) {
      std::fprintf(probe, "%s\n", path_setup_status_.c_str());
      std::fclose(probe);
    } else {
      path_setup_status_ += fmt::format(" probe_write_error={}", std::strerror(errno));
    }
#endif
    const std::string quick = rex::cvar::GetFlagByName("quick_launch_level");
    const std::string preview = rex::cvar::GetFlagByName("mods_editor_preview");
    if (!quick.empty() && preview != "true") {
      if (paths.cache_root.empty() && !paths.user_data_root.empty())
        paths.cache_root = paths.user_data_root / "cache";
      paths.user_data_root = paths.user_data_root / "quick-launch";
      std::error_code ec;
      std::filesystem::remove_all(paths.user_data_root, ec);
      std::filesystem::create_directories(paths.user_data_root, ec);
      rex::cvar::SetFlagByName("saves_screen", "false");
    }
  }
  void OnPostLoadXexImage() override {
    REXLOG_INFO("[PS4-STARTUP] phase=xex-loaded-before-patches");
    ApplyInkOutlineOptions(runtime()->memory());
    ApplyEyeShadingOptions(runtime()->memory());
    ApplyPhysicsStepOptions(runtime()->memory());
  }
  void OnLoadXexImage(std::string& image) override {
    REXLOG_INFO("[PS4-STARTUP] phase=before-xex-load path={}", image);
    modkit_game::Prepare(runtime());
    REXLOG_INFO("[PS4-STARTUP] phase=after-modkit-prepare");
  }
  void OnPostSetup() override {
    REXLOG_INFO("[PS4-STARTUP] phase=post-setup-begin");
    // Before anything takes guest memory for itself.
    host_memory::Init(runtime()->memory());
    modkit_game::InitText(runtime());
    InitFreecam(window());
    InitGamePrompts(runtime());
    InitGameMenu(runtime(), window(), config_path());
    InitGameThread(runtime());
    achievements::Init(runtime());
    InitPauseMenu(runtime());
    spawner::Init(runtime());
    snapshot::Init(runtime());
    saves::Init(runtime());
    canvas::Init(host_memory::Alloc(16), host_memory::Alloc(4096 * 28), 4096,
                 host_memory::AllocPhysical(canvas::kPictureMemory));
    debug_menu::Init(config_path());
    game_ui::Init(runtime(), window());
    InitCutsceneSkip(runtime(), window());
    // Only run subsystem shutdown after the complete game setup succeeded.
    // OnInitialize can fail earlier (for example, when default.xex has not
    // been imported yet), but the platform entry point still calls OnDestroy.
    post_setup_complete_ = true;
    REXLOG_INFO("[PS4-STARTUP] phase=post-setup-complete");
  }
  void OnPreLaunchModule() override {
    REXLOG_INFO("[PS4-STARTUP] phase=pre-launch-module");
  }
  void OnPostLaunchModule(rex::system::XThread* thread) override {
    (void)thread;
    REXLOG_INFO("[PS4-STARTUP] phase=module-thread-created");
  }
  void OnGuestThreadExit(rex::system::XThread* thread) override {
    (void)thread;
    REXLOG_ERROR("[PS4-STARTUP] guest-main-thread-exited");
  }
  void OnShutdown() override {
    REXLOG_INFO("[PS4-STARTUP] phase=shutdown-begin setup_complete={}", post_setup_complete_);
    if (!post_setup_complete_) return;
    post_setup_complete_ = false;
    ShutdownCutsceneSkip();
    spawner::Shutdown();
    modkit_game::Shutdown();
    saves::Shutdown();
    game_ui::Shutdown();
    overlay::Shutdown();
    achievements::Shutdown();
    ShutdownGameMenu();
    ShutdownGamePrompts();
    ShutdownFreecam(window());
  }
  void OnConfigureFonts(ImFontAtlas* atlas) override { overlay::ConfigureFonts(atlas); }
  void OnCreateDialogs(rex::ui::ImGuiDrawer* drawer) override {
    overlay::Init(window(), drawer, immediate_drawer());
  }

  // Override virtual hooks for customization:
  // void OnPostInitLogging() override {}
  // void OnPreSetup(rex::RuntimeConfig& config) override {}
  // void OnLoadXexImage(std::string& xex_image) override {}
  // void OnPostSetup() override {}
  // void OnCreateDialogs(rex::ui::ImGuiDrawer* drawer) override {}
  // void OnShutdown() override {}
  // void OnConfigurePaths(rex::PathConfig& paths) override {}

 private:
  bool post_setup_complete_ = false;
  std::string path_setup_status_ = "OnConfigurePaths was not reached";
};
