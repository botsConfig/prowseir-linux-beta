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

// ==================== A20: SCROLL POSITION RESTORE ====================
// Saves the scroll offset of the top frame when the page is hidden or unloaded. Posts the page
// message "scroll-pos:{"y":<integer>}" (name "scroll-pos:" followed by a JSON payload).
inline std::string scroll_save_js() {
    return R"JS((function(){
try{
  var W=window;
  if(W.top!==W) return;
  if(W.__horeyeusScrollSave) return;
  W.__horeyeusScrollSave=true;
  function post(m){
    try{
      var h=W.webkit&&W.webkit.messageHandlers&&W.webkit.messageHandlers.horeyeus;
      if(h) h.postMessage(String(m));
    }catch(_){}
  }
  function pos(){
    var d=document,y=W.pageYOffset;
    if(!y&&d.documentElement) y=d.documentElement.scrollTop;
    if(!y&&d.body) y=d.body.scrollTop;
    y=Math.round(+y||0);
    return y>0?y:0;
  }
  var last=-1;
  function save(){
    try{
      var y=pos();
      if(y===last) return;
      last=y;
      post('scroll-pos:'+JSON.stringify({y:y}));
    }catch(_){}
  }
  W.addEventListener('pagehide',save,true);
  document.addEventListener('visibilitychange',function(){
    try{ if(document.visibilityState==='hidden') save(); }catch(_){}
  },true);
}catch(_){}
})();)JS";
}

// Scrolls the top frame to `y` (negative values count as 0) once the document is tall enough,
// retrying every 100 ms for up to 2 s. Gives up without scrolling when the user scrolls (or uses
// the wheel, touch, keys or mouse) first, or when the page never grows tall enough. Runs once.
inline std::string scroll_restore_js(int y) {
    const std::string target = std::to_string(y > 0 ? y : 0);
    return std::string(R"JS((function(){
try{
  var W=window,D=document;
  if(W.top!==W) return;
  var Y=)JS") + target + R"JS(;
  if(!(Y>0)) return;
  if(W.__horeyeusScrollRestore) return;
  W.__horeyeusScrollRestore=true;
  var done=false,timer=0,start=Date.now(),deadline=start+2000;
  function cur(){
    var y=W.pageYOffset;
    if(!y&&D.documentElement) y=D.documentElement.scrollTop;
    if(!y&&D.body) y=D.body.scrollTop;
    return Math.round(+y||0);
  }
  var origin=cur();
  var evs=['wheel','touchstart','mousedown','keydown'];
  function stop(){
    done=true;
    if(timer){ try{ W.clearInterval(timer); }catch(_){} timer=0; }
    for(var i=0;i<evs.length;i++){ try{ W.removeEventListener(evs[i],stop,true); }catch(_){} }
  }
  for(var i=0;i<evs.length;i++){ try{ W.addEventListener(evs[i],stop,{capture:true,passive:true}); }catch(_){} }
  function tick(){
    try{
      if(done) return;
      if(Math.abs(cur()-origin)>2){ stop(); return; }
      var de=D.documentElement,b=D.body;
      var h=Math.max(de?de.scrollHeight:0,b?b.scrollHeight:0);
      if(h-(W.innerHeight||0)>=Y){
        try{ W.scrollTo({left:W.pageXOffset||0,top:Y,behavior:'instant'}); }
        catch(_){ W.scrollTo(W.pageXOffset||0,Y); }
        stop();
        return;
      }
      if(Date.now()>=deadline) stop();
    }catch(_){ stop(); }
  }
  timer=W.setInterval(tick,100);
  tick();
}catch(_){}
})();)JS";
}

// ==================== A28: VIM-STYLE KEYS ====================
// j/k scroll a line, d/u half a page, gg / G top / bottom, H / L history back / forward.
// The caller injects this only when vim mode is on. Inert while focus is in an input, textarea,
// select or contenteditable (also inside shadow roots), with Ctrl/Alt/Meta held, while composing
// text, and for every key it does not use (those are neither prevented nor stopped). Listens in the
// bubble phase so a page that handles a key itself (and calls preventDefault) wins.
inline std::string vim_scroll_js() {
    return R"JS((function(){
try{
  var W=window,D=document;
  if(W.top!==W) return;
  if(W.__horeyeusVimScroll) return;
  W.__horeyeusVimScroll=true;
  var LINE=48,pendingG=0;
  function editable(el){
    try{
      if(!el||el.nodeType!==1) return false;
      var t=(el.tagName||'').toUpperCase();
      if(t==='INPUT'||t==='TEXTAREA'||t==='SELECT') return true;
      if(el.isContentEditable) return true;
      var ce=el.getAttribute&&el.getAttribute('contenteditable');
      if(ce!==null&&ce!==undefined&&String(ce).toLowerCase()!=='false') return true;
      var role=el.getAttribute&&el.getAttribute('role');
      if(role==='textbox'||role==='combobox'||role==='searchbox') return true;
    }catch(_){}
    return false;
  }
  function focusEditable(e){
    try{
      if(D.designMode==='on') return true;
      var path=e.composedPath?e.composedPath():[];
      if(path.length&&editable(path[0])) return true;
      if(editable(e.target)) return true;
      var a=D.activeElement,guard=0;
      while(a&&guard++<20){
        if(editable(a)) return true;
        a=a.shadowRoot?a.shadowRoot.activeElement:null;
      }
    }catch(_){ return true; }
    return false;
  }
  function scrollBy(dy){
    try{ W.scrollBy({left:0,top:dy,behavior:'auto'}); }catch(_){ W.scrollBy(0,dy); }
  }
  function pageH(){
    var de=D.documentElement,b=D.body;
    return Math.max(de?de.scrollHeight:0,b?b.scrollHeight:0);
  }
  W.addEventListener('keydown',function(e){
    try{
      if(e.defaultPrevented||e.isComposing) return;
      if(e.ctrlKey||e.altKey||e.metaKey) return;
      var k=e.key;
      if(pendingG&&Date.now()-pendingG>800) pendingG=0;
      if(focusEditable(e)){ pendingG=0; return; }
      if(k==='g'){
        if(e.repeat){ return; }
        if(pendingG){ pendingG=0; e.preventDefault(); scrollBy(-pageH()); }
        else{ pendingG=Date.now(); e.preventDefault(); }
        return;
      }
      pendingG=0;
      switch(k){
        case 'j': e.preventDefault(); scrollBy(LINE); break;
        case 'k': e.preventDefault(); scrollBy(-LINE); break;
        case 'd': e.preventDefault(); scrollBy(Math.round((W.innerHeight||600)/2)); break;
        case 'u': e.preventDefault(); scrollBy(-Math.round((W.innerHeight||600)/2)); break;
        case 'G': if(e.repeat) return; e.preventDefault(); scrollBy(pageH()); break;
        case 'H': if(e.repeat) return; e.preventDefault(); W.history.back(); break;
        case 'L': if(e.repeat) return; e.preventDefault(); W.history.forward(); break;
        default: break;
      }
    }catch(_){}
  },false);
}catch(_){}
})();)JS";
}

// ==================== A50: ADDRESS AUTOFILL ====================
// Fills the empty address fields of the current page from a profile. `profile_json` is a JSON object
// with the optional string keys name, first_name, last_name, email, phone, street, city, postcode
// (alias zip) and country; it is embedded as an escaped string literal and parsed inside the page, so
// no profile text can break out of the script. Fields are matched by their autocomplete attribute
// first, then by name/id/placeholder/aria-label/label hints. Only empty, visible, enabled text-like
// fields (and a country <select>) are filled; password, credit-card, one-time-code, search, hidden,
// file, checkbox, radio and button fields are never touched; the form is never submitted. input and
// change events are fired so frameworks notice. The script evaluates to the number of fields filled.
inline std::string autofill_fill_js(const std::string& profile_json) {
    return std::string(R"JS((function(){
try{
  var W=window,D=document,filled=0;
  var P;
  try{ P=JSON.parse()JS") + content_scripts_detail::js_literal(profile_json) + R"JS(); }catch(_){ return 0; }
  if(!P||typeof P!=='object') return 0;
  function s(v){ return (typeof v==='string'||typeof v==='number')?String(v).trim():''; }
  var V={
    name:s(P.name),first:s(P.first_name),last:s(P.last_name),email:s(P.email),phone:s(P.phone),
    street:s(P.street),city:s(P.city),postcode:s(P.postcode||P.zip),country:s(P.country)
  };
  var parts=V.name?V.name.split(/\s+/):[];
  if(!V.first&&parts.length) V.first=parts[0];
  if(!V.last&&parts.length>1) V.last=parts.slice(1).join(' ');
  if(!V.name&&(V.first||V.last)) V.name=(V.first+' '+V.last).trim();
  // autocomplete tokens -> key
  var AC={
    'name':'name','given-name':'first','additional-name':'','address-line2':'','address-line3':'','address-level1':'','address-level3':'','address-level4':'','family-name':'last','email':'email',
    'tel':'phone','tel-national':'phone','street-address':'street','address-line1':'street',
    'address-level2':'city','postal-code':'postcode','country':'country','country-name':'country'
  };
  var NOFILL_AC=/^(cc-|current-password|new-password|one-time-code|username|transaction|bday|sex|organization|cc)/;
  var SKIP_TYPE=/^(password|hidden|submit|button|reset|image|file|checkbox|radio|range|color|search|date|datetime-local|month|week|time|number|url)$/;
  var SKIP_HINT=/(pass(word|wd)?|pwd|card|cc[-_ ]?(num|number|exp|csc|cvc|cvv)|cvv|cvc|csc|iban|account[-_ ]?num|otp|one[-_ ]?time|captcha|search|query|coupon|promo|voucher|user[-_ ]?name|login|company|organi[sz]ation|e-?mail[-_ ]?confirm|country[-_ ]?code|dial|display[-_ ]?name|screen[-_ ]?name|nick|(^|[^a-z])(apt|suite|apartment|flat|unit)([^a-z]|$)|line[-_ ]?[23])/;
  var HINTS=[
    ['email',/e-?mail/],
    ['phone',/(^|[^a-z])(phone|tel|telephone|mobile|cell|gsm)([^a-z]|$)/],
    ['postcode',/(post(al)?[-_ ]?code|zip|postcode|(^|[^a-z])psc([^a-z]|$))/],
    ['city',/(^|[^a-z])(city|town|locality|suburb|municipality)([^a-z]|$)/],
    ['country',/(country|nation)/],
    ['street',/(street|address[-_ ]?(line)?[-_ ]?1?|addr(ess)?([^a-z]|$)|adresa|ulice)/],
    ['first',/(first[-_ ]?name|given[-_ ]?name|forename|fname)/],
    ['last',/(last[-_ ]?name|family[-_ ]?name|surname|lname)/],
    ['name',/(^|[^a-z])(full[-_ ]?name|your[-_ ]?name|name)([^a-z]|$)/]
  ];
  function visible(el){
    try{
      if(el.hidden) return false;
      var st=W.getComputedStyle(el);
      if(st.display==='none'||st.visibility==='hidden') return false;
      return el.getClientRects().length>0;
    }catch(_){ return false; }
  }
  function labelText(el){
    var t='';
    try{
      if(el.labels&&el.labels.length){ for(var i=0;i<el.labels.length;i++) t+=' '+el.labels[i].textContent; }
      var al=el.getAttribute('aria-labelledby');
      if(al){
        al.split(/\s+/).forEach(function(id){ var n=id&&D.getElementById(id); if(n) t+=' '+n.textContent; });
      }
    }catch(_){}
    return t;
  }
  function classify(el){
    var ac=(el.getAttribute('autocomplete')||'').toLowerCase().trim();
    if(ac&&ac!=='on'&&ac!=='off'){
      var toks=ac.split(/\s+/),last=toks[toks.length-1];
      if(NOFILL_AC.test(last)||toks.some(function(t){ return NOFILL_AC.test(t); })) return '';
      if(Object.prototype.hasOwnProperty.call(AC,last)) return AC[last];
    }
    var hint=[el.getAttribute('name'),el.id,el.getAttribute('placeholder'),el.getAttribute('aria-label'),labelText(el)]
      .join(' ').toLowerCase().replace(/\s+/g,' ');
    if(SKIP_HINT.test(hint)) return '';
    for(var i=0;i<HINTS.length;i++){ if(HINTS[i][1].test(hint)) return HINTS[i][0]; }
    return '';
  }
  var proto={INPUT:W.HTMLInputElement&&W.HTMLInputElement.prototype,TEXTAREA:W.HTMLTextAreaElement&&W.HTMLTextAreaElement.prototype};
  function setValue(el,v){
    var p=proto[el.tagName],d=p&&Object.getOwnPropertyDescriptor(p,'value');
    if(d&&d.set) d.set.call(el,v); else el.value=v;
  }
  function fire(el){
    try{
      var ev;
      try{ ev=new InputEvent('input',{bubbles:true,composed:true,inputType:'insertReplacementText',data:null}); }
      catch(_){ ev=new Event('input',{bubbles:true}); }
      el.dispatchEvent(ev);
      el.dispatchEvent(new Event('change',{bubbles:true}));
    }catch(_){}
  }
  function norm(x){ return String(x||'').toLowerCase().replace(/[^a-z0-9]+/g,' ').trim(); }
  function fillSelect(el,v){
    var want=norm(v);
    if(!want) return false;
    var cur=el.options[el.selectedIndex];
    if(cur&&cur.value!==''&&el.selectedIndex>0) return false;
    if(cur&&cur.value!==''&&el.selectedIndex===0&&!cur.disabled&&!/(select|choose|pick|vyber)/i.test(cur.text)) return false;
    var hit=-1;
    for(var i=0;i<el.options.length;i++){
      var o=el.options[i];
      if(o.disabled||o.value==='') continue;
      var a=norm(o.text),b=norm(o.value);
      if(a===want||b===want){ hit=i; break; }
      if(hit<0&&want.length>3&&a.indexOf(want)===0) hit=i;
    }
    if(hit<0) return false;
    el.selectedIndex=hit;
    fire(el);
    return true;
  }
  var els=D.querySelectorAll('input,textarea,select');
  var limit=Math.min(els.length,600);
  for(var i=0;i<limit;i++){
    var el=els[i];
    try{
      if(el.disabled||el.readOnly) continue;
      var tag=el.tagName;
      if(tag==='INPUT'){
        var ty=(el.getAttribute('type')||'text').toLowerCase();
        if(SKIP_TYPE.test(ty)) continue;
      }
      if(!visible(el)) continue;
      var key=classify(el);
      if(!key) continue;
      var val=V[key];
      if(!val) continue;
      if(tag==='SELECT'){
        if(key==='country'&&fillSelect(el,val)) filled++;
        continue;
      }
      if(String(el.value||'').trim()!=='') continue;
      setValue(el,val);
      fire(el);
      filled++;
    }catch(_){}
  }
  return filled;
}catch(_){ return 0; }
})();)JS";
}

}  // namespace horeyeus
