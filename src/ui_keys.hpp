// Pure logic for the address-bar, keyboard, find-bar and share wiring in browser_ui.cpp (no GTK, unit-tested in
// tests/test_logic_b.inc).
#pragma once

#include "find_options.hpp"

#include <cctype>
#include <string>

namespace horeyeus {

// [keys] find bar: the count label. `counted` is false from the moment a search is started until WebKit reports the
// number of matches ("found-text" / "counted-matches" / "failed-to-find-text"); the label stays empty meanwhile instead of
// claiming "No matches" for a page that has not been counted yet.
inline std::string find_label_text(bool counted, unsigned current, unsigned total) {
    if (!counted) return "";
    return find_count_label(current, total);
}

// [keys] find bar: the 1-based match index after Next / Previous, wrapping around. total 0 keeps the index at 0.
inline unsigned find_step_index(unsigned current, unsigned total, bool forward) {
    if (total == 0) return 0;
    if (forward) return current >= total ? 1 : current + 1;
    return current <= 1 ? total : current - 1;
}

// [keys] find bar: the match count WebKit reports (guint; G_MAXUINT = "more than the maximum / unknown") turned into a
// usable total. Returns false when the count is unknown and the previous total should stay.
inline bool find_total_from_webkit(unsigned reported, unsigned* total) {
    if (reported == 0xFFFFFFFFu) return false;
    *total = reported;
    return true;
}

// [keys] B40: Ctrl+Enter in the address bar. A single word of letters, digits and hyphens ("example") becomes
// "https://www.example.com"; anything with a dot, a space or another character is left alone (returns ""). A word may
// not start or end with a hyphen and is at most 63 characters (one DNS label). The host is lower-cased.
inline std::string complete_dotcom(const std::string& typed) {
    size_t b = 0, e = typed.size();
    while (b < e && std::isspace(static_cast<unsigned char>(typed[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(typed[e - 1]))) --e;
    if (b == e || e - b > 63) return "";
    std::string word;
    for (size_t i = b; i < e; ++i) {
        const unsigned char c = static_cast<unsigned char>(typed[i]);
        if (!(std::isalnum(c) && c < 0x80) && c != '-') return "";
        word += static_cast<char>(std::tolower(c));
    }
    if (word.front() == '-' || word.back() == '-') return "";
    return "https://www." + word + ".com";
}

}  // namespace horeyeus
