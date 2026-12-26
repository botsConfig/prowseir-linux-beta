#pragma once
// Which beta this build is, and what is new in it. This is the one place to edit for a release: the three values below
// change together with the top block of docs/BETA_RELEASES.md, and a test fails when the two differ.

#include <string>

namespace horeyeus {

// "2.6.4-1". Empty means "not a beta build": no beta line and no "What is new" anywhere.
inline constexpr const char* kBetaRelease = "2.6.4-1";
// The day of the release, YYYY-MM-DD.
inline constexpr const char* kBetaDate = "2026-12-26";
// The notes of this release as plain text, in the form of docs/BETA_RELEASES.md: a line with the name of the group
// ("New", "Easier to use"), then one line "- Title: sentence." per entry.
inline constexpr const char* kReleaseNotes =
    "New\n"
    "- Your own sites on the start page: add, edit, order and keep your own tiles.\n"
    "- Answers while you type: sums, percentages and unit conversions in the address bar and on the start page, worked out on your computer.\n"
    "- More search engines in one click: Google, Bing, Ecosia, Qwant and Mojeek without typing an address. DuckDuckGo stays the default.\n"
    "- \"Did you mean\" for mistyped addresses: the error page offers the right website or Prowseir page, and `horeyeus://pages/` lists every built-in page.\n"
    "- Privacy check-up: one card in Settings > Privacy says what is on, what is off and what each choice costs, with a button per line.\n"
    "- About page: version and details on a real page, with one button that copies safe details for a bug report.\n"
    "- All open tabs on one page: search, close many, close duplicates, copy addresses and save tabs as bookmarks.\n"
    "- Keep the downloads list: finished and failed downloads are still listed, and can be retried, after a restart. Off by default.\n"
    "- Never ask me for this: refuse notification, location, camera or microphone requests for all sites at once.\n"
    "- Manage many bookmarks at once: select, move, open and delete them; rename or remove a folder.\n"
    "\n"
    "Easier to use\n"
    "- History page: titles and times instead of raw addresses, and clearing the history asks first.\n"
    "- Delete browsing data: useful choices are ticked from the start, the consequences are in plain words, and you see the result.\n"
    "- Site settings: one readable card per site instead of a wide table.\n";

// A release id as it is kept in config.ini: digits, dots and hyphens, at most 32 characters. Empty is allowed ("none").
inline bool valid_release_id(const std::string& id) {
    return id.size() <= 32 && id.find_first_not_of("0123456789.-") == std::string::npos;
}

}  // namespace horeyeus
