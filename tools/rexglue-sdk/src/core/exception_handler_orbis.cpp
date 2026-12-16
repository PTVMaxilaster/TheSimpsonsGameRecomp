/**
 ******************************************************************************
 * PS4 Orbis exception handler
 *
 * Uses the FreeBSD/amd64 signal context ABI supplied by ps4-kit. The generic
 * POSIX implementation is intentionally Linux/macOS-only because their
 * ucontext register layout is not the PS4 kernel's layout.
 ******************************************************************************
 */
#include <rex/exception_handler.h>

#if REX_PLATFORM_ORBIS

#include <signal.h>
#include <ucontext.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>

#include <rex/assert.h>
#include <rex/math.h>
#include <rex/platform.h>

namespace rex::arch {

static_assert(offsetof(ucontext_t, uc_mcontext) == 0x40,
              "PS4 ucontext_t machine-context offset changed");
static_assert(offsetof(mcontext_t, mc_rip) == 20 * sizeof(long),
              "PS4 mcontext_t register layout changed");
// OpenOrbis exposes mc_fpstate as an aligned 512-byte FXSAVE image
// (long[64]) but does not ship the FreeBSD FPU layout header.
struct alignas(16) OrbisFxSaveState {
  uint8_t legacy_state[160];
  uint8_t xmm_registers[16][16];
  uint8_t reserved[96];
};
static_assert(offsetof(OrbisFxSaveState, xmm_registers) == 160,
              "PS4 FXSAVE XMM offset changed");
static_assert(sizeof(OrbisFxSaveState) == 512,
              "PS4 FXSAVE image size changed");
static_assert(sizeof(OrbisFxSaveState) <= sizeof(mcontext_t{}.mc_fpstate),
              "PS4 FXSAVE state no longer fits mc_fpstate");

namespace {
bool signal_handlers_installed_ = false;
struct sigaction original_sigill_handler_{};
struct sigaction original_sigsegv_handler_{};
constexpr size_t kMaxHandlerCount = 8;
std::pair<ExceptionHandler::Handler, void*> handlers_[kMaxHandlerCount]{};

static void ExceptionHandlerCallback(int signal_number, siginfo_t* signal_info,
                                     void* signal_context) {
  auto& mcontext = reinterpret_cast<ucontext_t*>(signal_context)->uc_mcontext;
  HostThreadContext thread_context{};

  thread_context.rip = static_cast<uint64_t>(mcontext.mc_rip);
  thread_context.eflags = static_cast<uint32_t>(mcontext.mc_rflags);
  thread_context.rax = static_cast<uint64_t>(mcontext.mc_rax);
  thread_context.rbx = static_cast<uint64_t>(mcontext.mc_rbx);
  thread_context.rcx = static_cast<uint64_t>(mcontext.mc_rcx);
  thread_context.rdx = static_cast<uint64_t>(mcontext.mc_rdx);
  thread_context.rsp = static_cast<uint64_t>(mcontext.mc_rsp);
  thread_context.rbp = static_cast<uint64_t>(mcontext.mc_rbp);
  thread_context.rsi = static_cast<uint64_t>(mcontext.mc_rsi);
  thread_context.rdi = static_cast<uint64_t>(mcontext.mc_rdi);
  thread_context.r8 = static_cast<uint64_t>(mcontext.mc_r8);
  thread_context.r9 = static_cast<uint64_t>(mcontext.mc_r9);
  thread_context.r10 = static_cast<uint64_t>(mcontext.mc_r10);
  thread_context.r11 = static_cast<uint64_t>(mcontext.mc_r11);
  thread_context.r12 = static_cast<uint64_t>(mcontext.mc_r12);
  thread_context.r13 = static_cast<uint64_t>(mcontext.mc_r13);
  thread_context.r14 = static_cast<uint64_t>(mcontext.mc_r14);
  thread_context.r15 = static_cast<uint64_t>(mcontext.mc_r15);

  auto* fpstate = reinterpret_cast<OrbisFxSaveState*>(mcontext.mc_fpstate);
  std::memcpy(thread_context.xmm_registers, fpstate->sv_xmm,
              sizeof(thread_context.xmm_registers));

  Exception ex;
  switch (signal_number) {
    case SIGILL:
      ex.InitializeIllegalInstruction(&thread_context);
      break;
    case SIGSEGV: {
      constexpr uint64_t kX86PageFaultErrorCodeWrite = UINT64_C(1) << 1;
      const auto operation =
          (static_cast<uint64_t>(mcontext.mc_err) & kX86PageFaultErrorCodeWrite)
              ? Exception::AccessViolationOperation::kWrite
              : Exception::AccessViolationOperation::kRead;
      ex.InitializeAccessViolation(&thread_context,
                                   reinterpret_cast<uint64_t>(signal_info->si_addr),
                                   operation);
    } break;
    default:
      return;
  }

  for (size_t i = 0; i < rex::countof(handlers_) && handlers_[i].first; ++i) {
    if (!handlers_[i].first(&ex, handlers_[i].second)) {
      continue;
    }

    mcontext.mc_rip = static_cast<long>(thread_context.rip);
    mcontext.mc_rflags = static_cast<long>(thread_context.eflags);
    mcontext.mc_rax = static_cast<long>(thread_context.rax);
    mcontext.mc_rbx = static_cast<long>(thread_context.rbx);
    mcontext.mc_rcx = static_cast<long>(thread_context.rcx);
    mcontext.mc_rdx = static_cast<long>(thread_context.rdx);
    mcontext.mc_rsp = static_cast<long>(thread_context.rsp);
    mcontext.mc_rbp = static_cast<long>(thread_context.rbp);
    mcontext.mc_rsi = static_cast<long>(thread_context.rsi);
    mcontext.mc_rdi = static_cast<long>(thread_context.rdi);
    mcontext.mc_r8 = static_cast<long>(thread_context.r8);
    mcontext.mc_r9 = static_cast<long>(thread_context.r9);
    mcontext.mc_r10 = static_cast<long>(thread_context.r10);
    mcontext.mc_r11 = static_cast<long>(thread_context.r11);
    mcontext.mc_r12 = static_cast<long>(thread_context.r12);
    mcontext.mc_r13 = static_cast<long>(thread_context.r13);
    mcontext.mc_r14 = static_cast<long>(thread_context.r14);
    mcontext.mc_r15 = static_cast<long>(thread_context.r15);
    std::memcpy(fpstate->sv_xmm, thread_context.xmm_registers,
                sizeof(thread_context.xmm_registers));
    return;
  }
}
}  // namespace

void ExceptionHandler::Install(Handler fn, void* data) {
  if (!signal_handlers_installed_) {
    struct sigaction signal_handler{};
    signal_handler.sa_sigaction = ExceptionHandlerCallback;
    signal_handler.sa_flags = SA_SIGINFO;
    sigemptyset(&signal_handler.sa_mask);

    if (sigaction(SIGILL, &signal_handler, &original_sigill_handler_) != 0) {
      assert_always("Failed to install new SIGILL handler");
    }
    if (sigaction(SIGSEGV, &signal_handler, &original_sigsegv_handler_) != 0) {
      assert_always("Failed to install new SIGSEGV handler");
    }
    signal_handlers_installed_ = true;
  }

  for (size_t i = 0; i < rex::countof(handlers_); ++i) {
    if (!handlers_[i].first) {
      handlers_[i] = {fn, data};
      return;
    }
  }
  assert_always("Too many exception handlers installed");
}

void ExceptionHandler::Uninstall(Handler fn, void* data) {
  for (size_t i = 0; i < rex::countof(handlers_); ++i) {
    if (handlers_[i].first == fn && handlers_[i].second == data) {
      for (; i < rex::countof(handlers_) - 1; ++i) {
        handlers_[i] = handlers_[i + 1];
      }
      handlers_[rex::countof(handlers_) - 1] = {nullptr, nullptr};
      break;
    }
  }

  bool has_any = false;
  for (const auto& handler : handlers_) {
    if (handler.first) {
      has_any = true;
      break;
    }
  }
  if (!has_any && signal_handlers_installed_) {
    if (sigaction(SIGILL, &original_sigill_handler_, nullptr) != 0) {
      assert_always("Failed to restore original SIGILL handler");
    }
    if (sigaction(SIGSEGV, &original_sigsegv_handler_, nullptr) != 0) {
      assert_always("Failed to restore original SIGSEGV handler");
    }
    signal_handlers_installed_ = false;
  }
}

}  // namespace rex::arch

#endif  // REX_PLATFORM_ORBIS
