#pragma once
// JavaScript and CSS payloads that the browser injects into web pages for page features:
// forced dark mode, scroll position restore, reader view, vim-style keys, address autofill.
// Every function is a pure string builder (no I/O). Every script is an IIFE: it leaks no globals,
// guards against double injection, never throws and sends nothing but the existing page-to-browser
// message (window.webkit.messageHandlers.horeyeus.postMessage(String), the same channel as
// kBootUserScript in js_payloads.hpp). Messages follow the "name:payload" convention.

#include <string>

namespace horeyeus {

namespace content_scripts_detail {

// Turns arbitrary bytes into a pure-ASCII, double-quoted JavaScript string literal. Quotes,
// backslashes, control characters, '<' '>' '&' (so "</script>" can never close an HTML script
// element) and every non-ASCII character are written as \uXXXX; invalid UTF-8 becomes U+FFFD.
inline std::string js_literal(const std::string& s) {
    static const char* hex = "0123456789abcdef";
    std::string out = "\"";
    out.reserve(s.size() + 8);
    auto put_u = [&](unsigned cu) {
        out += "\\u";
        out += hex[(cu >> 12) & 15];
        out += hex[(cu >> 8) & 15];
        out += hex[(cu >> 4) & 15];
        out += hex[cu & 15];
    };
    const size_t n = s.size();
    for (size_t i = 0; i < n;) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            ++i;
            switch (c) {
                case '"': out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                default:
                    if (c < 0x20 || c == 0x7f || c == '<' || c == '>' || c == '&' || c == '\'') put_u(c);
                    else out += static_cast<char>(c);
            }
            continue;
        }
        unsigned len = 0, cp = 0, min = 0;
        if ((c & 0xE0) == 0xC0) { len = 2; cp = c & 0x1F; min = 0x80; }
        else if ((c & 0xF0) == 0xE0) { len = 3; cp = c & 0x0F; min = 0x800; }
        else if ((c & 0xF8) == 0xF0) { len = 4; cp = c & 0x07; min = 0x10000; }
        bool ok = len != 0 && i + len <= n;
        for (unsigned k = 1; ok && k < len; ++k) {
            const unsigned char cc = static_cast<unsigned char>(s[i + k]);
            if ((cc & 0xC0) != 0x80) ok = false;
            else cp = (cp << 6) | (cc & 0x3F);
        }
        if (ok && (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))) ok = false;
        if (!ok) { put_u(0xFFFD); ++i; continue; }
        i += len;
        if (cp >= 0x10000) {
            cp -= 0x10000;
            put_u(0xD800 + (cp >> 10));
            put_u(0xDC00 + (cp & 0x3FF));
        } else {
            put_u(cp);
        }
    }
    out += '"';
    return out;
}

}  // namespace content_scripts_detail

// ==================== A6: FORCED DARK MODE ====================
// The CSS the caller injects (in a <style>) when the guard below says the page is not dark yet.
// The whole page is inverted and hue-rotated (so colours keep their hue), then pictures, video,
// canvas, SVG images, frames and inline background images are inverted back to look natural.
// Pictures nested in an already re-inverted element are left alone (a second inversion would undo it).
inline std::string force_dark_css() {
    return
        "html{filter:invert(1) hue-rotate(180deg) !important;background-color:#fff !important;}"
        "img,video,picture,canvas,svg image,iframe,[style*=\"background-image\"]"
        "{filter:invert(1) hue-rotate(180deg) !important;}"
        "picture img,picture source,[style*=\"background-image\"] img,[style*=\"background-image\"] video,"
        "[style*=\"background-image\"] canvas,iframe img,video img,canvas img"
        "{filter:none !important;}";
}

// Evaluates to true when forced dark mode should be applied and to false when the page already is
// dark (declares only color-scheme dark through meta or CSS, or paints a dark background, or has
// light text on no background) and on any error (fail safe: leave the page alone). Reads only
// computed styles; changes nothing.
inline std::string force_dark_guard_js() {
    return R"JS((function(){
try{
  var d=document,de=d.documentElement,W=window;
  if(!de) return false;
  function onlyDark(v){
    v=String(v||'').toLowerCase();
    return v.indexOf('dark')>=0 && v.indexOf('light')<0;
  }
  var m=d.querySelectorAll('meta[name="color-scheme"]');
  for(var i=0;i<m.length;i++){ if(onlyDark(m[i].getAttribute('content'))) return false; }
  try{ if(onlyDark(W.getComputedStyle(de).colorScheme)) return false; }catch(_){}
  function parse(c){
    c=String(c||'').trim().toLowerCase();
    var r=/^rgba?\(\s*([\d.]+)[\s,]+([\d.]+)[\s,]+([\d.]+)(?:[\s,/]+([\d.]+)(%?))?\s*\)$/.exec(c);
    if(r){
      var a=r[4]===undefined?1:parseFloat(r[4]); if(r[5]==='%') a/=100;
      return {r:+r[1],g:+r[2],b:+r[3],a:a};
    }
    r=/^color\(\s*srgb\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)(?:\s*\/\s*([\d.]+)(%?))?\s*\)$/.exec(c);
    if(r){
      var a2=r[4]===undefined?1:parseFloat(r[4]); if(r[5]==='%') a2/=100;
      return {r:r[1]*255,g:r[2]*255,b:r[3]*255,a:a2};
    }
    return null;
  }
  function lum(c){ return (0.2126*c.r+0.7152*c.g+0.0722*c.b)/255; }
  var els=[d.body,de];
  for(var j=0;j<els.length;j++){
    var el=els[j]; if(!el) continue;
    var bg=parse(W.getComputedStyle(el).backgroundColor);
    if(bg && bg.a>=0.5) return !(lum(bg)<0.4);
  }
  // No background colour anywhere: the canvas is white unless the text is light (dark design with an image or gradient).
  if(d.body){
    var fg=parse(W.getComputedStyle(d.body).color);
    if(fg && lum(fg)>0.75 && !d.body.style.backgroundImage) {
      var bi=W.getComputedStyle(d.body).backgroundImage;
      if(bi && bi!=='none') return false;
    }
  }
  return true;
}catch(_){ return false; }
})();)JS";
}

}  // namespace horeyeus
