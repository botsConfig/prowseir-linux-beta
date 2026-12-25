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

static int tools_test_recently_closed() {
    using namespace horeyeus;
    const std::string empty = recently_closed_html("[]", 1000);
    CHECK(empty.find("No recently closed tabs") != std::string::npos, "recently closed: empty state");
    CHECK(empty.find("reopenClosed(this)\">Reopen") == std::string::npos, "recently closed: no Reopen button when empty");
    CHECK(recently_closed_html("not json", 1000).find("No recently closed tabs") != std::string::npos, "recently closed: bad json is empty");
    const std::string json = "[{\"title\":\"<img src=x onerror=alert(1)>\",\"url\":\"https://a.example/?q=\\\"&x\",\"closed_at\":700},"
                             "42,{\"title\":\"Second\",\"url\":\"https://b.example/\",\"closed_at\":990}]";
    const std::string html = recently_closed_html(json, 1000);
    CHECK(html.find("<img src=x") == std::string::npos, "recently closed: title is escaped");
    CHECK(html.find("&lt;img src=x onerror=alert(1)&gt;") != std::string::npos, "recently closed: escaped title shown");
    CHECK(html.find("q=&quot;&amp;x") != std::string::npos, "recently closed: url is escaped");
    CHECK(html.find("5 min ago") != std::string::npos, "recently closed: 300 s is 5 min ago");
    CHECK(html.find("just now") != std::string::npos, "recently closed: 10 s is just now");
    CHECK(html.find("data-index=\"0\"") != std::string::npos && html.find("data-index=\"2\"") != std::string::npos &&
          html.find("data-index=\"1\"") == std::string::npos, "recently closed: index is the position in the array");
    CHECK(html.find("post('reopen_closed:'+JSON.stringify({index:") != std::string::npos, "recently closed: posts reopen_closed with the index");
    CHECK(html.find("Closed tabs (2)") != std::string::npos, "recently closed: count skips invalid items");
    return 0;
}

static int run_tools_tests() {
    if (int r = tools_test_source_view()) return r;
    if (int r = tools_test_recently_closed()) return r;
    return 0;
}
