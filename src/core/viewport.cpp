#include "core/viewport.hpp"

#include "core/screen.hpp"

#include <algorithm>

namespace gd {

Viewport compute_viewport(int output_width, int output_height, PixelAspect aspect) {
    // Displayed width of the screen at scale 1, as the exact fraction width_num / width_den.
    const int width_num = aspect == PixelAspect::Ntsc ? kScreenWidth * 8 : kScreenWidth;
    const int width_den = aspect == PixelAspect::Ntsc ? 7 : 1;

    const int scale = std::min(output_width * width_den / width_num, output_height / kScreenHeight);

    Viewport view;
    if (scale >= 1) {
        view.width = (width_num * scale + width_den / 2) / width_den;
        view.height = kScreenHeight * scale;
    } else {
        const double fit = std::min(static_cast<double>(output_width) * width_den / width_num,
                                    static_cast<double>(output_height) / kScreenHeight);
        view.width = static_cast<int>(fit * width_num / width_den);
        view.height = static_cast<int>(fit * kScreenHeight);
    }
    view.x = (output_width - view.width) / 2;
    view.y = (output_height - view.height) / 2;
    return view;
}

} // namespace gd
