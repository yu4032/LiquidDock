/* These tests call the C observers directly, not the AArch64 trampolines. */
#include <stdint.h>
#define LD_DART_OBSERVER_H
#define LD_DART_OBSERVER(...)
struct ld_dart_context { uint64_t x[31]; };
/* Optional on restricted hosts: only the process_vm_readv primitive is
 * simulated, and only within the explicitly registered synthetic heap. */
#ifdef LD_LAYOUT_FIXTURE_READ
#include <sys/uio.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <string.h>
static uintptr_t ld_fixture_base;
static size_t ld_fixture_bytes;
static inline ssize_t ld_fixture_read(long nr, pid_t pid, const struct iovec *local, int nl,
                                      const struct iovec *remote, int nrmt, int flags)
{
    uintptr_t p=(uintptr_t)remote->iov_base;
    if(nr!=SYS_process_vm_readv || pid!=getpid() || nl!=1 || nrmt!=1 || flags ||
       local->iov_len!=remote->iov_len || p<ld_fixture_base || local->iov_len>ld_fixture_bytes ||
       p-ld_fixture_base>ld_fixture_bytes-local->iov_len) return -1;
    memcpy(local->iov_base,remote->iov_base,local->iov_len);
    return (ssize_t)local->iov_len;
}
#define syscall ld_fixture_read
#define LD_REGISTER_FIXTURE(p,n) (ld_fixture_base=(uintptr_t)(p),ld_fixture_bytes=(n))
#else
#define LD_REGISTER_FIXTURE(p,n) ((void)0)
#endif
#include "../native/dart_heap.h"
#ifdef LD_LAYOUT_FIXTURE_READ
#undef syscall
#endif
/* Use the same VM types and default offsets as native_entry.c. */
#include "../native/dart_field_offsets.h"

static inline void ld_layout_host_unused_apis(void)
{
    (void)ld_dart_offsets_decode;
    (void)ld_cross_check_strict;
    (void)ld_resolve_lib;
    (void)ld_launcher_apk_substr;
}
