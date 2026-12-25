// Named tab sessions: save the open tabs under a name, list them, load them back, delete them.
// Pure C++, header-only, no GTK. One file per session under a directory; a name can never leave that directory.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#if !defined(_WIN32)
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace horeyeus {

struct SessionTab {
    std::string url, title;
    bool pinned = false;
};

namespace sessions_store_detail {

inline constexpr const char* kExt = ".session";
inline constexpr const char* kMagic = "PROWSEIR-SESSION 1";
inline constexpr size_t kMaxNameBytes = 60;

inline bool is_ws(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; }

// Length of the valid UTF-8 sequence at s[i], 0 if invalid.
inline size_t utf8_seq_len(const std::string& s, size_t i) {
    unsigned char c = static_cast<unsigned char>(s[i]);
    if (c < 0x80) return 1;
    size_t n = 0;
    uint32_t cp = 0, min = 0;
    if ((c & 0xE0) == 0xC0) { n = 2; cp = c & 0x1F; min = 0x80; }
    else if ((c & 0xF0) == 0xE0) { n = 3; cp = c & 0x0F; min = 0x800; }
    else if ((c & 0xF8) == 0xF0) { n = 4; cp = c & 0x07; min = 0x10000; }
    else return 0;
    if (i + n > s.size()) return 0;
    for (size_t k = 1; k < n; ++k) {
        unsigned char cc = static_cast<unsigned char>(s[i + k]);
        if ((cc & 0xC0) != 0x80) return 0;
        cp = (cp << 6) | (cc & 0x3F);
    }
    if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return 0;
    return n;
}

inline std::string trim_name(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && is_ws(s[b])) ++b;
    while (e > b && (is_ws(s[e - 1]) || s[e - 1] == '.')) --e;  // trailing dots and spaces are trouble on Windows
    return s.substr(b, e - b);
}

inline std::string escape(const std::string& s) {
    std::string out;
    for (char c : s) {
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out += c;
        }
    }
    return out;
}

inline std::string unescape(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            char n = s[++i];
            switch (n) {
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case '\\': out += '\\'; break;
                default: out += '\\'; out += n;
            }
        } else {
            out += s[i];
        }
    }
    return out;
}

inline std::filesystem::path session_path(const std::string& dir, const std::string& clean_name) {
    return std::filesystem::path(dir) / (clean_name + kExt);
}

}  // namespace sessions_store_detail

// Makes a session name safe as a file name: trims, drops path separators, control characters and other characters
// that file systems reject, drops invalid UTF-8, removes leading dots, cuts to 60 bytes on a UTF-8 boundary.
// Returns "" when nothing is left.
inline std::string sanitize_session_name(const std::string& raw) {
    using namespace sessions_store_detail;
    std::string out;
    for (size_t i = 0; i < raw.size();) {
        unsigned char c = static_cast<unsigned char>(raw[i]);
        size_t n = utf8_seq_len(raw, i);
        if (n == 0) { ++i; continue; }  // invalid byte
        if (n == 1) {
            bool bad = c < 0x20 || c == 0x7F || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' ||
                       c == '"' || c == '<' || c == '>' || c == '|';
            if (!bad) out += static_cast<char>(c);
        } else if (n == 2 && c == 0xC2 && static_cast<unsigned char>(raw[i + 1]) >= 0x80 &&
                   static_cast<unsigned char>(raw[i + 1]) <= 0x9F) {
            // C1 control character: dropped
        } else if (n == 3 && c == 0xE2 && static_cast<unsigned char>(raw[i + 1]) == 0x80 &&
                   (static_cast<unsigned char>(raw[i + 2]) == 0xA8 || static_cast<unsigned char>(raw[i + 2]) == 0xA9 ||
                    (static_cast<unsigned char>(raw[i + 2]) >= 0xAA && static_cast<unsigned char>(raw[i + 2]) <= 0xAE))) {
            // line/paragraph separators and bidi overrides: dropped
        } else {
            out.append(raw, i, n);
        }
        i += n;
    }
    // trim white space and leading dots
    size_t b = 0;
    while (b < out.size() && (is_ws(out[b]) || out[b] == '.')) ++b;
    out = out.substr(b);
    if (out.size() > kMaxNameBytes) {
        size_t cut = kMaxNameBytes;
        while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) --cut;
        out = out.substr(0, cut);
    }
    return trim_name(out);
}

// Writes the session atomically (temp file in the same directory, then rename) with owner-only permissions.
inline bool save_named_session(const std::string& dir, const std::string& name, const std::vector<SessionTab>& tabs) {
    using namespace sessions_store_detail;
    namespace fs = std::filesystem;
    std::string clean = sanitize_session_name(name);
    if (clean.empty() || dir.empty()) return false;
    std::error_code ec;
    bool existed = fs::is_directory(dir, ec);
    if (!existed) {
        fs::create_directories(dir, ec);
        if (ec) return false;
        fs::permissions(dir, fs::perms::owner_all, fs::perm_options::replace, ec);
    }
    std::string body = std::string(kMagic) + "\n";
    for (const auto& t : tabs) body += std::string(t.pinned ? "1" : "0") + "\t" + escape(t.url) + "\t" + escape(t.title) + "\n";

    fs::path target = session_path(dir, clean);
    // Temp name starts with a dot and lacks the .session suffix, so list_sessions never shows it.
    fs::path tmp = fs::path(dir) / ("." + clean + ".tmp");
#if defined(_WIN32)
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f << body;
        f.close();
        if (!f) { fs::remove(tmp, ec); return false; }
    }
#else
    {
        int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
        if (fd < 0) return false;
        size_t off = 0;
        bool ok = true;
        while (off < body.size()) {
            ssize_t w = ::write(fd, body.data() + off, body.size() - off);
            if (w <= 0) { ok = false; break; }
            off += static_cast<size_t>(w);
        }
        if (ok && ::fsync(fd) != 0) ok = false;
        if (::close(fd) != 0) ok = false;
        if (!ok) { fs::remove(tmp, ec); return false; }
        fs::permissions(tmp, fs::perms::owner_read | fs::perms::owner_write, fs::perm_options::replace, ec);  // a pre-existing temp file
    }
#endif
    fs::rename(tmp, target, ec);
    if (ec) {
        std::error_code ec2;
        fs::remove(tmp, ec2);
        return false;
    }
    return true;
}

// Missing, unreadable or foreign files give an empty list. Lines that do not parse are skipped.
inline std::vector<SessionTab> load_named_session(const std::string& dir, const std::string& name) {
    using namespace sessions_store_detail;
    std::vector<SessionTab> out;
    std::string clean = sanitize_session_name(name);
    if (clean.empty() || dir.empty()) return out;
    std::ifstream f(session_path(dir, clean), std::ios::binary);
    if (!f) return out;
    std::string line;
    if (!std::getline(f, line)) return out;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line != kMagic) return out;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();  // tolerate CRLF
        size_t t1 = line.find('\t');
        if (t1 == std::string::npos) continue;
        size_t t2 = line.find('\t', t1 + 1);
        if (t2 == std::string::npos) continue;
        std::string flag = line.substr(0, t1);
        if (flag != "0" && flag != "1") continue;
        SessionTab t;
        t.pinned = flag == "1";
        t.url = unescape(line.substr(t1 + 1, t2 - t1 - 1));
        t.title = unescape(line.substr(t2 + 1));
        out.push_back(std::move(t));
    }
    return out;
}

// Session names, newest first (by modification time, then by name).
inline std::vector<std::string> list_sessions(const std::string& dir) {
    using namespace sessions_store_detail;
    namespace fs = std::filesystem;
    std::vector<std::pair<fs::file_time_type, std::string>> found;
    std::error_code ec;
    if (dir.empty() || !fs::is_directory(dir, ec)) return {};
    const std::string ext = kExt;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        if (!it->is_regular_file(e2)) continue;
        std::string fn = it->path().filename().string();
        if (fn.size() <= ext.size() || fn.compare(fn.size() - ext.size(), ext.size(), ext) != 0) continue;
        std::string name = fn.substr(0, fn.size() - ext.size());
        if (name.empty() || name[0] == '.') continue;
        auto mt = it->last_write_time(e2);
        if (e2) continue;
        found.emplace_back(mt, name);
    }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) {
        if (a.first != b.first) return a.first > b.first;
        return a.second < b.second;
    });
    std::vector<std::string> out;
    for (auto& p : found) out.push_back(std::move(p.second));
    return out;
}

inline bool delete_session(const std::string& dir, const std::string& name) {
    using namespace sessions_store_detail;
    std::string clean = sanitize_session_name(name);
    if (clean.empty() || dir.empty()) return false;
    std::error_code ec;
    return std::filesystem::remove(session_path(dir, clean), ec) && !ec;
}

}  // namespace horeyeus
