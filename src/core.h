#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>
namespace sw {
struct Error : std::runtime_error {
    using std::runtime_error::runtime_error;
};
struct Cancelled : Error {
    Cancelled() : Error("Проверка остановлена.") {}
};
struct Unit {
    char32_t ch;
    std::size_t begin, end;
};
using Text = std::vector<Unit>;
struct Row {
    std::vector<std::u32string> cells;
    std::size_t line;
};
struct Rule {
    std::u32string value;
    std::vector<std::size_t> lines;
};
struct Dictionary {
    std::vector<Rule> rules;
    std::size_t blank = 0, duplicates = 0, unusual = 0;
};
struct Options {
    bool sensitive = false, normalize = false;
};
struct Match {
    std::size_t rule, begin, end, unitBegin, unitEnd;
};
struct Result {
    std::vector<std::uint64_t> counts;
    std::vector<Match> matches;
    std::uint64_t total = 0;
    double milliseconds = 0;
};
constexpr std::size_t MaxRules = 100000, MaxRuleChars = 1000000, MaxRows = 150001, MaxMatches = 10000;
Text utf8(const std::string &bytes, bool bom = false);
Text cp1251(const std::string &bytes);
Text utf16(const std::string &bytes, bool bigEndian = false);
std::u32string chars(const Text &text);
std::string toUtf8(const std::u32string &text);
bool whitespace(char32_t c);
std::u32string visible(const std::u32string &text, std::size_t limit = 300);
std::vector<Row> csv(const std::u32string &text, char32_t delimiter);
// 0 means a single CSV column (quotes still follow CSV escaping).
// Automatic detection rejects inconsistent or ambiguous separators.
char32_t delimiter(const std::u32string &text);
Dictionary dictionary(const std::vector<Row> &rows, std::size_t column, bool header);
Result search(const Text &text, const std::vector<Rule> &rules, Options options,
              const std::atomic<bool> *cancel = nullptr);
} // namespace sw
