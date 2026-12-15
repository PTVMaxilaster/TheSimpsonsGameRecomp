#ifndef _PS4_FIXINC_SIGNAL_H
#define _PS4_FIXINC_SIGNAL_H
#include_next <signal.h>
#undef SIGRTMIN
#undef SIGRTMAX
#define SIGRTMIN 65
#define SIGRTMAX 126
#endif
