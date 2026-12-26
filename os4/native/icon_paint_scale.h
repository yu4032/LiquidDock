#ifndef LD_ICON_PAINT_SCALE_H
#define LD_ICON_PAINT_SCALE_H

#include <math.h>

/* The exact native wrapper paints around its center without participating in
 * layout. Keep the stock target for a non-square/invalid box, including a
 * negative per-edge offset that would collapse the drawing. */
static inline double ld_icon_paint_scale(double width, double height,
                                         double offset, double base_scale)
{
    if (!isfinite(width) || !isfinite(height) || !isfinite(offset) ||
        !isfinite(base_scale) || width <= 0.0 || height <= 0.0 ||
        base_scale <= 0.0 || width < 5.0 || height < 5.0 ||
        width > 256.0 || height > 256.0 || fabs(width-height) > 0.01 ||
        offset == 0.0 || offset < -40.0 || offset > 40.0)
        return base_scale;
    const double edge = fmin(width, height);
    const double target = edge + 2.0 * offset;
    const double scale = base_scale * target / edge;
    return target >= 5.0 && target <= 256.0 && isfinite(scale) && scale > 0.0 ? scale : base_scale;
}
#endif
