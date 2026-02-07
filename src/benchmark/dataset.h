#pragma once

#include <string>
#include <vector>

namespace benchmark::dataset {

std::vector<std::string> collect_files(const std::string& root);
std::string infer_category(const std::string& path);

}  // namespace benchmark::dataset
