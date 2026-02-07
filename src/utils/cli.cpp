#include "utils/cli.h"

#include <algorithm>

namespace compress::utils {

std::optional<ParsedCommand> parse_command(const int argc, char** argv) {
    if (argc < 2) {
        return std::nullopt;
    }
    ParsedCommand parsed;
    parsed.command = argv[1];
    for (int i = 2; i < argc; ++i) {
        parsed.args.emplace_back(argv[i]);
    }
    return parsed;
}

std::string get_option(const std::vector<std::string>& args,
                       const std::string& key,
                       const std::string& fallback) {
    for (std::size_t i = 0; i + 1 < args.size(); ++i) {
        if (args[i] == key) {
            return args[i + 1];
        }
    }
    return fallback;
}

bool has_flag(const std::vector<std::string>& args, const std::string& flag) {
    return std::find(args.begin(), args.end(), flag) != args.end();
}

std::vector<std::string> split_csv(const std::string& value) {
    std::vector<std::string> out;
    std::string current;
    for (const char c : value) {
        if (c == ',') {
            if (!current.empty()) {
                out.push_back(current);
            }
            current.clear();
        } else if (c != ' ' && c != '\t') {
            current.push_back(c);
        }
    }
    if (!current.empty()) {
        out.push_back(current);
    }
    return out;
}

}  // namespace compress::utils
