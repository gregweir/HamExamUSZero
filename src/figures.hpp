#pragma once

#include "lvgl.h"

#include <string_view>

namespace heuz {

const lv_image_dsc_t* figure_for(std::string_view question_id);

} // namespace heuz
