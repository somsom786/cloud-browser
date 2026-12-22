// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_RADAR_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_RADAR_H_

#include <deque>
#include <string>
#include <vector>

#include "base/memory/raw_ptr.h"
#include "base/values.h"
#include "chrome/browser/ui/cloud/cloud_token.h"

class PrefService;

namespace cloud {

// A verified token the Radar shows: what DexScreener said about it and where
// Cloud saw it. Only tokens DexScreener lists ever become entries.
struct RadarEntry {
  RadarEntry();
  RadarEntry(const RadarEntry&);
  RadarEntry(RadarEntry&&) noexcept;
  RadarEntry& operator=(const RadarEntry&);
  RadarEntry& operator=(RadarEntry&&) noexcept;
  ~RadarEntry();

  TokenInfo token;
  // "x", "telegram", "discord" or "web", and the page's host.
  std::string site;
  std::string host;
  // The poster (an X handle without "@", or a display name) and the post.
  std::string author;
  std::string post;
  double first_seen_ms = 0;
  double last_seen_ms = 0;
  // When the post was written, or 0 when the page did not say.
  double post_ms = 0;
  // The poster is one of the tracked X accounts.
  bool tracked = false;
  // The last time this entry counted as a new detection, which is what
  // automatic actions react to.
  double last_event_ms = 0;
  int sightings = 1;
};

// "x.com · @handle", "Telegram · name", the host...
std::string SourceLabel(const RadarEntry& entry);

// The Radar's memory: one entry per token, bounded, persisted in the profile.
//
// A token is announced again (a new "event") only when its last event is
// older than the expiry, or when a tracked account posts it with a post that
// is new. Seeing the same token again in the same post only refreshes it. The
// old WebKit Cloud never forgot a token; this one forgets after 30 minutes.
class CaStore {
 public:
  static constexpr size_t kMaxEntries = 200;
  static constexpr double kEventExpiryMs = 30 * 60 * 1000;

  explicit CaStore(PrefService* prefs);
  ~CaStore();
  CaStore(const CaStore&) = delete;
  CaStore& operator=(const CaStore&) = delete;

  struct Upsert {
    // The entry now in the store.
    raw_ptr<const RadarEntry> entry = nullptr;
    // True when this counts as a new detection.
    bool is_event = false;
  };
  Upsert Add(RadarEntry fresh, double now_ms);

  // The entry whose token address is `address` (any case for EVM), or null.
  const RadarEntry* Find(const std::string& address) const;
  // The newest `n` entries, newest first.
  std::vector<const RadarEntry*> Newest(size_t n) const;
  size_t size() const { return entries_.size(); }
  void Clear();
  // Writes the history to the profile (debounced by the caller).
  void Save() const;

  // The persisted form of `entry`, and back; both validate and bound every
  // field. Exposed for tests.
  static base::DictValue ToDict(const RadarEntry& entry);
  static bool FromDict(const base::DictValue& dict, RadarEntry* entry);

 private:
  void Load();

  raw_ptr<PrefService> prefs_;
  // Oldest first.
  std::deque<RadarEntry> entries_;
};

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_RADAR_H_
