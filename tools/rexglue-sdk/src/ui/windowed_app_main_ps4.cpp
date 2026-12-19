#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <cstring>
#include <exception>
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
constexpr char kStartupReport[] = "/data/simpsons-early-startup.txt";

constexpr char kStorageReport[] = "/data/simpsons-storage-diagnostic.txt";
constexpr char kStorageProbeFile[] = "/data/simpsons/.startup-storage-probe";

bool WriteAll(int fd, const char* data, size_t size, int* out_errno) {
  size_t offset = 0;
  while (offset < size) {
    const ssize_t n = ::write(fd, data + offset, size - offset);
    if (n < 0) {
      *out_errno = errno;
      return false;
    }
    if (n == 0) {
      *out_errno = EIO;
      return false;
    }
    offset += static_cast<size_t>(n);
  }
  *out_errno = 0;
  return true;
}

void AppendStorageReport(const char* line) {
  const int fd = ::open(kStorageReport, O_WRONLY | O_CREAT | O_APPEND, 0666);
  if (fd < 0) return;
  int write_errno = 0;
  (void)WriteAll(fd, line, std::strlen(line), &write_errno);
  (void)WriteAll(fd, "\n", 1, &write_errno);
  (void)::close(fd);
}

void RecordPS4StorageProbe(const char* phase) {
  struct stat data_stat {};
  const int stat_result = ::stat("/data", &data_stat);
  const int stat_errno = stat_result < 0 ? errno : 0;

  const int access_result = ::access("/data", W_OK | X_OK);
  const int access_errno = access_result < 0 ? errno : 0;

  const int mkdir_result = ::mkdir("/data/simpsons", 0777);
  const int mkdir_errno = mkdir_result < 0 ? errno : 0;
  struct stat simpsons_stat {};
  const int nested_stat_result = ::stat("/data/simpsons", &simpsons_stat);
  const int nested_stat_errno = nested_stat_result < 0 ? errno : 0;
  const bool nested_is_directory =
      nested_stat_result == 0 && S_ISDIR(simpsons_stat.st_mode);

  int open_result = -1;
  int open_errno = 0;
  int write_errno = 0;
  int close_result = -1;
  int close_errno = 0;
  int readback_result = -1;
  int readback_errno = 0;
  bool write_ok = false;
  bool readback_ok = false;
  constexpr char payload[] = "simpsons-storage-probe-v1\n";

  if (nested_is_directory) {
    open_result = ::open(kStorageProbeFile, O_WRONLY | O_CREAT | O_APPEND, 0666);
    open_errno = open_result < 0 ? errno : 0;
    if (open_result >= 0) {
      write_ok = WriteAll(open_result, payload, sizeof(payload) - 1, &write_errno);
      close_result = ::close(open_result);
      close_errno = close_result < 0 ? errno : 0;
      const int read_fd = ::open(kStorageProbeFile, O_RDONLY);
      readback_errno = read_fd < 0 ? errno : 0;
      if (read_fd >= 0) {
        char buffer[sizeof(payload)] = {};
        const ssize_t n = ::read(read_fd, buffer, sizeof(payload) - 1);
        readback_result = n < 0 ? -1 : static_cast<int>(n);
        if (n < 0) readback_errno = errno;
        else readback_ok = n == static_cast<ssize_t>(sizeof(payload) - 1) &&
                           std::memcmp(buffer, payload, sizeof(payload) - 1) == 0;
        (void)::close(read_fd);
      }
    }
  }

  char report[640];
  const int n = std::snprintf(
      report, sizeof(report),
      "phase=%s stat_data=%d stat_errno=%d access_data=%d access_errno=%d "
      "mkdir_simpsons=%d mkdir_errno=%d stat_simpsons=%d stat_simpsons_errno=%d "
      "simpsons_is_dir=%d open_probe=%d open_errno=%d write_ok=%d write_errno=%d "
      "close=%d close_errno=%d readback=%d readback_errno=%d readback_ok=%d",
      phase, stat_result, stat_errno, access_result, access_errno,
      mkdir_result, mkdir_errno, nested_stat_result, nested_stat_errno,
      nested_is_directory ? 1 : 0, open_result, open_errno, write_ok ? 1 : 0,
      write_errno, close_result, close_errno, readback_result, readback_errno,
      readback_ok ? 1 : 0);
  if (n > 0) AppendStorageReport(report);
}

void WritePS4StartupMarker(const char* phase) {
  // Keep the report path identical to the successful OpenOrbis storage probe.
  // Record syscall results instead of silently discarding failures.
  const int fd = ::open(kStartupReport, O_WRONLY | O_CREAT | O_APPEND, 0666);
  if (fd < 0) {
    const int open_errno = errno;
    char fallback[160];
    const int n = std::snprintf(fallback, sizeof(fallback),
        "[PS4 startup] report-open-failed phase=%s errno=%d\n", phase, open_errno);
    if (n > 0) (void)::write(STDERR_FILENO, fallback,
                            static_cast<size_t>(n) < sizeof(fallback)
                                ? static_cast<size_t>(n) : sizeof(fallback) - 1);
    return;
  }

  const size_t phase_size = std::strlen(phase);
  const ssize_t phase_written = ::write(fd, phase, phase_size);
  const int phase_errno = phase_written < 0 ? errno : 0;
  const char newline = '\n';
  const ssize_t newline_written = ::write(fd, &newline, 1);
  const int newline_errno = newline_written < 0 ? errno : 0;
  const int close_result = ::close(fd);
  const int close_errno = close_result < 0 ? errno : 0;

  // A second compact status line makes short writes and close failures visible
  // whenever the file itself is writable.
  const int status_fd = ::open(kStartupReport, O_WRONLY | O_CREAT | O_APPEND, 0666);
  if (status_fd >= 0) {
    char status[96];
    const int n = std::snprintf(status, sizeof(status),
        "write=%ld/%zu write_errno=%d newline=%ld close=%d close_errno=%d\n",
        static_cast<long>(phase_written), phase_size, phase_errno,
        static_cast<long>(newline_written), close_result, close_errno);
    if (n > 0) (void)::write(status_fd, status,
                             static_cast<size_t>(n) < sizeof(status)
                                 ? static_cast<size_t>(n) : sizeof(status) - 1);
    (void)::close(status_fd);
  }
}

void RecordTerminate() noexcept {
  WritePS4StartupMarker("std-terminate-entered");
  const auto exception = std::current_exception();
  if (exception) {
    try {
      std::rethrow_exception(exception);
    } catch (const std::exception& e) {
      WritePS4StartupMarker("std-terminate-std-exception");
      const char prefix[] = "[PS4 startup] terminate: ";
      (void)::write(STDERR_FILENO, prefix, sizeof(prefix) - 1);
      (void)::write(STDERR_FILENO, e.what(), std::strlen(e.what()));
      (void)::write(STDERR_FILENO, "\n", 1);
    } catch (...) {
      WritePS4StartupMarker("std-terminate-unknown-exception");
    }
  } else {
    WritePS4StartupMarker("std-terminate-without-active-exception");
  }
  std::_Exit(134);
}

__attribute__((constructor(101))) void RecordBeforeMain() {
  std::set_terminate(RecordTerminate);
  WritePS4StartupMarker("global-constructor-entered");
}
}  // namespace

extern "C" int main(int argc, char** argv) {
  std::set_terminate(RecordTerminate);
  RecordPS4StorageProbe("main-entered");
  WritePS4StartupMarker("main-entered");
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
  for (;;) {
    sceKernelUsleep(5 * 1000 * 1000);
  }
}
