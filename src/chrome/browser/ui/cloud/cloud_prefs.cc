// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_prefs.h"

#include <algorithm>
#include <string>
#include "chrome/browser/ui/cloud/cloud_hooks.h"
#include "components/pref_registry/pref_registry_syncable.h"

namespace cloud {

namespace prefs {

namespace {
// The terminals Cloud can open an address on. See cloud_terminals.cc.
constexpr std::string_view kTerminalKeys[] = {
    "axiom", "gmgn", "terminal", "photon", "bullx", "dexscreener",
};
}  // namespace

void RegisterProfilePrefs(user_prefs::PrefRegistrySyncable* registry) {
  registry->RegisterIntegerPref(kLayout, 1);
  registry->RegisterBooleanPref(kSidebar, true);
  registry->RegisterBooleanPref(kAutoCopy, false);
  registry->RegisterBooleanPref(kPrewarm, true);
  registry->RegisterBooleanPref(kAutoOpen, false);
  registry->RegisterStringPref(kTerminal, kDefaultTerminal);
  registry->RegisterBooleanPref(kScanGeneric, true);
  registry->RegisterBooleanPref(kFirewall, true);
  registry->RegisterBooleanPref(kStreamer, false);
  registry->RegisterBooleanPref(kReadImages, false);
  registry->RegisterBooleanPref(kCoinChecks, true);
  registry->RegisterStringPref(kAutoSources, std::string());
  registry->RegisterIntegerPref(kCooldown, kDefaultCooldownSeconds);
  registry->RegisterListPref(kTrackedAccounts);
  registry->RegisterStringPref(kTrackerList, std::string());
  registry->RegisterListPref(kRadarHistory);
}

bool IsTerminalKey(std::string_view key) {
  return std::ranges::find(kTerminalKeys, key) != std::end(kTerminalKeys);
}

}  // namespace prefs

void RegisterProfilePrefs(user_prefs::PrefRegistrySyncable* registry) {
  prefs::RegisterProfilePrefs(registry);
}

}  // namespace cloud
