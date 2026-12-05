#include "figures.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>

extern "C" {
#define FIGURE(symbol) \
    extern const unsigned char symbol[]; \
    extern const std::uint32_t symbol##_size;
#define FIGURE_QUESTION(id, symbol)
#include "figures.inc"
#undef FIGURE_QUESTION
#undef FIGURE
}

namespace heuz {
namespace {

lv_image_dsc_t png(const unsigned char* data, std::uint32_t size) {
    lv_image_dsc_t image{};
    image.header.magic = LV_IMAGE_HEADER_MAGIC;
    image.header.cf = LV_COLOR_FORMAT_RAW;
    image.data = data;
    image.data_size = size;
    return image;
}

#define FIGURE(symbol) const auto symbol##_descriptor = png(symbol, symbol##_size);
#define FIGURE_QUESTION(id, symbol)
#include "figures.inc"
#undef FIGURE_QUESTION
#undef FIGURE

struct Reference {
    std::string_view id;
    const lv_image_dsc_t* image;
};

const Reference references[] = {
#define FIGURE(symbol)
#define FIGURE_QUESTION(id, symbol) {id, &symbol##_descriptor},
#include "figures.inc"
#undef FIGURE_QUESTION
#undef FIGURE
};

} // namespace

const lv_image_dsc_t* figure_for(std::string_view question_id) {
    const auto found = std::lower_bound(std::begin(references), std::end(references), question_id,
        [](const Reference& reference, std::string_view id) { return reference.id < id; });
    return found != std::end(references) && found->id == question_id ? found->image : nullptr;
}

} // namespace heuz
