#pragma once

#include "storage.hpp"
#include "lvgl.h"

namespace heuz {

enum class Key {
    none, up, down, figure, enter, back, help, next, previous, bookmark,
    one, two, three, four, letter_b, quit
};

class App {
public:
    explicit App(const std::filesystem::path& directory, unsigned seed = std::random_device{}());
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    void key(Key input);
    bool running() const { return running_; }

private:
    enum class Page {
        main, about, exam_menu, sections, questions, saved,
        study, exam, exam_exit, review, submit, results, figure
    };

    void back();
    void activate();
    void show(Page page, std::size_t pick = 0);
    void open_exam(Exam exam);
    void open_study(Page source);
    void rebuild_saved();
    void submit();
    std::vector<std::string> list_rows() const;
    std::string heading() const;
    std::pair<std::string_view, std::string_view> bindings() const;

    void render(int scroll_position = 0);
    void render_list(const std::vector<std::string>& rows);
    void render_card();
    void render_result();
    void render_figure();
    int add_figure(const lv_image_dsc_t* source, int y, int area_width, int max_height);
    void render_help();
    lv_obj_t* panel(lv_obj_t* parent, int x, int y, int w, int h, std::uint32_t colour);
    lv_obj_t* label(lv_obj_t* parent, std::string_view value, int x, int y, int w,
                    const lv_font_t* font, std::uint32_t colour);

    Storage storage_;
    std::mt19937 random_;
    Exam exam_;
    Bank bank_;
    Page page_ = Page::main;
    Page before_figure_page_ = Page::study;
    int before_figure_scroll_ = 0;
    Page study_source_ = Page::questions;
    std::size_t pick_ = 0;
    std::size_t section_ = 0;
    std::size_t cursor_ = 0;
    std::vector<std::size_t> saved_;
    std::vector<Card> cards_;
    std::optional<Result> result_;
    std::string warning_;
    bool showing_help_ = false;
    int before_help_ = 0;
    bool running_ = true;

    lv_obj_t* root_ = nullptr;
    lv_obj_t* body_ = nullptr;
    lv_font_t* small_ = nullptr;
    lv_font_t* normal_ = nullptr;
    lv_font_t* large_ = nullptr;
};

} // namespace heuz
