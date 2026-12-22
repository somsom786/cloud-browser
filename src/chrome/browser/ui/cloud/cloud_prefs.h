// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_PREFS_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_PREFS_H_

#include <string_view>

namespace user_prefs {
class PrefRegistrySyncable;
}

// Cloud's own profile prefs. The names live here, not in pref_names.h, so
// that adding one does not rebuild a thousand files.
namespace cloud::prefs {

// The split layout (1-4) a new window starts with.
inline constexpr char kLayout[] = "cloud.layout";
inline constexpr char kSidebar[] = "cloud.sidebar";
inline constexpr char kAutoCopy[] = "cloud.auto_copy";
inline constexpr char kPrewarm[] = "cloud.prewarm";
inline constexpr char kAutoOpen[] = "cloud.auto_open";
// Key of the trading terminal contract addresses open on (see kTerminals).
inline constexpr char kTerminal[] = "cloud.terminal";

inline constexpr char kDefaultTerminal[] = "axiom";

// Radar. Everything automatic is off until the user turns it on.
// Scan pages other than X, Telegram and Discord for addresses.
inline constexpr char kScanGeneric[] = "cloud.scan_generic";
// Space-separated sources auto-copy and auto-open accept: site keys (x.com,
// telegram, discord, web) and "@handle"s. Empty means any source.
inline constexpr char kAutoSources[] = "cloud.auto_sources";
// Block sites on the scam list (cloud_scam_list.h).
inline constexpr char kFirewall[] = "cloud.firewall";
// Hide private keys and recovery phrases on every page (cloud_streamer.h).
inline constexpr char kStreamer[] = "cloud.streamer";
// Look for addresses in pictures (cloud_image_reader.h).
inline constexpr char kReadImages[] = "cloud.read_images";
// Check the coins in the Radar (cloud_coin_check.h).
inline constexpr char kCoinChecks[] = "cloud.coin_checks";
// Seconds between two automatic copies, and between two automatic opens.
inline constexpr char kCooldown[] = "cloud.cooldown_s";
// X handles the tracker follows (list of strings, no "@").
inline constexpr char kTrackedAccounts[] = "cloud.tracked_accounts";
// The X list the tracker opens (https://x.com/i/lists/<digits>), or empty.
inline constexpr char kTrackerList[] = "cloud.tracker_list";
// The Radar history: a bounded list of dictionaries, newest last.
inline constexpr char kRadarHistory[] = "cloud.radar_history";

inline constexpr int kDefaultCooldownSeconds = 15;

void RegisterProfilePrefs(user_prefs::PrefRegistrySyncable* registry);

// True if `key` is a terminal Cloud knows.
bool IsTerminalKey(std::string_view key);

}  // namespace cloud::prefs

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_PREFS_H_
