// Tests for ideas unit "logic_a". Included by tests/test_suite.cpp after the CHECK macro.
// Include the headers under test here, the same way test_suite.cpp does.

#include "../src/find_options.hpp"
#include "../src/closed_tabs_store.hpp"
#include "../src/password_gen.hpp"

#include <set>

static int logic_a_find_tests() {
    using namespace horeyeus;
    // Flag bits are the WebKitFindOptions values.
    CHECK(kFindCaseInsensitive == 1u && kFindAtWordStarts == 2u && kFindBackwards == 8u &&
              kFindWrapAround == 16u,
          "find: WebKitFindOptions bit values");
    FindOptions o;
    CHECK(webkit_find_flags(o) == (kFindCaseInsensitive | kFindWrapAround), "find: default flags");
    o.match_case = true;
    CHECK(webkit_find_flags(o) == kFindWrapAround, "find: match_case clears CASE_INSENSITIVE");
    o.backwards = true;
    CHECK(webkit_find_flags(o) == (kFindWrapAround | kFindBackwards), "find: backwards bit");
    o.match_case = false;
    CHECK(webkit_find_flags(o) == (kFindCaseInsensitive | kFindWrapAround | kFindBackwards),
          "find: insensitive + backwards");
    o.whole_word = true;  // not a WebKit flag: post-filter only
    CHECK((webkit_find_flags(o) & kFindAtWordStarts) == 0, "find: whole_word sets no WebKit bit");

    CHECK(find_count_label(3, 12) == "3 of 12", "find label: 3 of 12");
    CHECK(find_count_label(1, 1) == "1 of 1", "find label: 1 of 1");
    CHECK(find_count_label(0, 0) == "No matches", "find label: none");
    CHECK(find_count_label(5, 0) == "No matches", "find label: none ignores current");
    CHECK(find_count_label(0, 4) == "1 of 4", "find label: current clamped up");
    CHECK(find_count_label(9, 4) == "4 of 4", "find label: current clamped down");

    const std::string t = "cat concat cat_x cat. (cat) cats";
    CHECK(is_whole_word_match(t, 0, 3), "word: start of text, space after");
    CHECK(!is_whole_word_match(t, 7, 3), "word: 'cat' inside concat");
    CHECK(!is_whole_word_match(t, 4, 3), "word: 'con' prefix glued (cat in concat start)");
    CHECK(!is_whole_word_match(t, 11, 3), "word: underscore counts as word char");
    CHECK(is_whole_word_match(t, 17, 3), "word: followed by punctuation");
    CHECK(is_whole_word_match(t, 23, 3), "word: inside parentheses");
    CHECK(!is_whole_word_match(t, 28, 3), "word: 'cats' is not 'cat'");
    CHECK(is_whole_word_match("a cat", 2, 3), "word: end of text");
    CHECK(!is_whole_word_match("a cat", 2, 9), "word: length out of range");
    CHECK(!is_whole_word_match("a cat", 9, 1), "word: pos out of range");
    CHECK(!is_whole_word_match("a cat", 2, 0), "word: empty match");
    // UTF-8: a non-ASCII neighbour byte counts as a word character.
    const std::string u = "caf\xC3\xA9 cat \xC3\xA9" "cat";
    CHECK(!is_whole_word_match("\xC3\xA9" "cat", 2, 3), "word: non-ASCII before");
    CHECK(!is_whole_word_match("cat\xC3\xA9", 0, 3), "word: non-ASCII after");
    CHECK(is_whole_word_match(u, 6, 3), "word: ASCII word between spaces next to UTF-8 words");
    CHECK(!is_whole_word_match(u, 12, 3), "word: UTF-8 letter glued before");
    return 0;
}

static horeyeus::ClosedTab logic_a_tab(const std::string& url, int64_t at = 0) {
    horeyeus::ClosedTab t;
    t.url = url;
    t.title = "T " + url;
    t.closed_at = at;
    return t;
}

static int logic_a_closed_tests() {
    using namespace horeyeus;
    ClosedTabsStore s;
    CHECK(!s.pop().has_value() && !s.pop_window().has_value(), "closed: empty pops");
    s.push(logic_a_tab("a"));
    s.push(logic_a_tab("b"));
    s.push(logic_a_tab("c"));
    CHECK(s.items().size() == 3 && s.items()[0].url == "c", "closed: newest first");
    auto p = s.pop();
    CHECK(p && p->url == "c", "closed: LIFO pop c");
    p = s.pop();
    CHECK(p && p->url == "b", "closed: LIFO pop b");
    CHECK(s.items().size() == 1, "closed: one left");

    // Tab cap: 30, oldest dropped.
    ClosedTabsStore big;
    for (int i = 0; i < 40; ++i) big.push(logic_a_tab("u" + std::to_string(i)));
    CHECK(big.items().size() == 30, "closed: tab cap 30");
    CHECK(big.items().front().url == "u39" && big.items().back().url == "u10",
          "closed: oldest dropped at the cap");

    // Windows: cap 5, LIFO, empty ignored.
    ClosedTabsStore w;
    w.push_window({});
    CHECK(w.windows().empty(), "closed: empty window ignored");
    for (int i = 0; i < 7; ++i)
        w.push_window({logic_a_tab("w" + std::to_string(i) + "a"), logic_a_tab("w" + std::to_string(i) + "b")});
    CHECK(w.windows().size() == 5, "closed: window cap 5");
    auto pw = w.pop_window();
    CHECK(pw && pw->size() == 2 && (*pw)[0].url == "w6a", "closed: newest window pops first");
    CHECK(w.windows().size() == 4, "closed: window popped");

    // remove_at / clear / clear_since.
    ClosedTabsStore r;
    for (int i = 0; i < 4; ++i) r.push(logic_a_tab("r" + std::to_string(i), 100 + i * 10));
    CHECK(!r.remove_at(4), "closed: remove_at out of range");
    CHECK(r.remove_at(1) && r.items().size() == 3 && r.items()[1].url == "r1", "closed: remove_at(1)");
    r.push_window({logic_a_tab("x", 200)});
    r.push_window({logic_a_tab("y", 50)});
    r.clear_since(110);  // keeps closed_at < 110: r0 (100) and r? r1(110) is removed
    CHECK(r.items().size() == 1 && r.items()[0].url == "r0", "closed: clear_since keeps older");
    CHECK(r.windows().size() == 1 && r.windows()[0][0].url == "y", "closed: clear_since windows");
    r.clear();
    CHECK(r.items().empty() && r.windows().empty(), "closed: clear");

    // Serialize round trip with hostile bytes.
    ClosedTabsStore h;
    ClosedTab t;
    t.url = std::string("https://x.test/a\tb\nc\r\\d\x01") + std::string(1, '\0') + "\xFF\xC3\xA9";
    t.title = "line1\nline2\t\\n literal \\x41 \xE2\x82\xAC";
    t.pinned = true;
    t.index = 7;
    t.closed_at = 1700000123;
    h.push(t);
    h.push_window({t, logic_a_tab("w2", 5)});
    h.push(logic_a_tab("second", 9));
    std::string ser = h.serialize();
    CHECK(ser.find('\r') == std::string::npos && ser.find('\0') == std::string::npos,
          "closed: serialized text has no raw CR/NUL");
    size_t lines = 0;
    for (char c : ser) lines += c == '\n';
    CHECK(lines == 4, "closed: one line per record");
    ClosedTabsStore back = ClosedTabsStore::parse(ser);
    CHECK(back.items().size() == 2 && back.items()[0].url == "second", "closed: parse order");
    const ClosedTab& b = back.items()[1];
    CHECK(b.url == t.url && b.title == t.title && b.pinned && b.index == 7 && b.closed_at == 1700000123,
          "closed: tab round trip");
    CHECK(back.windows().size() == 1 && back.windows()[0].size() == 2 &&
              back.windows()[0][0].url == t.url && back.windows()[0][1].url == "w2",
          "closed: window round trip");
    CHECK(back.serialize() == ser, "closed: serialize stable");

    // Malformed input is skipped, valid lines survive.
    std::string bad = "garbage\n"
                      "T\t1\t0\t5\thttps://ok/\tfine\n"
                      "T\tx\t0\t5\turl\ttitle\n"        // bad number
                      "T\t1\t2\t5\turl\ttitle\n"        // pinned not 0/1
                      "T\t1\t0\t5\turl\n"                // missing field
                      "T\t1\t0\t5\turl\tti\\qtle\n"     // bad escape
                      "T\t1\t0\t5\turl\tti\\x4\n"       // truncated \x
                      "T\t1\t0\t5\turl\tti\\\n"         // trailing backslash
                      "W\t0\t1\t0\t5\turl\n"             // window short
                      "Z\t1\t2\t3\t4\t5\n"               // unknown record
                      "\n\r\n"
                      "T\t2\t1\t6\thttps://ok2/\tfine2\r\n";
    ClosedTabsStore pb = ClosedTabsStore::parse(bad);
    CHECK(pb.items().size() == 2 && pb.items()[0].url == "https://ok/" && pb.items()[1].url == "https://ok2/" &&
              pb.items()[1].pinned,
          "closed: malformed lines ignored");
    CHECK(pb.windows().empty(), "closed: malformed window ignored");
    CHECK(ClosedTabsStore::parse("").items().empty(), "closed: parse empty");
    std::string many;
    for (int i = 0; i < 50; ++i) many += "T\t0\t0\t1\tu" + std::to_string(i) + "\tt\n";
    CHECK(ClosedTabsStore::parse(many).items().size() == 30, "closed: parse applies the cap");

    // JSON.
    ClosedTabsStore j;
    CHECK(j.to_json() == "[]", "closed: empty json");
    ClosedTab q;
    q.url = "https://e.test/?a=1&b=<2>";
    q.title = "He said \"hi\"\\\n\t<script>\x01 \xC3\xA9 \xFF bad \xE2\x80\xA8";
    q.closed_at = 42;
    j.push(logic_a_tab("older", 1));
    j.push(q);
    std::string js = j.to_json();
    CHECK(js.find("{\"index\":0,\"url\":\"https://e.test/?a=1\\u0026b=\\u003c2\\u003e\",\"title\":\"") != std::string::npos,
          "closed: json first entry and html-safe escapes");
    CHECK(js.find("He said \\\"hi\\\"\\\\\\n\\t\\u003cscript\\u003e\\u0001 \xC3\xA9 \\ufffd bad \\u2028") !=
              std::string::npos,
          "closed: json title escaping");
    CHECK(js.find(",\"closed_at\":42}") != std::string::npos && js.find("{\"index\":1,\"url\":\"older\"") != std::string::npos,
          "closed: json fields and order");
    CHECK(js.find('\n') == std::string::npos && js.find('\t') == std::string::npos && js.find('<') == std::string::npos,
          "closed: json has no raw control or angle bytes");
    return 0;
}

static bool logic_a_has(const std::string& s, const char* set) {
    return s.find_first_of(set) != std::string::npos;
}

static int logic_a_password_tests() {
    using namespace horeyeus;
    const char* lower = "abcdefghijklmnopqrstuvwxyz";
    const char* upper = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    const char* digit = "0123456789";
    const char* sym = "!@#$%^&*()-_=+[]{};:,.?";
    std::string p = generate_password();
    CHECK(p.size() == 20, "pw: default length 20");
    CHECK(logic_a_has(p, lower) && logic_a_has(p, upper) && logic_a_has(p, digit) && logic_a_has(p, sym),
          "pw: all four classes");
    CHECK(generate_password(8).size() == 8 && generate_password(64).size() == 64, "pw: lengths honoured");
    CHECK(generate_password(0).size() == 8 && generate_password(3).size() == 8, "pw: clamp low to 8");
    CHECK(generate_password(500).size() == 128 && generate_password(129).size() == 128, "pw: clamp high to 128");

    std::set<std::string> seen;
    for (int i = 0; i < 200; ++i) {
        std::string x = generate_password(12 + (i % 10), (i % 2) == 0);
        CHECK(!x.empty(), "pw: generation did not fail");
        CHECK(logic_a_has(x, lower) && logic_a_has(x, upper) && logic_a_has(x, digit), "pw: letters+digit always");
        if (i % 2 == 0) CHECK(logic_a_has(x, sym), "pw: symbol when enabled");
        else CHECK(!logic_a_has(x, sym), "pw: no symbol when disabled");
        seen.insert(generate_password(20));
    }
    CHECK(seen.size() == 200, "pw: 200 outputs all distinct");
    // Every character class actually appears across many positions (no fixed layout).
    int first_is_lower = 0;
    for (int i = 0; i < 200; ++i) first_is_lower += logic_a_has(generate_password(20).substr(0, 1), lower);
    CHECK(first_is_lower > 20 && first_is_lower < 180, "pw: shuffled, first char not fixed class");
    // Rough uniformity: over a long sample no symbol-free alphabet char is missing.
    std::string big;
    for (int i = 0; i < 100; ++i) big += generate_password(128, false);
    std::set<char> chars(big.begin(), big.end());
    CHECK(chars.size() == 62, "pw: all 62 alphanumerics occur without symbols");

    // Strength.
    CHECK(password_strength("") == 0 && password_strength("abc") == 0 && password_strength("Ab1!") == 0,
          "strength: short is 0");
    CHECK(password_strength("aaaaaaaaaaaaaaaaaaaaaaaa") == 0, "strength: same char is 0");
    CHECK(password_strength("password") == 0 && password_strength("Password1") == 0 &&
              password_strength("PASSWORD") == 0,
          "strength: 'password' is 0");
    CHECK(password_strength("123456") == 0 && password_strength("12345678") == 0 &&
              password_strength("1234567890") == 0,
          "strength: 123456 is 0");
    CHECK(password_strength("qwertyuiop") == 0 && password_strength("asdfghjkl") == 0 &&
              password_strength("abcdefghij") == 0 && password_strength("zyxwvutsrq") == 0,
          "strength: keyboard runs are 0");
    CHECK(password_strength("abcabcabcabc") == 0, "strength: repeated unit is 0");
    CHECK(password_strength("lowercaseonly") >= 1 && password_strength("lowercaseonly") <= 2,
          "strength: single class capped");
    int s8 = password_strength("Xk9#mQ2!");
    int s12 = password_strength("Xk9#mQ2!vL7@");
    int s16 = password_strength("Xk9#mQ2!vL7@pR4$");
    int s20 = password_strength("Xk9#mQ2!vL7@pR4$wT6%");
    CHECK(s8 >= 1 && s8 < s12 && s12 < s16 && s16 < s20 && s20 == 4, "strength: grows with length");
    CHECK(password_strength("xkmqvlprwtzjhgfd") < password_strength("Xk9#mQ2!vL7@pR4$"),
          "strength: classes raise the score");
    CHECK(password_strength(generate_password(20)) == 4, "strength: default generated is Strong");
    CHECK(strength_label(0) == "Very weak" && strength_label(1) == "Weak" && strength_label(2) == "Fair" &&
              strength_label(3) == "Good" && strength_label(4) == "Strong",
          "strength: labels");
    CHECK(strength_label(-3) == "Very weak" && strength_label(9) == "Strong", "strength: label clamps");
    return 0;
}

static int run_logic_a_tests() {
    if (logic_a_find_tests() != 0) return 1;
    if (logic_a_closed_tests() != 0) return 1;
    if (logic_a_password_tests() != 0) return 1;
    return 0;
}
