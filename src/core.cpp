#include "core.h"
#include "unicode_lower.h"
#include <algorithm>
#include <chrono>
#include <limits>
#include <map>
#include <queue>
#include <unordered_map>
namespace sw {
Text utf8(const std::string &s, bool bom) {
    Text out;
    out.reserve(s.size());
    std::size_t i = (bom && s.compare(0, 3, "\xef\xbb\xbf") == 0) ? 3 : 0;
    while (i < s.size()) {
        const auto b = i;
        auto c = static_cast<unsigned char>(s[i++]);
        char32_t cp = 0;
        int more = 0;
        if (c < 0x80)
            cp = c;
        else if (c >= 0xc2 && c <= 0xdf) {
            cp = c & 31;
            more = 1;
        } else if (c >= 0xe0 && c <= 0xef) {
            cp = c & 15;
            more = 2;
        } else if (c >= 0xf0 && c <= 0xf4) {
            cp = c & 7;
            more = 3;
        } else
            throw Error("Недопустимый UTF-8. Проверьте кодировку.");
        if (i + more > s.size())
            throw Error("Оборванный символ UTF-8.");
        for (int j = 0; j < more; j++) {
            auto d = static_cast<unsigned char>(s[i++]);
            if ((d & 0xc0) != 0x80)
                throw Error("Недопустимый UTF-8.");
            cp = (cp << 6) | (d & 63);
        }
        if ((more == 1 && cp < 0x80) || (more == 2 && cp < 0x800) || (more == 3 && cp < 0x10000) ||
            cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff))
            throw Error("Недопустимый код символа UTF-8.");
        out.push_back({cp, b, i});
    }
    return out;
}
Text cp1251(const std::string &s) {
    static constexpr char32_t table[] = {
#include "cp1251_table.inc"
    };
    Text out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); i++) {
        auto c = static_cast<unsigned char>(s[i]);
        auto cp = c < 128 ? c : table[c - 128];
        if (cp == 0xfffd)
            throw Error("Недопустимый байт Windows-1251.");
        out.push_back({cp, i, i + 1});
    }
    return out;
}
Text utf16(const std::string &s, bool be) {
    if (s.size() % 2)
        throw Error("Нечётное число байтов UTF-16.");
    auto get = [&](std::size_t i) {
        const auto a = static_cast<unsigned char>(s[i]), b = static_cast<unsigned char>(s[i + 1]);
        return static_cast<char32_t>(be ? (a << 8) | b : (b << 8) | a);
    };
    Text out;
    std::size_t i = 0;
    if (s.size() >= 2 && get(0) == 0xfeff)
        i = 2;
    while (i < s.size()) {
        auto begin = i;
        auto c = get(i);
        i += 2;
        if (c >= 0xd800 && c <= 0xdbff) {
            if (i == s.size())
                throw Error("Оборванная суррогатная пара UTF-16.");
            auto d = get(i);
            if (d < 0xdc00 || d > 0xdfff)
                throw Error("Недопустимая пара UTF-16.");
            c = 0x10000 + ((c - 0xd800) << 10) + (d - 0xdc00);
            i += 2;
        } else if (c >= 0xdc00 && c <= 0xdfff)
            throw Error("Недопустимый UTF-16.");
        out.push_back({c, begin, i});
    }
    return out;
}
std::u32string chars(const Text &t) {
    std::u32string s;
    s.reserve(t.size());
    for (auto u : t)
        s += u.ch;
    return s;
}
std::string toUtf8(const std::u32string &s) {
    std::string o;
    for (auto c : s) {
        if (c < 128)
            o += static_cast<char>(c);
        else if (c < 0x800) {
            o += static_cast<char>(0xc0 | (c >> 6));
            o += static_cast<char>(0x80 | (c & 63));
        } else if (c < 0x10000) {
            o += static_cast<char>(0xe0 | (c >> 12));
            o += static_cast<char>(0x80 | ((c >> 6) & 63));
            o += static_cast<char>(0x80 | (c & 63));
        } else {
            o += static_cast<char>(0xf0 | (c >> 18));
            o += static_cast<char>(0x80 | ((c >> 12) & 63));
            o += static_cast<char>(0x80 | ((c >> 6) & 63));
            o += static_cast<char>(0x80 | (c & 63));
        }
    }
    return o;
}
bool whitespace(char32_t c) {
    return c == 0x20 || (c >= 9 && c <= 13) || c == 0xa0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200a) ||
           c == 0x2028 || c == 0x2029 || c == 0x202f || c == 0x205f || c == 0x3000 || c == 0xfeff;
}
std::u32string visible(const std::u32string &s, std::size_t limit) {
    std::u32string o;
    std::size_t n = 0;
    for (auto c : s) {
        if (n++ >= limit) {
            o += U'…';
            break;
        }
        if (c == U' ')
            o += U'␠';
        else if (c == U'\t')
            o += U'⇥';
        else if (c == U'\n')
            o += U'↵';
        else if (c == U'\r')
            o += U'␍';
        else if (c == 0xa0)
            o += U'⍽';
        else if (c == 0)
            o += U"[NUL]";
        else if (c == 0x200b || c == 0xfeff)
            o += U"[невидимый]";
        else
            o += c;
    }
    return o;
}
std::vector<Row> csv(const std::u32string &s, char32_t delim) {
    std::vector<Row> rows;
    std::vector<std::u32string> row;
    std::u32string field;
    int mode = 0;
    std::size_t line = 1, start = 1;
    auto finishField = [&] {
        if (row.size() >= 500)
            throw Error("Более 500 колонок CSV.");
        row.push_back(std::move(field));
        field.clear();
        mode = 0;
    };
    auto finishRow = [&] {
        if (rows.size() >= MaxRows)
            throw Error("Более 150 000 строк CSV.");
        finishField();
        rows.push_back({std::move(row), start});
        row.clear();
        start = line + 1;
    };
    for (std::size_t i = (!s.empty() && s[0] == 0xfeff) ? 1 : 0; i < s.size(); i++) {
        auto c = s[i];
        if (c == 0)
            throw Error("CSV содержит NUL. Проверьте кодировку файла.");
        if (mode == 1) {
            if (c == U'"') {
                if (i + 1 < s.size() && s[i + 1] == U'"') {
                    field += c;
                    i++;
                } else
                    mode = 2;
            } else {
                field += c;
                if (c == U'\r' || (c == U'\n' && (i == 0 || s[i - 1] != U'\r')))
                    line++;
            }
        } else if (c == delim)
            finishField();
        else if (c == U'\n' || c == U'\r') {
            finishRow();
            if (c == U'\r' && i + 1 < s.size() && s[i + 1] == U'\n')
                i++;
            line++;
        } else if (mode == 2)
            throw Error("Символ после закрывающей кавычки CSV, строка " + std::to_string(line) + ".");
        else if (c == U'"') {
            if (!field.empty())
                throw Error("Кавычка внутри неэкранированного поля CSV, строка " + std::to_string(line) +
                            ".");
            mode = 1;
        } else
            field += c;
    }
    if (mode == 1)
        throw Error("Незакрытая кавычка CSV, строка " + std::to_string(start) + ".");
    if (!field.empty() || !row.empty() || mode == 2)
        finishRow();
    return rows;
}
char32_t delimiter(const std::u32string &s) {
    // Never pick a separator merely because it occurs in a few phrases.
    // Ambiguity requires an explicit choice; 0 is single-column CSV.
    char32_t found = 0;
    bool sawColumns = false, multiple = false;
    for (auto d : {U';', U',', U'\t'}) {
        try {
            auto rows = csv(s, d);
            std::size_t width = 0;
            bool consistent = true;
            for (const auto &r : rows) {
                if (std::all_of(r.cells.begin(), r.cells.end(), [](const auto &c) { return c.empty(); }))
                    continue;
                sawColumns = sawColumns || r.cells.size() > 1;
                if (!width)
                    width = r.cells.size();
                else if (width != r.cells.size())
                    consistent = false;
            }
            if (consistent && width > 1) {
                multiple = multiple || found != 0;
                found = d;
            }
        } catch (const Error &) {
        }
    }
    if (multiple || (!found && sawColumns))
        throw Error("Разделитель неоднозначен. Выберите его вручную или «Одна колонка», "
                    "если каждая строка содержит одну фразу.");
    if (!found)
        csv(s, 0); // Preserve malformed-quote and encoding errors.
    return found;
}
Dictionary dictionary(const std::vector<Row> &rows, std::size_t col, bool header) {
    Dictionary d;
    if (rows.empty())
        throw Error("CSV пуст.");
    std::map<std::u32string, std::size_t> seen;
    std::size_t total = 0;
    const auto width = rows[0].cells.size();
    for (std::size_t i = header ? 1 : 0; i < rows.size(); i++) {
        const auto &r = rows[i];
        if (std::all_of(r.cells.begin(), r.cells.end(), [](const auto &c) { return c.empty(); })) {
            d.blank++;
            continue;
        }
        if (r.cells.size() != width || col >= r.cells.size())
            throw Error("Число колонок CSV отличается в строке " + std::to_string(r.line) + ".");
        const auto &v = r.cells[col];
        if (v.empty() || std::all_of(v.begin(), v.end(), whitespace)) {
            d.blank++;
            continue;
        }
        auto existing = seen.find(v);
        if (existing != seen.end()) {
            d.rules[existing->second].lines.push_back(r.line);
            d.duplicates++;
            continue;
        }
        if (d.rules.size() >= MaxRules || (total += v.size()) > MaxRuleChars)
            throw Error("Лимит: 100 000 правил и 1 000 000 символов в правилах.");
        if (std::any_of(v.begin(), v.end(),
                        [](auto c) { return (whitespace(c) && c != U' ') || (c >= 0x200b && c <= 0x200f); }))
            d.unusual++;
        seen.emplace(v, d.rules.size());
        d.rules.push_back({v, {r.line}});
    }
    if (d.rules.empty())
        throw Error("В выбранной колонке нет слов или фраз.");
    return d;
}
static void checkCancel(const std::atomic<bool> *c) {
    if (c && c->load(std::memory_order_relaxed))
        throw Cancelled();
}
static std::u32string lower(char32_t c) {
    auto it = std::lower_bound(std::begin(lowerTable), std::end(lowerTable), c,
                               [](const LowerEntry &e, char32_t v) { return e.from < v; });
    if (it != std::end(lowerTable) && it->from == c) {
        std::u32string s;
        s += it->to;
        if (it->extra)
            s += it->extra;
        return s;
    }
    return {c};
}
static Text transform(const Text &t, Options o, const std::atomic<bool> *cancel) {
    Text out;
    out.reserve(t.size());
    bool priorSpace = false;
    for (std::size_t i = 0; i < t.size(); i++) {
        if (i % 4096 == 0)
            checkCancel(cancel);
        auto u = t[i];
        bool ws = o.normalize && whitespace(u.ch);
        if (ws && priorSpace) {
            out.back().end = u.end;
            continue;
        }
        priorSpace = ws;
        if (ws)
            u.ch = U' ';
        if (o.sensitive)
            out.push_back(u);
        else
            for (auto c : lower(u.ch))
                out.push_back({c, u.begin, u.end});
    }
    return out;
}
Result search(const Text &source, const std::vector<Rule> &rules, Options options,
              const std::atomic<bool> *cancel) {
    auto began = std::chrono::steady_clock::now();
    checkCancel(cancel);
    auto text = transform(source, options, cancel);
    struct Node {
        std::unordered_map<char32_t, std::size_t> edge;
        std::size_t fail = 0, link = 0;
        std::vector<std::size_t> out;
    };
    std::vector<Node> nodes(1);
    std::vector<std::size_t> lengths;
    lengths.reserve(rules.size());
    for (std::size_t id = 0; id < rules.size(); id++) {
        checkCancel(cancel);
        Text p;
        std::size_t at = 0;
        for (auto c : rules[id].value) {
            p.push_back({c, 0, 0});
        }
        auto pattern = transform(p, options, cancel);
        lengths.push_back(pattern.size());
        for (auto u : pattern) {
            auto it = nodes[at].edge.find(u.ch);
            if (it == nodes[at].edge.end()) {
                auto next = nodes.size();
                nodes[at].edge.emplace(u.ch, next);
                nodes.emplace_back();
                at = next;
            } else
                at = it->second;
        }
        if (!pattern.empty())
            nodes[at].out.push_back(id);
    }
    std::vector<std::size_t> queue;
    for (auto [c, id] : nodes[0].edge) {
        (void)c;
        queue.push_back(id);
    }
    for (std::size_t q = 0; q < queue.size(); q++) {
        if (q % 4096 == 0)
            checkCancel(cancel);
        auto v = queue[q];
        for (auto [c, u] : nodes[v].edge) {
            queue.push_back(u);
            auto f = nodes[v].fail;
            while (f && !nodes[f].edge.count(c))
                f = nodes[f].fail;
            auto it = nodes[f].edge.find(c);
            nodes[u].fail = it == nodes[f].edge.end() ? 0 : it->second;
            auto target = nodes[u].fail;
            nodes[u].link = nodes[target].out.empty() ? nodes[target].link : target;
        }
    }
    Result result;
    result.counts.resize(rules.size());
    std::size_t at = 0;
    for (std::size_t i = 0; i < text.size(); i++) {
        if (i % 4096 == 0)
            checkCancel(cancel);
        auto c = text[i].ch;
        while (at && !nodes[at].edge.count(c))
            at = nodes[at].fail;
        auto it = nodes[at].edge.find(c);
        at = it == nodes[at].edge.end() ? 0 : it->second;
        for (auto v = at; v; v = nodes[v].link) {
            checkCancel(cancel);
            for (auto id : nodes[v].out) {
                if (++result.total > 20000000)
                    throw Error("Более 20 млн совпадений. Уменьшите объём текста или справочника.");
                result.counts[id]++;
                if (result.matches.size() < MaxMatches) {
                    auto first = i + 1 - lengths[id];
                    result.matches.push_back({id, text[first].begin, text[i].end, first, i + 1});
                }
            }
        }
    }
    std::stable_sort(result.matches.begin(), result.matches.end(),
                     [](auto &a, auto &b) { return a.begin != b.begin ? a.begin < b.begin : a.end < b.end; });
    result.milliseconds =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
    return result;
}
} // namespace sw
