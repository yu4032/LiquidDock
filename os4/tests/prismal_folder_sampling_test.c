#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void ld_blog(const char *fmt, ...) { (void)fmt; }
#include "grid_conf.h"
#include "hook_page_pin.h"
static struct ld_grid_conf g_home_options;
static unsigned g_ld_conf_inotify_active, g_ld_conf_inotify_gen, g_dock_size_dirty;
static int g_icon_glass_radius_installed;
#include "glass_superellipse.h"
#include "prismal_glass.h"

static int elide_square(float size) {
    /* Opaque normal SourceOver paint and valid optional rect, using exactly
     * the fields the production SaveLayer predicate recognizes. */
    _Alignas(8) uint8_t paint[0x90] = {0};
    _Alignas(8) uint8_t bounds[0x20] = {0};
    float alpha = 1.f, rect[4] = {0.f, 0.f, size, size};
    memcpy(paint + 0x0c, &alpha, sizeof alpha);
    paint[0x3c] = 3;
    memcpy(bounds, rect, sizeof rect);
    bounds[16] = 1;
    return ld_should_elide_icon_savelayer(paint, bounds, NULL, 2, 0);
}

int main(void) {
    (void)ld_glass_superellipse_install;
    (void)ld_soft_glass_corner_install;
    (void)ld_soft_glass_se_install;
    (void)ld_prismal_inotify_reload_cb;
    g_prismal_glass_active = 1;
    ld_gse_record_large_folder_dim(2, 2, 0, 183.f);
    ld_gse_record_large_folder_dim(2, 2, 1, 183.f);
    /* A 183dp folder has the same raw-number range as an icon in pixels.
     * Preserve its isolation and that of its edit/drag scale variants. */
    assert(!elide_square(183.f));
    assert(!elide_square(167.f));
    assert(!elide_square(200.f));
    assert(elide_square(70.f)); /* unambiguous logical icon */
    assert(elide_square(125.f)); /* no match to this recorded folder */
    assert(!elide_square(300.f));
    ld_gse_record_large_folder_dim(2, 2, 0, 70.f);
    ld_gse_record_large_folder_dim(2, 2, 1, 70.f);
    assert(!elide_square(70.f * ld_prismal_get_density())); /* compact folder in pixel bounds */
    puts("PASS prismal_folder_sampling_test");
}
