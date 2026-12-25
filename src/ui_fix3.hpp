#pragma once
// [fix3] Pure logic for the FIX3 round of the Linux browser (no GTK).
//
// Item 4: which tab was selected when the browser closed. It is kept as one extra line "sel <n>" at the END of the saved
// session file (open-tabs.txt). <n> is the position of the tab in the order the session is read back (pinned tabs first,
// see port_common.hpp load_open_session). Older builds read every line as an address and skip a line that is none, so a
// file with this line still loads there; a file without the line (every older file) still loads here and selects tab 1.
// Item 5: whether a page address is an offline reading copy. Item 6 (none): nothing here.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

namespace horeyeus::fix3 {

constexpr size_t kSessionFileMaxBytes = 2u * 1024u * 1024u;  // 100 tabs of at most 4096 bytes fit well inside

// "sel 3\n"
inline std::string selected_line(size_t index) { return "sel " + std::to_string(index) + "\n"; }

// The selected position written in `text` (a whole session file), or nothing when there is no valid "sel <n>" line or it
// points past the `tab_count` tabs that were loaded. Only one to three plain digits are accepted; the first valid line wins.
inline std::optional<size_t> parse_selected(const std::string& text, size_t tab_count) {
    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(pos, end - pos);
        pos = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.rfind("sel ", 0) != 0) continue;
        const std::string digits = line.substr(4);
        if (digits.empty() || digits.size() > 3) continue;
        bool ok = true;
        for (char c : digits) if (c < '0' || c > '9') ok = false;
        if (!ok) continue;
        const size_t n = static_cast<size_t>(std::stoul(digits));
        if (n < tab_count) return n;
        return std::nullopt;
    }
    return std::nullopt;
}

// Position of the tab with this id in the session order (the ids of the tabs that are saved, in file order).
inline std::optional<size_t> selected_position(const std::vector<uint64_t>& order, uint64_t tab_id) {
    for (size_t i = 0; i < order.size(); ++i) if (order[i] == tab_id) return i;
    return std::nullopt;
}

// Adds the "sel" line to an existing session file. Nothing is created: when the file is not there (the setting is off, or
// there was nothing to keep) no selection is written either.
inline bool append_selected(const std::string& path, size_t index) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) return false;
    std::ofstream out(path, std::ios::binary | std::ios::app);
    if (!out) return false;
    out << selected_line(index);
    return static_cast<bool>(out);
}

// The selected position stored in a session file (capped read), see parse_selected.
inline std::optional<size_t> read_selected(const std::string& path, size_t tab_count) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    std::string text(kSessionFileMaxBytes, '\0');
    in.read(text.data(), static_cast<std::streamsize>(text.size()));
    text.resize(static_cast<size_t>(in.gcount()));
    return parse_selected(text, tab_count);
}

}  // namespace horeyeus::fix3
