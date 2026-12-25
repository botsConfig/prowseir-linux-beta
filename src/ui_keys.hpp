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

// [keys] B61: Ctrl+mouse wheel zoom. `acc` collects smooth-scroll deltas (down = positive, as GDK reports them); every
// whole 1.0 is one 10% step. Returns the steps to zoom: positive = zoom in (wheel up, negative delta), negative = out.
// Tiny deltas of touchpads therefore add up instead of firing a step per event; a direction change drops the remainder.
inline int wheel_zoom_steps(double* acc, double delta_y) {
    if ((*acc > 0 && delta_y < 0) || (*acc < 0 && delta_y > 0)) *acc = 0;
    *acc += delta_y;
    int steps = 0;
    while (*acc >= 1.0) { --steps; *acc -= 1.0; }
    while (*acc <= -1.0) { ++steps; *acc += 1.0; }
    if (steps > 5) steps = 5;
    if (steps < -5) steps = -5;
    return steps;
}

// [keys] A95: "[title](url)" for a Markdown link. In the title `[`, `]`, `(`, `)` and the backslash get a backslash,
// control characters become a space, and an empty title falls back to the address. In the address a space, `(`, `)`,
// `<`, `>` and control characters are percent-encoded so the link cannot end early.
inline std::string markdown_link(const std::string& title, const std::string& url) {
    std::string t;
    for (const unsigned char c : title) {
        if (c < 0x20 || c == 0x7f) { if (!t.empty() && t.back() != ' ') t += ' '; continue; }
        if (c == '[' || c == ']' || c == '(' || c == ')' || c == '\\') t += '\\';
        t += static_cast<char>(c);
    }
    while (!t.empty() && t.back() == ' ') t.pop_back();
    std::string u;
    static const char* hex = "0123456789ABCDEF";
    for (const unsigned char c : url) {
        if (c <= 0x20 || c == 0x7f || c == '(' || c == ')' || c == '<' || c == '>') { u += '%'; u += hex[c >> 4]; u += hex[c & 15]; }
        else u += static_cast<char>(c);
    }
    if (t.empty()) {
        for (const unsigned char c : url) {
            if (c < 0x20 || c == 0x7f) continue;
            if (c == '[' || c == ']' || c == '(' || c == ')' || c == '\\') t += '\\';
            t += static_cast<char>(c);
        }
    }
    return "[" + t + "](" + u + ")";
}

}  // namespace horeyeus
