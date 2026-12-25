// Tests for item 08, "Keep the downloads list" (src/download_log.hpp). Included by tests/test_suite.cpp after the
// CHECK macro. Every path lives under horeyeus::platform::temp_root_dir() through test_tmp_path().
#include "../src/builtin_extra_pages.hpp"
#include "../src/builtin_pages.hpp"
#include "../src/download_log.hpp"
#include "../src/port_common.hpp"

namespace b1_08 {

static horeyeus::DownloadItemInfo item(uint64_t id, const std::string& status, const std::string& name = "a.zip",
                                       const std::string& url = "https://example.com/a.zip") {
    horeyeus::DownloadItemInfo d;
    d.id = id;
    d.status = status;
    d.filename = name;
    d.url = url;
    d.dest_path = "/srv/files/" + name;
    d.bytes = 1234;
    return d;
}

static horeyeus::download_log::Entry entry(const std::string& key, const std::string& status = "completed") {
    return {key, 0, item(0, status, key)};
}

static std::string keys_of(const std::vector<horeyeus::download_log::Entry>& v) {
    std::string out;
    for (const auto& e : v) out += e.key + " ";
    return out;
}

}  // namespace b1_08

static int run_b1_08_tests() {
    namespace dl = horeyeus::download_log;
    using b1_08::entry;
    using b1_08::item;
    using b1_08::keys_of;
    using Items = std::vector<horeyeus::DownloadItemInfo>;
    const auto gone = [](long long) { return false; };
    const auto running = [](long long) { return true; };
    const fs::path root_path = test_tmp_path("b1-08");
    fs::remove_all(root_path);
    fs::create_directories(root_path);
    const std::string root = root_path.string();

    // ---- defaults, config round trip, may_write ----
    {
        horeyeus::UserConfig cfg;
        CHECK(!cfg.remember_downloads, "remembering downloads is off by default");
        for (int on = 0; on < 2; ++on)
            for (int tor = 0; tor < 2; ++tor) {
                cfg.remember_downloads = on != 0;
                cfg.tor_whole_browser = tor != 0;
                CHECK(dl::may_write(cfg) == (on && !tor), "may_write: setting on and no whole-browser Tor");
            }
        cfg.remember_downloads = true;
        horeyeus::UserConfig back;
        back.import_config_text(cfg.export_config_text());
        CHECK(back.remember_downloads, "remember_downloads survives export and import");
        const std::string file = (root_path / "config.ini").string();
        cfg.save(file);
        horeyeus::UserConfig loaded;
        loaded.load(file);
        CHECK(loaded.remember_downloads, "remember_downloads survives save and load");
    }

    // ---- text form ----
    {
        const std::string name = "a\tb\nc\\d \"e\" 'f' \xC5\xBElu\xC5\xA5 \xE6\x97\xA5.zip";
        const std::string text = dl::to_text({item(1, "completed", name), item(2, "failed: No space", "b\\t.zip"), item(3, "canceled")}, {});
        const auto got = dl::from_text(text, 10, gone);
        CHECK(got.size() == 3 && got[0].item.filename == name && got[0].item.dest_path == "/srv/files/" + name && got[0].item.bytes == 1234 &&
                  got[0].item.url == "https://example.com/a.zip" && got[0].item.status == "completed" && got[0].item.progress == 1.0,
              "a finished download survives the round trip");
        CHECK(got[1].item.filename == "b\\t.zip" && got[1].item.status == "failed: No space" && got[2].item.status == "canceled",
              "failed and cancelled keep their state");
        CHECK(got[0].item.id == 10 && got[1].item.id == 11 && got[2].item.id == 12, "ids are new, unique and start at first_id");

        const std::string live = dl::to_text({item(1, "downloading")}, {});
        const auto dead = dl::from_text(live, 1, gone);
        CHECK(dead.size() == 1 && dead[0].item.status == "failed: Prowseir was closed before it finished", "an interrupted download failed");
        const auto st = horeyeus::download_state(dead[0].item.status);
        CHECK(st.kind == "failed" && st.reason == "Prowseir was closed before it finished", "with the reason the page shows");
        CHECK(dl::from_text(live, 1, running).empty(), "a download running in another window is left out");

        const std::string priv = dl::to_text({item(1, "completed", "open.zip"), item(2, "completed", "secret.zip")}, {2});
        CHECK(priv.find("open.zip") != std::string::npos && priv.find("secret") == std::string::npos, "private downloads are not written");

        Items many;
        for (int i = 1; i <= 201; ++i) many.push_back(item(static_cast<uint64_t>(i), "completed", "f" + std::to_string(i)));
        const auto capped = dl::from_text(dl::to_text(many, {}), 1, gone);
        CHECK(capped.size() == 200 && capped.front().item.filename == "f2" && capped.back().item.filename == "f201",
              "201 downloads become 200, the oldest goes");

        const std::string two = dl::to_text({item(1, "completed", "one"), item(2, "completed", "two")}, {});
        const std::string broken = "rubbish\n1-1\tcompleted\t0\tx\tn\tu\tp\n" + two + "1-9\tcompleted\t0\n";
        CHECK(dl::parse(broken).size() == 2, "a damaged line loses only that line");
        CHECK(dl::parse("").empty() && dl::parse(std::string(5u * 1024 * 1024, 'x')).empty(), "an empty or 5 MB file is an empty list");
        const auto bad = dl::parse("1-1\tcompleted\t0\t5\tn\tjavascript:alert(1)\t/p\n");
        CHECK(bad.size() == 1 && bad[0].item.url.empty(), "a javascript: address is dropped");
        const std::string auth = dl::to_text({item(1, "completed", "a", "https://user:pw@x.example/a")}, {});
        CHECK(auth.find("user:pw@") == std::string::npos && auth.find("https://x.example/a") != std::string::npos,
              "user name and password are not saved");
        CHECK(dl::clean_address("http://x.example/a@b") == "http://x.example/a@b" && dl::clean_address("HTTPS://u@x.example") == "HTTPS://x.example" &&
                  dl::clean_address("data:text/plain,hi").empty() && dl::clean_address("file:///etc/passwd").empty() &&
                  dl::clean_address("https://x.example/" + std::string(9000, 'a')).empty(),
              "only web addresses of a sane length are kept");
    }

    // ---- merge ----
    {
        CHECK(keys_of(dl::merge({entry("1-1"), entry("2-1")}, {entry("1-1"), entry("1-2")}, {"1-1", "1-2"})) == "1-1 2-1 1-2 ",
              "an entry of another window stays and a new one is added last");
        CHECK(keys_of(dl::merge({entry("1-1"), entry("2-1"), entry("1-2")}, {entry("1-2")}, {"1-1", "1-2"})) == "2-1 1-2 ",
              "a cleared entry goes, another window's stays");
        CHECK(keys_of(dl::merge({entry("1-1"), entry("1-1")}, {entry("1-1"), entry("1-1")}, {"1-1"})) == "1-1 ", "no row twice");
        CHECK(keys_of(dl::merge({entry("1-2"), entry("2-1")}, {entry("1-1"), entry("1-2")}, {"1-1", "1-2"})) == "1-1 1-2 2-1 ",
              "an older own entry goes back before the newer one, not on top of it");
        const auto upd = dl::merge({entry("1-1", "downloading")}, {entry("1-1", "completed")}, {"1-1"});
        CHECK(upd.size() == 1 && upd[0].item.status == "completed", "the own state replaces the saved one");
    }

    // ---- file: two windows, clearing, permissions ----
    {
        dl::Keys a, b;
        CHECK(dl::save(root, {}, {}, a) && !fs::exists(dl::path(root)), "nothing to keep, no file");
        CHECK(dl::save(root, {item(1, "completed", "from-a")}, {}, a), "window A saves");
        CHECK(dl::save(root, {item(2, "completed", "from-b")}, {}, b), "window B saves");  // its own id: one test process, one pid
        const std::string other = dl::read_file(dl::path(root));
        CHECK(other.find("from-a") != std::string::npos && other.find("from-b") != std::string::npos && dl::parse(other).size() == 2,
              "saving in one window keeps what another wrote");
#if !defined(_WIN32)
        struct stat sb{};
        CHECK(::stat(dl::path(root).c_str(), &sb) == 0 && (sb.st_mode & 0777) == 0600, "only the user can read the file");
#endif
        dl::forget(root);
        CHECK(!fs::exists(dl::path(root)), "forget removes the file");

        // Another window's line has a key this one does not know.
        std::ofstream(dl::path(root), std::ios::binary) << "999999-1\tcompleted\t0\t5\ttheirs\thttps://x.example/\t/p\n";
        dl::Keys c;
        CHECK(dl::save(root, {item(1, "completed", "mine")}, {}, c) && dl::parse(dl::read_file(dl::path(root))).size() == 2, "both are kept");
        CHECK(dl::save(root, {}, {}, c), "clear");
        const auto left = dl::parse(dl::read_file(dl::path(root)));
        CHECK(left.size() == 1 && left[0].item.filename == "theirs", "clearing removes only what this window shows");

        const dl::Loaded got = dl::load(root, 7);
        CHECK(got.items.size() == 1 && got.items[0].id == 7 && got.keys.at(7) == "999999-1", "load keeps the key of a row");

        // A process id that comes back must not take over a loaded key.
        dl::Keys keys{{1, std::to_string(horeyeus::platform::current_pid()) + "-2"}};
        const auto made = dl::entries_of({item(1, "completed"), item(2, "completed")}, {}, keys, horeyeus::platform::current_pid());
        CHECK(made.size() == 2 && made[0].key != made[1].key, "keys stay unique");
    }

    // ---- one window: start, changes, whole-browser Tor, switching off ----
    {
        dl::forget(root);
        horeyeus::UserConfig cfg;
        cfg.remember_downloads = true;
        dl::Window w;
        Items list{item(1, "completed", "kept"), item(2, "failed: x", "broke"), item(3, "completed", "secret")};
        dl::changed(w, cfg, root, list, {3});
        dl::Window next;
        Items again;
        uint64_t next_id = 1;
        dl::open(next, cfg, root, again, next_id);
        CHECK(again.size() == 2 && again[0].filename == "kept" && again[1].filename == "broke" && next_id == 3,
              "the list comes back after a restart");

        cfg.tor_whole_browser = true;
        again.push_back(item(next_id++, "completed", "over-tor"));
        dl::changed(next, cfg, root, again, {});
        CHECK(dl::read_file(dl::path(root)).find("over-tor") == std::string::npos, "nothing is written with whole-browser Tor");
        CHECK(dl::parse(dl::read_file(dl::path(root))).size() == 2, "and the existing list is kept");
        again.erase(again.begin());
        dl::changed(next, cfg, root, again, {});
        CHECK(dl::parse(dl::read_file(dl::path(root))).size() == 1, "a cleared row still leaves the disk");
        cfg.tor_whole_browser = false;
        dl::changed(next, cfg, root, again, {});
        CHECK(dl::read_file(dl::path(root)).find("over-tor") == std::string::npos, "a Tor download is not written later either");

        horeyeus::keybinds::Keymap km;
        horeyeus::site_modes::Rules sr;
        int saved_now = 0;
        dl::on_turned_on() = [&saved_now] { ++saved_now; };
        const auto on = horeyeus::port::apply_setting("cfg_remember_downloads:1", cfg, km, sr, root);
        CHECK(on.handled && cfg.remember_downloads && on.toast == "Downloads will be remembered" && saved_now == 1,
              "switching on saves the list at once");
        const auto off = horeyeus::port::apply_setting("cfg_remember_downloads:0", cfg, km, sr, root);
        CHECK(off.handled && !cfg.remember_downloads && off.toast == "Downloads will not be remembered" && !fs::exists(dl::path(root)),
              "switching off deletes the saved list");
        dl::on_turned_on() = nullptr;

        std::ofstream(dl::path(root), std::ios::binary) << "1-1\tcompleted\t0\t5\tn\t\t/p\n";
        dl::Window idle;
        Items none;
        uint64_t first = 1;
        dl::open(idle, cfg, root, none, first);
        CHECK(none.empty() && first == 1 && !fs::exists(dl::path(root)), "with the setting off a leftover file is removed");
    }

    // ---- pages and messages ----
    {
        const auto has = [](const std::string& s, const char* what) { return s.find(what) != std::string::npos; };
        horeyeus::UserConfig cfg;
        std::string page = horeyeus::build_downloads_page_html({}, cfg, "/srv/files");
        CHECK(has(page, "This list clears when Prowseir closes. Your files stay in /srv/files."), "note with the setting off");
#if defined(__linux__) && !defined(__APPLE__)
        CHECK(has(page, "id=\"dl-keep\" aria-labelledby=\"dl-keep-l\" onchange=") && has(page, "Remember downloads after closing"),
              "the switch is on the downloads page, off");
        cfg.remember_downloads = true;
        page = horeyeus::build_downloads_page_html({}, cfg, "/srv/files");
        CHECK(has(page, "Downloads stay in this list until you clear them. Your files stay in /srv/files.") &&
                  has(page, "aria-labelledby=\"dl-keep-l\" checked"),
              "note and switch with the setting on");
        cfg.tor_whole_browser = true;
        page = horeyeus::build_downloads_page_html({}, cfg, "/srv/files");
        CHECK(has(page, "Nothing new is remembered while Tor is on. Your files stay in /srv/files."), "note with whole-browser Tor");
        const std::string settings = horeyeus::build_settings_page_html(cfg, horeyeus::ExtensionsManager(), "general");
        CHECK(has(settings, "data-post=\"cfg_remember_downloads\""), "Settings has the switch");
#endif
        const auto* m = horeyeus::page_messages::find("cfg_remember_downloads:");
        CHECK(m && (m->ports & horeyeus::page_messages::kLinux), "cfg_remember_downloads: is handled on Linux");
        CHECK(has(horeyeus::page_actions::route_script("t"), "'cfg_remember_downloads:'"), "the message keeps the real bridge");
    }

    fs::remove_all(root_path);
    return 0;
}
