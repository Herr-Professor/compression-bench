#pragma once

#include <optional>
#include <string>
#include <vector>

#include "compress/compress.h"

namespace compress::utils {

struct ParsedCommand {
    std::string command;
    std::vector<std::string> args;
};

std::optional<ParsedCommand> parse_command(int argc, char** argv);
std::string get_option(const std::vector<std::string>& args, const std::string& key, const std::string& fallback = "");
bool has_flag(const std::vector<std::string>& args, const std::string& flag);
std::vector<std::string> split_csv(const std::string& value);

}  // namespace compress::utils
