// ui_save.hpp: pure logic for saving pages, downloads and notifications (Linux wiring, tag "save"). No GTK calls.
#pragma once

#include <algorithm>
#include <cctype>
#include <string>

#include "port_common.hpp"

namespace horeyeus {

// [save] download defects: is a "load failed" report really a navigation that turned into a download?
// WebKit reports such a hand-off as a failure of the page load: WebKitPolicyError ("webkit-policy-error-quark")
// FRAME_LOAD_INTERRUPTED_BY_POLICY_CHANGE = 102 ("Frame load interrupted"), or WebKitNetworkError
// ("webkit-network-error-quark") CANCELLED = 302. Such a failure must not show the error page and must not mark
// the tab as an error page. The domain is compared case-insensitively, as a substring, so both the quark string
// and the class name ("WebKitPolicyError") are accepted.
inline bool is_download_handoff_failure(const std::string& domain, int code) {
    std::string d = domain;
    for (char& c : d) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (d.find("policy") != std::string::npos) return code == 102;
    if (d.find("network") != std::string::npos) return code == 302;
    return false;
}

// [save] A56/A65: the suggested file name for "Save page as" (ext = ".mhtml") and "Save as PDF" (ext = ".pdf"). It is the
// page title (path separators turned into "_"), else the host of the address, else "page"; always through
// port::sanitize_filename, so control characters, reserved names and over-long names are handled in one place.
inline std::string page_save_name(const std::string& title, const std::string& url, const std::string& ext) {
    std::string base;
    for (char c : title) base.push_back(c == '/' || c == '\\' ? '_' : c);
    const auto first = base.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) base.clear();
    else base = base.substr(first);
    if (base.empty()) {
        const auto scheme = url.find("://");
        if (scheme != std::string::npos) {
            const auto start = scheme + 3;
            const auto end = url.find_first_of("/?#:", start);
            base = url.substr(start, end == std::string::npos ? std::string::npos : end - start);
        }
    }
    if (base.empty()) base = "page";
    return port::sanitize_filename(base + ext);
}

}  // namespace horeyeus
