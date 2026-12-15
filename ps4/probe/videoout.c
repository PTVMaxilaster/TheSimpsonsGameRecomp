// Compile/link smoke test for the OpenOrbis VideoOut ABI.
// This is not a display driver and is not intended to be run as a game.
#include <stddef.h>
#include <orbis/VideoOut.h>
#include <orbis/_types/video.h>

int main(void) {
    int32_t handle = sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN, 0, 0, NULL);
    if (handle >= 0) {
        OrbisVideoOutResolutionStatus status = {0};
        (void)sceVideoOutGetResolutionStatus(handle, &status);
        (void)sceVideoOutClose(handle);
    }
    return 0;
}
