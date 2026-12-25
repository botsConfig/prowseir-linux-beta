// Tests for ideas unit "tools". Included by tests/test_suite.cpp after the CHECK macro.
// Include the headers under test here, the same way test_suite.cpp does.
#include "../src/tools_pages.hpp"

static size_t tools_count(const std::string& hay, const std::string& needle) {
    size_t n = 0;
    for (size_t at = hay.find(needle); at != std::string::npos; at = hay.find(needle, at + needle.size())) ++n;
    return n;
}

static int tools_test_source_view() {
    using namespace horeyeus;
    const std::string html = source_view_html("https://example.com/a?x=1&y=<b>", "<script>alert(1)</script>\nline two\r\n\nlast\n");
    CHECK(html.find("<script>alert(1)</script>") == std::string::npos, "source view must escape the page source");
    CHECK(html.find("&lt;script&gt;alert(1)&lt;/script&gt;") != std::string::npos, "source view shows the escaped source");
    CHECK(tools_count(html, "<tr>") == 4, "source view: one row per line, no row for the trailing newline");
    CHECK(html.find("data-n=\"4\"") != std::string::npos && html.find("data-n=\"5\"") == std::string::npos, "source view: line numbers 1-4");
    CHECK(html.find("<title>Source of https://example.com/a?x=1&amp;y=&lt;b&gt;</title>") != std::string::npos, "source view title");
    CHECK(html.find("Wrap lines") != std::string::npos && html.find("toggleWrap") != std::string::npos, "source view has a wrap toggle");
    CHECK(html.find("\r") == std::string::npos, "source view drops carriage returns");
    const std::string empty = source_view_html("u", "");
    CHECK(tools_count(empty, "<tr>") == 1, "empty source is one empty line");
    return 0;
}

static int run_tools_tests() {
    if (int r = tools_test_source_view()) return r;
    return 0;
}
