// PS4 (Orbis) compatibility shim.
// libc++ only probes RNDGETENTCNT when this Linux-specific header defines it.
// Orbis exposes /dev/urandom but does not provide Linux's asm/types.h or
// linux/random.h ABI. Leave RNDGETENTCNT undefined; random_device::entropy()
// will conservatively report zero while random_device reads from /dev/urandom.
#pragma once
