// Tests for ideas unit "logic_d". Included by tests/test_suite.cpp after the CHECK macro.
// Include the headers under test here, the same way test_suite.cpp does.
#include "../src/navigation.hpp"

static int run_logic_d_tests() {
    // ==================== B14: engine names ====================
    {
        for (const char* n : {"ddg", "DDG", "Wikipedia", "wiki", "Scholar", "BRAVE", "startpage", "Custom"})
            CHECK(horeyeus::is_known_engine(n), std::string("known engine: ") + n);
        for (const char* n : {"", "google", "bing", "ddg ", "duckduckgo", "brav"})
            CHECK(!horeyeus::is_known_engine(n), std::string("unknown engine: ") + n);
        CHECK(horeyeus::known_engines_hint() == "ddg, wikipedia, scholar, brave, startpage, custom", "engine hint text");
    }

    // ==================== B15 + B44: address bar fixups and scheme typos ====================
    {
        horeyeus::UserConfig cfg;
        const auto search = [&](const std::string& q) { return cfg.search_url_for(horeyeus::url_encode(q)); };
        const std::vector<std::pair<std::string, std::string>> table = {
            // B15: local and private addresses open as pages
            {"localhost", "http://localhost"},
            {"localhost:3000", "http://localhost:3000"},
            {"localhost/admin", "http://localhost/admin"},
            {"192.168.1.1", "http://192.168.1.1"},
            {"192.168.1.1:8080", "http://192.168.1.1:8080"},
            {"10.0.0.5/status?x=1", "http://10.0.0.5/status?x=1"},
            {"[::1]:8080", "http://[::1]:8080"},
            {"printer.local", "http://printer.local"},
            {"nas.local:5000/files", "http://nas.local:5000/files"},
            {"router.lan", "http://router.lan"},
            {"intranet/", "http://intranet/"},
            {"wiki-team/", "http://wiki-team/"},
            {"/home/u/a.html", "file:///home/u/a.html"},
            {"/srv/www/index.htm", "file:///srv/www/index.htm"},
            // B15: a leading ? forces a search of what follows
            {"? localhost", search("localhost")},
            {"?  intranet/", search("intranet/")},
            {"?example.org", search("example.org")},
            // B15: ordinary text stays a search
            {"intranet", search("intranet")},
            {"hello world", search("hello world")},
            {"and/or", search("and/or")},
            {"word word/", search("word word/")},
            {"3.14", search("3.14")},
            {"300.1.1.1", search("300.1.1.1")},
            {"/not-a-file", search("/not-a-file")},
            {"//cdn.example.org/x.js", search("//cdn.example.org/x.js")},
            {"?unknown", search("?unknown")},
            // already working before
            {"example.org", "https://example.org"},
            {"example.org/path?q=1", "https://example.org/path?q=1"},
            // B44: scheme typos
            {"htp://x.org", "http://x.org"},
            {"htps://x.org", "https://x.org"},
            {"hhtp://x.org/a", "http://x.org/a"},
            {"hhtps://x.org/a?b=1", "https://x.org/a?b=1"},
            {"http//x.org", "http://x.org"},
            {"https//x.org/p", "https://x.org/p"},
            {"http:/x.org", "http://x.org"},
            {"https:/x.org/p", "https://x.org/p"},
            {"http:x.org", "http://x.org"},
            {"https:x.org", "https://x.org"},
            {"HTPS://X.org", "https://X.org"},
            {"https:localhost:3000/a", "https://localhost:3000/a"},
            // B44: searches that merely mention http are untouched
            {"http protocol explained", search("http protocol explained")},
            {"http: the protocol", search("http: the protocol")},
            {"https vs http", search("https vs http")},
            {"htps", search("htps")},
            {"http:foo", search("http:foo")},
            {"http//", search("http//")},
            {"what is http//x", search("what is http//x")},
        };
        for (const auto& [input, expected] : table)
            CHECK(horeyeus::normalize_browser_input(input, cfg) == expected, "address bar: " + input + " gave " +
                  horeyeus::normalize_browser_input(input, cfg));
        CHECK(horeyeus::file_url_for_path("/home/u/My Docs/a#1.html") == "file:///home/u/My%20Docs/a%231.html", "file url escapes");
        CHECK(horeyeus::fix_scheme_typo("https://x.org").empty(), "a correct address needs no typo fix");
        CHECK(horeyeus::is_ipv4_literal("1.2.3.4") && !horeyeus::is_ipv4_literal("1.2.3") && !horeyeus::is_ipv4_literal("1.2.3.256"),
              "ipv4 literal check");
    }

    // ==================== A35: paste and go ====================
    {
        using horeyeus::clean_pasted_input;
        CHECK(clean_pasted_input("  https://example.org/a  \n") == "https://example.org/a", "paste: trims");
        CHECK(clean_pasted_input("") == "" && clean_pasted_input(" \n\t ") == "", "paste: empty");
        CHECK(clean_pasted_input("https://example.org/some/long/path/that/was/broken/\r\nacross/two/lines.html") ==
                  "https://example.org/some/long/path/that/was/broken/across/two/lines.html",
              "paste: joins a URL broken across lines");
        CHECK(clean_pasted_input("https://example.org/aaaaaaaaaaaaaaaaaaaaaaaaaaa\n  bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\ncc") ==
                  "https://example.org/aaaaaaaaaaaaaaaaaaaaaaaaaaabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbcc",
              "paste: joins three lines");
        CHECK(clean_pasted_input("Have a look at https://example.org/a?b=1, it is good.") == "https://example.org/a?b=1",
              "paste: first URL in a text");
        CHECK(clean_pasted_input("see (https://example.org/x_(y)) now\nand http://other.org") == "https://example.org/x_(y)",
              "paste: balanced bracket kept, outer one dropped");
        CHECK(clean_pasted_input("https://example.org\nhello") == "https://example.org", "paste: URL then a word is not joined");
        CHECK(clean_pasted_input("https://a.org/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\nhttps://b.org/x") ==
                  "https://a.org/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", "paste: two URLs give the first");
        CHECK(clean_pasted_input("hello\nbig   world\r\n  again") == "hello big   world again", "paste: newlines become spaces");
        CHECK(clean_pasted_input("just some words") == "just some words", "paste: plain words");
        CHECK(clean_pasted_input("example.org") == "example.org", "paste: bare address");
        CHECK(clean_pasted_input("xhttps://") == "xhttps://", "paste: scheme without address");
    }
    return 0;
}
