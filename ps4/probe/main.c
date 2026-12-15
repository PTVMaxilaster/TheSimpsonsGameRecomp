#include <orbis/libkernel.h>

int main(void)
{
    // Minimal native PS4 entry point. This is only a toolchain/loader probe;
    // it does not link ReXGlue or contain game code.
    sceKernelUsleep(100000);
    for (;;) {
        sceKernelUsleep(1000000);
    }
    return 0;
}
