#include "storage.hpp"

#include <cerrno>
#include <fcntl.h>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sys/file.h>
#include <system_error>
#include <unistd.h>

namespace heuz {
namespace {

using Json = nlohmann::json;
using std::filesystem::path;

[[noreturn]] void failure(const char* operation) {
    throw std::system_error(errno, std::generic_category(), operation);
}

class FileDescriptor {
public:
    explicit FileDescriptor(int fd) : fd_(fd) {
        if (fd_ == -1) failure("Opening state file");
    }
    ~FileDescriptor() { if (fd_ >= 0) close(fd_); }
    FileDescriptor(const FileDescriptor&) = delete;
    FileDescriptor& operator=(const FileDescriptor&) = delete;
    int get() const { return fd_; }
    void finish() {
        const auto fd = fd_;
        fd_ = -1;
        if (close(fd) < 0) failure("Closing state file");
    }
private:
    int fd_;
};

Json read_object(const path& file) {
    if (!std::filesystem::exists(file)) return Json::object();
    std::ifstream input(file);
    if (!input) throw std::runtime_error("Could not read " + file.filename().string());
    auto object = Json::parse(input);
    if (!object.is_object()) throw std::runtime_error("State must be a JSON object");
    return object;
}

void write_object(const path& file, const Json& value) {
    const std::string text = value.dump(2) + "\n";
    std::string temp = file.string() + ".XXXXXX";
    FileDescriptor descriptor(mkstemp(temp.data()));
    try {
        std::size_t offset = 0;
        while (offset < text.size()) {
            const auto written = write(descriptor.get(), text.data() + offset, text.size() - offset);
            if (written < 0 && errno == EINTR) continue;
            if (written <= 0) failure("Writing state file");
            offset += static_cast<std::size_t>(written);
        }
        if (fsync(descriptor.get()) < 0) failure("Syncing state file");
        descriptor.finish();
        if (rename(temp.c_str(), file.c_str()) < 0) failure("Replacing state file");
    } catch (...) {
        unlink(temp.c_str());
        throw;
    }
}

template<class Update>
void update_file(const path& file, Update update) {
    const auto parent = file.parent_path();
    std::filesystem::create_directories(parent);
    const FileDescriptor directory(open(parent.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    while (flock(directory.get(), LOCK_EX) < 0) {
        if (errno != EINTR) failure("Locking settings directory");
    }
    auto value = read_object(file);
    update(value);
    write_object(file, value);
    // Keep the rename durable across reboot where the filesystem supports it.
    if (fsync(directory.get()) < 0 && errno != EINVAL && errno != EROFS) {
        failure("Syncing settings directory");
    }
}

Settings read_settings(const Json& value) {
    const auto stored = value.value("exam", key(Exam::technician));
    for (const auto exam : exams) {
        if (stored == key(exam)) return {exam};
    }
    return {};
}

std::optional<Result> read_result(const Json& results, Exam exam) {
    const auto stored = results.find(key(exam));
    if (stored == results.end()) return std::nullopt;
    Result result{stored->at("correct"), stored->at("total"), stored->at("unanswered"), {}};
    if (result.total != exam_length(exam) || result.correct < 0 || result.unanswered < 0 ||
        result.correct > result.total || result.unanswered > result.total - result.correct) {
        throw std::runtime_error("Invalid saved result");
    }
    const auto& sections = stored->at("sections");
    if (!sections.is_object()) throw std::runtime_error("Invalid saved sections");
    int correct = 0;
    int total = 0;
    for (const auto& [section, row] : sections.items()) {
        const SectionScore score{row.at("correct"), row.at("total")};
        if (score.correct < 0 || score.total < score.correct || score.total > result.total - total) {
            throw std::runtime_error("Invalid saved section score");
        }
        result.sections.emplace(section, score);
        correct += score.correct;
        total += score.total;
    }
    if (correct != result.correct || total != result.total) throw std::runtime_error("Invalid saved totals");
    return result;
}

} // namespace

Storage::Storage(path directory) : directory_(std::move(directory)) {
    for (const auto exam : exams) {
        results_[exam] = std::nullopt;
        bookmarks_[exam] = {};
    }
    const auto read = [&](const char* file, auto load) {
        try {
            load(read_object(directory_ / file));
        } catch (const std::exception&) {
            if (warning_.empty()) warning_ = std::string("Could not read ") + file;
        }
    };
    read("settings.json", [&](const Json& value) {
        settings_ = read_settings(value);
    });
    read("bookmarks.json", [&](const Json& value) {
        for (auto& [exam, ids] : bookmarks_) ids = value.value(key(exam), std::set<std::string>{});
    });
    read("results.json", [&](const Json& value) {
        for (auto& [exam, result] : results_) result = read_result(value, exam);
    });
}

void Storage::set_preferred_exam(Exam exam) {
    update_file(directory_ / "settings.json", [&](Json& value) {
        value["exam"] = key(exam);
    });
    settings_.preferred_exam = exam;
}

void Storage::toggle_bookmark(Exam exam, const std::string& id) {
    std::set<std::string> ids;
    update_file(directory_ / "bookmarks.json", [&](Json& value) {
        ids = value.value(key(exam), std::set<std::string>{});
        if (ids.erase(id) == 0) ids.insert(id);
        value[key(exam)] = ids;
    });
    bookmarks_[exam] = std::move(ids);
}

void Storage::save_result(Exam exam, const Result& result) {
    Json sections = Json::object();
    for (const auto& [section, row] : result.sections) {
        sections[section] = {{"correct", row.correct}, {"total", row.total}};
    }
    update_file(directory_ / "results.json", [&](Json& value) {
        value[key(exam)] = {{"correct", result.correct}, {"total", result.total},
                            {"unanswered", result.unanswered}, {"sections", sections}};
    });
    results_[exam] = result;
}

} // namespace heuz
