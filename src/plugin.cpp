#define UNICODE
#define _UNICODE
#define NOMINMAX
#include "Docking.h"
#include "PluginInterface.h"
#include "core.h"
#include "resource.h"
#include <algorithm>
#include <atomic>
#include <commctrl.h>
#include <commdlg.h>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <windows.h>
namespace {
constexpr wchar_t Name[] = L"Dictionary Search";
constexpr UINT Done = WM_APP + 47;
constexpr std::size_t MaxFile = 10 * 1024 * 1024, MaxDocument = 16 * 1024 * 1024;
HINSTANCE module = nullptr;
NppData npp;
HWND panel = nullptr;
int indicator = -1;
bool shuttingDown = false;
FuncItem functions[9];
ShortcutKey checkKey{true, true, false, 'S'};
std::vector<sw::Rule> rules;
std::wstring dictionaryPath;
std::size_t dictionaryColumn = 0;
std::uint64_t revision = 0;
std::atomic<bool> cancel{false};
std::atomic<bool> finished{false};
std::thread worker;
bool busy = false;
UINT_PTR jobBuffer = 0;
void *jobDoc = nullptr;
HWND jobView = nullptr;
bool valid = false;
std::size_t active = 0;
struct DisplayRow {
    std::wstring rule, line, column, context;
};
struct Completed {
    sw::Result result;
    std::vector<DisplayRow> rows;
    std::vector<sw::Rule> rules;
    std::wstring file, dict;
    sw::Options options;
    std::size_t column = 0;
    bool selection = false;
    std::uint64_t revision = 0;
    std::string error;
};
std::mutex pendingMutex;
std::unique_ptr<Completed> pending, current;
LRESULT sci(HWND h, UINT message, WPARAM w = 0, LPARAM l = 0) {
    return SendMessageW(h, message, w, l);
}
std::wstring wide(const std::u32string &s) {
    std::wstring out;
    for (auto c : s) {
        if (c <= 0xffff)
            out += static_cast<wchar_t>(c);
        else {
            c -= 0x10000;
            out += static_cast<wchar_t>(0xd800 + (c >> 10));
            out += static_cast<wchar_t>(0xdc00 + (c & 1023));
        }
    }
    return out;
}
std::wstring wide(const std::string &s) {
    return wide(sw::chars(sw::utf8(s)));
}
std::u32string u32(const std::wstring &s) {
    std::u32string out;
    for (std::size_t i = 0; i < s.size(); i++) {
        char32_t c = s[i];
        if (c >= 0xd800 && c <= 0xdbff && i + 1 < s.size()) {
            char32_t d = s[++i];
            if (d >= 0xdc00 && d <= 0xdfff)
                c = 0x10000 + ((c - 0xd800) << 10) + (d - 0xdc00);
            else
                c = 0xfffd;
        }
        out += c;
    }
    return out;
}
void notice(const std::wstring &s, UINT flags = MB_ICONINFORMATION) {
    MessageBoxW(panel ? panel : npp._nppHandle, s.c_str(), Name, MB_OK | flags);
}
void status(const std::wstring &s) {
    if (panel)
        SetDlgItemTextW(panel, IDC_STATUS, s.c_str());
}
HWND view() {
    int i = 0;
    SendMessageW(npp._nppHandle, NPPM_GETCURRENTSCINTILLA, 0, reinterpret_cast<LPARAM>(&i));
    return i == 1 ? npp._scintillaSecondHandle : npp._scintillaMainHandle;
}
UINT_PTR buffer() {
    return static_cast<UINT_PTR>(SendMessageW(npp._nppHandle, NPPM_GETCURRENTBUFFERID, 0, 0));
}
void *doc(HWND h) {
    return reinterpret_cast<void *>(sci(h, SCI_GETDOCPOINTER));
}
bool checked(int id) {
    return panel && IsDlgButtonChecked(panel, id) == BST_CHECKED;
}
void clearIndicators() {
    if (indicator < 0)
        return;
    for (auto h : {npp._scintillaMainHandle, npp._scintillaSecondHandle})
        if (IsWindow(h)) {
            sci(h, SCI_SETINDICATORCURRENT, indicator);
            sci(h, SCI_INDICATORCLEARRANGE, 0, sci(h, SCI_GETLENGTH));
        }
}
void controls() {
    if (!panel)
        return;
    EnableWindow(GetDlgItem(panel, IDC_CHECK), !busy && !rules.empty());
    EnableWindow(GetDlgItem(panel, IDC_SELECTION), !busy && !rules.empty());
    EnableWindow(GetDlgItem(panel, IDC_LOAD), !busy);
    EnableWindow(GetDlgItem(panel, IDC_STOP), busy);
    EnableWindow(GetDlgItem(panel, IDC_EXPORT), valid);
    bool navigation = valid && current && !current->result.matches.empty();
    EnableWindow(GetDlgItem(panel, IDC_PREV), navigation);
    EnableWindow(GetDlgItem(panel, IDC_NEXT), navigation);
}
void invalidate(const wchar_t *reason) {
    revision++;
    cancel.store(true);
    bool wasValid = valid || busy;
    valid = false;
    clearIndicators();
    if (panel) {
        ListView_SetItemCountEx(GetDlgItem(panel, IDC_RESULTS), 0, LVSICF_NOSCROLL);
        if (wasValid)
            status(reason);
    }
    current.reset();
    controls();
}
void failure(const std::exception &e) {
    try {
        status(L"Ошибка: " + wide(std::string(e.what())));
        notice(wide(std::string(e.what())), MB_ICONERROR);
    } catch (...) {
        notice(L"Не удалось завершить операцию.", MB_ICONERROR);
    }
}
struct Handle {
    HANDLE h = INVALID_HANDLE_VALUE;
    ~Handle() {
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
    }
};
std::string readFile(const std::wstring &path) {
    Handle f{CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (f.h == INVALID_HANDLE_VALUE)
        throw sw::Error("Не удалось открыть CSV.");
    LARGE_INTEGER size;
    if (!GetFileSizeEx(f.h, &size) || size.QuadPart < 0 || size.QuadPart > static_cast<LONGLONG>(MaxFile))
        throw sw::Error("CSV должен быть не больше 10 МиБ.");
    std::string bytes(static_cast<std::size_t>(size.QuadPart), '\0');
    DWORD read = 0;
    if (!ReadFile(f.h, bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr) ||
        read != bytes.size())
        throw sw::Error("Не удалось полностью прочитать CSV.");
    return bytes;
}
void writeFile(const std::wstring &path, const std::string &bytes) {
    Handle f{
        CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (f.h == INVALID_HANDLE_VALUE)
        throw sw::Error("Не удалось создать отчёт.");
    DWORD written = 0;
    if (!WriteFile(f.h, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) ||
        written != bytes.size())
        throw sw::Error("Не удалось полностью записать отчёт.");
}
std::wstring fileDialog(bool save) {
    std::vector<wchar_t> path(32768);
    if (save)
        lstrcpyW(path.data(), L"dictionary-search-report.txt");
    OPENFILENAMEW o{};
    o.lStructSize = sizeof(o);
    o.hwndOwner = panel ? panel : npp._nppHandle;
    o.lpstrFile = path.data();
    o.nMaxFile = static_cast<DWORD>(path.size());
    o.lpstrFilter = save ? L"Текстовый отчёт (*.txt)\0*.txt\0\0"
                         : L"Справочник CSV / TSV\0*.csv;*.tsv\0Все файлы\0*.*\0\0";
    o.lpstrDefExt = save ? L"txt" : L"csv";
    o.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (save ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o))
        return path.data();
    return {};
}
// CSV живёт только в памяти. Не сохраняем справочник или пути в настройках Notepad++.
struct Import {
    std::string bytes;
    std::wstring path;
    sw::Dictionary dict;
    std::size_t column = 0;
    bool ready = false;
};
void importPreview(HWND h, Import &data) {
    data.ready = false;
    EnableWindow(GetDlgItem(h, IDOK), FALSE);
    SetDlgItemTextW(h, IDC_PREVIEW, L"");
    try {
        int enc = static_cast<int>(SendDlgItemMessageW(h, IDC_ENCODING, CB_GETCURSEL, 0, 0));
        sw::Text decoded;
        if (enc == 1)
            decoded = sw::cp1251(data.bytes);
        else if (enc == 2)
            decoded = sw::utf16(data.bytes);
        else if (enc == 3)
            decoded = sw::utf16(data.bytes, true);
        else
            decoded = sw::utf8(data.bytes, true);
        auto text = sw::chars(decoded);
        int d = static_cast<int>(SendDlgItemMessageW(h, IDC_DELIMITER, CB_GETCURSEL, 0, 0));
        char32_t delim = d == 1 ? U';' : d == 2 ? U',' : d == 3 ? U'\t' : d == 4 ? 0 : sw::delimiter(text);
        auto rows = sw::csv(text, delim);
        BOOL translated = FALSE;
        UINT col = GetDlgItemInt(h, IDC_COLUMN, &translated, FALSE);
        if (!translated || col < 1 || col > 500)
            throw sw::Error("Укажите номер колонки от 1 до 500.");
        data.column = col - 1;
        std::wstring preview;
        for (std::size_t i = 0; i < std::min<std::size_t>(rows.size(), 12); i++) {
            preview += L"Строка " + std::to_wstring(rows[i].line) + L": ";
            for (std::size_t j = 0; j < std::min<std::size_t>(rows[i].cells.size(), 8); j++) {
                if (j)
                    preview += L"  |  ";
                preview += L"[" + std::to_wstring(j + 1) + L"] " + wide(sw::visible(rows[i].cells[j], 100));
            }
            if (rows[i].cells.size() > 8)
                preview += L" …";
            preview += L"\r\n";
        }
        SetDlgItemTextW(h, IDC_PREVIEW, preview.c_str());
        data.dict = sw::dictionary(rows, data.column, IsDlgButtonChecked(h, IDC_HEADER) == BST_CHECKED);
        data.ready = true;
        EnableWindow(GetDlgItem(h, IDOK), TRUE);
        std::wstring msg = L"Правил: " + std::to_wstring(data.dict.rules.size()) + L". Дубликатов: " +
                           std::to_wstring(data.dict.duplicates) + L". Пустых: " +
                           std::to_wstring(data.dict.blank) + L". Необычных пробелов/символов: " +
                           std::to_wstring(data.dict.unusual) + L". Разделитель: " +
                           (!delim ? L"одна колонка" : delim == U'\t' ? L"табуляция" : wide(std::u32string(1, delim))) + L".";
        SetDlgItemTextW(h, IDC_IMPORT_STATUS, msg.c_str());
    } catch (const std::exception &e) {
        SetDlgItemTextW(h, IDC_IMPORT_STATUS, wide(std::string(e.what())).c_str());
    }
}
INT_PTR CALLBACK importProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    auto *data = reinterpret_cast<Import *>(GetWindowLongPtrW(h, DWLP_USER));
    try {
        switch (msg) {
        case WM_INITDIALOG: {
            data = reinterpret_cast<Import *>(l);
            SetWindowLongPtrW(h, DWLP_USER, l);
            for (auto s : {L"UTF-8", L"Windows-1251", L"UTF-16 LE", L"UTF-16 BE"})
                SendDlgItemMessageW(h, IDC_ENCODING, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
            for (auto s : {L"Автоматически", L"Точка с запятой ;", L"Запятая ,", L"Табуляция", L"Одна колонка"})
                SendDlgItemMessageW(h, IDC_DELIMITER, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
            int enc = data->bytes.compare(0, 2, "\xff\xfe") == 0   ? 2
                      : data->bytes.compare(0, 2, "\xfe\xff") == 0 ? 3
                                                                   : 0;
            SendDlgItemMessageW(h, IDC_ENCODING, CB_SETCURSEL, enc, 0);
            SendDlgItemMessageW(h, IDC_DELIMITER, CB_SETCURSEL, 0, 0);
            CheckDlgButton(h, IDC_HEADER, BST_CHECKED);
            SetDlgItemInt(h, IDC_COLUMN, 1, FALSE);
            SendDlgItemMessageW(h, IDC_COLUMN, EM_SETLIMITTEXT, 3, 0);
            SetDlgItemTextW(h, IDC_PATH, data->path.c_str());
            SendMessageW(npp._nppHandle, NPPM_DARKMODESUBCLASSANDTHEME, NppDarkMode::dmfInit,
                         reinterpret_cast<LPARAM>(h));
            importPreview(h, *data);
            return TRUE;
        }
        case WM_COMMAND:
            if (!data)
                return FALSE;
            if (LOWORD(w) == IDCANCEL) {
                EndDialog(h, IDCANCEL);
                return TRUE;
            }
            if (LOWORD(w) == IDOK) {
                importPreview(h, *data);
                if (data->ready)
                    EndDialog(h, IDOK);
                return TRUE;
            }
            if (HIWORD(w) == CBN_SELCHANGE || LOWORD(w) == IDC_HEADER ||
                (LOWORD(w) == IDC_COLUMN && HIWORD(w) == EN_CHANGE)) {
                KillTimer(h, 1);
                SetTimer(h, 1, 200, nullptr);
                return TRUE;
            }
            break;
        case WM_TIMER:
            KillTimer(h, 1);
            if (data)
                importPreview(h, *data);
            return TRUE;
        case WM_DESTROY:
            KillTimer(h, 1);
            return TRUE;
        }
    } catch (...) {
        SetDlgItemTextW(h, IDC_IMPORT_STATUS, L"Не удалось обработать CSV.");
        EnableWindow(GetDlgItem(h, IDOK), FALSE);
    }
    return FALSE;
}
void ensurePanel();
void load() {
    ensurePanel();
    if (busy)
        return;
    auto path = fileDialog(false);
    if (path.empty())
        return;
    Import data;
    data.path = path;
    data.bytes = readFile(path);
    if (DialogBoxParamW(module, MAKEINTRESOURCEW(IDD_IMPORT), panel, importProc,
                        reinterpret_cast<LPARAM>(&data)) != IDOK)
        return;
    invalidate(L"Справочник заменён. Выполните проверку заново.");
    rules = std::move(data.dict.rules);
    dictionaryPath = path;
    dictionaryColumn = data.column;
    std::wstring info = L"Правил: " + std::to_wstring(rules.size()) + L" · колонка " +
                        std::to_wstring(dictionaryColumn + 1) + L" · " + dictionaryPath;
    SetDlgItemTextW(panel, IDC_INFO, info.c_str());
    status(L"Справочник загружен. Пробелы сохранены буквально.");
    controls();
}
// Scintilla хранит UTF-16-файлы в UTF-8. Для ANSI учитываем charset стиля редактора.
UINT documentCodePage(HWND h) {
    UINT cp = static_cast<UINT>(sci(h, SCI_GETCODEPAGE));
    if (cp)
        return cp;
    CHARSETINFO info{};
    auto cs = static_cast<DWORD>(sci(h, SCI_STYLEGETCHARACTERSET, STYLE_DEFAULT));
    if (cs != DEFAULT_CHARSET &&
        TranslateCharsetInfo(reinterpret_cast<DWORD *>(static_cast<UINT_PTR>(cs)), &info, TCI_SRCCHARSET))
        return info.ciACP;
    return GetACP();
}
sw::Text decodeDocument(const std::string &s, UINT cp) {
    if (cp == CP_UTF8)
        return sw::utf8(s);
    if (cp == 1251)
        return sw::cp1251(s);
    sw::Text text;
    text.reserve(s.size());
    for (std::size_t i = 0; i < s.size();) {
        auto begin = i;
        int n = IsDBCSLeadByteEx(cp, static_cast<BYTE>(s[i])) ? 2 : 1;
        if (i + n > s.size())
            throw sw::Error("Оборванный символ в кодировке документа.");
        wchar_t out[2]{};
        int count = MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, s.data() + i, n, out, 2);
        if (count <= 0)
            throw sw::Error("Не удалось прочитать кодировку документа. Преобразуйте документ в UTF-8 "
                            "средствами Notepad++.");
        i += n;
        char32_t c = out[0];
        if (count == 2 && c >= 0xd800 && c <= 0xdbff)
            c = 0x10000 + ((c - 0xd800) << 10) + (out[1] - 0xdc00);
        else if (count != 1)
            throw sw::Error("Неподдерживаемая кодировка документа. Используйте UTF-8.");
        text.push_back({c, begin, i});
    }
    return text;
}
std::wstring currentName() {
    std::vector<wchar_t> name(32768);
    SendMessageW(npp._nppHandle, NPPM_GETFULLCURRENTPATH, name.size(), reinterpret_cast<LPARAM>(name.data()));
    return name.data();
}
void buildRows(Completed &done, const sw::Text &text) {
    std::vector<std::size_t> lineUnits{0};
    for (std::size_t i = 0; i < text.size(); i++) {
        if (i % 4096 == 0 && cancel.load())
            throw sw::Cancelled();
        if (text[i].ch == U'\n' || (text[i].ch == U'\r' && (i + 1 == text.size() || text[i + 1].ch != U'\n')))
            lineUnits.push_back(i + 1);
    }
    for (const auto &m : done.result.matches) {
        if (cancel.load())
            throw sw::Cancelled();
        auto a =
            static_cast<std::size_t>(std::lower_bound(text.begin(), text.end(), m.begin,
                                                      [](auto u, std::size_t b) { return u.begin < b; }) -
                                     text.begin());
        auto b =
            static_cast<std::size_t>(std::lower_bound(text.begin(), text.end(), m.end,
                                                      [](auto u, std::size_t p) { return u.begin < p; }) -
                                     text.begin());
        auto lineIt = std::upper_bound(lineUnits.begin(), lineUnits.end(), a);
        auto ln = static_cast<std::size_t>(lineIt - lineUnits.begin());
        auto col = a - lineUnits[ln - 1] + 1;
        std::u32string context;
        auto start = a > 40 ? a - 40 : 0, end = std::min(text.size(), b + 40);
        if (start)
            context += U'…';
        for (auto i = start; i < end && context.size() < 350; i++) {
            if (i == a)
                context += U'⟦';
            auto c = text[i].ch;
            context += c == U'\n' ? U'↵' : c == U'\r' ? U'␍' : c == U'\t' ? U'⇥' : c;
            if (i + 1 == b)
                context += U'⟧';
        }
        if (end < text.size() || b - a > 270)
            context += U'…';
        done.rows.push_back({wide(sw::visible(done.rules[m.rule].value, 200)), std::to_wstring(ln),
                             std::to_wstring(col), wide(context)});
    }
}
void configureIndicator() {
    if (indicator < 0)
        return;
    bool dark = SendMessageW(npp._nppHandle, NPPM_ISDARKMODEENABLED, 0, 0) != 0;
    for (auto h : {npp._scintillaMainHandle, npp._scintillaSecondHandle}) {
        sci(h, SCI_INDICSETSTYLE, indicator, INDIC_ROUNDBOX);
        sci(h, SCI_INDICSETFORE, indicator, dark ? RGB(255, 195, 70) : RGB(218, 105, 0));
        sci(h, SCI_INDICSETALPHA, indicator, dark ? 65 : 45);
        sci(h, SCI_INDICSETOUTLINEALPHA, indicator, 220);
        sci(h, SCI_INDICSETUNDER, indicator, TRUE);
    }
}
void start(bool selection) {
    ensurePanel();
    if (busy)
        return;
    if (rules.empty()) {
        notice(L"Сначала загрузите справочник CSV.");
        return;
    }
    HWND h = view();
    auto length = sci(h, SCI_GETLENGTH);
    if (length <= 0) {
        notice(L"Открытая вкладка пуста.");
        return;
    }
    if (length > static_cast<LRESULT>(MaxDocument))
        throw sw::Error("Документ больше 16 МиБ. Проверьте меньший файл.");
    std::size_t begin = 0, end = static_cast<std::size_t>(length);
    if (selection) {
        if (sci(h, SCI_GETSELECTIONS) != 1 || sci(h, SCI_SELECTIONISRECTANGLE)) {
            notice(L"Выберите один обычный фрагмент текста. Множественное и прямоугольное выделение не "
                   L"поддерживаются.");
            return;
        }
        begin = static_cast<std::size_t>(sci(h, SCI_GETSELECTIONSTART));
        end = static_cast<std::size_t>(sci(h, SCI_GETSELECTIONEND));
        if (begin == end) {
            notice(L"Сначала выделите текст.");
            return;
        }
    }
    std::string bytes(static_cast<std::size_t>(length) + 1, '\0');
    auto copied = sci(h, SCI_GETTEXT, bytes.size(), reinterpret_cast<LPARAM>(bytes.data()));
    if (copied != length)
        throw sw::Error("Не удалось получить полный текст вкладки.");
    bytes.resize(static_cast<std::size_t>(length));
    auto cp = documentCodePage(h);
    auto options = sw::Options{checked(IDC_CASE), checked(IDC_NORMALIZE)};
    auto snapshot = rules;
    auto file = currentName();
    auto dict = dictionaryPath;
    auto col = dictionaryColumn;
    invalidate(L"Выполняется проверка…");
    if (worker.joinable())
        worker.join();
    finished.store(false);
    cancel.store(false);
    busy = true;
    jobView = h;
    jobDoc = doc(h);
    jobBuffer = buffer();
    auto generation = revision;
    controls();
    status(L"Проверка в фоне… Можно остановить кнопкой «Остановить».");
    SetTimer(panel, 2, 100, nullptr);
    try {
        worker = std::thread([bytes = std::move(bytes), snapshot = std::move(snapshot), options, cp, begin,
                              end, selection, generation, file = std::move(file), dict = std::move(dict),
                              col]() mutable {
            auto done = std::make_unique<Completed>();
            done->revision = generation;
            try {
                auto text = decodeDocument(bytes, cp);
                if (cancel.load())
                    throw sw::Cancelled();
                sw::Text range;
                for (auto u : text)
                    if (u.begin >= begin && u.end <= end)
                        range.push_back(u);
                done->result = sw::search(range, snapshot, options, &cancel);
                done->rules = std::move(snapshot);
                done->file = std::move(file);
                done->dict = std::move(dict);
                done->options = options;
                done->selection = selection;
                done->column = col;
                buildRows(*done, text);
            } catch (const std::exception &e) {
                done->error = e.what();
            } catch (...) {
                done->error = "Не удалось завершить проверку.";
            }
            {
                std::lock_guard<std::mutex> lock(pendingMutex);
                pending = std::move(done);
            }
            finished.store(true);
            PostMessageW(panel, Done, 0, 0);
        });
    } catch (...) {
        busy = false;
        KillTimer(panel, 2);
        controls();
        throw;
    }
}
void complete() {
    if (!busy || !finished.load())
        return;
    if (worker.joinable())
        worker.join();
    busy = false;
    KillTimer(panel, 2);
    std::unique_ptr<Completed> result;
    {
        std::lock_guard<std::mutex> lock(pendingMutex);
        result = std::move(pending);
    }
    if (!result || cancel.load() || result->revision != revision || buffer() != jobBuffer ||
        doc(view()) != jobDoc) {
        controls();
        return;
    }
    if (!result->error.empty()) {
        status(L"Проверка не завершена: " + wide(result->error));
        controls();
        return;
    }
    current = std::move(result);
    valid = true;
    active = 0;
    configureIndicator();
    if (indicator >= 0) {
        sci(jobView, SCI_SETINDICATORCURRENT, indicator);
        for (const auto &m : current->result.matches)
            sci(jobView, SCI_INDICATORFILLRANGE, m.begin, m.end - m.begin);
    }
    ListView_SetItemCountEx(GetDlgItem(panel, IDC_RESULTS), static_cast<int>(current->rows.size()),
                            LVSICF_NOSCROLL);
    InvalidateRect(GetDlgItem(panel, IDC_RESULTS), nullptr, TRUE);
    const auto &r = current->result;
    auto count = std::count_if(r.counts.begin(), r.counts.end(), [](auto n) { return n > 0; });
    std::wstring msg = L"Совпадений: " + std::to_wstring(r.total) + L" · правил: " + std::to_wstring(count) +
                       L" · поиск: " + std::to_wstring(static_cast<long long>(r.milliseconds)) + L" мс.";
    if (r.total > r.matches.size())
        msg += L" Подсветка и детали: первые 10 000. Все количества — в отчёте.";
    if (indicator < 0)
        msg += L" Подсветка недоступна: Notepad++ не выделил индикатор.";
    status(msg);
    controls();
}
void jump(std::size_t index) {
    if (!valid || !current || index >= current->result.matches.size())
        return;
    if (buffer() != jobBuffer || doc(view()) != jobDoc) {
        invalidate(L"Вкладка изменилась. Выполните проверку заново.");
        return;
    }
    active = index;
    auto m = current->result.matches[index];
    HWND h = view();
    auto line = sci(h, SCI_LINEFROMPOSITION, m.begin);
    sci(h, SCI_ENSUREVISIBLE, line);
    sci(h, SCI_ENSUREVISIBLE, sci(h, SCI_LINEFROMPOSITION, m.end));
    sci(h, SCI_SETSEL, m.begin, m.end);
    sci(h, SCI_SCROLLCARET);
    ListView_SetItemState(GetDlgItem(panel, IDC_RESULTS), static_cast<int>(index),
                          LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_EnsureVisible(GetDlgItem(panel, IDC_RESULTS), static_cast<int>(index), FALSE);
    SetFocus(h);
}
void next() {
    if (valid && current && !current->rows.empty())
        jump((active + 1) % current->rows.size());
}
void previous() {
    if (valid && current && !current->rows.empty())
        jump((active + current->rows.size() - 1) % current->rows.size());
}
void clear() {
    invalidate(L"Результаты и подсветка очищены. Справочник остаётся загруженным.");
    status(L"Результаты и подсветка очищены. Справочник остаётся загруженным.");
}
void exportReport() {
    if (!valid || !current)
        return;
    auto path = fileDialog(true);
    if (path.empty())
        return;
    const auto &r = *current;
    std::wstring out = L"DICTIONARY SEARCH 0.2.0 — ОТЧЁТ\r\n";
    SYSTEMTIME now{};
    GetLocalTime(&now);
    out += L"Дата (местное время): " + std::to_wstring(now.wYear) + L"-" + std::to_wstring(now.wMonth) +
           L"-" + std::to_wstring(now.wDay) + L" " + std::to_wstring(now.wHour) + L":" +
           std::to_wstring(now.wMinute) + L"\r\nДокумент: " + r.file + L"\r\nСправочник: " + r.dict +
           L"\r\nКолонка CSV: " + std::to_wstring(r.column + 1) + L"\r\nОбласть: " +
           (r.selection ? L"выделение" : L"вся вкладка") + L"\r\nРегистр: " +
           (r.options.sensitive ? L"учитывается" : L"не учитывается") + L"\r\nНормализация пробелов: " +
           (r.options.normalize ? L"включена" : L"выключена") + L"\r\nВсего совпадений: " +
           std::to_wstring(r.result.total) + L"\r\n\r\nПРАВИЛА (все количества)\r\n";
    for (std::size_t i = 0; i < r.rules.size(); i++)
        if (r.result.counts[i]) {
            out += wide(sw::visible(r.rules[i].value, sw::MaxRuleChars)) + L" | " +
                   std::to_wstring(r.result.counts[i]) + L" | строки CSV: ";
            for (auto ln : r.rules[i].lines)
                out += std::to_wstring(ln) + L" ";
            out += L"\r\n";
        }
    out += L"\r\nВХОЖДЕНИЯ (до 10 000; позиции — символы, табуляция считается одним символом)\r\n";
    for (const auto &row : r.rows)
        out +=
            row.rule + L" | строка " + row.line + L", символ " + row.column + L" | " + row.context + L"\r\n";
    out += L"\r\nHTML проверяется как исходный код. Пробелы по краям правил не удаляются.\r\n";
    writeFile(path, "\xef\xbb\xbf" + sw::toUtf8(u32(out)));
    status(L"Отчёт сохранён: " + path);
}
void help() {
    notice(L"Dictionary Search 0.2.0\n\n1. Загрузите CSV, выберите кодировку и колонку. Если заголовка нет — "
           L"снимите флажок.\n2. Откройте текст или HTML во вкладке Notepad++.\n3. Нажмите «Проверить "
           L"вкладку» или «Выделение».\n4. Двойной щелчок по результату — переход к совпадению.\n\nПробелы "
           L"буквальные: « ад » не найдётся в «администрация», «ад!» или в начале строки без пробела. «бой» "
           L"найдётся в «разбойник».\n\nHTML проверяется как исходный код, включая теги и атрибуты.\nПо "
           L"умолчанию регистр не учитывается; «е» и «ё» различаются.\nНормализация пробелов — отдельный "
           L"флажок.\nТема панели следует настройке Notepad++.\n\nПосле правки, замены справочника или смены "
           L"вкладки нужна новая проверка.\nCSV и текст не отправляются в сеть и не сохраняются плагином. "
           L"Отчёт сохраняется только по вашей команде.\n\nЛимиты: CSV 10 МиБ, документ 16 МиБ, 100 000 "
           L"правил / 1 млн символов. Детали и подсветка — до 10 000 вхождений, счётчики — все (до 20 "
           L"млн).\n\nНастроить горячие клавиши: Параметры → Горячие клавиши → Plugin commands.");
}
int px(HWND h, int n) {
    HDC dc = GetDC(h);
    int dpi = dc ? GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc)
        ReleaseDC(h, dc);
    return MulDiv(n, dpi, 96);
}
void layout(HWND h) {
    RECT r{};
    GetClientRect(h, &r);
    const int right = static_cast<int>(r.right), bottom = static_cast<int>(r.bottom);
    const int m = px(h, 8), gap = px(h, 6), height = px(h, 27);
    int x = m, y = m;
    auto place = [&](int id, int width) {
        int w = px(h, width);
        if (x + w > right - m && x > m) {
            x = m;
            y += height + gap;
        }
        MoveWindow(GetDlgItem(h, id), x, y, std::min(w, std::max(20, right - 2 * m)), height, TRUE);
        x += w + gap;
    };
    place(IDC_LOAD, 122);
    place(IDC_CHECK, 145);
    place(IDC_SELECTION, 98);
    place(IDC_STOP, 98);
    place(IDC_PREV, 32);
    place(IDC_NEXT, 32);
    place(IDC_EXPORT, 105);
    place(IDC_CLEAR, 90);
    place(IDC_SWHELP, 85);
    y += height + gap;
    x = m;
    place(IDC_CASE, 175);
    place(IDC_NORMALIZE, 370);
    y += height + gap;
    MoveWindow(GetDlgItem(h, IDC_INFO), m, y, std::max(1, right - 2 * m), px(h, 20), TRUE);
    y += px(h, 23);
    MoveWindow(GetDlgItem(h, IDC_STATUS), m, y, std::max(1, right - 2 * m), px(h, 38), TRUE);
    y += px(h, 41);
    MoveWindow(GetDlgItem(h, IDC_RESULTS), m, y, std::max(1, right - 2 * m),
               std::max(px(h, 60), bottom - y - m), TRUE);
    HWND list = GetDlgItem(h, IDC_RESULTS);
    ListView_SetColumnWidth(list, 0, px(h, 170));
    ListView_SetColumnWidth(list, 1, px(h, 65));
    ListView_SetColumnWidth(list, 2, px(h, 75));
    ListView_SetColumnWidth(list, 3, std::max(px(h, 250), right - 2 * m - px(h, 330)));
}
INT_PTR CALLBACK panelProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    try {
        switch (msg) {
        case WM_INITDIALOG: {
            panel = h;
            HWND list = GetDlgItem(h, IDC_RESULTS);
            ListView_SetExtendedListViewStyle(list,
                                              LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
            int i = 0;
            for (auto s : {L"Правило (␠ = пробел)", L"Строка", L"Символ", L"Контекст"}) {
                LVCOLUMNW c{};
                c.mask = LVCF_TEXT | LVCF_WIDTH;
                c.pszText = const_cast<wchar_t *>(s);
                c.cx = 150;
                ListView_InsertColumn(list, i++, &c);
            }
            layout(h);
            controls();
            return TRUE;
        }
        case WM_SIZE:
            layout(h);
            return TRUE;
        case Done:
            complete();
            return TRUE;
        case WM_TIMER:
            if (w == 2)
                complete();
            return TRUE;
        case WM_CLOSE:
            SendMessageW(npp._nppHandle, NPPM_DMMHIDE, 0, reinterpret_cast<LPARAM>(h));
            return TRUE;
        case WM_COMMAND:
            switch (LOWORD(w)) {
            case IDC_LOAD:
                load();
                break;
            case IDC_CHECK:
                start(false);
                break;
            case IDC_SELECTION:
                start(true);
                break;
            case IDC_STOP:
                invalidate(L"Проверка остановлена. Новый результат не сформирован.");
                status(L"Проверка остановлена. Новый результат не сформирован.");
                break;
            case IDC_CASE:
            case IDC_NORMALIZE:
                invalidate(L"Настройки изменились. Выполните проверку заново.");
                break;
            case IDC_PREV:
                previous();
                break;
            case IDC_NEXT:
                next();
                break;
            case IDC_EXPORT:
                exportReport();
                break;
            case IDC_CLEAR:
                clear();
                break;
            case IDC_SWHELP:
                help();
                break;
            default:
                return FALSE;
            }
            return TRUE;
        case WM_NOTIFY: {
            auto *nm = reinterpret_cast<NMHDR *>(l);
            if (nm->idFrom != IDC_RESULTS)
                return FALSE;
            if (nm->code == LVN_GETDISPINFOW) {
                auto *di = reinterpret_cast<NMLVDISPINFOW *>(l);
                if ((di->item.mask & LVIF_TEXT) && valid && current && di->item.iItem >= 0 &&
                    static_cast<std::size_t>(di->item.iItem) < current->rows.size()) {
                    const auto &r = current->rows[di->item.iItem];
                    const std::wstring *text = di->item.iSubItem == 0   ? &r.rule
                                               : di->item.iSubItem == 1 ? &r.line
                                               : di->item.iSubItem == 2 ? &r.column
                                                                        : &r.context;
                    lstrcpynW(di->item.pszText, text->c_str(), di->item.cchTextMax);
                }
                return TRUE;
            }
            if (nm->code == NM_DBLCLK) {
                auto *a = reinterpret_cast<NMITEMACTIVATE *>(l);
                if (a->iItem >= 0)
                    jump(static_cast<std::size_t>(a->iItem));
                return TRUE;
            }
            if (nm->code == LVN_KEYDOWN) {
                auto *key = reinterpret_cast<NMLVKEYDOWN *>(l);
                if (key->wVKey == VK_RETURN) {
                    auto i = ListView_GetNextItem(GetDlgItem(h, IDC_RESULTS), -1, LVNI_SELECTED);
                    if (i >= 0)
                        jump(static_cast<std::size_t>(i));
                    return TRUE;
                }
            }
            if (nm->code == LVN_ITEMCHANGED) {
                auto *lv = reinterpret_cast<NMLISTVIEW *>(l);
                if (lv->iItem >= 0 && (lv->uNewState & LVIS_SELECTED))
                    active = static_cast<std::size_t>(lv->iItem);
                return TRUE;
            }
            break;
        }
        }
    } catch (const std::exception &e) {
        failure(e);
    } catch (...) {
        status(L"Не удалось выполнить операцию.");
    }
    return FALSE;
}
void ensurePanel() {
    if (panel) {
        SendMessageW(npp._nppHandle, NPPM_DMMSHOW, 0, reinterpret_cast<LPARAM>(panel));
        return;
    }
    INITCOMMONCONTROLSEX init{sizeof(init), ICC_LISTVIEW_CLASSES};
    InitCommonControlsEx(&init);
    HWND h = CreateDialogParamW(module, MAKEINTRESOURCEW(IDD_PANEL), npp._nppHandle, panelProc, 0);
    if (!h)
        throw sw::Error("Не удалось создать панель плагина.");
    panel = h;
    DockedWidgetData data{};
    data.hClient = h;
    data.pszName = Name;
    data.dlgID = 0;
    data.uMask = DWS_DF_CONT_BOTTOM;
    data.pszModuleName = L"DictionarySearch.dll";
    SendMessageW(npp._nppHandle, NPPM_DMMREGASDCKDLG, 0, reinterpret_cast<LPARAM>(&data));
    SendMessageW(npp._nppHandle, NPPM_MODELESSDIALOG, MODELESSDIALOGADD, reinterpret_cast<LPARAM>(h));
    int id = 0;
    if (SendMessageW(npp._nppHandle, NPPM_ALLOCATEINDICATOR, 1, reinterpret_cast<LPARAM>(&id)))
        indicator = id;
    configureIndicator();
    SendMessageW(npp._nppHandle, NPPM_DMMSHOW, 0, reinterpret_cast<LPARAM>(h));
}
void safe(void (*fn)()) {
    try {
        fn();
    } catch (const std::exception &e) {
        failure(e);
    } catch (...) {
        notice(L"Не удалось выполнить команду.", MB_ICONERROR);
    }
}
void menuPanel() {
    safe(ensurePanel);
}
void menuLoad() {
    safe(load);
}
void menuCheck() {
    safe([] { start(false); });
}
void menuSelection() {
    safe([] { start(true); });
}
void menuNext() {
    safe(next);
}
void menuPrevious() {
    safe(previous);
}
void menuClear() {
    safe(clear);
}
void menuExport() {
    safe(exportReport);
}
void menuHelp() {
    safe(help);
}
void initFunctions() {
    const wchar_t *names[] = {L"Панель результатов",
                              L"Загрузить справочник CSV…",
                              L"Проверить открытую вкладку",
                              L"Проверить выделение",
                              L"Следующее совпадение",
                              L"Предыдущее совпадение",
                              L"Очистить подсветку и результаты",
                              L"Сохранить отчёт TXT…",
                              L"Справка"};
    PFUNCPLUGINCMD commands[] = {menuPanel,    menuLoad,  menuCheck,  menuSelection, menuNext,
                                 menuPrevious, menuClear, menuExport, menuHelp};
    for (int i = 0; i < 9; i++) {
        lstrcpynW(functions[i]._itemName, names[i], menuItemSize);
        functions[i]._pFunc = commands[i];
    }
    functions[2]._pShKey = &checkKey;
}
void shutdown() {
    shuttingDown = true;
    cancel.store(true);
    if (worker.joinable())
        worker.join();
    busy = false;
    {
        std::lock_guard<std::mutex> lock(pendingMutex);
        pending.reset();
    }
    current.reset();
    if (panel) {
        KillTimer(panel, 2);
        SendMessageW(npp._nppHandle, NPPM_MODELESSDIALOG, MODELESSDIALOGREMOVE,
                     reinterpret_cast<LPARAM>(panel));
    }
    clearIndicators();
}
} // namespace
BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        module = h;
        DisableThreadLibraryCalls(h);
    }
    return TRUE;
}
extern "C" __declspec(dllexport) BOOL isUnicode() {
    return TRUE;
}
extern "C" __declspec(dllexport) const wchar_t *getName() {
    return Name;
}
extern "C" __declspec(dllexport) void setInfo(NppData data) {
    npp = data;
}
extern "C" __declspec(dllexport) FuncItem *getFuncsArray(int *count) {
    static bool initialized = false;
    if (!initialized) {
        initFunctions();
        initialized = true;
    }
    *count = 9;
    return functions;
}
extern "C" __declspec(dllexport) LRESULT messageProc(UINT, WPARAM, LPARAM) {
    return TRUE;
}
extern "C" __declspec(dllexport) void beNotified(SCNotification *note) {
    if (!note || shuttingDown)
        return;
    try {
        switch (note->nmhdr.code) {
        case NPPN_SHUTDOWN:
            shutdown();
            break;
        case NPPN_BUFFERACTIVATED:
            // Focus can produce a repeated activation for the same buffer.
            if (panel && (busy || valid) && (note->nmhdr.idFrom != jobBuffer || doc(view()) != jobDoc))
                invalidate(L"Открыта другая вкладка. Выполните проверку заново.");
            else if (panel && !busy && !valid)
                clearIndicators();
            break;
        case NPPN_FILEBEFORECLOSE:
            if ((busy || valid) && note->nmhdr.idFrom == jobBuffer)
                invalidate(L"Проверяемая вкладка закрыта.");
            break;
        case SCN_MODIFIED:
            if ((busy || valid) && (note->modificationType & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT)) &&
                (note->nmhdr.hwndFrom == npp._scintillaMainHandle ||
                 note->nmhdr.hwndFrom == npp._scintillaSecondHandle) &&
                doc(static_cast<HWND>(note->nmhdr.hwndFrom)) == jobDoc)
                invalidate(L"Текст изменился. Выполните проверку заново.");
            break;
        case NPPN_GLOBALMODIFIED:
            // Replace All suppresses individual SCN_MODIFIED notifications.
            // This notification carries BufferID in hwndFrom, not idFrom.
            if ((busy || valid) && reinterpret_cast<UINT_PTR>(note->nmhdr.hwndFrom) == jobBuffer)
                invalidate(L"Текст изменился. Выполните проверку заново.");
            break;
        case NPPN_DARKMODECHANGED:
            configureIndicator();
            if (panel)
                InvalidateRect(panel, nullptr, TRUE);
            break;
        default:
            break;
        }
    } catch (...) {
        cancel.store(true);
        valid = false;
    }
}
