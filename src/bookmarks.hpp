#pragma once
// Declares the page bookmark record and BookmarkManager.

#include <string>
#include <vector>

namespace horeyeus {

// ==================== BOOKMARK TYPES ====================
struct PageBookmark {
    std::string url;
    std::string title;
    std::string added_at;
    std::string folder;  // empty = top level; stored as an optional 4th TSV column
};

class BookmarkManager {
public:
    bool init(const std::string& custom_dir = "");

    bool add_or_update_page(const std::string& url, const std::string& title);
    bool remove_page(const std::string& url);
    bool is_bookmarked(const std::string& url) const;
    const std::vector<PageBookmark>& page_bookmarks() const { return pages_; }

    // Folders: names are trimmed, at most kMaxFolderBytes bytes, without control characters.
    static constexpr size_t kMaxFolderBytes = 80;
    // Trims `in` into `out`; false (out untouched) when it has control characters or is too long. "" is valid (top level).
    static bool normalize_folder_name(const std::string& in, std::string& out);
    // Sorted, unique, non-empty folder names in use.
    std::vector<std::string> folders() const;
    // Puts the bookmark with this exact url into `folder` ("" = top level). False for an unknown url or invalid name.
    bool move_to_folder(const std::string& url, const std::string& folder);

    // Edits the bookmark whose url is exactly old_url: sets the title (an empty title keeps the old one) and the url,
    // keeping its position, folder and added date. False (nothing changed) for an unknown old_url, an empty new_url
    // (after trimming), a new_url with control characters, or a new_url that another bookmark already uses.
    bool update(const std::string& old_url, const std::string& title, const std::string& new_url);

    std::string export_all_text() const;
    const std::string& storage_dir() const { return storage_dir_; }

private:
    void load();
    void save_pages() const;
    static std::string sanitize_field(const std::string& s);
    static std::string now_timestamp();

    std::string storage_dir_;
    std::vector<PageBookmark> pages_;
};

} // namespace horeyeus
