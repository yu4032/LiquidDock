#ifndef LD_OS4_GLASS_TRACE_H
#define LD_OS4_GLASS_TRACE_H
#include "dart_observer.h"

/* Three Dart AOT pipeline observers; strict safety mode checks their exact
 * function bodies. They preserve registers, allocate nothing and do not mutate
 * material or config. */
static volatile unsigned g_os4_pipeline_counts[3] __attribute__((used));
static unsigned g_os4_pipeline_mask;
static void *g_os4_trace_light_original __attribute__((used));
static void *g_os4_trace_dark_original __attribute__((used));
static void *g_os4_trace_filter_original __attribute__((used));

static inline void ld_glass_scope_on_image_filter_entry(struct ld_dart_context *c);
static inline void ld_glass_scope_set_pending(int scope);

__attribute__((used)) static void ld_observe_glass_light(struct ld_dart_context *c) {
    (void)c;
    __atomic_add_fetch(&g_os4_pipeline_counts[0],1u,__ATOMIC_RELAXED);
    ld_glass_scope_set_pending(LD_GLASS_SCOPE_DOCK);
}
__attribute__((used)) static void ld_observe_glass_dark(struct ld_dart_context *c) {
    (void)c;
    __atomic_add_fetch(&g_os4_pipeline_counts[1],1u,__ATOMIC_RELAXED);
    ld_glass_scope_set_pending(LD_GLASS_SCOPE_DOCK);
}
__attribute__((used)) static void ld_observe_glass_filter(struct ld_dart_context *c) {
    __atomic_add_fetch(&g_os4_pipeline_counts[2],1u,__ATOMIC_RELAXED);
    ld_glass_scope_on_image_filter_entry(c);
}
LD_DART_OBSERVER(repl_os4_trace_light,ld_observe_glass_light,g_os4_trace_light_original)
LD_DART_OBSERVER(repl_os4_trace_dark,ld_observe_glass_dark,g_os4_trace_dark_original)
LD_DART_OBSERVER(repl_os4_trace_filter,ld_observe_glass_filter,g_os4_trace_filter_original)
#endif
