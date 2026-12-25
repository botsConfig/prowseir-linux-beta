// Tests for ideas package 4. Included by tests/test_suite.cpp after the CHECK macro.
// Include the headers under test here, the same way test_suite.cpp does.
#include "../src/bookmarks.hpp"
#include "../src/platform.hpp"
#include "../src/privacy_manager.hpp"

static int run_pkg4_tests() {
    namespace pfs = std::filesystem;

    // B23 ranged history clearing.
    {
        const pfs::path dir = horeyeus::platform::temp_root_dir() / "horeyeus_test_pkg4_history";
        std::error_code ec;
        pfs::remove_all(dir, ec);
        {
            horeyeus::PrivacyManager pm;
            pm.init_directories(dir.string());
            pm.record_history_at("https://old.test/", 1000);
            pm.record_history_at("https://mid.test/", 2000);
            pm.record_history_at("https://new.test/", 3000);
            pm.record_history_at("https://mid.test/", 3500);
            pm.record_history_at("https://newest.test/", 4000);
            CHECK(pm.history().size() == 5 && pm.history_time(2) == 3000, "B23: timestamps recorded");
            pm.persist_history();
            CHECK(pm.remove_history_entry("https://mid.test/"), "B23: remove_history_entry reports removal");
            CHECK(pm.history().size() == 3, "B23: remove_history_entry removes every entry of that URL");
            CHECK(!pm.remove_history_entry("https://mid.test/"), "B23: removing an absent URL returns false");
            CHECK(pm.history_time(1) == 3000 && pm.history_time(2) == 4000, "B23: times stay aligned after remove");
        }
        {
            horeyeus::PrivacyManager pm;
            pm.init_directories(dir.string());
            CHECK(pm.history().size() == 3, "B23: removal persisted across reload");
            CHECK(pm.history_time(0) == 1000 && pm.history_time(2) == 4000, "B23: times persisted across reload");
            CHECK(pm.clear_history_since(3000) == 2, "B23: clear_history_since removes entries at or after the cut-off");
            CHECK(pm.history().size() == 1 && pm.history()[0] == "https://old.test/", "B23: entries before the cut-off kept");
            CHECK(pm.clear_history_since(9999) == 0, "B23: nothing removed after a future cut-off");
        }
        {
            horeyeus::PrivacyManager pm;
            pm.init_directories(dir.string());
            CHECK(pm.history().size() == 1, "B23: ranged clear persisted");
            CHECK(pm.clear_history_since(0) == 1 && pm.history().empty(), "B23: since <= 0 clears everything");
        }
        // Old history file without timestamps: entries load with 0 and survive ranged clears.
        {
            pfs::create_directories(dir, ec);
            pfs::remove(dir / "history_times.txt", ec);
            std::ofstream(dir / "history.txt") << "https://legacy-a.test/\nhttps://legacy-b.test/\n";
            horeyeus::PrivacyManager pm;
            pm.init_directories(dir.string());
            CHECK(pm.history().size() == 2 && pm.history_time(0) == 0, "B23: old file loads with time 0");
            CHECK(pm.clear_history_since(1) == 0 && pm.history().size() == 2, "B23: untimed entries survive a ranged clear");
            CHECK(pm.clear_history_since(0) == 2, "B23: all-time clear removes untimed entries");
        }
        pfs::remove_all(dir, ec);
    }

    return 0;
}
