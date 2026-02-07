#pragma once

#include <string>
#include <vector>

#include "compress/benchmark.h"

namespace benchmark::visualizer {

void print_terminal_report(const std::vector<Result>& results);
void write_csv_report(const std::vector<Result>& results, const std::string& path);
void write_html_report(const std::vector<Result>& results, const std::string& path);

}  // namespace benchmark::visualizer
