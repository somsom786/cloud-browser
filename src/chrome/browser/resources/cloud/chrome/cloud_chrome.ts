// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

// The Cloud chrome: top bar, tab strip, sidebar and pane headers. Ported from
// the <script> of the Cloud app's chrome.html; window.ipc messages became
// PageHandler calls and the state arrives through the Page interface.
//
// Security: this page is privileged. Page-controlled strings (titles, URLs)
// only ever reach the DOM through textContent or attributes, never innerHTML.

import {BrowserProxy} from './browser_proxy.js';
import type {CaEntry, Fav, State, Tab, Toast} from './cloud_chrome.mojom-webui.js';
import {DropZone, NavAction, PaneAction, WindowAction} from './cloud_chrome.mojom-webui.js';

const proxy = BrowserProxy.getInstance();
const handler = proxy.handler;

function $<T extends Element = HTMLElement>(s: string): T {
  const el = document.querySelector<T>(s);
  if (!el) {
    throw new Error(`missing ${s}`);
  }
  return el;
}
function q<T extends Element = HTMLElement>(root: ParentNode, s: string): T {
  const el = root.querySelector<T>(s);
  if (!el) {
    throw new Error(`missing ${s}`);
  }
  return el;
}
// Builds static markup only; never pass page-controlled strings.
function h(html: string): HTMLElement {
  const t = document.createElement('template');
  t.innerHTML = html.trim();
  return t.content.firstElementChild as HTMLElement;
}
function text(el: Element, v: unknown) {
  const s = String(v ?? '');
  if (el.textContent !== s) {
    el.textContent = s;
  }
}
const short = (ca: string) =>
    ca.length > 12 ? ca.slice(0, 4) + '…' + ca.slice(-4) : ca;
// Pages that show the address placeholder instead of their URL.
const PLACEHOLDER_HOSTS = new Set(['newtab', 'new-tab-page', 'cloud-newtab']);
function parse(u: string): URL|null {
  try {
    const x = new URL(u);
    if (/^https?:$/.test(x.protocol)) {
      return x;
    }
    // Extension pages (a wallet's approve window, its onboarding page) show
    // their id, so they are never mistaken for a website.
    if (x.protocol === 'chrome-extension:') {
      return x;
    }
    return x.protocol === 'chrome:' && !PLACEHOLDER_HOSTS.has(x.host) ? x :
                                                                        null;
  } catch {
    return null;
  }
}
const hostOf = (u: string) => parse(u)?.host.replace(/^www\./, '') || '';
// Letter-tile colours; each keeps white text above 4.5:1.
const COLORS = [
  '#18122B',
  '#7B2EFF',
  '#C2410C',
  '#3768E6',
  '#13804F',
  '#6D45C9',
  '#C53030',
];
const tint = (s: string) =>
    COLORS[[...s].reduce((a, c) => a + c.charCodeAt(0), 0) % COLORS.length]!;
function ago(t: number) {
  const s = Math.max(0, Math.round((Date.now() - t) / 1000));
  return s < 5 ? 'now' :
      s < 60   ? s + 's' :
      s < 3600 ? Math.floor(s / 60) + 'm' :
                 Math.floor(s / 3600) + 'h';
}
const ICON = (id: string) => `<span class="i ${id}"></span>`;
const probe = document.createElement('i');
const toneCache = new Map<string, string>();
function lumOf(...rgb: number[]) {
  const [r = 0, g = 0, b = 0] = rgb.map(
      (v) => (v /= 255) <= .03928 ? v / 12.92 : ((v + .055) / 1.055) ** 2.4);
  return .2126 * r + .7152 * g + .0722 * b;
}
const INK_L = lumOf(24, 18, 43);
// Which ink reads better on a page's theme colour: "dark" (white ink) or
// "light" (dark ink), plus "mid" when even the better one is under 7:1. Empty
// for unusable colours.
function tone(color: string): string {
  if (!color) {
    return '';
  }
  if (!toneCache.has(color)) {
    probe.style.color = '';
    probe.style.color = color;
    let t = '';
    if (probe.style.color) {
      document.body.appendChild(probe);
      const [r = 0, g = 0, b, a = 1] =
          (getComputedStyle(probe).color.match(/[\d.]+/g) || []).map(Number);
      probe.remove();
      if (b !== undefined && a > .5) {
        const L = lumOf(r, g, b);
        const onWhite = 1.05 / (L + .05);
        const onInk = (L + .05) / (INK_L + .05);
        t = (onWhite > onInk ? 'dark' : 'light') +
            (Math.max(onWhite, onInk) < 7 ? ' mid' : '');
      }
    }
    toneCache.set(color, t);
  }
  return toneCache.get(color)!;
}

// Keyed in-place list update: existing nodes are patched, never rebuilt.
function keyed<T>(
    root: HTMLElement, items: T[], key: (it: T) => string | number,
    make: (it: T) => HTMLElement, patch: (el: HTMLElement, it: T) => void) {
  const old = new Map<string, HTMLElement>();
  for (const el of root.children) {
    old.set((el as HTMLElement).dataset['k']!, el as HTMLElement);
  }
  let prev: HTMLElement|null = null;
  for (const it of items) {
    const k = String(key(it));
    let el = old.get(k);
    let isNew = false;
    if (el) {
      old.delete(k);
    } else {
      el = make(it);
      el.dataset['k'] = k;
      isNew = true;
    }
    patch(el, it);
    const want: Node|null = prev ? prev.nextSibling : root.firstChild;
    if (want !== el) {
      root.insertBefore(el, want);
    }
    if (isNew) {
      const added = el;
      requestAnimationFrame(
          () => requestAnimationFrame(() => added.classList.add('in')));
    }
    prev = el;
  }
  for (const el of old.values()) {
    el.remove();
  }
}

const favHtml =
    `<span class="fav"><img alt=""><span class="lt"></span><span class="i i-page mk"></span></span>`;
const SLOTS: Record<number, number[][]> = {
  2: [[.5, .5, 6.5, 10], [8, .5, 7.5, 10]],
  3: [[.5, .5, 7, 10], [8.5, .5, 7, 4.5], [8.5, 6, 7, 4.5]],
  4: [
    [.5, .5, 7, 4.5],
    [8.5, .5, 7, 4.5],
    [.5, 6, 7, 4.5],
    [8.5, 6, 7, 4.5],
  ],
};
const PANE_NAMES: Record<number, string[]> = {
  2: ['left', 'right'],
  3: ['left', 'top right', 'bottom right'],
  4: ['top left', 'top right', 'bottom left', 'bottom right'],
};
// Which split pane a tab is showing in, drawn as the layout with that slot
// filled.
function setSlot(p: HTMLElement, pane: number) {
  const shown = pane >= 0 && S.layout > 1;
  const key = shown ? S.layout + ':' + pane : '';
  if (p.dataset['g'] === key) {
    return;
  }
  p.dataset['g'] = key;
  p.style.display = shown ? '' : 'none';
  p.title = shown ? `In the ${PANE_NAMES[S.layout]![pane]} pane` : '';
  p.innerHTML = shown ?
      `<svg viewBox="0 0 16 11">${
          SLOTS[S.layout]!
              .map(
                  ([x, y, w, hh], k) =>
                      `<rect x="${x}" y="${y}" width="${w}" height="${
                          hh}" rx="1.4"${k === pane ? ' class="on"' : ''}/>`)
              .join('')}</svg>` :
      '';
}

// Icons the browser supplies: a tab's live favicon, or a favourite's bundled
// icon.
const ICON_PREFIXES = ['data:image/', 'chrome://cloud-newtab/icons/'];

// Favicons are the icon the browser supplied when there is one, else come
// from the favicon database; unknown sites fall back to a letter tile.
function setFav(el: HTMLElement, url: string, size = 16, icon = '') {
  const host = hostOf(url);
  el.classList.toggle('blank', !host);
  if (!host) {
    return;
  }
  const scale = Math.max(1, Math.ceil(window.devicePixelRatio || 1));
  const src = ICON_PREFIXES.some((p) => icon.startsWith(p)) ?
      icon :
      `chrome://favicon2/?size=${size}&scaleFactor=${scale}x` +
          `&forceEmptyDefaultFavicon=1&allowGoogleServerFallback=0` +
          `&pageUrl=${encodeURIComponent(url)}`;
  const img = q<HTMLImageElement>(el, 'img');
  if (img.dataset['src'] !== src) {
    img.dataset['src'] = src;
    el.classList.remove('noimg');
    img.onload = () => el.classList.toggle('noimg', img.naturalWidth < 2);
    img.onerror = () => el.classList.add('noimg');
    img.src = src;
  }
  const lt = q(el, '.lt');
  text(lt, host[0]!.toUpperCase());
  lt.style.setProperty('--c', tint(host));
}

interface Drag {
  id: number;
  el: HTMLElement;
  tabs: HTMLElement[];
  from: number;
  to: number;
  cell: number;
  zone: DropZone;
  x0: number;
  y0: number;
  moved: boolean;
  rects: DOMRect[];
}

let S!: State;
let hasState = false;
let drawerOpen = false;
let drag: Drag|null = null;
let pending: State|null = null;
let lastActiveTab: number|null|undefined = undefined;
const doneTimers = new WeakMap<Element, number>();

function setState(s: State) {
  if (drag) {
    pending = s;
    return;
  }
  S = s;
  hasState = true;
  document.body.classList.toggle('collapsed', !s.settings.sidebar);
  document.documentElement.style.setProperty('--top', s.top + 'px');
  document.documentElement.style.setProperty('--hd', s.head + 'px');
  document.documentElement.style.setProperty('--native', s.nativeTail + 'px');
  renderTop();
  renderStrip();
  renderFavs();
  renderTabs();
  renderCells();
  renderCas();
  renderSettings();
}

function showToast(t: Toast) {
  const el = h(`<div class="toast${
      t.kind === 'block' ?
          ' bad' :
          ''}"><span class="k"></span><span class="v"></span></div>`);
  text(q(el, '.k'), t.title);
  text(q(el, '.v'), t.text);
  if (t.action) {
    const b = document.createElement('button');
    b.textContent = t.action;
    b.addEventListener('click', () => {
      handler.toastAction(t.token);
      el.remove();
    });
    el.appendChild(b);
  }
  const dismiss = () => {
    el.classList.remove('in');
    setTimeout(() => el.remove(), 320);
  };
  const life = t.action ? 9000 : 3200;
  let timer = setTimeout(dismiss, life);
  el.addEventListener('mouseenter', () => clearTimeout(timer));
  el.addEventListener('mouseleave', () => {
    clearTimeout(timer);
    timer = setTimeout(dismiss, life / 2);
  });
  const toasts = $('#toasts');
  toasts.appendChild(el);
  requestAnimationFrame(
      () => requestAnimationFrame(() => el.classList.add('in')));
  while (toasts.children.length > 3) {
    toasts.firstElementChild!.remove();
  }
}

const activePane = () => S.panes[S.active];
const paneOf = (id: number) => S.panes.findIndex((p) => p.tab === id);
const tabTitle = (t: Tab) => t.title || hostOf(t.url) || 'New tab';
// Expansion tooltip: the full title and address, since both are usually
// truncated.
function setTip(el: HTMLElement, t: Tab) {
  const tip =
      [tabTitle(t), parse(t.url) ? t.url : ''].filter(Boolean).join('\n');
  if (el.title !== tip) {
    el.title = tip;
  }
}
// Enter and Space activate focusable rows, as they would a button.
function activateOnKey(el: HTMLElement, fn: () => void) {
  el.addEventListener('keydown', (e) => {
    if ((e.key === 'Enter' || e.key === ' ') && e.target === el) {
      e.preventDefault();
      fn();
    }
  });
}

function renderTop() {
  for (const b of $('#layouts').children) {
    const on = Number((b as HTMLElement).dataset['n']) === S.layout;
    b.classList.toggle('on', on);
    b.setAttribute('aria-pressed', String(on));
  }
  text(
      $('#shieldText'),
      S.streaming                 ? 'Keys hidden' :
          S.blocked               ? 'Blocked' :
          S.settings.firewall     ? 'Firewall on' :
                                    'Firewall off');
  let n = document.querySelector<HTMLElement>('#shieldBtn .n');
  if (S.blocked) {
    if (!n) {
      n = h(`<span class="n"></span>`);
      $('#shieldBtn').appendChild(n);
    }
    text(n, S.blocked);
  } else if (n) {
    n.remove();
  }
}

function setBar(bar: HTMLElement, loading: boolean) {
  const on = bar.classList.contains('on');
  if (loading && !on) {
    clearTimeout(doneTimers.get(bar));
    bar.classList.remove('done');
    void bar.offsetWidth;
    bar.classList.add('on');
  } else if (!loading && on) {
    bar.classList.replace('on', 'done');
    doneTimers.set(bar, setTimeout(() => bar.classList.remove('done'), 650));
  }
}

function renderStrip() {
  const activeTab = activePane()?.tab;
  const strip = $('#strip');
  keyed(
      strip, S.tabs, (t) => t.id,
      (t) => {
        const el = h(`<div class="ttab fresh" role="tab">${
            favHtml}<span class="t"></span><span class="p"></span><button class="x" aria-label="Close tab" title="Close tab (Ctrl+W)">${
            ICON('i-x')}</button><span class="bar"></span></div>`);
        el.addEventListener('mousedown', (e) => tabDown(e, el, t.id));
        el.addEventListener('auxclick', (e) => {
          if (e.button === 1) {
            handler.closeTab(t.id);
          }
        });
        q(el, '.x').addEventListener('click', (e) => {
          e.stopPropagation();
          handler.closeTab(t.id);
        });
        return el;
      },
      (el, t) => {
        const pane = paneOf(t.id);
        el.classList.toggle('active', t.id === activeTab);
        el.setAttribute('aria-selected', String(t.id === activeTab));
        el.classList.toggle('shown', pane >= 0 && t.id !== activeTab);
        el.classList.toggle('loading', t.loading);
        setBar(q(el, '.bar'), t.loading);
        setFav(q(el, '.fav'), t.url, 16, t.icon);
        text(q(el, '.t'), tabTitle(t));
        setTip(el, t);
        setSlot(q(el, '.p'), pane);
      });
  if (activeTab !== lastActiveTab) {
    lastActiveTab = activeTab;
    strip.querySelector('.ttab.active')
        ?.scrollIntoView({block: 'nearest', inline: 'nearest'});
  }
}

function tabDown(e: MouseEvent, el: HTMLElement, id: number) {
  if (e.button !== 0 || (e.target as Element).closest('.x')) {
    return;
  }
  e.preventDefault();
  const tabs = [...$('#strip').children] as HTMLElement[];
  const from = tabs.indexOf(el);
  drag = {
    id,
    el,
    tabs,
    from,
    to: from,
    cell: -1,
    zone: DropZone.kReplace,
    x0: e.clientX,
    y0: e.clientY,
    moved: false,
    rects: tabs.map((t) => t.getBoundingClientRect()),
  };
}

interface Cell {
  x: number;
  y: number;
  width: number;
  height: number;
}
// Port of PaneArea() and PaneCells() in cloud_geometry.cc; both must agree.
// Computed from this page's own viewport so that, while the window resizes,
// the cells move in the same frame as the native page views.
function computeCells(): Cell[] {
  const x0 = S.settings.sidebar ? S.sidebarWidth : S.padding;
  const y0 = S.top;
  const cw = Math.max(240, innerWidth - x0 - S.padding);
  const ch = Math.max(200, innerHeight - S.top - S.padding);
  const gap = S.gap;
  const halfW = Math.trunc((cw - gap) / 2);
  const halfH = Math.trunc((ch - gap) / 2);
  const rect = (x: number, y: number, width: number, height: number) =>
      ({x, y, width, height});
  switch (S.layout) {
    case 1:
      return [rect(x0, y0, cw, ch)];
    case 2: {
      const left = Math.trunc((cw - gap) * 0.44);
      return [
        rect(x0, y0, left, ch),
        rect(x0 + left + gap, y0, cw - left - gap, ch),
      ];
    }
    case 3: {
      const right = x0 + halfW + gap;
      const rw = cw - halfW - gap;
      return [
        rect(x0, y0, halfW, ch),
        rect(right, y0, rw, halfH),
        rect(right, y0 + halfH + gap, rw, ch - halfH - gap),
      ];
    }
    default: {
      const rx = x0 + halfW + gap;
      const by = y0 + halfH + gap;
      const rw = cw - halfW - gap;
      const bh = ch - halfH - gap;
      return [
        rect(x0, y0, halfW, halfH),
        rect(rx, y0, rw, halfH),
        rect(x0, by, halfW, bh),
        rect(rx, by, rw, bh),
      ];
    }
  }
}
let cells: Cell[] = [];

const cellAt = (x: number, y: number) => cells.findIndex(
    (c) => x >= c.x && x < c.x + c.width && y >= c.y && y < c.y + c.height);

addEventListener('mousemove', (e) => {
  if (!drag) {
    return;
  }
  const dx = e.clientX - drag.x0;
  if (!drag.moved) {
    if (Math.abs(dx) < 5 && Math.abs(e.clientY - drag.y0) < 5) {
      return;
    }
    drag.moved = true;
    drag.el.classList.add('drag');
  }
  const r = drag.rects[drag.from]!;
  const lo = drag.rects[0]!.left - r.left;
  const hi = drag.rects[drag.rects.length - 1]!.right - r.right;
  const x = Math.max(lo, Math.min(hi, dx));
  drag.el.style.transform = `translateX(${x}px)`;
  const center = r.left + r.width / 2 + x;
  const d = drag;
  drag.to =
      drag.rects
          .filter(
              (rect, k) => k !== d.from && rect.left + rect.width / 2 < center)
          .length;
  const shift = r.width + 3;
  drag.tabs.forEach((t, k) => {
    if (k === d.from) {
      return;
    }
    const s = k > d.from && k <= d.to ? -shift :
        k < d.from && k >= d.to       ? shift :
                                        0;
    const v = s ? `translateX(${s}px)` : '';
    if (t.style.transform !== v) {
      t.style.transform = v;
    }
  });
  drag.cell = e.clientY > S.top ? cellAt(e.clientX, e.clientY) : -1;
  [...$('#cells').children].forEach(
      (c, k) => c.classList.toggle('drop', k === d.cell));
  drag.el.style.opacity = drag.cell >= 0 ? '.55' : '';
  const hint = dropHint(drag.cell, e.clientX, e.clientY);
  drag.zone = hint.zone;
  showHint(hint.rect);
});

// What a drop at (x, y) over pane `cell` does: on an edge band (outer 25%) it
// opens a new pane on that side, in the middle it replaces the pane's tab.
// The rect is the part of the pane the tab would take, which the browser
// outlines above the pages.
const EDGE = .25;
function dropHint(cell: number, x: number, y: number):
    {zone: DropZone, rect: Cell|null} {
  const c = cells[cell];
  if (!c) {
    return {zone: DropZone.kReplace, rect: null};
  }
  if (S.layout < 4) {
    const dist = [
      (x - c.x) / c.width,
      (c.x + c.width - x) / c.width,
      (y - c.y) / c.height,
      (c.y + c.height - y) / c.height,
    ];
    const least = Math.min(...dist);
    if (least < EDGE) {
      const side = dist.indexOf(least);
      const halfW = Math.round(c.width / 2);
      const halfH = Math.round(c.height / 2);
      switch (side) {
        case 0:
          return {
            zone: DropZone.kBefore,
            rect: {x: c.x, y: c.y, width: halfW, height: c.height},
          };
        case 1:
          return {
            zone: DropZone.kAfter,
            rect: {x: c.x + c.width - halfW, y: c.y, width: halfW, height: c.height},
          };
        case 2:
          return {
            zone: DropZone.kBefore,
            rect: {x: c.x, y: c.y, width: c.width, height: halfH},
          };
        default:
          return {
            zone: DropZone.kAfter,
            rect: {x: c.x, y: c.y + c.height - halfH, width: c.width, height: halfH},
          };
      }
    }
  }
  return {zone: DropZone.kReplace, rect: c};
}

let hintKey = '';
function showHint(r: Cell|null) {
  const key = r ? `${r.x},${r.y},${r.width},${r.height}` : '';
  if (key === hintKey) {
    return;
  }
  hintKey = key;
  if (r) {
    handler.setDropHint(r.x, r.y, r.width, r.height);
  } else {
    handler.setDropHint(0, 0, 0, 0);
  }
}

addEventListener('mouseup', () => {
  if (!drag) {
    return;
  }
  const d = drag;
  drag = null;
  const strip = $('#strip');
  strip.classList.add('notrans');
  d.tabs.forEach((t) => {
    t.style.transform = '';
    t.style.opacity = '';
  });
  d.el.classList.remove('drag');
  [...$('#cells').children].forEach((c) => c.classList.remove('drop'));
  showHint(null);
  if (!d.moved) {
    handler.showTab(d.id);
  } else if (d.cell >= 0) {
    if (d.zone === DropZone.kReplace) {
      handler.tabToPane(d.id, d.cell);
    } else {
      handler.dropTab(d.id, d.cell, d.zone);
    }
  } else if (d.to !== d.from) {
    const others = d.tabs.filter((t) => t !== d.el);
    strip.insertBefore(d.el, others[d.to] || null);
    handler.moveTab(d.id, d.to);
  }
  void strip.offsetWidth;
  strip.classList.remove('notrans');
  if (pending) {
    const s = pending;
    pending = null;
    setState(s);
  }
});

$('#strip').addEventListener('wheel', (e) => {
  $('#strip').scrollLeft += e.deltaY + e.deltaX;
  e.preventDefault();
}, {passive: false});

function renderFavs() {
  const activeHost = hostOf(activePane()?.url || '');
  keyed(
      $('#favs'), S.favs, (f: Fav) => f.url,
      (f) => {
        const el = h(`<button class="fav-tile">${favHtml}</button>`);
        el.setAttribute('aria-label', f.name);
        el.title = f.name;
        el.onclick = () => handler.open(f.url);
        return el;
      },
      (el, f) => {
        if (!el.dataset['init']) {
          el.dataset['init'] = '1';
          setFav(q(el, '.fav'), f.url, 32, f.icon);
        }
        el.classList.toggle('on', hostOf(f.url) === activeHost);
      });
}

function renderTabs() {
  const activeTab = activePane()?.tab;
  keyed(
      $('#tabs'), S.tabs, (t) => t.id,
      (t) => {
        const el = h(`<li class="row tab" tabindex="0">${
            favHtml}<span class="t"></span><span class="p"></span><button class="x" aria-label="Close tab" title="Close tab">${
            ICON('i-x')}</button></li>`);
        el.addEventListener('click', (e) => {
          if ((e.target as Element).closest('.x')) {
            handler.closeTab(t.id);
          } else {
            handler.showTab(t.id);
          }
        });
        activateOnKey(el, () => handler.showTab(t.id));
        return el;
      },
      (el, t) => {
        const pane = paneOf(t.id);
        el.classList.toggle('active', t.id === activeTab);
        el.toggleAttribute('aria-current', t.id === activeTab);
        el.classList.toggle('loading', t.loading);
        setFav(q(el, '.fav'), t.url, 16, t.icon);
        text(q(el, '.t'), tabTitle(t));
        setTip(el, t);
        setSlot(q(el, '.p'), pane);
      });
}

// Shows `u` as a bold host followed by the muted path, built from text nodes.
function setShownUrl(shown: HTMLElement, u: URL|null) {
  const host = u ? u.host.replace(/^www\./, '') : '';
  const prefix = u && !/^https?:$/.test(u.protocol) ? u.protocol + '//' : '';
  const path = u ? (u.pathname + u.search).replace(/\/$/, '').slice(0, 160) :
                   'Search, enter a URL or paste a contract address';
  const key = `${prefix}${host}\n${path}`;
  if (shown.dataset['key'] === key) {
    return;
  }
  shown.dataset['key'] = key;
  shown.replaceChildren();
  if (u) {
    const b = document.createElement('b');
    b.textContent = prefix + host;
    shown.append(b);
  }
  shown.append(path);
}

function renderCells() {
  const root = $('#cells');
  root.className = S.layout > 1 ? 'multi' : 'single';
  cells = computeCells();
  const items = cells.map((_c, i) => i);
  keyed(
      root, items, (i) => i,
      (i) => {
        const el = h(`<div class="cell"><div class="head">${favHtml}
            <div class="purl" role="button" tabindex="0" aria-label="Edit address (Ctrl+L)"><span class="i lock i-search"></span><span class="shown"></span>
              <input class="addr" tabindex="-1" spellcheck="false" autocomplete="off" autocapitalize="off" aria-label="Address" placeholder="Search, enter a URL or paste a contract address"><span class="kbd">Ctrl L</span></div>
            <span class="acts">
              <button class="ib solo" data-act="back" aria-label="Back" title="Back">${
            ICON('i-back')}</button>
              <button class="ib solo" data-act="reload" aria-label="Reload" title="Reload">${
            ICON('i-reload')}</button>
              <button class="ib solo" data-act="expand" aria-label="Focus this pane" title="Focus this pane">${
            ICON('i-expand')}</button>
              <button class="ib solo" data-act="close" aria-label="Remove from split" title="Remove from split">${
            ICON('i-x')}</button>
            </span><span class="bar"></span></div></div>`);
        el.addEventListener('mousedown', (e) => {
          if (!(e.target as Element).closest('[data-act], .purl')) {
            handler.focusPane(i);
          }
        });
        el.querySelectorAll<HTMLElement>('[data-act]')
            .forEach((b) => b.addEventListener('click', () => {
              handler.pane(i, PANE_ACTIONS[b.dataset['act']!] ?? PaneAction.kExpand);
            }));
        q(el, '.head').addEventListener('dblclick', (e) => {
          if (!(e.target as Element).closest('.purl') && S.layout > 1) {
            handler.pane(i, PaneAction.kExpand);
          }
        });
        const purl = q(el, '.purl');
        purl.addEventListener('mousedown', (e) => {
          if (e.button !== 0 ||
              (editing === i &&
               (e.target as Element).classList.contains('addr'))) {
            return;
          }
          // Keep the click from moving focus anywhere; the field takes it
          // instead.
          e.preventDefault();
          if (editing !== i) {
            startEdit(i);
          }
        });
        activateOnKey(purl, () => startEdit(i));
        wireField(q<HTMLInputElement>(el, '.addr'), i);
        return el;
      },
      (el, i) => {
        const c = cells[i]!;
        const st = el.style;
        if (st.left !== c.x + 'px') {
          st.left = c.x + 'px';
        }
        if (st.top !== c.y + 'px') {
          st.top = c.y + 'px';
        }
        if (st.width !== c.width + 'px') {
          st.width = c.width + 'px';
        }
        if (st.height !== c.height + 'px') {
          st.height = c.height + 'px';
        }
        el.classList.toggle('active', i === S.active);
        const p = S.panes[i];
        const page = p?.theme || '';
        if (el.dataset['page'] !== page) {
          el.dataset['page'] = page;
          const t = tone(page);
          if (t) {
            el.style.setProperty('--page', page);
          } else {
            el.style.removeProperty('--page');
          }
          el.classList.remove('dark', 'light', 'mid');
          if (t) {
            el.classList.add(...t.split(' '));
          }
        }
        const url = p?.url || '';
        const u = parse(url);
        setFav(q(el, '.fav'), url, 16, p?.icon);
        setShownUrl(q(el, '.shown'), u);
        const purl = q(el, '.purl');
        const tip = editing === i ? '' : u ? url : '';
        if (purl.title !== tip) {
          purl.title = tip;
        }
        const https = u?.protocol === 'https:';
        const lock = q(el, '.lock');
        lock.classList.toggle('i-lock', https);
        lock.classList.toggle('i-search', !https);
        setBar(q(el, '.bar'), !!p?.loading);
      });
  if (editing >= S.layout) {
    editing = -1;
  }
}

// Inline address editing. While a field is open, state updates leave its
// value alone.
let editing = -1;
const cellAtIndex = (i: number) =>
    $('#cells').children[i] as HTMLElement | undefined;
function editableUrl(i: number) {
  const u = S.panes[i]?.url || '';
  return parse(u) ? u : '';
}

function startEdit(i: number) {
  const el = cellAtIndex(i);
  if (!el) {
    return;
  }
  const field = q<HTMLInputElement>(el, '.addr');
  if (editing === i) {
    if (field.dataset['url'] !== editableUrl(i)) {
      field.value = field.dataset['url'] = editableUrl(i);
    }
  } else {
    if (editing >= 0) {
      endEdit();
    }
    editing = i;
    field.value = field.dataset['url'] = editableUrl(i);
    el.classList.add('editing');
    q(el, '.purl').title = '';
    handler.startEdit(i);
  }
  field.focus();
  field.select();
}

function endEdit() {
  if (editing < 0) {
    return;
  }
  const i = editing;
  const el = cellAtIndex(i);
  editing = -1;
  if (!el) {
    return;
  }
  el.classList.remove('editing');
  const field = q<HTMLInputElement>(el, '.addr');
  if (document.activeElement === field) {
    field.blur();
  }
  q(el, '.purl').title = editableUrl(i);
}

// Inline completion against known addresses, compared without scheme or
// "www.".
const bare = (u: string) =>
    u.replace(/^[a-z][\w+.-]*:\/\//i, '').replace(/^www\./i, '');
function completion(typed: string) {
  const tail = bare(typed);
  if (!tail || /\s/.test(typed)) {
    return '';
  }
  const low = tail.toLowerCase();
  const known = [
    ...S.hist,
    ...S.tabs.map((t) => t.url),
    ...S.favs.map((f) => f.url),
  ];
  for (const url of known) {
    if (!/^https?:/.test(url)) {
      continue;
    }
    const b = bare(url).replace(/\/$/, '');
    if (!b.toLowerCase().startsWith(low)) {
      continue;
    }
    // Complete the host first, like Safari; the path only once the typing
    // reaches it.
    const slash = b.indexOf('/');
    const full = low.includes('/') || slash < 0 ? b : b.slice(0, slash);
    if (full.length > tail.length) {
      return typed + full.slice(tail.length);
    }
  }
  return '';
}

function wireField(field: HTMLInputElement, i: number) {
  field.addEventListener('input', (ie) => {
    if (ie.isComposing || ie.inputType !== 'insertText' ||
        field.selectionEnd !== field.value.length) {
      return;
    }
    const typed = field.value;
    const c = completion(typed);
    if (c) {
      field.value = c;
      field.setSelectionRange(typed.length, c.length);
    }
  });
  field.addEventListener('keydown', (e) => {
    if (e.isComposing) {
      return;
    }
    if (e.key === 'Enter') {
      e.preventDefault();
      const value = field.value.trim();
      endEdit();
      if (value) {
        handler.go(i, value);
      } else {
        handler.focusPane(i);
      }
    } else if (e.key === 'Escape') {
      e.preventDefault();
      endEdit();
      handler.focusPane(i);
    } else if (
        e.key === 'Tab' && !e.shiftKey &&
        field.selectionStart !== field.selectionEnd &&
        field.selectionEnd === field.value.length) {
      e.preventDefault();
      field.setSelectionRange(field.value.length, field.value.length);
    }
  });
  field.addEventListener('blur', () => {
    if (editing === i) {
      endEdit();
    }
  });
}

function renderCas() {
  text($('#caCount'), S.cas.length || '');
  $('#caEmpty').style.display = S.cas.length ? 'none' : '';
  keyed(
      $('#cas'), S.cas, (c: CaEntry) => c.ca,
      (c) => {
        const el = h(`<li class="ca enter" tabindex="0"><div class="inner">
            <div class="r1"><span class="chain"></span><span class="sym"></span><code></code><span class="rdy" title="Loaded, opens right away"></span><span class="ago"></span></div>
            <div class="r2"><span class="trk">TRACKED</span><span class="src"></span></div>
            <div class="r2 r3"><span class="px"></span></div>
            <div class="r2 r4"><span class="chk"></span></div>
            <span class="acts"><button data-copy>Copy</button><button class="go" data-open>Open</button></span>
          </div></li>`);
        el.addEventListener('click', (e) => {
          if ((e.target as Element).closest('[data-copy]')) {
            handler.copyCa(c.ca);
          } else {
            handler.openCa(c.ca);
          }
        });
        activateOnKey(el, () => handler.openCa(c.ca));
        let rest = 0;
        el.addEventListener('mouseenter', () => {
          rest = setTimeout(() => handler.preloadCa(c.ca), 90);
        });
        el.addEventListener('mouseleave', () => clearTimeout(rest));
        return el;
      },
      (el, c) => {
        el.title = `${c.name ? c.name + '\n' : ''}${c.ca}`;
        text(q(el, '.chain'), c.chain);
        text(q(el, '.sym'), c.symbol);
        q(el, '.sym').style.display = c.symbol ? '' : 'none';
        text(q(el, 'code'), short(c.ca));
        q(el, '.trk').style.display = c.tracked ? '' : 'none';
        const when = c.postMs > 0 ? c.postMs : c.atMs;
        const a = q(el, '.ago');
        a.dataset['at'] = String(when);
        text(a, ago(when));
        text(q(el, '.src'), c.source);
        const px = [c.price, c.liquidity ? `liq ${c.liquidity}` : '']
                       .filter(Boolean)
                       .join(' · ');
        text(q(el, '.px'), px);
        q(el, '.r3').style.display = px ? '' : 'none';
        q(el, '.rdy').style.display = c.warm ? '' : 'none';
        const chk = q(el, '.chk');
        text(chk, c.check);
        chk.className = 'chk ' + c.checkLevel;
        q(el, '.r4').style.display = c.check ? '' : 'none';
      });
}

function settingOn(key: string) {
  switch (key) {
    case 'autoCopy':
      return S.settings.autoCopy;
    case 'prewarm':
      return S.settings.prewarm;
    case 'autoOpen':
      return S.settings.autoOpen;
    case 'scanGeneric':
      return S.settings.scanGeneric;
    case 'firewall':
      return S.settings.firewall;
    case 'streamer':
      return S.settings.streamer;
    case 'readImages':
      return S.settings.readImages;
    case 'coinChecks':
      return S.settings.coinChecks;
    default:
      return false;
  }
}

// Sets an input from the state unless the user is typing in it.
function setField(selector: string, value: string) {
  const el = $<HTMLInputElement>(selector);
  if (document.activeElement !== el && el.value !== value) {
    el.value = value;
  }
}

function renderSettings() {
  document.querySelectorAll<HTMLElement>('.opt[data-key]').forEach((r) => {
    const on = settingOn(r.dataset['key']!);
    q(r, '.sw').classList.toggle('on', on);
    r.setAttribute('aria-checked', String(on));
  });
  const sel = $<HTMLSelectElement>('#terminal');
  if (!sel.options.length) {
    for (const t of S.terminals) {
      const o = document.createElement('option');
      o.value = t.key;
      o.textContent = t.label;
      sel.appendChild(o);
    }
  }
  if (sel.value !== S.settings.terminal) {
    sel.value = S.settings.terminal;
  }
  setField('#autoSources', S.settings.autoSources);
  setField('#cooldown', String(S.settings.cooldown));
  setField('#tracked', S.settings.trackedAccounts);
  setField('#trackerList', S.settings.trackerList);
  text(
      $('#footText'),
      !S.settings.firewall ? 'Firewall off' :
          S.blocked        ? `Firewall on · ${S.blocked} blocked` :
                             'Firewall on');
}

const PANE_ACTIONS: Record<string, PaneAction> = {
  back: PaneAction.kBack,
  forward: PaneAction.kForward,
  reload: PaneAction.kReload,
  expand: PaneAction.kExpand,
  close: PaneAction.kClose,
};
const WINDOW_ACTIONS: Record<string, WindowAction> = {
  close: WindowAction.kClose,
  minimize: WindowAction.kMinimize,
  maximize: WindowAction.kMaximize,
};
const NAV_ACTIONS: Record<string, NavAction> = {
  back: NavAction.kBack,
  forward: NavAction.kForward,
  reload: NavAction.kReload,
};

$('#stripAdd').addEventListener('click', () => handler.newTab());
document.querySelectorAll<HTMLElement>('[data-win]').forEach((b) => {
  const action = WINDOW_ACTIONS[b.dataset['win']!];
  if (action !== undefined) {
    b.addEventListener('click', () => handler.window(action));
  }
});
document.querySelectorAll<HTMLElement>('[data-nav]').forEach((b) => {
  const action = NAV_ACTIONS[b.dataset['nav']!];
  if (action !== undefined) {
    b.addEventListener('click', () => handler.nav(action));
  }
});
$('#sideBtn').addEventListener('click', () => handler.toggleSidebar());
$('#layouts').addEventListener('click', (e) => {
  const b = (e.target as Element).closest<HTMLElement>('button');
  if (b) {
    handler.setLayout(Number(b.dataset['n']));
  }
});
$('#newTab').addEventListener('click', () => handler.newTab());
function toggleDrawer() {
  drawerOpen = !drawerOpen;
  $('#drawer').classList.toggle('open', drawerOpen);
  $('#tuneBtn').classList.toggle('on', drawerOpen);
  $('#tuneBtn').setAttribute('aria-expanded', String(drawerOpen));
  $('#shieldBtn').setAttribute('aria-expanded', String(drawerOpen));
  document.body.classList.toggle('drawer', drawerOpen);
  if (drawerOpen && hasState && !S.settings.sidebar) {
    handler.toggleSidebar();
  }
}
$('#tuneBtn').addEventListener('click', toggleDrawer);
$('#extBtn').addEventListener('click', () => handler.openExtensions());
$('#shieldBtn').addEventListener('click', toggleDrawer);
document.querySelectorAll<HTMLElement>('.opt[data-key]')
    .forEach((r) => r.addEventListener('click', () => {
      const key = r.dataset['key']!;
      handler.setSetting(key, !settingOn(key));
    }));
$<HTMLSelectElement>('#terminal').addEventListener('change', (e) => {
  handler.setTerminal((e.target as HTMLSelectElement).value);
});

for (const [id, key] of [
         ['#autoSources', 'autoSources'],
         ['#cooldown', 'cooldown'],
         ['#tracked', 'tracked'],
         ['#trackerList', 'trackerList'],
]) {
  const el = $<HTMLInputElement>(id!);
  const commit = () => handler.setText(key!, el.value);
  el.addEventListener('change', commit);
  el.addEventListener('keydown', (e) => {
    if (e.key === 'Enter') {
      commit();
      el.blur();
    }
  });
}
$('#trackerBtn').addEventListener('click', () => handler.openTracker());
$('#clearRadar').addEventListener('click', () => handler.clearRadar());

addEventListener('resize', () => {
  if (hasState) {
    renderCells();
  }
});

setInterval(() => {
  document.querySelectorAll<HTMLElement>('.ago[data-at]')
      .forEach((el) => text(el, ago(Number(el.dataset['at']))));
}, 1000);

proxy.callbackRouter.setState.addListener(setState);
proxy.callbackRouter.edit.addListener((i: number) => {
  if (hasState) {
    startEdit(i);
  }
});
proxy.callbackRouter.showToast.addListener(showToast);
handler.ready();
