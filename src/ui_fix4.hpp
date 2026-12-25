// [fix4] pure helpers for the page context menu "Search <engine> for selection" entry (no GTK).
#pragma once
#include <string>
#include <vector>
#include "ui_life.hpp"

namespace horeyeus::ui_fix4 {

// The entry is added while the menu is built, when the selected text is not known yet (asking the page would need a nested
// main loop inside WebKit's "context-menu" handler). So the label has no phrase; the text is fetched when the entry is used.
inline std::string search_selection_generic_label(const std::string& engine) {
    return "Search " + ui_life::search_engine_label(engine) + " for selection";
}

// The script that reads the page selection when the entry is activated: plain text, cut in the page to 2000 UTF-16 units.
inline const char* selection_js() {
    return "(function(){try{var s=window.getSelection();return s?String(s).slice(0,2000):''}catch(_){return ''}})()";
}

// The search phrase from what the page answered (untrusted): one clean line, at most 200 characters; empty if there is none.
// `fetched` is tried first, then `prefetched` (a copy asked for when the menu opened) in case the selection was cleared since.
inline std::string pick_search_phrase(bool has_fetched, const std::string& fetched, const std::string& prefetched) {
    if (has_fetched) {
        const std::string q = ui_life::clean_selection(fetched);
        if (!q.empty()) return q;
    }
    return ui_life::clean_selection(prefetched);
}

// The horeyeus://act/ route used to answer first (the answer sends the page straight back, which loads the page again) and apply
// the page messages in an idle callback afterwards. The page is then built before the setting is saved, so the start page came
// back with the tip or card it had just hidden. Messages that only change a start-page setting (no view is rebuilt or closed
// by them) are applied before the answer, so the reload sees the new config. All messages of the request must qualify.
inline bool act_applies_before_answer(const std::vector<std::string>& messages) {
    if (messages.empty() || messages.size() > 8) return false;
    for (const std::string& m : messages)
        if (m.size() > 64 || m.rfind("cfg_home_show:", 0) != 0) return false;
    return true;
}

}  // namespace horeyeus::ui_fix4
