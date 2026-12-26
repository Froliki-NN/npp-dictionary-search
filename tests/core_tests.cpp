#include "core.h"
#include <algorithm>
#include <chrono>
#include <functional>
#include <iostream>
#include <random>
#include <string>
#include <thread>
using namespace sw;
int passed = 0;
void require(bool condition, const char *message = "assertion failed") {
    if (!condition)
        throw Error(message);
}
void test(const char *name, const std::function<void()> &f) {
    f();
    ++passed;
    std::cout << "PASS " << name << '\n';
}
template <class F> void rejects(F f) {
    bool threw = false;
    try {
        f();
    } catch (const Error &) {
        threw = true;
    }
    require(threw, "expected Error");
}
std::vector<Rule> make(std::initializer_list<std::u32string> p) {
    std::vector<Rule> r;
    for (auto &s : p)
        r.push_back({s, {1}});
    return r;
}
Result run(const std::u32string &s, std::initializer_list<std::u32string> p, Options options = {}) {
    return search(utf8(toUtf8(s)), make(p), options);
}
std::u32string simple(const std::u32string &s, Options o) {
    std::u32string out;
    bool was = false;
    for (auto c : s) {
        if (o.normalize && whitespace(c)) {
            if (was)
                continue;
            c = U' ';
            was = true;
        } else
            was = false;
        if (!o.sensitive) {
            if (c >= U'А' && c <= U'Я')
                c += 32;
            else if (c == U'Ё')
                c = U'ё';
            else if (c >= U'A' && c <= U'Z')
                c += 32;
        }
        out += c;
    }
    return out;
}
int main() {
    try {
        test("literal edge spaces and substring", [] {
            auto r = run(U"ад ад! это ад какой-то администрация разбойник бой", {U" ад ", U"бой"});
            require(r.counts == std::vector<std::uint64_t>{1, 2});
        });
        test("one-sided spaces", [] {
            auto r = run(U" администрация ад", {U" ад", U"ад "});
            require(r.counts == std::vector<std::uint64_t>{2, 0});
        });
        test("punctuation and start/end are not padded",
             [] { require(run(U"ад (ад) ад!", {U" ад "}).total == 0); });
        test("overlaps and suffix outputs", [] {
            require(run(U"абаба", {U"аба", U"ба", U"а"}).counts == std::vector<std::uint64_t>{2, 2, 3});
        });
        test("case and е/ё", [] {
            require(run(U"БОЙ бой елка ёлка", {U"бой", U"елка", U"ёлка"}).counts ==
                    std::vector<std::uint64_t>{2, 1, 1});
            require(run(U"БОЙ бой", {U"бой"}, {true, false}).total == 1);
        });
        test("Unicode lowercase outside Cyrillic",
             [] { require(run(U"É Α Ω 𐐀", {U"é", U"α", U"ω", U"𐐨"}).total == 4); });
        test("literal regex metacharacters",
             [] { require(run(U"a+b [x] .* aab", {U"a+b", U"[x]", U".*"}).total == 3); });
        test("normalization opt-in", [] {
            require(run(U"это\u00a0ад\r\nздесь", {U" ад "}).total == 0);
            require(run(U"это\u00a0ад\r\nздесь", {U" ад "}, {false, true}).total == 1);
        });
        test("normalization preserves original byte interval", [] {
            auto s = std::string(u8"это\u00a0ад\r\nздесь");
            auto r = search(utf8(s), make({U" ад "}), {false, true});
            auto m = r.matches[0];
            require(s.substr(m.begin, m.end - m.begin) == std::string(u8"\u00a0ад\r\n"));
        });
        test("normalization applies equally to rules", [] {
            require(run(U"а б", {U"а\t\nб"}, {false, true}).total == 1);
            require(run(U"ад", {U" ад "}, {false, true}).total == 0);
        });
        test("UTF-8 offsets after emoji and case expansion", [] {
            auto s = std::string(u8"😀İБой");
            auto r = search(utf8(s), make({U"бой"}), {});
            require(r.matches[0].begin == 6);
            require(s.substr(r.matches[0].begin, r.matches[0].end - r.matches[0].begin) ==
                    std::string(u8"Бой"));
        });
        test("UTF-8 BOM behavior is explicit", [] {
            auto s = std::string("\xef\xbb\xbf") + u8"бой";
            require(utf8(s).size() == 4);
            require(utf8(s, true).size() == 3);
        });
        test("UTF-8 rejects invalid, overlong, surrogates, out of range", [] {
            for (auto s : {"\xc0\xaf", "\xed\xa0\x80", "\xf4\x90\x80\x80", "\xe2\x82", "\xff"})
                rejects([&] { utf8(s); });
        });
        test("Windows-1251 roundtrip and offsets", [] {
            std::string s = "\xe1\xee\xe9";
            auto t = cp1251(s);
            require(chars(t) == U"бой");
            auto r = search(t, make({U"бой"}), {});
            require(r.matches[0].begin == 0 && r.matches[0].end == 3);
            rejects([] { cp1251("\x98"); });
        });
        test("UTF-16 endian, BOM, surrogate pair", [] {
            std::string le{char(0xff), char(0xfe), char(0x3d), char(0xd8), char(0), char(0xde)};
            require(chars(utf16(le)) == U"😀");
            std::string be{char(0xfe), char(0xff), char(0x04), char(0x31)};
            require(chars(utf16(be, true)) == U"б");
            rejects([] { utf16("x"); });
            rejects([] { utf16(std::string("\0\xdc", 2)); });
        });
        test("CSV BOM, edge spaces and quotes", [] {
            auto r = csv(U"\ufeffСлово;Примечание\r\n\" ад \";\"a;\"\"b\"\"\"\r\n", U';');
            require(r.size() == 2);
            require(r[1].cells[0] == U" ад ");
            require(r[1].cells[1] == U"a;\"b\"");
            require(r[1].line == 2);
        });
        test("CSV multiline field and physical line numbers", [] {
            auto r = csv(U"a;b\r\n\"x\r\ny\";z\r\nv;w", U';');
            require(r[1].cells[0] == U"x\r\ny");
            require(r[2].line == 4);
        });
        test("CSV CR-only quoted lines", [] {
            auto r = csv(U"a\r\"x\ry\"\rz", U';');
            require(r[2].line == 4);
        });
        test("CSV final empty fields", [] {
            auto r = csv(U"a;\nb;", U';');
            require(r.size() == 2 && r[1].cells.size() == 2 && r[1].cells[1].empty());
        });
        test("CSV malformed quoting rejected", [] {
            rejects([] { csv(U"\"word", U';'); });
            rejects([] { csv(U"a\"b", U';'); });
            rejects([] { csv(U"\"a\"x", U';'); });
            rejects([] { csv(std::u32string{U'a', 0, U'b'}, U';'); });
        });
        test("CSV auto delimiter respects quoted separators", [] {
            require(delimiter(U"name,note\n\" ад \",\"a;b\"") == U',');
            require(delimiter(U"name\tnote\nбой\tx") == U'\t');
        });
        test("single-column CSV preserves punctuation and literal spaces", [] {
            auto rows = csv(U"Phrase\r\n\" ад \"\r\nбой,\r\nбой;\r\n\"say \"\"hello\"\"\"\r\n", 0);
            auto d = dictionary(rows, 0, true);
            require(d.rules.size() == 4);
            require(d.rules[0].value == U" ад ");
            require(d.rules[1].value == U"бой,");
            require(d.rules[2].value == U"бой;");
            require(d.rules[3].value == U"say \"hello\"");
        });
        test("auto refuses punctuation-based guesses", [] {
            rejects([] { delimiter(U"FilterWord\n ад \nбой\nбой,\nбой;\n"); });
            rejects([] { delimiter(U"word,note\na,x\nb\n"); });
            rejects([] { delimiter(U"word,note;info\na,b;c\n"); });
        });
        test("auto detects single column and scans beyond first 40 rows", [] {
            require(delimiter(U"Word\n\" ад \"\nбой\n") == 0);
            require(delimiter(U"Word\n\"hello, world; again\"\n") == 0);
            std::u32string s = U"word,note\n";
            for (int i = 0; i < 45; ++i) s += U"word,note\n";
            s += U"broken\n";
            rejects([&] { delimiter(s); });
            rejects([] { delimiter(U"\"unfinished\n"); });
        });
        test("HTML search is literal source, not rendered text", [] {
            auto r = run(U"<p data-key=\"apple\">apple</p><!-- apple -->"
                         U"<b>ap</b>ple &amp;", {U"apple", U"&", U"amp;"});
            require(r.counts == std::vector<std::uint64_t>{3, 1, 1});
        });
        test("CSV column, header and deduplication", [] {
            auto rows = csv(U"id;word\n1;\" ад \"\n2;\" ад \"\n3;ад\n4;\" \"", U';');
            auto d = dictionary(rows, 1, true);
            require(d.rules.size() == 2 && d.duplicates == 1 && d.blank == 1);
            require(d.rules[0].lines == std::vector<std::size_t>{2, 3});
            require(dictionary(csv(U"бой\nад", U';'), 0, false).rules.size() == 2);
        });
        test("CSV ragged and wrong column rejected", [] {
            rejects([] { dictionary(csv(U"a;b\nx", U';'), 1, true); });
            rejects([] { dictionary(csv(U"a\nx", U';'), 1, true); });
        });
        test("empty dictionaries and whitespace-only entries rejected",
             [] { rejects([] { dictionary(csv(U"word\n\" \"\n\t", U';'), 0, true); }); });
        test("normalization collisions retain distinct rules", [] {
            auto r = run(U"бой БОЙ", {U"бой", U"БОЙ"});
            require(r.counts == std::vector<std::uint64_t>{2, 2});
        });
        test("source selection uses original document byte coordinates", [] {
            auto t = utf8(u8"начало разбойник конец");
            Text part;
            for (auto u : t)
                if (u.begin >= 13 && u.end <= 29)
                    part.push_back(u);
            auto r = search(part, make({U"бой"}), {});
            require(r.total == 1);
            require(std::string(u8"начало разбойник конец")
                        .substr(r.matches[0].begin, r.matches[0].end - r.matches[0].begin) ==
                    std::string(u8"бой"));
        });
        test("detail cap retains complete counters", [] {
            auto r = run(std::u32string(12000, U'а'), {U"а", U"аа"});
            require(r.total == 23999 && r.matches.size() == MaxMatches);
            require(r.counts[0] == 12000);
        });
        test("cancellation before work", [] {
            std::atomic<bool> c{true};
            rejects([&] { search(utf8("abc"), make({U"a"}), {}, &c); });
        });
        test("2000 randomized comparisons with independent brute-force matcher", [] {
            std::mt19937 rng(201225);
            std::u32string alphabet = U"абАБёЁ aA!\t\n\u00a0😀";
            for (int trial = 0; trial < 2000; trial++) {
                std::u32string s;
                for (int i = 0; i < 100; i++)
                    s += alphabet[rng() % alphabet.size()];
                Options o{bool(trial % 2), bool((trial / 2) % 2)};
                std::vector<Rule> rules;
                for (int k = 0; k < 20; k++) {
                    std::u32string p;
                    int n = 1 + rng() % 8;
                    for (int i = 0; i < n; i++)
                        p += alphabet[rng() % alphabet.size()];
                    rules.push_back({p, {1}});
                }
                auto r = search(utf8(toUtf8(s)), rules, o);
                auto hay = simple(s, o);
                for (std::size_t k = 0; k < rules.size(); k++) {
                    auto p = simple(rules[k].value, o);
                    std::uint64_t count = 0;
                    for (std::size_t i = 0; i + p.size() <= hay.size(); i++)
                        if (hay.compare(i, p.size(), p) == 0)
                            count++;
                    require(r.counts[k] == count, "random oracle mismatch");
                }
            }
        });
        test("50,000 rules performance and exact result", [] {
            std::vector<Rule> r;
            for (int i = 0; i < 50000; i++)
                r.push_back(
                    {U"термин" + chars(utf8(std::to_string(100000 + i))), {static_cast<std::size_t>(i + 2)}});
            std::string s;
            for (int i = 0; i < 6000; i++)
                s += u8"Обычный текст без совпадений. ";
            s += u8"термин100000 термин112345 термин149999";
            auto result = search(utf8(s), r, {});
            require(result.total == 3);
            std::cout << "BENCHMARK rules=50000 bytes=" << s.size() << " search_ms=" << result.milliseconds
                      << '\n';
        });
        std::cout << "RESULT: " << passed << " scenarios passed; randomized trials=2000\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << "FAIL after " << passed << ": " << e.what() << '\n';
        return 1;
    }
}
