#include "benchmark/dataset.h"

#include <algorithm>
#include <cctype>
#include <filesystem>

namespace benchmark::dataset {

std::vector<std::string> collect_files(const std::string& root) {
    namespace fs = std::filesystem;

    std::vector<std::string> files;
    if (!fs::exists(root)) {
        return files;
    }

    for (const auto& entry : fs::recursive_directory_iterator(root)) {
        if (entry.is_regular_file()) {
            files.push_back(entry.path().string());
        }
    }

    std::sort(files.begin(), files.end());
    return files;
}

std::string infer_category(const std::string& path) {
    const std::string lower = [&] {
        std::string s = path;
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return s;
    }();

    if (lower.find("text") != std::string::npos || lower.find(".txt") != std::string::npos ||
        lower.find(".md") != std::string::npos || lower.find(".log") != std::string::npos ||
        lower.find(".cpp") != std::string::npos || lower.find(".h") != std::string::npos) {
        return "text";
    }

    if (lower.find("synthetic") != std::string::npos) {
        return "synthetic";
    }

    if (lower.find("structured") != std::string::npos || lower.find(".json") != std::string::npos ||
        lower.find(".xml") != std::string::npos || lower.find(".csv") != std::string::npos ||
        lower.find(".sql") != std::string::npos) {
        return "structured";
    }

    return "binary";
}

}  // namespace benchmark::dataset
