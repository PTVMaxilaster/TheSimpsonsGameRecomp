/* Orbis kernel uses FreeBSD signal numbering; OpenOrbis musl headers expose Linux values. */
#include_next <bits/signal.h>
#undef SIGBUS
#undef SIGUSR1
#undef SIGUSR2
#undef SIGSYS
#define SIGBUS 10
#define SIGUSR1 30
#define SIGUSR2 31
#define SIGSYS 12
#define SIGRTMIN 65
#define SIGRTMAX 126
