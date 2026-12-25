// Tests for ideas unit "notes". Included by tests/test_suite.cpp after the CHECK macro.
// Include the headers under test here, the same way test_suite.cpp does.
#include "../src/ai_notes_board.hpp"
#include "../src/notes_page.hpp"

// Stale-tab safe saves: revisions, per-item merge, tombstones, old format (see notes_merge_stores).
namespace notes_test {
using horeyeus::passkeys::Json;

inline Json parse(const std::string& s) {
    Json j;
    horeyeus::passkeys::json_parse(s, j);
    return j;
}
inline const Json* board_of(const Json& store, const std::string& id) {
    const Json* b = store.find("boards");
    if (!b) return nullptr;
    for (const auto& x : b->items) if (x.get_string("id") == id) return &x;
    return nullptr;
}
inline const Json* item_of(const Json* board, const char* list, const std::string& id) {
    const Json* l = board ? board->find(list) : nullptr;
    if (!l) return nullptr;
    for (const auto& x : l->items) if (x.get_string("id") == id) return &x;
    return nullptr;
}
inline std::size_t count_of(const Json* board, const char* list) {
    const Json* l = board ? board->find(list) : nullptr;
    return l ? l->items.size() : 0;
}
// Times are an hour ago plus a small offset, so they sit inside the 180 day tombstone window like real ones.
inline long long base_ms() { static const long long b = static_cast<long long>(horeyeus::ai::notes_now_ms()) - 3600000; return b; }
inline std::string tomb1(const std::string& id, long long t) { return "{\"" + id + "\":" + std::to_string(base_ms() + t) + "}"; }
inline std::string note(const std::string& id, const std::string& title, long long mt) {
    return "{\"id\":\"" + id + "\",\"type\":\"note\",\"x\":0,\"y\":0,\"w\":240,\"h\":140,\"title\":\"" + title + "\",\"mt\":" +
           std::to_string(base_ms() + mt) + "}";
}
inline std::string board(const std::string& id, const std::string& elements, long long mt = 10, const std::string& links = "") {
    return "{\"id\":\"" + id + "\",\"name\":\"" + id + "\",\"mt\":" + std::to_string(base_ms() + mt) + ",\"elements\":[" + elements +
           "],\"links\":[" + links + "]}";
}
inline std::string doc(long long rev, const std::string& boards, const std::string& tomb = "{}", const std::string& active = "b1") {
    return "{\"activeBoardId\":\"" + active + "\",\"rev\":" + std::to_string(rev) + ",\"tomb\":" + tomb + ",\"boards\":[" + boards + "]}";
}
}  // namespace notes_test

static int run_notes_tests() {
    using namespace notes_test;
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path dir = horeyeus::platform::temp_root_dir() / "horeyeus_test_notes_revisions";
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const fs::path file = dir / "notes_boards.json";
    auto write_file = [&](const std::string& text) { std::ofstream o(file, std::ios::binary | std::ios::trunc); o << text; };
    auto stored = [&]() { return parse(horeyeus::load_notes_store_json(file)); };

    // ---- the reported case: an older tab saves after another tab created a whole new board ----
    // disk: revision 6, written by tab B, which added the board "nb" with a card
    write_file(doc(6, board("b1", note("n1", "one", 5)) + "," + board("nb", note("x1", "new board card", 200), 200), "{}", "nb"));
    // tab A loaded revision 5 (only b1) and edits its note n1
    CHECK(horeyeus::ai::save_notes_store_keep_ai(doc(5, board("b1", note("n1", "one EDITED", 300), 10)), file), "stale save works");
    Json s = stored();
    CHECK(board_of(s, "nb") != nullptr && item_of(board_of(s, "nb"), "elements", "x1") != nullptr,
          "stale tab: the board created in the newer tab is kept with its card");
    CHECK(item_of(board_of(s, "b1"), "elements", "n1") && item_of(board_of(s, "b1"), "elements", "n1")->get_string("title") == "one EDITED",
          "stale tab: its own edit is saved");
    CHECK(s.get_number("rev") == 7, "every save raises the stored revision by one");

    // ---- concurrent edits to different notes: both kept; same note: newer wins ----
    write_file(doc(10, board("b1", note("n1", "one", 5) + "," + note("n2", "two B", 400) + "," + note("n3", "three B", 100))));
    CHECK(horeyeus::ai::save_notes_store_keep_ai(
              doc(9, board("b1", note("n1", "one A", 500) + "," + note("n2", "two A", 150) + "," + note("n3", "three A", 300))), file),
          "concurrent save works");
    s = stored();
    const Json* b1 = board_of(s, "b1");
    CHECK(item_of(b1, "elements", "n1")->get_string("title") == "one A", "edit made only in the stale tab is kept");
    CHECK(item_of(b1, "elements", "n2")->get_string("title") == "two B", "conflict on one note: the newer edit (stored) wins");
    CHECK(item_of(b1, "elements", "n3")->get_string("title") == "three A", "conflict on one note: the newer edit (page) wins");
    CHECK(count_of(b1, "elements") == 3, "no note is duplicated or lost");

    // ---- a note that exists only in the stored copy is kept (new in the newer tab) ----
    write_file(doc(3, board("b1", note("n1", "one", 5) + "," + note("late", "added later", 90))));
    CHECK(horeyeus::ai::save_notes_store_keep_ai(doc(2, board("b1", note("n1", "one", 5))), file), "save");
    CHECK(item_of(board_of(stored(), "b1"), "elements", "late") != nullptr, "a note only the newer copy has survives a stale save");

    // ---- delete vs edit ----
    // the stale tab deleted n2 (tombstone newer than the stored copy of n2): it stays deleted
    write_file(doc(4, board("b1", note("n1", "one", 5) + "," + note("n2", "two", 50))));
    CHECK(horeyeus::ai::save_notes_store_keep_ai(doc(3, board("b1", note("n1", "one", 5)), tomb1("n2", 100)), file), "save");
    s = stored();
    CHECK(item_of(board_of(s, "b1"), "elements", "n2") == nullptr && item_of(board_of(s, "b1"), "elements", "n1") != nullptr,
          "a note deleted in one tab is not brought back by the merge");
    CHECK(s.find("tomb") && s.find("tomb")->find("n2"), "the tombstone is stored");
    // the other tab then saves its old copy that still has n2: still deleted
    CHECK(horeyeus::ai::save_notes_store_keep_ai(doc(3, board("b1", note("n1", "one", 5) + "," + note("n2", "two", 50))), file), "save");
    CHECK(item_of(board_of(stored(), "b1"), "elements", "n2") == nullptr, "a stale tab that still has the deleted note does not resurrect it");
    // but a note edited after the deletion survives it
    write_file(doc(4, board("b1", note("n1", "one", 5) + "," + note("n2", "edited after", 500)), tomb1("n2", 100)));
    CHECK(horeyeus::ai::save_notes_store_keep_ai(doc(3, board("b1", note("n1", "one", 5))), file), "save");
    CHECK(item_of(board_of(stored(), "b1"), "elements", "n2") != nullptr, "an edit newer than the deletion keeps the note");

    // deleting a whole board in one tab; a stale tab with the untouched board does not bring it back
    write_file(doc(8, board("b1", note("n1", "one", 5)) + "," + board("old", note("o1", "old", 20), 20)));
    CHECK(horeyeus::ai::save_notes_store_keep_ai(doc(7, board("b1", note("n1", "one", 5)), tomb1("old", 1000)), file), "save");
    CHECK(board_of(stored(), "old") == nullptr, "a deleted board is gone");
    CHECK(horeyeus::ai::save_notes_store_keep_ai(doc(7, board("b1", note("n1", "one", 5)) + "," + board("old", note("o1", "old", 20), 20)), file), "save");
    CHECK(board_of(stored(), "old") == nullptr, "a stale tab does not resurrect a deleted board");
    // ... unless something on it was changed after the deletion (never drop work silently)
    write_file(doc(8, board("b1", note("n1", "one", 5)) + "," + board("old", note("o1", "changed", 2000), 20), tomb1("old", 1000)));
    CHECK(horeyeus::ai::save_notes_store_keep_ai(doc(7, board("b1", note("n1", "one", 5))), file), "save");
    CHECK(board_of(stored(), "old") != nullptr, "a board with a change newer than its deletion is kept");

    // ---- page copy at the stored revision is written as it is (a deletion needs no tombstone to stick) ----
    write_file(doc(12, board("b1", note("n1", "one", 5) + "," + note("n2", "two", 5))));
    CHECK(horeyeus::ai::save_notes_store_keep_ai(doc(12, board("b1", note("n1", "one", 5))), file), "save");
    s = stored();
    CHECK(item_of(board_of(s, "b1"), "elements", "n2") == nullptr && s.get_number("rev") == 13, "save at the stored revision is authoritative");

    // ---- old format: no rev, no mt, no tomb ----
    const std::string old_store = R"({"activeBoardId":"b1","boards":[{"id":"b1","name":"Old","elements":[{"id":"e1","type":"note","title":"legacy"}],"links":[]}]})";
    write_file(old_store);
    CHECK(horeyeus::load_notes_store_json(file) == old_store, "an old file loads byte for byte");
    // a new page whose copy has the same ids: merges, keeps everything
    CHECK(horeyeus::ai::save_notes_store_keep_ai(doc(0, board("b1", note("e1", "legacy", 0) + "," + note("e2", "new", 50), 0)), file), "save over old file");
    s = stored();
    CHECK(count_of(board_of(s, "b1"), "elements") == 2 && s.get_number("rev") == 1, "old file + new page: both notes, revision starts at 1");
    // an old page (no rev) still saves the way it did before
    write_file(old_store);
    CHECK(horeyeus::ai::save_notes_store_keep_ai(R"({"activeBoardId":"b1","boards":[{"id":"b1","name":"Old","elements":[],"links":[]}]})", file), "old page save");
    CHECK(count_of(board_of(stored(), "b1"), "elements") == 0 && !stored().find("rev"), "a page without rev behaves as before");
    // an old file merged with a newer copy: missing mt counts as 0, nothing is dropped
    {
        const Json merged = horeyeus::ai::notes_merge_stores(parse(old_store), parse(doc(3, board("b1", note("e9", "z", 70)))), 1e12);
        CHECK(count_of(board_of(merged, "b1"), "elements") == 2 && merged.get_number("rev") == 3, "merging an old-format copy keeps its cards");
    }

    // ---- pure merge rules ----
    {
        // a link whose card was deleted is dropped; a link between kept cards stays
        const std::string links = R"({"id":"l1","from":"n1","to":"n2","mt":5},{"id":"l2","from":"n1","to":"n3","mt":5})";
        const Json m = horeyeus::ai::notes_merge_stores(
            parse(doc(1, board("b1", note("n1", "a", 5) + "," + note("n2", "b", 5), 5, links), tomb1("n3", 9))),
            parse(doc(1, board("b1", note("n1", "a", 5) + "," + note("n3", "c", 5), 5, links))), 1e12);
        CHECK(item_of(board_of(m, "b1"), "links", "l2") == nullptr, "a line to a deleted card is dropped");
        CHECK(item_of(board_of(m, "b1"), "links", "l1") != nullptr, "a line between kept cards stays");
        // merging is symmetric in content and idempotent
        const Json a = parse(doc(2, board("b1", note("n1", "A", 9) + "," + note("n2", "x", 1)) + "," + board("b2", note("q", "q", 3), 3)));
        const Json b = parse(doc(5, board("b1", note("n1", "B", 8) + "," + note("n3", "y", 1)) + "," + board("b3", note("r", "r", 3), 3)));
        const Json ab = horeyeus::ai::notes_merge_stores(a, b, 1e12), ba = horeyeus::ai::notes_merge_stores(b, a, 1e12);
        CHECK(ab.find("boards")->items.size() == 3, "three boards after merging two copies");
        CHECK(ab.find("boards")->items.size() == ba.find("boards")->items.size() &&
                  item_of(board_of(ab, "b1"), "elements", "n1")->get_string("title") == "A" &&
                  item_of(board_of(ba, "b1"), "elements", "n1")->get_string("title") == "A" && ab.get_number("rev") == 5,
              "the newer edit wins whichever side is local");
        const Json abab = horeyeus::ai::notes_merge_stores(ab, b, 1e12);
        CHECK(abab.dump() == ab.dump(), "merging the same copy again changes nothing");
        // the last board is never dropped
        const Json last = horeyeus::ai::notes_merge_stores(parse(doc(1, board("b1", note("n1", "a", 5)), tomb1("b1", 999))), parse(doc(1, board("b1", note("n1", "a", 5)))), 1e12);
        CHECK(last.find("boards")->items.size() == 1, "the last board is never dropped");
        // old tombstones are pruned
        const Json pruned = horeyeus::ai::notes_merge_stores(parse(doc(1, board("b1", note("n1", "a", 5)), "{\"ghost\":5}")), parse("{\"boards\":[]}"), 1e12);
        CHECK(pruned.find("tomb")->find("ghost") == nullptr, "tombstones older than 180 days are dropped");
    }

    // ---- the companion's writes ----
    {
        const fs::path af = dir / "ai_notes.json";
        fs::remove(af, ec);
        horeyeus::ai::notes_page_opened();
        { std::ofstream o(af, std::ios::binary); o << doc(4, board("b1", note("n1", "mine", 5))); }
        CHECK(horeyeus::ai::add_note_to_board(af, "AI card", "found", "").empty(), "the companion adds a card");
        const Json after = parse(horeyeus::load_notes_store_json(af));
        CHECK(after.get_number("rev") == 5, "a companion write raises the revision");
        const Json* ai_board = board_of(after, horeyeus::ai::kAiBoardId);
        CHECK(ai_board && ai_board->get_number("mt") > 0 && item_of(ai_board, "elements", ai_board->find("elements")->items[0].get_string("id"))->get_number("mt") > 0,
              "the companion's new board and card carry a change time");
        CHECK(item_of(board_of(after, "b1"), "elements", "n1")->get_number("mt") == static_cast<double>(base_ms() + 5), "the user's card is left untouched");
        // an open page (revision 4) that edits its own card must not drop the companion's board
        CHECK(horeyeus::ai::save_notes_store_keep_ai(doc(4, board("b1", note("n1", "mine EDITED", 700))), af), "page save");
        const Json merged = parse(horeyeus::load_notes_store_json(af));
        CHECK(board_of(merged, horeyeus::ai::kAiBoardId) != nullptr && item_of(board_of(merged, "b1"), "elements", "n1")->get_string("title") == "mine EDITED",
              "a stale page does not erase the companion's board and keeps its own edit");
        // the adopt script hands the page what is stored, only when the page is behind
        const std::string script = horeyeus::ai::notes_adopt_script("4", af);
        CHECK(script.find("horeyeusNotesAdopt") != std::string::npos && script.find("JSON.parse(") != std::string::npos &&
                  script.find('<') == std::string::npos, "the adopt script calls the page and carries no raw angle bracket");
        CHECK(horeyeus::ai::notes_adopt_script("99", af).empty(), "nothing to send when the page is already ahead");
        CHECK(!horeyeus::ai::notes_adopt_script("", af).empty(), "an empty page revision always gets the stored copy");
    }

    // ---- a page that only asks for the latest data (same content) causes no write and no revision bump ----
    write_file(doc(20, board("b1", note("n1", "one", 5))));
    CHECK(horeyeus::ai::save_notes_store_keep_ai(doc(19, board("b1", note("n1", "one", 5))), file), "refresh-style save");
    CHECK(stored().get_number("rev") == 20, "an unchanged merge leaves the revision alone");

    // ---- the page: revisions, merge function and refresh hooks are in the generated page ----
    {
        horeyeus::UserConfig cfg;
        const std::string html = horeyeus::build_notes_page_html(cfg, "");
        auto has = [&](const char* needle) { return html.find(needle) != std::string::npos; };
        CHECK(has("function mergeNotesStores(a, b, nowMs)") && has("function stampStore(prime)") && has("function adoptRemoteStore("),
              "page: merge, stamping and adopt functions exist");
        CHECK(has("rev: baseRev") && has("tomb: tomb") && has("mt: sanitizeMt(re.mt)") && has("mt: b.mt || 0"),
              "page: saves carry the revision, tombstones and change times; loading keeps them");
        CHECK(has("addEventListener('focus'") && has("visibilitychange") && has("addEventListener('storage'") && has("function refreshFromOutside") &&
                  has("window.horeyeusNotesAdopt") && !has("notes_pull:"),
              "page: a tab reloads newer data when it is shown or focused");
        CHECK(has("'brd_start'") && has("createStarterBoard(true)"), "page: the starter board has fixed ids, so two fresh tabs merge into one");
        CHECK(has("horeyeus-sparse-notes-v1") && has("/^#[0-9a-fA-F]{3,8}$/"), "page: the old board format and its checks are unchanged");
    }

    fs::remove_all(dir, ec);
    return 0;
}
