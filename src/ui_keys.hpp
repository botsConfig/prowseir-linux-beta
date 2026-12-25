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

}  // namespace horeyeus
