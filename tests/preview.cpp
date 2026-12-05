#include "app.hpp"
#include "figures.hpp"
#include "src/draw/lv_image_decoder_private.h"
#include "keyboard.hpp"
#include "src/drivers/sdl/lv_sdl_window.h"

#include <SDL.h>
#include <algorithm>
#include <iostream>
#include <set>
#include <stdexcept>
#include <tuple>
#include <unistd.h>

using namespace heuz;
namespace fs = std::filesystem;

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

lv_obj_t* text(std::string_view part, lv_obj_t* object = lv_screen_active()) {
    if (lv_obj_check_type(object, &lv_label_class) &&
        std::string_view(lv_label_get_text(object)).find(part) != std::string_view::npos) return object;
    for (std::uint32_t i = 0; i < lv_obj_get_child_count(object); ++i) {
        if (auto* found = text(part, lv_obj_get_child(object, static_cast<int>(i)))) return found;
    }
    return nullptr;
}

lv_obj_t* figure(lv_obj_t* object = lv_screen_active()) {
    if (lv_obj_check_type(object, &lv_image_class)) return object;
    for (std::uint32_t i = 0; i < lv_obj_get_child_count(object); ++i) {
        if (auto* found = figure(lv_obj_get_child(object, static_cast<int>(i)))) return found;
    }
    return nullptr;
}

void capture(const char* directory, const char* name) {
    if (!directory) return;
    auto* image = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_ARGB8888);
    check(image && image->header.w == 320 && image->header.h == 170, "capture native screen");
    auto* surface = SDL_CreateRGBSurfaceWithFormatFrom(image->data, image->header.w, image->header.h,
                                                      32, image->header.stride, SDL_PIXELFORMAT_ARGB8888);
    check(surface, "create capture surface");
    const auto output = fs::path(directory) / (std::string(name) + ".bmp");
    check(SDL_SaveBMP(surface, output.c_str()) == 0, "save capture");
    SDL_FreeSurface(surface);
    lv_draw_buf_destroy(image);
}

void send_key(Keyboard& keyboard, App& app, SDL_Keycode code) {
    SDL_Event event{};
    event.type = SDL_KEYDOWN;
    event.key.keysym.sym = code;
    SDL_PushEvent(&event);
    keyboard.dispatch(app);
    lv_refr_now(nullptr);
}

void verify_embedded_figures() {
    std::set<const lv_image_dsc_t*> distinct;
    int count = 0;
    for (const auto exam : exams) {
        const auto bank = load_bank(exam);
        for (const auto& question : bank.questions) {
            if (const auto* source = figure_for(question.id)) {
                distinct.insert(source);
                ++count;
            }
        }
    }
    check(count == 45 && distinct.size() == 14, "embedded figure inventory");
    for (const auto* source : distinct) {
        lv_image_decoder_dsc_t decoded{};
        check(lv_image_decoder_open(&decoded, source, nullptr) == LV_RESULT_OK, "embedded PNG decodes");
        check(decoded.header.w <= 300 && decoded.header.h <= 300, "figure dimensions stay within budget");
        lv_image_decoder_close(&decoded);
    }
}

struct TemporaryHome {
    std::string name = (fs::temp_directory_path() / "heuz-preview-XXXXXX").string();
    TemporaryHome() { check(mkdtemp(name.data()), "create preview state directory"); }
    ~TemporaryHome() { fs::remove_all(name); }
};

int main(int argc, char** argv) try {
    TemporaryHome state;
    const auto* images = argc == 2 ? argv[1] : nullptr;
    lv_init();
    lv_tick_set_cb(SDL_GetTicks);
    check(lv_sdl_window_create(320, 170), "open SDL preview");
    verify_embedded_figures();
    {
        Keyboard keyboard;
        App app(state.name, 155);
        const auto press = [&](SDL_Keycode code) { send_key(keyboard, app, code); };
        const auto enter = [&] { press(SDLK_RETURN); };
        const auto back = [&] { press(SDLK_ESCAPE); };
        const auto down = [&] { press(SDLK_x); };

        check(text("409 questions") && text("423 questions") && text("599 questions"), "main shows all bank counts");
        capture(images, "menu");
        press(SDLK_h);
        check(text("Keyboard help") && text("Main menu"), "main keyboard help");
        const auto* credit = text("Provided by tartanleaf.com");
        check(credit && lv_obj_get_height(credit) <= 18, "keyboard help credits the provider on one line");
        back();
        enter();
        enter();
        check(text("T0A") && text("12 questions"), "section counts are visible");
        capture(images, "sections");
        enter();
        enter();
        check(text("T0A01"), "open the first Technician question");
        const auto scroll = [&] { return lv_obj_get_scroll_y(lv_obj_get_parent(text("1 / 12"))); };
        check(scroll() == 0, "start at top of question");
        down();
        check(scroll() == 29, "X scrolls the question by 29 pixels");
        press(SDLK_f);
        check(scroll() == 0, "F scrolls back by 29 pixels");
        press(SDLK_h);
        check(text("A–D/1–4") && text("Bookmark after answering"), "study help shows both answer keys");
        back();
        press(SDLK_b);
        check(text("Correct") || text("Incorrect"), "B answers an ungraded study card");
        check(Storage(state.name).bookmarks(Exam::technician).empty(), "answer is not a bookmark");
        press(SDLK_b);
        check(Storage(state.name).bookmarks(Exam::technician).count("T0A01") == 1, "B bookmarks after grading");
        press(SDLK_n);
        check(text("T0A02"), "N advances the study card");
        back();
        back();
        down();
        enter();
        enter();
        check(!Storage(state.name).bookmarks(Exam::technician).empty(), "bookmark survives changing sections");
        press(SDLK_m);
        check(Storage(state.name).bookmarks(Exam::technician).size() == 2, "second section bookmark persisted");
        back();
        back();
        back();
        press(SDLK_x);
        press(SDLK_x);
        enter();
        check(text("Saved questions"), "open the bookmark list");
        enter();
        check(text("T0A01"), "reopen saved question");
        press(SDLK_m);
        check(Storage(state.name).bookmarks(Exam::technician).size() == 1, "remove a bookmark");
        back();
        back();

        press(SDLK_f);
        enter();
        check(text("1 / 35") && text("0 answered"), "start full Technician exam");
        capture(images, "simulation");
        press(SDLK_2);
        check(text("Selected B"), "numeric key answers an exam card");
        press(SDLK_d);
        check(text("Selected D"), "letter key changes an exam answer");
        check(text("1 answered") && !text("Correct answer"), "exam hides the answer key");
        press(SDLK_n);
        check(text("2 / 35"), "N advances the exam");
        press(SDLK_p);
        check(text("1 / 35") && text("1 answered"), "P returns to the answered question");
        back();
        down();
        enter();
        check(text("Review answered") && text("01."), "review lists answered cards");
        enter();
        check(text("1 / 35"), "review jumps to answered question");
        back();
        down();
        down();
        enter();
        check(text("34 unanswered"), "submit confirmation shows unanswered count");
        down();
        enter();
        check(text("Fail") && text("34 unanswered") && text("Section"), "results count blanks and show sections");
        const auto result = Storage(state.name).result(Exam::technician);
        check(result && result->total == 35 && result->unanswered == 34, "results persisted");
        back();
        back();
        check(text("Last: " + std::to_string(result->percentage()) + "%"), "main shows last result");
        down();
        down();
        enter();
        down();
        enter();
        check(text("1 / 50"), "start full Extra exam");
        back();
        down();
        down();
        down();
        enter();
        check(!Storage(state.name).result(Exam::extra), "quit leaves last result alone");
        back();
        back();
        check(!app.running(), "Escape exits main");
    }
    {
        const App restarted(state.name, 155);
        const Storage saved(state.name);
        check(saved.settings().preferred_exam == Exam::extra &&
              saved.bookmarks(Exam::technician).size() == 1 &&
              saved.result(Exam::technician)->unanswered == 34, "restart preserves progress");
    }
    for (const auto [exam, section, question, id] : {
             std::tuple{Exam::technician, 21, 8, "T6A09"},
             std::tuple{Exam::general, 25, 8, "G7A09"},
             std::tuple{Exam::extra, 22, 9, "E5C10"},
         }) {
        const TemporaryHome study;
        Storage(study.name).set_preferred_exam(exam);
        Keyboard keyboard;
        App app(study.name, 155);
        const auto press = [&](SDL_Keycode code) { send_key(keyboard, app, code); };
        press(SDLK_RETURN);
        press(SDLK_RETURN);
        for (int i = 0; i < section; ++i) press(SDLK_x);
        press(SDLK_RETURN);
        for (int i = 0; i < question; ++i) press(SDLK_x);
        press(SDLK_RETURN);
        check(text(id) && figure(), "each class displays an inline study figure");
        check(lv_obj_get_width(figure()) < 300, "inline figure is reduced to fit");
        if (exam == Exam::technician) capture(images, "question-figure");
        press(SDLK_x);
        const auto card_scroll = lv_obj_get_scroll_y(lv_obj_get_parent(figure()));
        press(SDLK_f);
        check(figure() && !text(id) && lv_obj_get_width(figure()) >= 280, "F opens the native-resolution figure");
        const int zoom_scroll = lv_obj_get_height(figure()) > 170 ? 29 : 0;
        press(SDLK_x);
        check(lv_obj_get_scroll_y(lv_obj_get_parent(figure())) == zoom_scroll, "scroll only if zoom exceeds the viewport");
        press(SDLK_h);
        check(text("Keyboard help") && text("Return to question"), "zoomed figure help");
        press(SDLK_ESCAPE);
        check(figure() && lv_obj_get_scroll_y(lv_obj_get_parent(figure())) == zoom_scroll, "help preserves figure position");
        press(SDLK_f);
        check(lv_obj_get_scroll_y(lv_obj_get_parent(figure())) == 0, "F scrolls back in zoomed figure");
        press(SDLK_ESCAPE);
        check(text(id) && lv_obj_get_scroll_y(lv_obj_get_parent(figure())) == card_scroll,
              "Escape restores question and scroll position");
    }
    // A deterministic paper containing a diagram verifies the same path in simulation.
    {
        const auto bank = load_bank(Exam::technician);
        const TemporaryHome simulation;
        unsigned seed = 154;
        std::vector<Card> paper;
        std::vector<Card>::iterator diagram;
        do {
            std::mt19937 random(++seed);
            paper = make_exam(bank, Exam::technician, random);
            diagram = std::find_if(paper.begin(), paper.end(), [&](const Card& card) {
                return figure_for(bank.questions[card.index].id);
            });
        } while (diagram == paper.end() && seed < 200);
        check(diagram != paper.end(), "sample includes a figure question");
        App app(simulation.name, seed);
        app.key(Key::enter);
        app.key(Key::down);
        app.key(Key::enter);
        for (auto it = paper.begin(); it != diagram; ++it) app.key(Key::next);
        check(figure(), "simulation renders the diagram");
        app.key(Key::figure);
        check(figure() && !text("answered"), "zoom opens during simulation");
        app.key(Key::back);
        check(figure() && text("0 answered"), "zoom returns to the same unanswered simulation card");
    }
    if (images) {
        TemporaryHome sample_state;
        constexpr unsigned seed = 154;
        std::mt19937 random(seed);
        const auto bank = load_bank(Exam::technician);
        const auto paper = make_exam(bank, Exam::technician, random);
        App app(sample_state.name, seed);
        const auto press = [&](Key input) {
            app.key(input);
            lv_refr_now(nullptr);
        };
        press(Key::enter);
        press(Key::down);
        press(Key::enter);
        for (std::size_t i = 0; i < paper.size(); ++i) {
            if (i < 26) {
                press(static_cast<Key>(static_cast<int>(Key::one) + paper[i].correct(bank)));
            }
            press(Key::next);
        }
        press(Key::enter);
        press(Key::down);
        press(Key::enter);
        check(text("74%") && text("Pass") && text("9 unanswered"), "capture a passing paper at the official cutoff");
        capture(images, "results");
    }
    lv_deinit();
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
