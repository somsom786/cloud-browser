// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_scanner_script.h"

#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"

namespace cloud {

namespace {

// Runs in an isolated world: it shares the page's DOM and nothing else, so
// the page cannot see or change it. It only reads: it never clicks, types or
// navigates, never reads form fields or contenteditable composers, and puts
// nothing into the page. The adapters below are the only site-specific part;
// when one finds no container the hit still goes out with no author (the
// generic scanner). The selectors of X, Telegram and Discord follow what
// their pages looked like when written; they are in one table (ADAPTERS) so
// that a change of markup is a one-place fix.
constexpr char kScript[] = R"JS((function() {
  if (window.__cloudScan) { return; }
  var SITE = '__SITE__';
  var MAX_QUEUE = 400, MAX_TEXT = 20000, BUDGET = 400;
  var SOL = /(?<![A-Za-z0-9])[1-9A-HJ-NP-Za-km-z]{32,44}(?![A-Za-z0-9])/g;
  var EVM = /(?<![A-Za-z0-9])0x[0-9a-fA-F]{40}(?![A-Za-z0-9])/g;
  var SKIP = {SCRIPT: 1, STYLE: 1, NOSCRIPT: 1, TEXTAREA: 1, INPUT: 1,
              SELECT: 1, OPTION: 1, TEMPLATE: 1};
  var queue = [], seen = new Set(), pending = new Set(), timer = 0;
  var lastMutation = Date.now(), scanned = 0;

  function lenOk(s) { return typeof s === 'string' ? s.slice(0, 80) : ''; }
  function elOf(n) { return n.nodeType === 3 ? n.parentElement : n; }
  function timeOf(root) {
    var t = root && root.querySelector && root.querySelector('time[datetime]');
    var v = t ? Date.parse(t.getAttribute('datetime')) : NaN;
    return isFinite(v) ? v : 0;
  }
  function editable(el) {
    return !!(el && el.closest &&
              el.closest('textarea,input,[contenteditable=""],' +
                         '[contenteditable="true"],[role="textbox"]'));
  }

  // Each adapter returns {author, post, ts, quoted, ad} for the container of
  // `el`, or null when it does not recognise one.
  var ADAPTERS = {
    x: function(el) {
      var art = el.closest('article');
      if (!art) { return null; }
      var main = art.querySelector('[data-testid="tweetText"]');
      var inMain = !!(main && main.contains(el));
      var t = art.querySelector('a[href*="/status/"] time');
      var a = t && t.closest('a');
      var m = a && /^\/([A-Za-z0-9_]{1,15})\/status\/(\d+)/.exec(a.getAttribute('href') || '');
      return {author: inMain && m ? m[1] : '', post: m ? m[2] : '',
              ts: timeOf(art), quoted: !inMain,
              ad: !!art.querySelector('[data-testid="placementTracking"]')};
    },
    telegram: function(el) {
      var msg = el.closest('.Message,.message-list-item,.bubble,.message');
      if (!msg) { return null; }
      var who = msg.querySelector('.message-title-name,.sender-name,.peer-title,.name');
      var chat = document.querySelector('.ChatInfo .title,.chat-info .peer-title,#MiddleColumn .fullName');
      var time = msg.querySelector('.message-time,.time');
      var ts = time ? Date.parse(time.getAttribute('title') || '') : NaN;
      return {author: lenOk((who && who.textContent || chat && chat.textContent || '').trim()),
              post: msg.getAttribute('data-message-id') || msg.id || '',
              ts: isFinite(ts) ? ts : 0, quoted: false, ad: false};
    },
    discord: function(el) {
      var li = el.closest('li[id^="chat-messages-"]');
      if (!li) { return null; }
      var node = li, name = null;
      for (var i = 0; node && i < 40 && !name; i++, node = node.previousElementSibling) {
        name = node.querySelector('h3 [class*="username"]');
      }
      return {author: lenOk(name && name.textContent.trim() || ''),
              post: li.id, ts: timeOf(li), quoted: !!el.closest('[class*="repliedMessage"]'),
              ad: false};
    }
  };

  function context(node) {
    var el = elOf(node);
    if (!el) { return null; }
    var ad = ADAPTERS[SITE];
    try { return ad ? ad(el) : null; } catch (e) { return null; }
  }

  function push(ca, kind, node) {
    var c = context(node) || {author: '', post: '', ts: 0, quoted: false, ad: false};
    var key = ca + '|' + c.post + '|' + c.author;
    if (seen.has(key)) { return; }
    if (seen.size > 5000) { seen.clear(); }
    seen.add(key);
    if (queue.length >= MAX_QUEUE) { queue.shift(); }
    queue.push({ca: ca, kind: kind, author: c.author, post: c.post, ts: c.ts,
                quoted: !!c.quoted, ad: !!c.ad});
  }

  function scanString(s, kind, node) {
    if (!s || s.length < 32 || s.length > MAX_TEXT) { return; }
    var m;
    SOL.lastIndex = 0;
    while ((m = SOL.exec(s))) {
      var v = m[0];
      if (/[0-9]/.test(v) && /[a-z]/.test(v) && /[A-Z]/.test(v)) { push(v, kind, node); }
    }
    EVM.lastIndex = 0;
    while ((m = EVM.exec(s))) { push(m[0], kind, node); }
  }

  function scanNode(root) {
    if (!root) { return; }
    if (root.nodeType === 3) {
      var p = root.parentElement;
      if (p && !SKIP[p.tagName] && !editable(p)) { scanString(root.nodeValue, 'text', root); }
      return;
    }
    if (root.nodeType !== 1 || SKIP[root.tagName] || editable(root)) { return; }
    var walker = document.createTreeWalker(root, NodeFilter.SHOW_TEXT);
    var n, count = 0;
    while ((n = walker.nextNode()) && count++ < 4000) {
      var pe = n.parentElement;
      if (pe && !SKIP[pe.tagName] && !editable(pe)) { scanString(n.nodeValue, 'text', n); }
    }
    var anchors = root.querySelectorAll ? root.querySelectorAll('a[href]') : [];
    for (var i = 0; i < anchors.length && i < 2000; i++) {
      var href = anchors[i].getAttribute('href') || '';
      if (href.length >= 32 && href.length < 2048 && !editable(anchors[i])) {
        var d = href;
        try { d = decodeURIComponent(href); } catch (e) {}
        scanString(d.replace(/[\/?#=&:]/g, ' '), 'href', anchors[i]);
      }
    }
    scanned++;
  }

  function flush() {
    timer = 0;
    var nodes = Array.from(pending).slice(0, BUDGET);
    nodes.forEach(function(n) { pending.delete(n); });
    nodes.forEach(function(n) {
      try { if (n.isConnected) { scanNode(n); } } catch (e) {}
    });
    if (pending.size) { timer = setTimeout(flush, 120); }
  }
  function later(n) {
    if (pending.size < 5000) { pending.add(n); }
    if (!timer) { timer = setTimeout(flush, 150); }
  }

  var observer = new MutationObserver(function(records) {
    lastMutation = Date.now();
    for (var i = 0; i < records.length; i++) {
      var r = records[i];
      if (r.type === 'characterData') { later(r.target); continue; }
      for (var j = 0; j < r.addedNodes.length; j++) { later(r.addedNodes[j]); }
    }
  });
  observer.observe(document.documentElement,
                   {childList: true, subtree: true, characterData: true});
  later(document.body || document.documentElement);

  var PHOTOS = {
    x: 'article a[href*="/photo/"] img[src*="pbs.twimg.com/media/"]',
    telegram: '.Message .media-inner img,.bubble img.media-photo',
    discord: 'li[id^="chat-messages-"] img[src*="/attachments/"]'
  };
  var seenImages = new Set();
  // The pictures of posts that have not been handed over yet.
  function images() {
    var out = [];
    if (!PHOTOS[SITE]) { return out; }
    var all = document.querySelectorAll(PHOTOS[SITE]);
    for (var i = all.length - 1; i >= 0 && out.length < 6; i--) {
      var img = all[i], src = img.currentSrc || img.src;
      if (!src || !img.complete || img.naturalWidth < 160) { continue; }
      src = src.replace(/([?&]name=)\w+/, '$1large');
      if (seenImages.has(src)) { continue; }
      if (seenImages.size > 2000) { seenImages.clear(); }
      seenImages.add(src);
      var c = context(img) || {author: '', post: '', ts: 0, ad: false};
      if (SITE === 'x') {
        // The link of a photo names its post, also inside a quote.
        var m = /^\/([A-Za-z0-9_]{1,15})\/status\/(\d+)/.exec(
            img.closest('a').getAttribute('href') || '');
        c = {author: m ? m[1] : '', post: m ? m[2] : '', ts: c.ts,
             quoted: !!m && m[2] !== c.post, ad: c.ad};
      }
      out.push({src: src, author: c.author, post: c.post, ts: c.ts,
                quoted: !!c.quoted, ad: !!c.ad});
    }
    return out;
  }

  window.__cloudScan = true;
  window.__cloudDrain = function(withImages) {
    var items = queue.splice(0, 100);
    return JSON.stringify({
      v: 1, path: location.pathname.slice(0, 64), ready: document.readyState,
      mut: lastMutation, scanned: scanned, items: items,
      images: withImages ? images() : []});
  };
})();)JS";

}  // namespace

std::u16string ScannerScript(std::string_view site) {
  std::string script = kScript;
  base::ReplaceFirstSubstringAfterOffset(&script, 0, "__SITE__", site);
  return base::UTF8ToUTF16(script);
}

std::u16string DrainExpression(bool images) {
  return images ? u"window.__cloudDrain ? window.__cloudDrain(true) : null"
                : u"window.__cloudDrain ? window.__cloudDrain(false) : null";
}

}  // namespace cloud
