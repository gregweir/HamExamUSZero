#include "exam.hpp"

#include "src/libs/lodepng/lodepng.h"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <nlohmann/json.hpp>
#include <stdexcept>

extern "C" {
extern const unsigned char technician[], general[], extra[];
extern const std::uint32_t technician_size, general_size, extra_size;
}

namespace heuz {
namespace {

std::uint32_t little_endian(const unsigned char* p) {
    return std::uint32_t(p[0]) | (std::uint32_t(p[1]) << 8) |
           (std::uint32_t(p[2]) << 16) | (std::uint32_t(p[3]) << 24);
}

nlohmann::json read_gzip(const unsigned char* bytes, std::size_t size) {
    // The converter writes a single gzip member with flags cleared.
    if (size < 18 || bytes[0] != 0x1f || bytes[1] != 0x8b || bytes[2] != 8 || bytes[3] != 0) {
        throw std::runtime_error("Invalid question bank gzip header");
    }
    const auto length = little_endian(bytes + size - 4);
    if (length == 0 || length > 1024 * 1024) throw std::runtime_error("Invalid question bank size");
    LodePNGDecompressSettings settings = lodepng_default_decompress_settings;
    settings.max_output_size = length;
    unsigned char* data = nullptr;
    std::size_t actual = 0;
    const auto error = lodepng_inflate(&data, &actual, bytes + 10, size - 18, &settings);
    const std::unique_ptr<unsigned char, decltype(&lv_free)> buffer(data, lv_free);
    if (error || actual != length || lodepng_crc32(data, actual) != little_endian(bytes + size - 8)) {
        throw std::runtime_error("Could not decompress the question bank");
    }
    return nlohmann::json::parse(data, data + actual);
}

struct ExamInfo {
    const char* key;
    const char* title;
    int count;
    int length;
    const unsigned char* data;
    const std::uint32_t& size;
};

const ExamInfo& info(Exam exam) {
    static const std::array<ExamInfo, exams.size()> info{{
        {"technician", "Technician", 409, 35, technician, technician_size},
        {"general", "General", 423, 35, general, general_size},
        {"extra", "Extra", 599, 50, extra, extra_size},
    }};
    return info.at(static_cast<std::size_t>(exam));
}

} // namespace

const char* key(Exam exam) { return info(exam).key; }
const char* title(Exam exam) { return info(exam).title; }
int bank_size(Exam exam) { return info(exam).count; }
int exam_length(Exam exam) { return info(exam).length; }

Bank load_bank(Exam exam) {
    const auto& source = info(exam);
    const auto rows = read_gzip(source.data, source.size);
    if (!rows.is_array() || rows.size() != static_cast<std::size_t>(bank_size(exam))) {
        throw std::runtime_error("Invalid question bank count");
    }
    Bank bank;
    bank.questions.reserve(rows.size());
    for (const auto& row : rows) {
        Question question{row.at("id"), row.at("s"), row.at("q"), row.at("o"), row.at("a")};
        if (question.answer < 0 || question.answer >= 4) throw std::runtime_error("Invalid answer index");
        bank.sections[question.section].push_back(bank.questions.size());
        bank.questions.push_back(std::move(question));
    }
    return bank;
}

int Card::correct(const Bank& bank) const {
    const auto answer = bank.questions.at(index).answer;
    return static_cast<int>(std::find(order.begin(), order.end(), answer) - order.begin());
}

std::vector<Card> make_cards(const std::vector<std::size_t>& indices, std::mt19937& random) {
    std::vector<Card> cards;
    cards.reserve(indices.size());
    for (const auto index : indices) {
        Card card{index};
        std::shuffle(card.order.begin(), card.order.end(), random);
        cards.push_back(card);
    }
    return cards;
}

std::vector<Card> make_exam(const Bank& bank, Exam exam, std::mt19937& random) {
    struct Quota {
        std::vector<std::size_t> pool;
        std::size_t count;
        std::size_t remainder;
    };
    const auto length = static_cast<std::size_t>(exam_length(exam));
    const auto total = bank.questions.size();
    if (total < length) throw std::invalid_argument("Question bank is too small for the exam");
    std::vector<Quota> quotas;
    std::size_t assigned = 0;
    for (const auto& [section, pool] : bank.sections) {
        const auto weight = length * pool.size();
        quotas.push_back({pool, weight / total, weight % total});
        assigned += quotas.back().count;
    }
    std::stable_sort(quotas.begin(), quotas.end(), [](const Quota& left, const Quota& right) {
        return left.remainder > right.remainder;
    });
    for (std::size_t i = 0; i < length - assigned; ++i) ++quotas.at(i).count;

    std::vector<std::size_t> indices;
    indices.reserve(length);
    for (auto& quota : quotas) std::shuffle(quota.pool.begin(), quota.pool.end(), random);
    for (std::size_t row = 0; indices.size() < length; ++row) {
        for (const auto& quota : quotas) {
            if (row < quota.count) indices.push_back(quota.pool[row]);
        }
    }
    return make_cards(indices, random);
}

Result grade(const Bank& bank, Exam exam, const std::vector<Card>& cards) {
    if (cards.size() != static_cast<std::size_t>(exam_length(exam))) {
        throw std::invalid_argument("Cannot grade an incomplete exam paper");
    }
    Result result{0, static_cast<int>(cards.size()), 0, {}};
    for (const auto& card : cards) {
        auto& section = result.sections[bank.questions.at(card.index).section];
        ++section.total;
        if (card.selected < 0) {
            ++result.unanswered;
        } else if (card.selected == card.correct(bank)) {
            ++section.correct;
            ++result.correct;
        }
    }
    return result;
}

} // namespace heuz
