// ui_save.hpp: pure logic for saving pages, downloads and notifications (Linux wiring, tag "save"). No GTK calls.
#pragma once

#include <algorithm>
#include <cctype>
#include <string>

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

}  // namespace horeyeus
