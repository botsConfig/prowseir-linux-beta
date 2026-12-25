// Tests for ideas unit "scripts". Included by tests/test_suite.cpp after the CHECK macro.
// Include the headers under test here, the same way test_suite.cpp does.
#include "../src/content_scripts.hpp"

static int run_scripts_tests() {
    using namespace horeyeus;
    // ---- js_literal ----
    {
        const std::string lit = content_scripts_detail::js_literal(std::string("a\"b\\c\n</script>\xE2\x80\xA8\xFF"));
        CHECK(lit.front() == '"' && lit.back() == '"', "js_literal quotes the value");
        CHECK(lit.find('<') == std::string::npos && lit.find('>') == std::string::npos, "js_literal escapes angle brackets");
        CHECK(lit.find('\n') == std::string::npos, "js_literal escapes newlines");
        CHECK(lit.find("\\u2028") != std::string::npos, "js_literal escapes U+2028");
        CHECK(lit.find("\\ufffd") != std::string::npos, "js_literal turns invalid UTF-8 into U+FFFD");
        for (unsigned char c : lit) CHECK(c < 0x80, "js_literal output is ASCII only");
    }
    // ---- A6 forced dark mode ----
    {
        const std::string css = force_dark_css();
        CHECK(css.find("html{filter:invert(1) hue-rotate(180deg)") != std::string::npos, "dark css inverts html");
        for (const char* sel : {"img", "video", "picture", "canvas", "svg image", "iframe", "[style*=\"background-image\"]"})
            CHECK(css.find(sel) != std::string::npos, std::string("dark css re-inverts ") + sel);
        const std::string g = force_dark_guard_js();
        CHECK(g.find("meta[name=\"color-scheme\"]") != std::string::npos, "dark guard checks the color-scheme meta");
        CHECK(g.find("colorScheme") != std::string::npos, "dark guard checks CSS color-scheme");
        CHECK(g.find("backgroundColor") != std::string::npos, "dark guard checks the computed background");
        CHECK(g.find("catch(_){ return false; }") != std::string::npos, "dark guard fails safe");
        CHECK(g.rfind("(function(){", 0) == 0, "dark guard is an IIFE");
    }
    // ---- A20 scroll position restore ----
    {
        const std::string sv = scroll_save_js();
        CHECK(sv.rfind("(function(){", 0) == 0, "scroll save is an IIFE");
        CHECK(sv.find("addEventListener('pagehide'") != std::string::npos, "scroll save listens for pagehide");
        CHECK(sv.find("visibilitychange") != std::string::npos && sv.find("visibilityState==='hidden'") != std::string::npos,
              "scroll save listens for visibility hidden");
        CHECK(sv.find("scroll-pos:") != std::string::npos && sv.find("JSON.stringify({y:y})") != std::string::npos,
              "scroll save posts scroll-pos with y");
        CHECK(sv.find("messageHandlers.horeyeus") != std::string::npos, "scroll save uses the horeyeus message handler");
        CHECK(sv.find("__horeyeusScrollSave") != std::string::npos, "scroll save guards double injection");
        const std::string r = scroll_restore_js(1234);
        CHECK(r.find("var Y=1234;") != std::string::npos, "scroll restore embeds y as a number");
        CHECK(scroll_restore_js(-50).find("var Y=0;") != std::string::npos, "negative y is treated as 0");
        CHECK(scroll_restore_js(0).find("var Y=0;") != std::string::npos, "zero y");
        CHECK(r.find("deadline=start+2000") != std::string::npos, "scroll restore retries for 2 s");
        CHECK(r.find("'wheel'") != std::string::npos && r.find("'touchstart'") != std::string::npos &&
                  r.find("'keydown'") != std::string::npos, "scroll restore gives up on user input");
        CHECK(r.find("Math.abs(cur()-origin)>2") != std::string::npos, "scroll restore gives up when the user scrolled");
        CHECK(r.find("__horeyeusScrollRestore") != std::string::npos, "scroll restore guards double injection");
        CHECK(r.find("scrollHeight") != std::string::npos, "scroll restore waits for the document to be tall enough");
    }
    // ---- A28 vim-style keys ----
    {
        const std::string v = vim_scroll_js();
        CHECK(v.rfind("(function(){", 0) == 0, "vim script is an IIFE");
        CHECK(v.find("__horeyeusVimScroll") != std::string::npos, "vim script guards double injection");
        for (const char* k : {"case 'j'", "case 'k'", "case 'd'", "case 'u'", "case 'G'", "case 'H'", "case 'L'", "k==='g'"})
            CHECK(v.find(k) != std::string::npos, std::string("vim script handles ") + k);
        CHECK(v.find("history.back()") != std::string::npos && v.find("history.forward()") != std::string::npos,
              "vim script navigates history");
        CHECK(v.find("'INPUT'") != std::string::npos && v.find("'TEXTAREA'") != std::string::npos &&
                  v.find("'SELECT'") != std::string::npos && v.find("isContentEditable") != std::string::npos,
              "vim script is inactive in editable elements");
        CHECK(v.find("e.ctrlKey||e.altKey||e.metaKey") != std::string::npos, "vim script ignores modified keys");
        CHECK(v.find("default: break;") != std::string::npos, "vim script leaves other keys alone");
        CHECK(v.find("e.defaultPrevented") != std::string::npos, "vim script yields to pages that handle the key");
    }
    return 0;
}
