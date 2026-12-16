// Minimal ps4-kit hooks required by the statically linked PS4 RADV build.
 // Keep this separate from the full ps4-kit runtime: this port currently uses
 // ReXGlue/OpenOrbis for its process runtime, not ps4kit_runtime.
extern "C" {
void* ps4kit_scePthreadSelf(void) __asm__("scePthreadSelf");
int ps4kit_scePthreadSetprio(void* thread, int priority) __asm__("scePthreadSetprio");

// The WSI accepts an optional boot-trace callback. Until the game's diagnostics
// runtime is integrated, provide a real no-op definition (not an unresolved weak
// import; create-fself rejects unresolved imports).
void ps4_boot_trace(const char*) {}

// Mesa's PS4 winsys calls this on its GPU submission worker. Match ps4-kit:
// raise that worker above the default priority (700) without outranking audio (400).
void ps4_boost_thread(void) {
    void* thread = ps4kit_scePthreadSelf();
    if (thread)
        (void)ps4kit_scePthreadSetprio(thread, 650);
}
}
