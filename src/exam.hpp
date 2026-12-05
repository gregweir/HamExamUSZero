#pragma once

#include <array>
#include <map>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace heuz {

enum class Exam { technician, general, extra };
inline constexpr std::array exams{Exam::technician, Exam::general, Exam::extra};

const char* key(Exam exam);
const char* title(Exam exam);
int bank_size(Exam exam);
int exam_length(Exam exam);

struct Question {
    std::string id;
    std::string section;
    std::string text;
    std::array<std::string, 4> options;
    int answer;
};

struct Bank {
    std::vector<Question> questions;
    std::map<std::string, std::vector<std::size_t>> sections;
};

struct Card {
    std::size_t index;
    std::array<int, 4> order{0, 1, 2, 3};
    int selected = -1;
    int correct(const Bank& bank) const;
};

struct SectionScore {
    int correct = 0;
    int total = 0;
};

struct Result {
    int correct;
    int total;
    int unanswered;
    std::map<std::string, SectionScore> sections;

    int percentage() const { return correct * 100 / total; }
    bool passed() const { return correct * 100 >= 74 * total; }
};

Bank load_bank(Exam exam);
std::vector<Card> make_cards(const std::vector<std::size_t>& indices, std::mt19937& random);
std::vector<Card> make_exam(const Bank& bank, Exam exam, std::mt19937& random);
Result grade(const Bank& bank, Exam exam, const std::vector<Card>& cards);

} // namespace heuz
