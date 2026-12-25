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

static int tools_test_page_info() {
    using namespace horeyeus;
    PageInfoData d;
    d.url = "https://evil.example/\"><script>alert(1)</script>";
    d.host = "evil.example\"'><b>";
    d.tls_summary = "TLS 1.3 <b>AES</b>";
    d.cookie_count = 3;
    d.tracker_count = 7;
    d.perms_json = "{\"camera\":\"allow\",\"user_agent\":\"<i>x</i>\"}";
    d.secure = true;
    std::string html = page_info_html(d);
    CHECK(html.find("evil.example/\"><script>") == std::string::npos, "page info: url is escaped");
    CHECK(html.find("&quot;&gt;&lt;script&gt;alert(1)&lt;/script&gt;") != std::string::npos, "page info: escaped url shown");
    CHECK(html.find("data-host=\"evil.example&quot;&#39;&gt;&lt;b&gt;\"") != std::string::npos, "page info: host attribute escaped");
    CHECK(html.find("TLS 1.3 <b>AES</b>") == std::string::npos && html.find("TLS 1.3 &lt;b&gt;AES&lt;/b&gt;") != std::string::npos, "page info: tls summary escaped");
    CHECK(html.find(">Secure</span>") != std::string::npos, "page info: secure label");
    CHECK(html.find("Not secure") == std::string::npos, "page info: secure page has no insecure warning");
    CHECK(html.find("3 cookies") != std::string::npos, "page info: cookie count");
    CHECK(html.find("<dt>Trackers blocked</dt><dd>7</dd>") != std::string::npos, "page info: tracker count");
    CHECK(html.find("Camera: <strong>Allowed</strong>") != std::string::npos, "page info: permission shown");
    CHECK(html.find("User agent: <strong>&lt;i&gt;x&lt;/i&gt;</strong>") != std::string::npos, "page info: permission value escaped");
    CHECK(html.find("href=\"horeyeus://site-settings\"") != std::string::npos && html.find("Site settings") != std::string::npos, "page info: site settings link");
    CHECK(html.find("Clear data for this site") != std::string::npos && html.find("post('clear_site_data:'+JSON.stringify({host:") != std::string::npos, "page info: clear data button posts the host");
    d.secure = false;
    d.perms_json = "";
    d.cookie_count = 1;
    html = page_info_html(d);
    CHECK(html.find("Not secure - information you send can be read by others") != std::string::npos, "page info: insecure wording");
    CHECK(html.find(">Secure</span>") == std::string::npos, "page info: insecure page is not labelled Secure");
    CHECK(html.find("1 cookie<") != std::string::npos, "page info: singular cookie");
    CHECK(html.find("No special permissions") != std::string::npos, "page info: no permissions text");
    return 0;
}

static int tools_test_site_settings() {
    using namespace horeyeus;
    const std::string empty = site_settings_html("{}");
    CHECK(empty.find("No site-specific settings yet") != std::string::npos, "site settings: empty state text");
    CHECK(empty.find("id=\"no-sites\" hidden") == std::string::npos, "site settings: empty state visible when no sites");
    CHECK(tools_count(empty, "<tr data-host=") == 0, "site settings: no rows when empty");
    const std::string json = "{\"a.example\":{\"zoom\":125,\"camera\":\"block\",\"location\":\"allow\",\"user_agent\":\"mobile\"},"
                             "\"<b>x.example\":{\"zoom\":1.5,\"popups\":\"bogus\"}}";
    const std::string html = site_settings_html(json);
    CHECK(tools_count(html, "<tr data-host=") == 2, "site settings: one row per host");
    CHECK(html.find("<b>x.example") == std::string::npos && html.find("&lt;b&gt;x.example") != std::string::npos, "site settings: host escaped");
    CHECK(html.find("<option value=\"125\" selected>125%</option>") != std::string::npos, "site settings: zoom 125 selected");
    CHECK(html.find("<option value=\"150\" selected>150%</option>") != std::string::npos, "site settings: factor 1.5 read as 150%");
    CHECK(html.find("data-kind=\"camera\"") != std::string::npos && html.find("<option value=\"block\" selected>Block</option>") != std::string::npos, "site settings: camera blocked shown");
    CHECK(html.find("<option value=\"allow\" selected>Allow</option>") != std::string::npos, "site settings: location allowed shown");
    CHECK(html.find("<option value=\"mobile\" selected>Mobile</option>") != std::string::npos, "site settings: user agent shown");
    CHECK(html.find("data-kind=\"microphone\"") != std::string::npos && html.find("data-kind=\"notifications\"") != std::string::npos &&
          html.find("data-kind=\"popups\"") != std::string::npos && html.find("data-kind=\"autoplay\"") != std::string::npos &&
          html.find("data-kind=\"user_agent\"") != std::string::npos, "site settings: all kinds present");
    CHECK(html.find("post('site_pref_set:'+JSON.stringify({host:s.dataset.host,kind:s.dataset.kind,value:s.value}))") != std::string::npos, "site settings: posts site_pref_set");
    CHECK(html.find("post('site_pref_clear:'+JSON.stringify({host:") != std::string::npos && html.find(">Reset</button>") != std::string::npos, "site settings: reset posts site_pref_clear");
    const std::string arr = site_settings_html("[{\"host\":\"z.example\",\"autoplay\":\"block\"},{\"nohost\":1}]");
    CHECK(tools_count(arr, "<tr data-host=") == 1 && arr.find("id=\"no-sites\" hidden") != std::string::npos, "site settings: array form");
    return 0;
}

static int tools_test_clear_data() {
    using namespace horeyeus;
    const std::string html = clear_data_html();
    for (const char* item : {"history", "cookies", "cache", "downloads", "closed_tabs"}) {
        CHECK(html.find(std::string("type=\"checkbox\" name=\"item\" value=\"") + item + "\"") != std::string::npos, std::string("clear data: checkbox ") + item);
    }
    for (const char* r : {"hour", "day", "week", "all"}) {
        CHECK(html.find(std::string("type=\"radio\" name=\"range\" value=\"") + r + "\"") != std::string::npos, std::string("clear data: range ") + r);
    }
    CHECK(html.find("Last hour") != std::string::npos && html.find("Last 24 hours") != std::string::npos &&
          html.find("Last 7 days") != std::string::npos && html.find("All time") != std::string::npos, "clear data: range labels");
    CHECK(html.find("Cookies and site data") != std::string::npos && html.find("Download list") != std::string::npos, "clear data: item labels");
    CHECK(html.find("id=\"clear-btn\" onclick=\"doClear()\" disabled>Clear</button>") != std::string::npos, "clear data: Clear starts disabled");
    CHECK(html.find("disabled=picked().length===0") != std::string::npos, "clear data: button enabled only with a ticked box");
    CHECK(html.find("post('clear_data:'+JSON.stringify({items:items,range:") != std::string::npos, "clear data: posts clear_data");
    CHECK(valid_clear_data_payload("{\"items\":[\"history\",\"cache\"],\"range\":\"day\"}"), "clear data: good payload accepted");
    CHECK(valid_clear_data_payload("{\"range\":\"all\",\"items\":[\"closed_tabs\",\"cookies\",\"downloads\"]}"), "clear data: key order does not matter");
    CHECK(!valid_clear_data_payload(""), "clear data: empty rejected");
    CHECK(!valid_clear_data_payload("[]"), "clear data: array rejected");
    CHECK(!valid_clear_data_payload("{\"items\":[],\"range\":\"day\"}"), "clear data: no items rejected");
    CHECK(!valid_clear_data_payload("{\"items\":[\"history\"]}"), "clear data: missing range rejected");
    CHECK(!valid_clear_data_payload("{\"items\":[\"history\"],\"range\":\"year\"}"), "clear data: unknown range rejected");
    CHECK(!valid_clear_data_payload("{\"items\":[\"passwords\"],\"range\":\"day\"}"), "clear data: unknown item rejected");
    CHECK(!valid_clear_data_payload("{\"items\":[\"history\",\"history\"],\"range\":\"day\"}"), "clear data: repeated item rejected");
    CHECK(!valid_clear_data_payload("{\"items\":[\"history\",3],\"range\":\"day\"}"), "clear data: non-string item rejected");
    CHECK(!valid_clear_data_payload("{\"items\":\"history\",\"range\":\"day\"}"), "clear data: items must be an array");
    CHECK(!valid_clear_data_payload("{\"items\":[\"history\"],\"range\":\"day\",\"extra\":1}"), "clear data: unknown key rejected");
    CHECK(!valid_clear_data_payload("{\"items\":[\"history\"],\"range\":7}"), "clear data: non-string range rejected");
    return 0;
}

static int run_tools_tests() {
    if (int r = tools_test_source_view()) return r;
    if (int r = tools_test_recently_closed()) return r;
    if (int r = tools_test_page_info()) return r;
    if (int r = tools_test_site_settings()) return r;
    if (int r = tools_test_clear_data()) return r;
    return 0;
}
