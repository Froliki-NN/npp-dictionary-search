#include "core.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
std::string read(const char *name) {
    std::ifstream file(name, std::ios::binary);
    if (!file) throw std::runtime_error(name);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}
int main() {
    try {
        auto text = sw::chars(sw::utf8(read("examples/dictionary.csv"), true));
        auto dict = sw::dictionary(sw::csv(text, sw::delimiter(text)), 0, true);
        const char *files[] = {"examples/sample.txt", "examples/sample.html"};
        const std::vector<std::uint64_t> expected[] = {{1,2,1,1,1,2,1}, {2,4,1,1,1,2,1}};
        for (int i = 0; i < 2; ++i) {
            auto source = sw::utf8(read(files[i]));
            for (bool sensitive : {false, true}) {
                auto want = expected[i];
                if (sensitive) want[5] = 1;
                auto result = sw::search(source, dict.rules, {sensitive, false});
                if (result.counts != want) throw std::runtime_error("Example counts differ");
                std::cout << "PASS " << files[i] << " sensitive=" << sensitive
                          << " total=" << result.total << '\n';
            }
        }
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
