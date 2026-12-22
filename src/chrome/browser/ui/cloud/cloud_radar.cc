// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_radar.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "base/strings/strcat.h"
#include "base/strings/string_util.h"
#include "chrome/browser/ui/cloud/cloud_prefs.h"
#include "components/prefs/pref_service.h"
#include "components/prefs/scoped_user_pref_update.h"

namespace cloud {

namespace {

bool Bounded(const std::string* s, size_t max, std::string* out) {
  if (!s || s->size() > max || !base::IsStringUTF8(*s)) {
    return false;
  }
  *out = *s;
  return true;
}

double Num(const base::DictValue& d, std::string_view key, double fallback) {
  const std::optional<double> v = d.FindDouble(key);
  return v && std::isfinite(*v) ? *v : fallback;
}

}  // namespace

RadarEntry::RadarEntry() = default;
RadarEntry::RadarEntry(const RadarEntry&) = default;
RadarEntry::RadarEntry(RadarEntry&&) noexcept = default;
RadarEntry& RadarEntry::operator=(const RadarEntry&) = default;
RadarEntry& RadarEntry::operator=(RadarEntry&&) noexcept = default;
RadarEntry::~RadarEntry() = default;

std::string SourceLabel(const RadarEntry& e) {
  const std::string who = e.author.empty() ? std::string() : e.author;
  const bool handle = e.site == "x";
  const std::string suffix =
      who.empty() ? std::string()
                  : base::StrCat({" · ", handle ? "@" : "", who});
  if (e.site == "x") {
    return "x.com" + suffix;
  }
  if (e.site == "telegram") {
    return "Telegram" + suffix;
  }
  if (e.site == "discord") {
    return "Discord" + suffix;
  }
  return e.host.empty() ? "web" : e.host;
}

CaStore::CaStore(PrefService* prefs) : prefs_(prefs) {
  Load();
}

CaStore::~CaStore() = default;

CaStore::Upsert CaStore::Add(RadarEntry fresh, double now_ms) {
  const std::string key = CaKey(fresh.token.net, fresh.token.address);
  for (auto it = entries_.begin(); it != entries_.end(); ++it) {
    if (CaKey(it->token.net, it->token.address) != key) {
      continue;
    }
    RadarEntry updated = *it;
    const bool expired = now_ms - it->last_event_ms > kEventExpiryMs;
    const bool new_tracked_post =
        fresh.tracked && !fresh.post.empty() &&
        (fresh.post != it->post || fresh.author != it->author);
    const bool is_event = expired || new_tracked_post;
    // Price and liquidity are always the latest.
    updated.token = fresh.token;
    updated.last_seen_ms = now_ms;
    ++updated.sightings;
    if (is_event) {
      updated.site = fresh.site;
      updated.host = fresh.host;
      updated.author = fresh.author;
      updated.post = fresh.post;
      updated.post_ms = fresh.post_ms;
      updated.tracked = fresh.tracked;
      updated.last_event_ms = now_ms;
    } else if (fresh.tracked && !updated.tracked) {
      updated.tracked = true;
    }
    // Most recently seen last.
    entries_.erase(it);
    entries_.push_back(std::move(updated));
    return {&entries_.back(), is_event};
  }
  fresh.first_seen_ms = now_ms;
  fresh.last_seen_ms = now_ms;
  fresh.last_event_ms = now_ms;
  entries_.push_back(std::move(fresh));
  while (entries_.size() > kMaxEntries) {
    entries_.pop_front();
  }
  return {&entries_.back(), true};
}

const RadarEntry* CaStore::Find(const std::string& address) const {
  for (const RadarEntry& e : entries_) {
    if (e.token.address == address ||
        (e.token.net != Net::kSolana &&
         base::EqualsCaseInsensitiveASCII(e.token.address, address))) {
      return &e;
    }
  }
  return nullptr;
}

std::vector<const RadarEntry*> CaStore::Newest(size_t n) const {
  std::vector<const RadarEntry*> out;
  for (auto it = entries_.rbegin(); it != entries_.rend() && out.size() < n;
       ++it) {
    out.push_back(&*it);
  }
  return out;
}

void CaStore::Clear() {
  entries_.clear();
  Save();
}

base::DictValue CaStore::ToDict(const RadarEntry& e) {
  base::DictValue d;
  d.Set("ca", e.token.address);
  d.Set("net", std::string(NetKey(e.token.net)));
  d.Set("pair", e.token.pair);
  d.Set("symbol", e.token.symbol);
  d.Set("name", e.token.name);
  d.Set("dex", e.token.dex);
  d.Set("price", e.token.price_usd);
  d.Set("liq", e.token.liquidity_usd);
  d.Set("vol", e.token.volume_h24_usd);
  d.Set("created", e.token.pair_created_ms);
  d.Set("site", e.site);
  d.Set("host", e.host);
  d.Set("author", e.author);
  d.Set("post", e.post);
  d.Set("first", e.first_seen_ms);
  d.Set("last", e.last_seen_ms);
  d.Set("post_ms", e.post_ms);
  d.Set("tracked", e.tracked);
  d.Set("event", e.last_event_ms);
  d.Set("n", e.sightings);
  return d;
}

bool CaStore::FromDict(const base::DictValue& d, RadarEntry* e) {
  RadarEntry out;
  std::string net;
  if (!Bounded(d.FindString("ca"), 64, &out.token.address) ||
      out.token.address.empty() ||
      !Bounded(d.FindString("net"), 8, &net) ||
      !Bounded(d.FindString("pair"), 100, &out.token.pair) ||
      !Bounded(d.FindString("symbol"), 100, &out.token.symbol) ||
      !Bounded(d.FindString("name"), 200, &out.token.name) ||
      !Bounded(d.FindString("dex"), 100, &out.token.dex) ||
      !Bounded(d.FindString("site"), 12, &out.site) ||
      !Bounded(d.FindString("host"), 255, &out.host) ||
      !Bounded(d.FindString("author"), 200, &out.author) ||
      !Bounded(d.FindString("post"), 200, &out.post)) {
    return false;
  }
  const std::optional<Net> parsed = NetFromKey(net);
  if (!parsed) {
    return false;
  }
  out.token.net = *parsed;
  out.token.price_usd = Num(d, "price", -1);
  out.token.liquidity_usd = Num(d, "liq", -1);
  out.token.volume_h24_usd = Num(d, "vol", -1);
  out.token.pair_created_ms = Num(d, "created", 0);
  out.first_seen_ms = Num(d, "first", 0);
  out.last_seen_ms = Num(d, "last", 0);
  out.post_ms = Num(d, "post_ms", 0);
  out.last_event_ms = Num(d, "event", out.last_seen_ms);
  out.tracked = d.FindBool("tracked").value_or(false);
  out.sightings = std::clamp(d.FindInt("n").value_or(1), 1, 1000000);
  *e = std::move(out);
  return true;
}

void CaStore::Load() {
  const base::ListValue& list = prefs_->GetList(prefs::kRadarHistory);
  for (const base::Value& v : list) {
    RadarEntry entry;
    if (const base::DictValue* d = v.GetIfDict();
        d && FromDict(*d, &entry)) {
      entries_.push_back(std::move(entry));
    }
    if (entries_.size() > kMaxEntries) {
      entries_.pop_front();
    }
  }
}

void CaStore::Save() const {
  base::ListValue list;
  for (const RadarEntry& e : entries_) {
    list.Append(ToDict(e));
  }
  prefs_->SetList(prefs::kRadarHistory, std::move(list));
}

}  // namespace cloud
