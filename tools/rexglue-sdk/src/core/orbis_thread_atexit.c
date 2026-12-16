/* OpenOrbis does not export __cxa_thread_atexit_impl from its libc.
 *
 * libc++abi forwards non-trivial thread_local destructors to that function.
 * Implement the hook with pthread-key destructors so destructors run on the
 * registering thread, in reverse registration order, instead of silently
 * leaking per-thread objects.
 *
 * The DSO handle is intentionally unused: this runtime is not dlclose()d.
 * As with pthread-key destructors generally, the initial thread's callbacks
 * are not run at process exit; worker-thread teardown is handled correctly.
 *
 * Adapted from orbis-ports/orbis-compat/src/orbis_thread_atexit.c.
 * SPDX-License-Identifier: MIT
 */
#include <pthread.h>
#include <stdlib.h>

struct orbis_thread_dtor {
    void (*func)(void *);
    void *obj;
    struct orbis_thread_dtor *next;
};

static pthread_key_t orbis_thread_dtor_key;
static pthread_once_t orbis_thread_dtor_once = PTHREAD_ONCE_INIT;

static void orbis_thread_dtor_run(void *head) {
    struct orbis_thread_dtor *d = (struct orbis_thread_dtor *)head;
    while (d) {
        struct orbis_thread_dtor *next = d->next;
        d->func(d->obj);
        free(d);
        d = next;
    }
}

static void orbis_thread_dtor_init(void) {
    (void)pthread_key_create(&orbis_thread_dtor_key, orbis_thread_dtor_run);
}

int __cxa_thread_atexit_impl(void (*func)(void *), void *obj, void *dso_handle) {
    struct orbis_thread_dtor *d;
    (void)dso_handle;

    if (pthread_once(&orbis_thread_dtor_once, orbis_thread_dtor_init) != 0)
        return -1;

    d = (struct orbis_thread_dtor *)malloc(sizeof(*d));
    if (!d)
        return -1;

    d->func = func;
    d->obj = obj;
    d->next = (struct orbis_thread_dtor *)pthread_getspecific(orbis_thread_dtor_key);

    if (pthread_setspecific(orbis_thread_dtor_key, d) != 0) {
        free(d);
        return -1;
    }

    return 0;
}
