#pragma once
// Which beta this build is, and what is new in it. This is the one place to edit for a release: the three values below
// change together with the top block of docs/BETA_RELEASES.md, and a test fails when the two differ.

#include <string>

namespace horeyeus {

// "2.6.4-2". Empty means "not a beta build": no beta line and no "What is new" anywhere.
inline constexpr const char* kBetaRelease = "2.6.4-2";
// The day of the release, YYYY-MM-DD.
inline constexpr const char* kBetaDate = "2026-12-26";
// The notes of this release as plain text, in the form of docs/BETA_RELEASES.md: a line with the name of the group
// ("New", "Easier to use"), then one line "- Title: sentence." per entry.
inline constexpr const char* kReleaseNotes =
    "New\n"
    "- Several pages at start-up: mail, calendar and news open by themselves, each in its own tab. The list is kept on your computer and needs no account.\n"
    "- Email and phone links open the right program: a click on an email address starts a message instead of an error page. Prowseir asks before another program opens; email links can also open in Gmail or another web mail.\n"
    "- Find what you selected: Ctrl+F searches for the selected words, and F3 or Ctrl+G jumps to the next match while you read.\n"
    "- Name and folder right when you bookmark: the star opens a small window with both. Pressing it again no longer deletes the bookmark.\n"
    "- A question before closing while files are downloading: a large download is not lost by closing the window.\n"
    "- See and tidy up saved sessions: tabs, number and age of each session. Rename or replace a session, remove one tab or open just one.\n"
    "- Keep your history for as long as you say: 7, 30 or 90 days, 1 year, or up to 5000 pages. The pages you visit are forgotten when you close Prowseir, unless you choose a time.\n"
    "- What is new: the About page and the start page tell you what an update brought, and bug reports name the beta release.\n"
    "- Bookmarks that do not get lost: two windows no longer overwrite each other, and daily backups can be restored from the bookmarks page.\n"
    "- The sites you really use on the start page: visited sites are ordered by how often you use them, and you choose which sites are shown and how many.\n"
    "\n"
    "Easier to use\n"
    "- Downloads page: a click on the file name opens the file, each file has one clear button, and the rest is under \"More\".\n"
    "- Keyboard shortcuts: groups and a search, messages right at the shortcut you change, and a question before all shortcuts are replaced.\n"
    "- Editing a bookmark: one form for name, address, folder and keyword, and mistakes are shown before it closes.\n";

// A release id as it is kept in config.ini: digits, dots and hyphens, at most 32 characters. Empty is allowed ("none").
inline bool valid_release_id(const std::string& id) {
    return id.size() <= 32 && id.find_first_not_of("0123456789.-") == std::string::npos;
}

}  // namespace horeyeus
