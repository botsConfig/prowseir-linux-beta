// Tests for ideas unit "logic_a". Included by tests/test_suite.cpp after the CHECK macro.
// Include the headers under test here, the same way test_suite.cpp does.

#include "../src/find_options.hpp"
#include "../src/closed_tabs_store.hpp"
#include "../src/password_gen.hpp"
#include "../src/vault.hpp"
#include "../src/data_import.hpp"
#include "../src/passkeys_openssl.hpp"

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

static int logic_a_vault_tests() {
    using namespace horeyeus;
    // ---- A34 health ----
    std::vector<VaultEntry> v = {
        {"id1", "a.test", "u", "Xk9#mQ2!vL7@pR4$wT6%"},  // strong, unique
        {"id2", "b.test", "u", "Sh4red!Pass#word99xy"},  // reused with id4
        {"id3", "c.test", "u", "abc"},                    // weak, unique
        {"id4", "d.test", "u", "Sh4red!Pass#word99xy"},  // reused with id2
        {"id5", "e.test", "u", "hunter2"},                // weak, reused with id6
        {"id6", "f.test", "u", "hunter2"},
        {"id7", "g.test", "u", ""},                       // empty is not "reused"
        {"id8", "h.test", "u", ""},
    };
    VaultHealth h = vault_health(v);
    CHECK((h.reused_ids == std::vector<std::string>{"id2", "id4", "id5", "id6"}), "health: reused ids in input order");
    CHECK((h.weak_ids == std::vector<std::string>{"id3", "id5", "id6", "id7", "id8"}), "health: weak ids (empty counts as weak)");
    std::string hj = vault_health_json(h);
    CHECK(hj == "{\"reused\":[\"id2\",\"id4\",\"id5\",\"id6\"],\"weak\":[\"id3\",\"id5\",\"id6\",\"id7\",\"id8\"],"
                "\"reused_count\":4,\"weak_count\":5}",
          "health: json shape");
    CHECK(hj.find("hunter2") == std::string::npos && hj.find("Sh4red") == std::string::npos, "health: json holds no password");
    VaultHealth none = vault_health({});
    CHECK(none.reused_ids.empty() && none.weak_ids.empty() && vault_health_json(none) ==
              "{\"reused\":[],\"weak\":[],\"reused_count\":0,\"weak_count\":0}", "health: empty vault");
    VaultHealth q;
    q.weak_ids = {"a\"b"};
    CHECK(vault_health_json(q).find("[\"a\\\"b\"]") != std::string::npos, "health: ids are JSON escaped");

    // ---- A68 TOTP: RFC 6238 appendix B, SHA1, secret "12345678901234567890" ----
    const std::string sec = "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ";
    CHECK(totp_code(sec, 59, 8) == "94287082", "totp: RFC t=59");
    CHECK(totp_code(sec, 1111111109, 8) == "07081804", "totp: RFC t=1111111109 (leading zero)");
    CHECK(totp_code(sec, 1111111111, 8) == "14050471", "totp: RFC t=1111111111");
    CHECK(totp_code(sec, 1234567890, 8) == "89005924", "totp: RFC t=1234567890");
    CHECK(totp_code(sec, 2000000000, 8) == "69279037", "totp: RFC t=2000000000");
    CHECK(totp_code(sec, 20000000000LL, 8) == "65353130", "totp: RFC t=20000000000");
    CHECK(totp_code(sec, 59) == "287082" && totp_code(sec, 59, 7) == "4287082", "totp: 6 and 7 digit truncations");
    CHECK(totp_code(sec, 59) == totp_code(sec, 30) && totp_code(sec, 59) != totp_code(sec, 60), "totp: 30 s steps");
    CHECK(totp_code(sec, 59, 8, 60) == totp_code(sec, 0, 8, 60), "totp: custom period");
    // base32 variants: lower case, spaces, hyphens, padding present or missing
    CHECK(totp_code("gezd gnbv gy3t qojq gezd gnbv gy3t qojq", 59, 8) == "94287082", "totp: lower case + spaces");
    CHECK(totp_code("GEZDGNBV-GY3TQOJQ-GEZDGNBV-GY3TQOJQ", 59, 8) == "94287082", "totp: hyphens");
    CHECK(totp_code("MFRGGZDFMY", 59, 8) == totp_code("MFRGGZDFMY======", 59, 8) && !totp_code("MFRGGZDFMY", 59, 8).empty(),
          "totp: padding optional");
    std::string raw;
    CHECK(totp_base32_decode("MZXW6===", raw) && raw == "foo" && totp_base32_decode("MZXW6", raw) && raw == "foo" &&
              totp_base32_decode("MZXW6YQ=", raw) && raw == "foob" && totp_base32_decode("MZXW6YQ", raw) && raw == "foob",
          "totp: base32 RFC 4648 vectors with and without padding");
    CHECK(totp_code("", 59).empty() && totp_code("!!!!", 59).empty() && totp_code("ABC1", 59).empty() &&
              totp_code("AB=CD", 59).empty() && totp_code("====", 59).empty(),
          "totp: invalid secret gives empty");
    CHECK(totp_code(sec, 59, 5).empty() && totp_code(sec, 59, 9).empty() && totp_code(sec, 59, 6, 0).empty() &&
              totp_code(sec, 59, 6, -30).empty() && totp_code(sec, -1).empty(),
          "totp: invalid digits/period/time gives empty");
    CHECK(totp_seconds_left(0) == 30 && totp_seconds_left(1) == 29 && totp_seconds_left(29) == 1 &&
              totp_seconds_left(30) == 30 && totp_seconds_left(59, 60) == 1 && totp_seconds_left(5, 0) == 0 &&
              totp_seconds_left(-1) == 1,
          "totp: seconds left");

    std::string s_secret, s_issuer, s_account;
    int s_digits = 0, s_period = 0;
    CHECK(parse_otpauth_uri("otpauth://totp/Example:alice@example.com?secret=gezd-gnbv gy3t&issuer=Example&period=60&digits=8",
                            s_secret, s_issuer, s_account, s_digits, s_period) &&
              s_secret == "GEZDGNBVGY3T" && s_issuer == "Example" && s_account == "alice@example.com" && s_digits == 8 &&
              s_period == 60,
          "otpauth: full uri");
    CHECK(parse_otpauth_uri("OTPAUTH://TOTP/ACME%20Co%3Ajohn.doe%40email.com?secret=JBSWY3DPEHPK3PXP&issuer=ACME%20Co&algorithm=sha1",
                            s_secret, s_issuer, s_account, s_digits, s_period) &&
              s_secret == "JBSWY3DPEHPK3PXP" && s_issuer == "ACME Co" && s_account == "john.doe@email.com" &&
              s_digits == 6 && s_period == 30,
          "otpauth: percent decoding, defaults, case-insensitive scheme");
    CHECK(parse_otpauth_uri("otpauth://totp/bob?secret=JBSWY3DPEHPK3PXP===", s_secret, s_issuer, s_account, s_digits, s_period) &&
              s_issuer.empty() && s_account == "bob" && s_secret == "JBSWY3DPEHPK3PXP",
          "otpauth: no issuer, padded secret normalized");
    CHECK(parse_otpauth_uri("otpauth://totp/Old:bob?secret=JBSWY3DPEHPK3PXP&issuer=New", s_secret, s_issuer, s_account,
                            s_digits, s_period) && s_issuer == "New" && s_account == "bob",
          "otpauth: issuer parameter wins");
    const std::string keep = "KEEP";
    s_secret = keep;
    for (const char* bad : {"otpauth://hotp/x?secret=JBSWY3DPEHPK3PXP&counter=1", "otpauth://totp/x?secret=JBSWY3DPEHPK3PXP&algorithm=SHA256",
                            "otpauth://totp/x?secret=JBSWY3DPEHPK3PXP&algorithm=SHA512", "otpauth://totp/x", "otpauth://totp/x?secret=!!",
                            "otpauth://totp/x?secret=JBSWY3DPEHPK3PXP&digits=5", "otpauth://totp/x?secret=JBSWY3DPEHPK3PXP&digits=9",
                            "otpauth://totp/x?secret=JBSWY3DPEHPK3PXP&period=0", "otpauth://totp/x?secret=JBSWY3DPEHPK3PXP&period=abc",
                            "otpauth://totp/%zz?secret=JBSWY3DPEHPK3PXP", "otpauth://totp/x?secret=JBSWY3DPEHPK3PXP&issuer=%4",
                            "https://totp/x?secret=JBSWY3DPEHPK3PXP", "otpauth://totp?secret=JBSWY3DPEHPK3PXP", "", "otpauth://"}) {
        CHECK(!parse_otpauth_uri(bad, s_secret, s_issuer, s_account, s_digits, s_period), std::string("otpauth: rejected: ") + bad);
    }
    CHECK(s_secret == keep, "otpauth: outputs untouched on failure");

    // ---- A80 export ----
    std::vector<VaultEntry> ev = {
        {"1", "example.com", "alice", "pa,ss"},
        {"2", "b.test", "bob \"B\"", "line1\nline2\r\nend"},
        {"3", "c.test", "+420123", "=cmd|' /C calc'!A0\"'"},
        {"4", "d.test", "plain", "  spaced  "},
        {"5", "e.test", "", "only-pass"},
    };
    std::string csv = export_vault_csv(ev);
    CHECK(csv.rfind("name,url,username,password,note\r\n", 0) == 0, "export: header");
    CHECK(csv.find("example.com,https://example.com,alice,\"pa,ss\",\r\n") != std::string::npos, "export: comma quoted");
    CHECK(csv.find("\"bob \"\"B\"\"\"") != std::string::npos, "export: quotes doubled");
    CHECK(csv.find("\"line1\nline2\r\nend\"") != std::string::npos, "export: CR/LF quoted");
    CHECK(csv.find(",+420123,\"=cmd|' /C calc'!A0\"\"'\",") != std::string::npos, "export: no formula prefix on username or password");
    CHECK(export_vault_csv({}) == "name,url,username,password,note\r\n", "export: empty vault is header only");
    std::vector<data_import::ImportedLogin> back = data_import::parse_passwords_csv(csv);
    CHECK(back.size() == ev.size(), "export: all rows re-import");
    for (size_t i = 0; i < ev.size() && i < back.size(); ++i) {
        CHECK(back[i].host == "https://" + ev[i].host && back[i].username == ev[i].username && back[i].password == ev[i].password,
              "export: round trip exact for row " + std::to_string(i));
    }

    // ---- real vault sample: create, add, health, export, import into a second vault ----
    namespace fs = std::filesystem;
    const fs::path dir = platform::temp_root_dir() / "horeyeus-logic-a-vault";
    fs::remove_all(dir);
    fs::create_directories(dir);
    passkeys::OpenSslCryptoBackend crypto;
    Vault a(crypto, dir / "a.bin");
    CHECK(a.create("correct horse battery").empty(), "vault sample: create");
    CHECK(a.add("one.test", "u1", "Xk9#mQ2!vL7@pR4$wT6%").empty() && a.add("two.test", "u2", "samepass-123").empty() &&
              a.add("three.test", "u3", "samepass-123").empty() && a.add("four.test", "u4", "abc").empty(),
          "vault sample: add");
    std::vector<VaultEntry> listed = a.list();
    CHECK(listed.size() == 4, "vault sample: list");
    VaultHealth vh = vault_health(listed);
    CHECK(vh.reused_ids.size() == 2 && vh.weak_ids.size() == 1, "vault sample: health counts");
    std::string vcsv = export_vault_csv(listed);
    Vault b(crypto, dir / "b.bin");
    CHECK(b.create("another master pass").empty(), "vault sample: second vault");
    data_import::ImportResult ir = data_import::apply_passwords_csv(vcsv, &b);
    CHECK(ir.error.empty() && ir.passwords == 4, "vault sample: CSV re-imports through apply_passwords_csv");
    std::vector<VaultEntry> bl = b.list();
    CHECK(bl.size() == 4 && bl[0].host == "one.test" && bl[0].username == "u1" && bl[0].password == "Xk9#mQ2!vL7@pR4$wT6%" &&
              bl[3].password == "abc",
          "vault sample: entries identical after round trip");
    Vault::wipe(vcsv);
    Vault::wipe(listed);
    Vault::wipe(bl);
    fs::remove_all(dir);
    return 0;
}

static int run_logic_a_tests() {
    if (logic_a_find_tests() != 0) return 1;
    if (logic_a_closed_tests() != 0) return 1;
    if (logic_a_password_tests() != 0) return 1;
    if (logic_a_vault_tests() != 0) return 1;
    return 0;
}
