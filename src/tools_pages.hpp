#pragma once
// Built-in tool pages: view-source, recently closed tabs, page info, site settings, clear browsing data,
// shortcuts help, saved sessions and cookie manager (plus a QR code). Pure functions that return a complete
// HTML page; the browser decides which horeyeus:// address shows which page and handles the messages the pages post.
//
// Every builder takes an optional trailing `const UserConfig* cfg`. With it the page uses the theme palette and the
// bridge token of that configuration (so its buttons reach the browser); without it the page uses the default palette
// and posts without a token (used by tests and previews). All input is untrusted: values are HTML-escaped, and values
// that must reach JavaScript travel through data-* attributes and are posted with JSON.stringify.
//
// Messages posted (format "name:<json>"; names are on the whitelist in page_messages.hpp):
//   reopen_closed:{index}  clear_site_data:{host}  site_pref_set:{host,kind,value}  site_pref_clear:{host}
//   clear_data:{items:[...],range}  session_save:{name}  session_open:{name}  session_delete:{name}
//   cookie_delete:{domain,name?}  clear_cookies (no payload; delete all cookies)

#include "builtin_extra_pages.hpp"
#include "passkeys.hpp"

#include <ctime>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace horeyeus {

namespace tools_pages_detail {

inline std::string esc(const std::string& s) { return extra_html_escape(s); }

// Page-specific layout only; colours, spacing tokens and controls come from the shared page stylesheet.
inline const char* extra_css() {
    return ".src{width:100%;border-collapse:collapse;font:12px/1.5 ui-monospace,'DejaVu Sans Mono',monospace}"
           ".src td{padding:0 8px;vertical-align:top}"
           ".src td.n{width:1%;text-align:right;color:var(--muted);user-select:none;-webkit-user-select:none;white-space:nowrap}"
           ".src td.n::before{content:attr(data-n)}"
           ".src td.c{white-space:pre;tab-size:4}"
           ".src.wrap-on td.c{white-space:pre-wrap;word-break:break-word}"
           ".src-card{overflow:auto;padding:8px 0}"
           ".kv{display:grid;grid-template-columns:max-content 1fr;gap:8px 24px;margin:0}"
           ".kv dt{color:var(--muted)}.kv dd{margin:0;word-break:break-word}"
           ".opts{display:flex;flex-direction:column;gap:8px;margin-bottom:16px}"
           ".opts label{display:flex;gap:8px;align-items:center;cursor:pointer}"
           ".sitegrid{width:100%;border-collapse:collapse;font-size:13px}"
           ".sitegrid th{text-align:left;color:var(--muted);font-weight:500;padding:8px;border-bottom:1px solid var(--border);white-space:nowrap}"
           ".sitegrid td{padding:8px;border-bottom:1px solid var(--border);vertical-align:middle}"
           ".sitegrid tr:last-child td{border-bottom:0}.sitegrid select{min-height:32px;line-height:30px}"
           ".tablewrap{overflow-x:auto}"
           ".confirm{display:none;gap:8px;align-items:center;flex-wrap:wrap}.confirm.show{display:flex}"
           ".ck summary{cursor:pointer;display:flex;gap:12px;align-items:center;justify-content:space-between;padding:8px 0}"
           ".ck-list{padding:0 0 8px 16px}"
           ".searchrow{display:flex;gap:8px;align-items:center;margin-bottom:12px}";
}

// Whole page: head (title, shared stylesheet, bridge helper), header with title and actions, body, footer.
//   actions_html : buttons for the header (already escaped HTML)
//   body_html    : the page content
//   script       : page JavaScript (without <script> tags)
inline std::string page(const std::string& title, const std::string& subtitle, const std::string& actions_html,
                        const std::string& body_html, const std::string& script, const std::string& footer_label,
                        const UserConfig* cfg) {
    const UserConfig fallback;
    const UserConfig& c = cfg ? *cfg : fallback;
    const std::string prefix = (cfg && !cfg->bridge_token.empty()) ? "@internal:" + cfg->bridge_token + ":" : std::string();
    std::ostringstream out;
    out << "<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\">"
        << "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
        << "<title>" << esc(title) << "</title><style>" << build_extra_page_css(c.palette()) << extra_css()
        << "</style><script>"
        << "const BRIDGE_PREFIX=" << ExtensionsManager::js_string_literal(prefix) << ";"
        << "function post(m){try{window.webkit.messageHandlers.horeyeus.postMessage(BRIDGE_PREFIX+m);}catch(_){}}"
        << script
        << "</script></head><body><main class=\"wrap\">"
        << "<header class=\"top\"><div class=\"brand\"><div><h1>" << esc(title) << "</h1>";
    if (!subtitle.empty()) out << "<div class=\"muted\">" << esc(subtitle) << "</div>";
    out << "</div></div>";
    if (!actions_html.empty()) out << "<div class=\"actions\">" << actions_html << "</div>";
    out << "</header>" << body_html
        << "<footer><span>Prowseir &middot; " << esc(footer_label) << "</span><span>by roman a. s. arco</span></footer>"
        << "</main></body></html>";
    return out.str();
}

// Parses text as JSON; false for malformed input.
inline bool parse(const std::string& text, passkeys::Json& out) {
    return passkeys::json_parse(text, out, 16);
}

// "just now", "5 min ago", "3 h ago", "2 d ago", "4 w ago" ...
inline std::string age_text(long long now, long long then) {
    if (then <= 0) return "";
    const long long d = now - then;
    if (d < 60) return "just now";
    if (d < 3600) return std::to_string(d / 60) + " min ago";
    if (d < 86400) return std::to_string(d / 3600) + " h ago";
    if (d < 86400LL * 14) return std::to_string(d / 86400) + " d ago";
    if (d < 86400LL * 90) return std::to_string(d / (86400LL * 7)) + " w ago";
    if (d < 86400LL * 730) return std::to_string(d / (86400LL * 30)) + " mo ago";
    return std::to_string(d / (86400LL * 365)) + " y ago";
}

// "2026-12-25 14:30 UTC" from unix seconds.
inline std::string utc_text(long long t) {
    if (t <= 0) return "";
    std::time_t tt = static_cast<std::time_t>(t);
    std::tm tmv{};
    if (!gmtime_r(&tt, &tmv)) return "";
    char buf[40];
    if (std::strftime(buf, sizeof buf, "%Y-%m-%d %H:%M UTC", &tmv) == 0) return "";
    return buf;
}

}  // namespace tools_pages_detail

// ==================== A7: VIEW SOURCE ====================
inline std::string source_view_html(const std::string& url, const std::string& source,
                                    const UserConfig* cfg = nullptr) {
    namespace d = tools_pages_detail;
    std::ostringstream body;
    body << "<section class=\"card src-card\"><table class=\"src\" id=\"src\" aria-label=\"Page source\"><tbody>";
    size_t start = 0;
    size_t n = 0;
    while (start <= source.size()) {
        size_t nl = source.find('\n', start);
        const bool last = nl == std::string::npos;
        if (last && start == source.size() && n > 0) break;  // trailing newline: no extra empty line
        std::string line = source.substr(start, last ? std::string::npos : nl - start);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        ++n;
        body << "<tr><td class=\"n\" data-n=\"" << n << "\"></td><td class=\"c\">" << d::esc(line) << "</td></tr>";
        if (last) break;
        start = nl + 1;
    }
    body << "</tbody></table></section>";
    const std::string actions =
        "<button type=\"button\" class=\"btn\" id=\"wrap-btn\" aria-pressed=\"false\" onclick=\"toggleWrap(this)\">Wrap lines</button>";
    const std::string script =
        "function toggleWrap(b){const on=document.getElementById('src').classList.toggle('wrap-on');"
        "b.setAttribute('aria-pressed',on?'true':'false');b.classList.toggle('on',on);}";
    const std::string title = "Source of " + url;
    return d::page(title, std::to_string(n) + (n == 1 ? " line" : " lines"), actions, body.str(), script, "View source", cfg);
}

// ==================== A8: RECENTLY CLOSED TABS ====================
// items_json: array of {title, url, closed_at (unix seconds)}. "Reopen" posts reopen_closed:{index} where index is the
// position in this array (as rendered; the button then turns into "Reopened", so indexes stay valid until the page is
// drawn again). `now` (unix seconds, 0 = current time) only decides the "5 min ago" text.
inline std::string recently_closed_html(const std::string& items_json, long long now = 0,
                                        const UserConfig* cfg = nullptr) {
    namespace d = tools_pages_detail;
    if (now <= 0) now = static_cast<long long>(std::time(nullptr));
    passkeys::Json root;
    const passkeys::Json* list = nullptr;
    if (d::parse(items_json, root)) {
        if (root.is_array()) list = &root;
        else if (root.is_object()) {
            const passkeys::Json* it = root.find("items");
            if (it && it->is_array()) list = it;
        }
    }
    size_t shown = 0;
    std::ostringstream rows;
    if (list) {
        for (size_t i = 0; i < list->items.size(); ++i) {
            const passkeys::Json& it = list->items[i];
            if (!it.is_object()) continue;
            const std::string url = it.get_string("url");
            std::string title = it.get_string("title");
            if (title.empty()) title = url;
            if (title.empty() && url.empty()) continue;
            const std::string age = d::age_text(now, static_cast<long long>(it.get_number("closed_at")));
            rows << "<div class=\"row\" data-closed><div><strong>" << d::esc(title) << "</strong>"
                 << "<div class=\"muted\" style=\"word-break:break-all;margin-top:4px;\">" << d::esc(url);
            if (!age.empty()) rows << " &middot; " << d::esc(age);
            rows << "</div></div><div class=\"actions\"><button type=\"button\" class=\"btn btn-sm\" data-index=\"" << i
                 << "\" onclick=\"reopenClosed(this)\">Reopen</button></div></div>";
            ++shown;
        }
    }
    std::ostringstream body;
    body << "<section class=\"card\">";
    if (shown == 0) {
        body << "<div class=\"empty\"><p class=\"empty-title\">No recently closed tabs</p>"
                "<p class=\"muted\">Tabs you close show up here so you can bring them back.</p></div>";
    } else {
        body << "<h2>Closed tabs (" << shown << ")</h2>" << rows.str();
    }
    body << "</section>";
    const std::string actions = "<a class=\"btn\" href=\"horeyeus://home/\">Start page</a>"
                                "<a class=\"btn\" href=\"horeyeus://history/\">History</a>";
    const std::string script =
        "function reopenClosed(b){post('reopen_closed:'+JSON.stringify({index:Number(b.dataset.index)}));"
        "b.disabled=true;b.textContent='Reopened';}";
    return d::page("Recently closed tabs", "Tabs you closed recently", actions, body.str(), script,
                   "Recently closed", cfg);
}

// ==================== A16: PAGE INFO ====================
struct PageInfoData {
    std::string url, host, tls_summary;
    int cookie_count = 0;
    int tracker_count = 0;
    std::string perms_json;  // object {"camera":"allow",...} or array [{"kind":"camera","value":"allow"},...]
    bool secure = false;
};

namespace tools_pages_detail {
// "camera" -> "Camera", "user_agent" -> "User agent".
inline std::string kind_label(std::string k) {
    for (char& c : k) if (c == '_' || c == '-') c = ' ';
    if (!k.empty() && k[0] >= 'a' && k[0] <= 'z') k[0] = static_cast<char>(k[0] - 'a' + 'A');
    return k;
}
inline std::string state_label(const std::string& v) {
    if (v == "allow") return "Allowed";
    if (v == "block") return "Blocked";
    if (v == "ask" || v.empty()) return "Ask";
    return v;
}
}  // namespace tools_pages_detail

// Sends: clear_site_data:{host}. "Site settings" is a plain link to horeyeus://site-settings.
inline std::string page_info_html(const PageInfoData& info, const UserConfig* cfg = nullptr) {
    namespace d = tools_pages_detail;
    std::ostringstream body;
    body << "<section class=\"card\"><dl class=\"kv\">"
         << "<dt>Address</dt><dd>" << d::esc(info.url) << "</dd>"
         << "<dt>Connection</dt><dd>";
    if (info.secure) {
        body << "<span class=\"badge badge-ok\">Secure</span>";
        if (!info.tls_summary.empty()) body << " " << d::esc(info.tls_summary);
    } else {
        body << "<strong style=\"color:var(--danger)\">Not secure - information you send can be read by others</strong>";
    }
    body << "</dd><dt>Cookies</dt><dd>" << info.cookie_count << (info.cookie_count == 1 ? " cookie" : " cookies") << "</dd>"
         << "<dt>Trackers blocked</dt><dd>" << info.tracker_count << "</dd>"
         << "<dt>Permissions</dt><dd>";
    std::vector<std::pair<std::string, std::string>> perms;
    passkeys::Json pj;
    if (!info.perms_json.empty() && d::parse(info.perms_json, pj)) {
        if (pj.is_object()) {
            for (const auto& m : pj.members) {
                if (m.second.is_string()) perms.emplace_back(m.first, m.second.string);
            }
        } else if (pj.is_array()) {
            for (const auto& it : pj.items) {
                if (!it.is_object()) continue;
                std::string k = it.get_string("kind", it.get_string("name"));
                if (!k.empty()) perms.emplace_back(k, it.get_string("value", it.get_string("state")));
            }
        }
    }
    if (perms.empty()) {
        body << "<span class=\"muted\">No special permissions set for this site</span>";
    } else {
        for (const auto& p : perms) {
            body << "<div>" << d::esc(d::kind_label(p.first)) << ": <strong>" << d::esc(d::state_label(p.second))
                 << "</strong></div>";
        }
    }
    body << "</dd></dl></section>"
         << "<section class=\"card\"><div class=\"actions\">"
         << "<a class=\"btn\" href=\"horeyeus://site-settings\">Site settings</a>"
         << "<button type=\"button\" class=\"btn btn-del\" data-host=\"" << d::esc(info.host) << "\" onclick=\"clearSiteData(this)\""
         << (info.host.empty() ? " disabled" : "") << ">Clear data for this site</button></div></section>";
    const std::string script =
        "function clearSiteData(b){post('clear_site_data:'+JSON.stringify({host:b.dataset.host}));"
        "b.disabled=true;b.textContent='Clearing\\u2026';}";
    return d::page(info.host.empty() ? "Page info" : "Page info: " + info.host, "", "", body.str(), script, "Page info", cfg);
}

} // namespace horeyeus
