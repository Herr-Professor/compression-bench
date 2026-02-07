#include <iostream>
#include <vector>

int main() {
    std::vector<int> values;
    values.reserve(1024);
    for (int i = 0; i < 1024; ++i) {
        values.push_back(i * i);
    }
    long long sum = 0;
    for (int v : values) {
        sum += v;
    }
    std::cout << "sum=" << sum << "\n";
    return 0;
}
