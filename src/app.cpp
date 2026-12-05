#include "app.hpp"
#include "figures.hpp"

#include <algorithm>
#include <iterator>
#include <stdexcept>

extern "C" {
extern const unsigned char exam_font[];
extern const std::uint32_t exam_font_size;
}

namespace heuz {
namespace {

constexpr int width = 320;
constexpr int height = 170;
constexpr int scroll_step = 29;
constexpr int content_width = 296;
constexpr std::uint32_t base = 0x111923;
constexpr std::uint32_t surface = 0x1b2836;
constexpr std::uint32_t focus = 0x224347;
constexpr std::uint32_t accent = 0x89e5ce;
constexpr std::uint32_t ink = 0xf2f5fa;
constexpr std::uint32_t dim = 0xbfcbd9;
constexpr std::uint32_t warning = 0xffb6a8;

std::string score(const std::optional<Result>& result) {
    return result ? std::to_string(result->percentage()) + "%" : "—";
}

std::string short_description(const Question& question) {
    return question.id + "  " + question.text;
}

int answered(const std::vector<Card>& cards) {
    return static_cast<int>(std::count_if(cards.begin(), cards.end(), [](const Card& card) {
        return card.selected >= 0;
    }));
}

} // namespace

App::App(const std::filesystem::path& directory, unsigned seed)
    : storage_(directory), random_(seed), exam_(storage_.settings().preferred_exam), warning_(storage_.warning()) {
    small_ = lv_tiny_ttf_create_data(exam_font, exam_font_size, 12);
    normal_ = lv_tiny_ttf_create_data(exam_font, exam_font_size, 14);
    large_ = lv_tiny_ttf_create_data(exam_font, exam_font_size, 18);
    root_ = lv_screen_active();
    show(Page::main, static_cast<std::size_t>(exam_));
}

App::~App() {
    lv_obj_clean(root_);
    for (auto* font : {small_, normal_, large_}) if (font) lv_tiny_ttf_destroy(font);
}

void App::show(Page page, std::size_t pick) {
    page_ = page;
    pick_ = pick;
    render();
}

void App::open_exam(Exam exam) {
    const auto settings = storage_.settings();
    auto next_bank = load_bank(exam);
    if (exam != settings.preferred_exam) {
        try {
            storage_.set_preferred_exam(exam);
        } catch (const std::exception&) {
            warning_ = "Could not save exam preference";
        }
    }
    exam_ = exam;
    bank_ = std::move(next_bank);
    show(Page::exam_menu);
}

void App::rebuild_saved() {
    saved_.clear();
    const auto& ids = storage_.bookmarks(exam_);
    for (std::size_t i = 0; i < bank_.questions.size(); ++i) {
        if (ids.count(bank_.questions[i].id)) saved_.push_back(i);
    }
}

void App::open_study(Page source) {
    study_source_ = source;
    if (source == Page::saved) {
        cards_ = make_cards(saved_, random_);
    } else {
        auto section = std::next(bank_.sections.begin(), static_cast<long>(section_));
        cards_ = make_cards(section->second, random_);
    }
    cursor_ = pick_;
    show(Page::study);
}

void App::submit() {
    result_ = grade(bank_, exam_, cards_);
    try {
        storage_.save_result(exam_, *result_);
    } catch (const std::exception&) {
        warning_ = "Could not save result";
    }
    cards_.clear();
    show(Page::results);
}

void App::back() {
    switch (page_) {
        case Page::main:
            running_ = false;
            break;
        case Page::about:
        case Page::exam_menu:
            show(Page::main, static_cast<std::size_t>(exam_));
            break;
        case Page::sections: show(Page::exam_menu); break;
        case Page::questions: show(Page::sections, section_); break;
        case Page::saved: show(Page::exam_menu, 2); break;
        case Page::study: {
            const auto index = cards_[cursor_].index;
            if (study_source_ == Page::saved) {
                rebuild_saved();
                auto found = std::lower_bound(saved_.begin(), saved_.end(), index);
                show(Page::saved, std::distance(saved_.begin(), found));
            } else {
                show(Page::questions, cursor_);
            }
            break;
        }
        case Page::exam: show(Page::exam_exit); break;
        case Page::exam_exit: show(Page::exam); break;
        case Page::review: show(Page::exam_exit, 1); break;
        case Page::submit: show(Page::exam_exit, 2); break;
        case Page::results: show(Page::exam_menu, 3); break;
        case Page::figure:
            page_ = before_figure_page_;
            render(before_figure_scroll_);
            break;
    }
}

void App::activate() {
    switch (page_) {
        case Page::main:
            if (pick_ < exams.size()) open_exam(exams[pick_]);
            else show(Page::about);
            break;
        case Page::exam_menu:
            if (pick_ == 0) show(Page::sections);
            else if (pick_ == 1) {
                cards_ = make_exam(bank_, exam_, random_);
                cursor_ = 0;
                show(Page::exam);
            } else if (pick_ == 2) {
                rebuild_saved();
                show(Page::saved);
            } else if (storage_.result(exam_)) {
                result_ = storage_.result(exam_);
                show(Page::results);
            }
            break;
        case Page::sections:
            section_ = pick_;
            show(Page::questions);
            break;
        case Page::questions:
        case Page::saved:
            if (!list_rows().empty()) open_study(page_);
            break;
        case Page::exam_exit:
            if (pick_ == 0) show(Page::exam);
            else if (pick_ == 1) show(Page::review);
            else if (pick_ == 2) show(Page::submit);
            else {
                cards_.clear();
                show(Page::exam_menu, 1);
            }
            break;
        case Page::review: {
            std::size_t row = 0;
            for (std::size_t i = 0; i < cards_.size(); ++i) {
                if (cards_[i].selected < 0) continue;
                if (row++ == pick_) {
                    cursor_ = i;
                    show(Page::exam);
                    break;
                }
            }
            break;
        }
        case Page::submit:
            if (pick_ == 0) show(Page::exam);
            else submit();
            break;
        default:
            break;
    }
}

void App::key(Key input) {
    if (!running_ || input == Key::none) return;
    if (input == Key::quit) {
        running_ = false;
        return;
    }
    const int scroll = lv_obj_get_scroll_y(body_);
    if (input == Key::help || (showing_help_ && input == Key::back)) {
        if (!showing_help_) before_help_ = scroll;
        showing_help_ = !showing_help_;
        render(showing_help_ ? 0 : before_help_);
        return;
    }
    const bool up = input == Key::up || input == Key::figure;
    const bool direction = up || input == Key::down;
    const int step = up ? -1 : 1;
    if (showing_help_) {
        if (direction) lv_obj_scroll_by_bounded(body_, 0, -step * scroll_step, LV_ANIM_OFF);
        return;
    }

    warning_.clear();
    try {
        if (input == Key::back) {
            back();
        } else if (page_ == Page::study || page_ == Page::exam) {
            auto& card = cards_[cursor_];
            const bool study = page_ == Page::study;
            const bool save = study && (input == Key::bookmark || (input == Key::letter_b && card.selected >= 0));
            if (input == Key::figure && figure_for(bank_.questions[card.index].id)) {
                before_figure_page_ = page_;
                before_figure_scroll_ = scroll;
                show(Page::figure);
            } else if (save) {
                storage_.toggle_bookmark(exam_, bank_.questions[card.index].id);
                render(scroll);
            } else if (direction) {
                lv_obj_scroll_by_bounded(body_, 0, -step * scroll_step, LV_ANIM_OFF);
            } else if (input == Key::letter_b || (input >= Key::one && input <= Key::four)) {
                if (study && card.selected >= 0) return;
                card.selected = input == Key::letter_b ? 1 : static_cast<int>(input) - static_cast<int>(Key::one);
                render(scroll);
            } else if (input == Key::next) {
                if (cursor_ + 1 < cards_.size()) {
                    ++cursor_;
                    render();
                } else if (page_ == Page::exam) {
                    show(Page::exam_exit, 2);
                } else {
                    back();
                }
            } else if (input == Key::previous && page_ == Page::exam && cursor_ > 0) {
                --cursor_;
                render();
            }
        } else if (direction) {
            const auto size = list_rows().size();
            if (size > 0) {
                if (up && pick_ > 0) --pick_;
                if (input == Key::down && pick_ + 1 < size) ++pick_;
                render(scroll);
            } else {
                lv_obj_scroll_by_bounded(body_, 0, -step * scroll_step, LV_ANIM_OFF);
            }
        } else if (input == Key::enter) {
            activate();
        }
    } catch (const std::exception& error) {
        warning_ = (page_ == Page::main) ? "Could not open question bank" : "Could not complete action";
        LV_LOG_ERROR("%s", error.what());
        render(scroll);
    }
}

std::vector<std::string> App::list_rows() const {
    std::vector<std::string> rows;
    switch (page_) {
        case Page::main:
            for (const auto exam : exams) {
                rows.push_back(std::string(title(exam)) + "   " + std::to_string(bank_size(exam)) +
                               " questions   Last: " + score(storage_.result(exam)));
            }
            rows.push_back("About");
            break;
        case Page::exam_menu:
            rows = {"Study by section", "Simulate exam   " + std::to_string(exam_length(exam_)) + " questions",
                    "Bookmarks   " + std::to_string(storage_.bookmarks(exam_).size()),
                    "Last result   " + score(storage_.result(exam_))};
            break;
        case Page::sections:
            for (const auto& [section, indices] : bank_.sections) {
                rows.push_back(section + "    " + std::to_string(indices.size()) + " questions");
            }
            break;
        case Page::questions:
            for (const auto i : std::next(bank_.sections.begin(), static_cast<long>(section_))->second) {
                const auto& question = bank_.questions[i];
                const auto marked = storage_.bookmarks(exam_).count(question.id);
                rows.push_back((marked ? "✓ " : "") + short_description(question));
            }
            break;
        case Page::saved:
            for (const auto i : saved_) rows.push_back(short_description(bank_.questions[i]));
            break;
        case Page::exam_exit:
            rows = {"Resume exam", "Review answered   " + std::to_string(answered(cards_)),
                    "Submit and grade", "Quit without saving"};
            break;
        case Page::review:
            for (std::size_t i = 0; i < cards_.size(); ++i) {
                const auto& card = cards_[i];
                if (card.selected < 0) continue;
                const std::string number = (i < 9 ? "0" : "") + std::to_string(i + 1);
                rows.push_back(number + ".  " + char('A' + card.selected) + "  " +
                               bank_.questions[card.index].text);
            }
            break;
        case Page::submit:
            rows = {"Return to exam", "Submit   " + std::to_string(cards_.size() - answered(cards_)) + " unanswered"};
            break;
        default:
            break;
    }
    return rows;
}

std::string App::heading() const {
    switch (page_) {
        case Page::main: return "HamExamUSZero";
        case Page::about: return "About HamExamUSZero";
        case Page::exam_menu: return std::string(title(exam_)) + " exam";
        case Page::sections: return std::string(title(exam_)) + " sections";
        case Page::questions: return std::next(bank_.sections.begin(), static_cast<long>(section_))->first + " questions";
        case Page::saved: return "Saved questions";
        case Page::study: return "Study  ·  " + bank_.questions[cards_[cursor_].index].id;
        case Page::exam: return std::string(title(exam_)) + " simulation";
        case Page::exam_exit: return "Exam paused";
        case Page::review: return "Review answered";
        case Page::submit: return "Submit exam?";
        case Page::results: return std::string(title(exam_)) + " result";
        case Page::figure: return "Figure";
    }
    return {};
}

std::pair<std::string_view, std::string_view> App::bindings() const {
    switch (page_) {
        case Page::main: return {"Main menu", "F/X or ↑/↓  Move\nEnter  Open row\nEsc  Exit app"};
        case Page::about: return {"About", "F/X or ↑/↓  Scroll\nEsc  Main menu"};
        case Page::exam_menu: return {"Exam menu", "F/X or ↑/↓  Move\nEnter  Open row\nEsc  Main menu"};
        case Page::sections: return {"Section list", "F/X or ↑/↓  Move\nEnter  Open section\nEsc  Exam menu"};
        case Page::questions: case Page::saved:
            return {"Question list", "F/X or ↑/↓  Move\nEnter  Open question\nEsc  Back"};
        case Page::study:
            return {"Study", "A–D/1–4  Choose an option\n↑/↓ or X  Scroll\nF  Zoom figure, or scroll up\nN  Next question\nM  Toggle bookmark\nB  Bookmark after answering\nEsc  Question list"};
        case Page::exam:
            return {"Exam simulation", "A–D/1–4  Choose or change\nN/P  Next/previous\n↑/↓ or X  Scroll\nF  Zoom figure, or scroll up\nEsc  Open exam menu"};
        case Page::exam_exit: case Page::review: case Page::submit:
            return {"Exam menu and review", "F/X or ↑/↓  Move\nEnter  Open or confirm row\nEsc  Back"};
        case Page::results: return {"Results", "F/X or ↑/↓  Scroll\nEsc  Exam menu"};
        case Page::figure: return {"Figure", "F/X or ↑/↓  Scroll\nEsc  Return to question"};
    }
    return {};
}

lv_obj_t* App::panel(lv_obj_t* parent, int x, int y, int w, int h, std::uint32_t colour) {
    auto* object = lv_obj_create(parent);
    lv_obj_remove_style_all(object);
    lv_obj_set_pos(object, x, y);
    lv_obj_set_size(object, w, h);
    lv_obj_set_style_bg_color(object, lv_color_hex(colour), 0);
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
    lv_obj_clear_flag(object, LV_OBJ_FLAG_SCROLLABLE);
    return object;
}

lv_obj_t* App::label(lv_obj_t* parent, std::string_view value, int x, int y, int w,
                     const lv_font_t* font, std::uint32_t colour) {
    auto* object = lv_label_create(parent);
    lv_obj_set_pos(object, x, y);
    lv_obj_set_width(object, w);
    lv_obj_set_style_text_font(object, font ? font : LV_FONT_DEFAULT, 0);
    lv_obj_set_style_text_color(object, lv_color_hex(colour), 0);
    lv_obj_set_style_text_line_space(object, 1, 0);
    lv_label_set_text(object, std::string(value).c_str());
    return object;
}

void App::render_list(const std::vector<std::string>& rows) {
    const bool sections = page_ == Page::sections;
    const bool compact = page_ == Page::questions || page_ == Page::saved || page_ == Page::review;
    const int stride = sections ? 14 : compact ? 21 : 26;
    const int row_height = stride - 2;
    const std::size_t visible = sections ? 8 : compact ? 5 : 4;
    pick_ = std::min(pick_, rows.size() - 1);
    const auto start = std::min((pick_ / visible) * visible, rows.size() > visible ? rows.size() - visible : 0);
    for (std::size_t i = start; i < std::min(rows.size(), start + visible); ++i) {
        const bool selected = i == pick_;
        const int y = static_cast<int>(i - start) * stride;
        auto* row = panel(body_, 0, y, content_width, row_height, selected ? focus : surface);
        if (selected) panel(row, 0, 0, 3, row_height, accent);
        const int offset = sections ? -1 : compact ? 2 : 3;
        auto* name = label(row, rows[i], 9, offset, content_width - 16, sections || compact ? small_ : normal_,
                           selected ? accent : ink);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        lv_obj_set_height(name, row_height - offset);
    }
}

int App::add_figure(const lv_image_dsc_t* source, int y, int area_width, int max_height) {
    lv_image_header_t header{};
    if (lv_image_decoder_get_info(source, &header) != LV_RESULT_OK || header.w == 0 || header.h == 0) {
        label(body_, "Figure unavailable", 2, y, area_width - 4, small_, warning);
        return 18;
    }
    const int image_height = std::min<int>(header.h, max_height);
    const int image_width = image_height * header.w / header.h;
    auto* image = lv_image_create(body_);
    lv_image_set_src(image, source);
    lv_obj_set_size(image, image_width, image_height);
    lv_image_set_inner_align(image, LV_IMAGE_ALIGN_CONTAIN);
    lv_obj_set_pos(image, (area_width - image_width) / 2, y);
    return image_height;
}

void App::render_figure() {
    const auto* source = figure_for(bank_.questions[cards_[cursor_].index].id);
    add_figure(source, 0, width, width);
}

void App::render_card() {
    const auto& card = cards_[cursor_];
    const auto& question = bank_.questions[card.index];
    const bool study = page_ == Page::study;
    const bool graded = study && card.selected >= 0;
    std::string meta = std::to_string(cursor_ + 1) + " / " + std::to_string(cards_.size());
    if (!study) {
        meta += "  ·  " + std::to_string(answered(cards_)) + " answered";
        if (card.selected >= 0) meta += "  ·  Selected " + std::string(1, char('A' + card.selected));
    } else if (storage_.bookmarks(exam_).count(question.id)) {
        meta += "  ·  Bookmarked";
    }
    const auto* source = figure_for(question.id);
    if (source) meta += "  ·  F Zoom";
    label(body_, meta, 2, 0, content_width - 8, small_, accent);

    int y = 18;
    auto* prompt = label(body_, question.text, 2, y, content_width - 10, normal_, ink);
    lv_obj_update_layout(prompt);
    y += lv_obj_get_height(prompt) + 9;
    if (source) {
        const int thumbnail_height = std::clamp(110 - y, 56, 80);
        y += add_figure(source, y, content_width, thumbnail_height) + 8;
    }
    for (int slot = 0; slot < 4; ++slot) {
        const bool selected = card.selected == slot;
        const bool correct = graded && card.correct(bank_) == slot;
        const auto colour = correct ? accent : selected && graded ? warning : ink;
        auto* row = panel(body_, 0, y, content_width, 22, selected || correct ? focus : surface);
        if (selected || correct) panel(row, 0, 0, 3, 1, colour);
        std::string prefix = std::string(1, static_cast<char>('A' + slot)) + ".";
        if (correct) prefix += " ✓";
        else if (selected) prefix += " ›";
        label(row, prefix, 7, 4, 28, small_, colour);
        auto* option = label(row, question.options[card.order[slot]], 32, 3, content_width - 40, normal_, colour);
        lv_obj_update_layout(option);
        const int row_height = lv_obj_get_height(option) + 7;
        lv_obj_set_height(row, row_height);
        if (selected || correct) lv_obj_set_height(lv_obj_get_child(row, 0), row_height);
        y += row_height + 3;
    }
}

void App::render_result() {
    const auto& result = *result_;
    const auto status_colour = result.passed() ? accent : warning;
    const char* verdict = result.passed() ? "Pass" : "Fail";
    label(body_, std::to_string(result.percentage()) + "%  ·  " + verdict, 2, 0, content_width - 8,
          large_, status_colour);
    label(body_, std::to_string(result.correct) + " / " + std::to_string(result.total) + " correct   ·   " +
                 std::to_string(result.unanswered) + " unanswered", 2, 24, content_width - 8, small_, dim);

    auto table = [this](int y, std::string_view section, std::string_view right, std::string_view total,
                        bool header) {
        auto* row = panel(body_, 0, y, content_width, 15, header ? focus : surface);
        const auto colour = header ? accent : ink;
        label(row, section, 8, 0, 100, small_, colour);
        label(row, right, 135, 0, 62, small_, colour);
        label(row, total, 230, 0, 60, small_, colour);
    };
    table(43, "Section", "Correct", "Total", true);
    int y = 60;
    for (const auto& [section, row] : result.sections) {
        table(y, section, std::to_string(row.correct), std::to_string(row.total), false);
        y += 17;
    }
}

void App::render_help() {
    label(root_, "Provided by tartanleaf.com", 147, 9, width - 151, small_, dim);
    const auto [context, keys] = bindings();
    label(body_, context, 2, 0, content_width - 8, normal_, accent);
    auto* list = label(body_, keys, 2, 20, content_width - 8, normal_, ink);
    lv_obj_update_layout(list);
    label(body_, "H / Esc  Close help", 2, 23 + lv_obj_get_height(list), content_width - 8, small_, dim);
}

void App::render(int scroll_position) {
    lv_obj_clean(root_);
    lv_obj_remove_style_all(root_);
    lv_obj_set_style_bg_color(root_, lv_color_hex(base), 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
    lv_obj_clear_flag(root_, LV_OBJ_FLAG_SCROLLABLE);

    const bool zoomed = page_ == Page::figure && !showing_help_;
    if (zoomed) {
        body_ = panel(root_, 0, 0, width, height, base);
    } else {
        label(root_, showing_help_ ? "Keyboard help" : heading(), 11, 5, width - 23, large_, ink);
        panel(root_, 11, 30, width - 22, 1, focus);
        body_ = panel(root_, 11, 33, width - 16, 113, base);
    }
    lv_obj_add_flag(body_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(body_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(body_, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_bg_color(body_, lv_color_hex(accent), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(body_, LV_OPA_COVER, LV_PART_SCROLLBAR);
    lv_obj_set_style_width(body_, 2, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_bottom(body_, 2, 0);

    if (zoomed) {
        render_figure();
        lv_obj_update_layout(root_);
        lv_obj_scroll_to_y(body_, scroll_position, LV_ANIM_OFF);
        return;
    }

    std::string footer = "F/X Move   Enter Open   Esc Back";
    if (showing_help_) {
        render_help();
        footer = "F/X Scroll   H/Esc Close";
    } else if (page_ == Page::study || page_ == Page::exam) {
        render_card();
        footer = page_ == Page::study ? "A–D/1–4 Answer  N Next  M Save" : "A–D/1–4 Answer  N/P Move  Esc";
        const auto& card = cards_[cursor_];
        if (page_ == Page::study && card.selected >= 0) {
            const int right = card.correct(bank_);
            footer = card.selected == right ? "Correct" : "Incorrect  ·  Correct: " + std::string(1, char('A' + right));
            footer += "  ·  N Next  B Save";
        }
    } else if (page_ == Page::results) {
        render_result();
        footer = "F/X Scroll   Esc Back";
    } else if (page_ == Page::about) {
        label(body_, HEUZ_VERSION "  ·  Greg Weir VA1GW\n\nOffline US amateur radio practice. Public question pools from the NCVEC. Independent practice app.",
              2, 0, content_width - 8, normal_, ink);
        footer = "F/X Scroll   Esc Back";
    } else {
        const auto rows = list_rows();
        if (rows.empty()) {
            label(body_, page_ == Page::saved ? "No bookmarked questions.\nPress M on a study card to save it."
                                             : "No answers yet. Press Esc to return.",
                  2, 1, content_width - 8, normal_, dim);
        } else {
            render_list(rows);
        }
        if (page_ == Page::main) footer = "F/X Move   Enter Open   Esc Exit";
        if (page_ == Page::submit) {
            label(body_, "Blank answers count as incorrect.", 2, 58, content_width - 8, small_, dim);
        }
    }
    panel(root_, 0, 148, width, height - 148, surface);
    label(root_, warning_.empty() ? footer : warning_, 11, 151, 258, small_, warning_.empty() ? dim : warning);
    if (!showing_help_) label(root_, "H Help", 269, 151, 48, small_, accent);
    lv_obj_update_layout(root_);
    lv_obj_scroll_to_y(body_, scroll_position, LV_ANIM_OFF);
}

} // namespace heuz
