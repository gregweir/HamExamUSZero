#include "exam.hpp"
#include "storage.hpp"

#include <filesystem>
#include <iostream>
#include <set>
#include <stdexcept>
#include <unistd.h>

using namespace heuz;
namespace fs = std::filesystem;

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void verify_exam(Exam exam, int questions, int length, int pass) {
    const auto bank = load_bank(exam);
    check(bank.questions.size() == static_cast<std::size_t>(questions), "wrong bank count");
    std::mt19937 random(155);
    auto sample = make_exam(bank, exam, random);
    check(sample.size() == static_cast<std::size_t>(length), "wrong exam length");
    std::set<std::size_t> unique;
    std::map<std::string, int> actual;
    for (const auto& card : sample) {
        unique.insert(card.index);
        ++actual[bank.questions.at(card.index).section];
        const std::set<int> order(card.order.begin(), card.order.end());
        check(order == std::set<int>({0, 1, 2, 3}), "options must form a permutation");
    }
    check(unique.size() == sample.size(), "duplicate sampled question");
    check(actual.size() == bank.sections.size(), "missing exam section");
    for (const auto& [section, count] : actual) {
        check(count == 1, "current pools should allocate one question per section");
    }
    for (int solved : {pass - 1, pass}) {
        for (int i = 0; i < length; ++i) {
            sample[i].selected = i < solved ? sample[i].correct(bank) : -1;
        }
        const auto result = grade(bank, exam, sample);
        check(result.correct == solved && result.total == length, "wrong score");
        check(result.unanswered == length - solved, "unanswered questions must be graded incorrect");
        check(result.passed() == (solved == pass), "incorrect pass boundary");
        int correct = 0;
        for (const auto& [section, row] : result.sections) {
            check(row.total == actual.at(section), "section denominator excludes unanswered");
            correct += row.correct;
        }
        check(correct == solved, "incorrect section numerator");
    }
    for (auto& card : sample) card.selected = (card.correct(bank) + 1) % 4;
    const auto result = grade(bank, exam, sample);
    check(result.correct == 0 && result.unanswered == 0, "wrong answers count as answered");
}

struct TemporaryHome {
    std::string name = (fs::temp_directory_path() / "heuz-core-XXXXXX").string();
    TemporaryHome() { check(mkdtemp(name.data()), "create state fixture directory"); }
    ~TemporaryHome() { fs::remove_all(name); }
};

int main() try {
    verify_exam(Exam::technician, 409, 35, 26);
    verify_exam(Exam::general, 423, 35, 26);
    verify_exam(Exam::extra, 599, 50, 37);

    const TemporaryHome path;
    {
        Storage a(path.name);
        Storage b(path.name);
        check(a.settings().preferred_exam == Exam::technician, "initial default must be Technician");
        a.set_preferred_exam(Exam::extra);
        a.toggle_bookmark(Exam::technician, "T1A01");
        b.toggle_bookmark(Exam::general, "G1A01");
        a.save_result(Exam::technician, Result{26, 35, 9, {{"T1A", {26, 35}}}});
        b.save_result(Exam::general, Result{25, 35, 10, {{"G1A", {25, 35}}}});
        a.save_result(Exam::extra, Result{37, 50, 13, {{"E1A", {37, 50}}}});
    }
    {
        Storage reopened(path.name);
        check(reopened.settings().preferred_exam == Exam::extra, "exam default did not persist");
        check(reopened.bookmarks(Exam::technician).count("T1A01") == 1, "Technician bookmark missing");
        check(reopened.bookmarks(Exam::general).count("G1A01") == 1, "General bookmark missing");
        check(reopened.bookmarks(Exam::extra).empty(), "bookmarks must stay separate");
        reopened.toggle_bookmark(Exam::technician, "T1A01");
        check(reopened.result(Exam::technician)->sections.at("T1A").correct == 26, "section score did not persist");
        check(!reopened.result(Exam::general)->passed(), "General score did not persist");
        check(reopened.result(Exam::extra)->unanswered == 13, "Extra score did not persist");
    }
    check(Storage(path.name).bookmarks(Exam::technician).empty(), "bookmark removal did not persist");
    for (const auto& entry : fs::directory_iterator(path.name)) {
        check(entry.path().extension() == ".json", "temporary file left behind");
    }
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
