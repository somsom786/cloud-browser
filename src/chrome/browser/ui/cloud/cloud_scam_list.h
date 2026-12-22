// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_SCAM_LIST_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_SCAM_LIST_H_

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "base/files/file_path.h"
#include "base/memory/scoped_refptr.h"
#include "base/memory/weak_ptr.h"
#include "base/no_destructor.h"
#include "base/timer/timer.h"

namespace network {
class SharedURLLoaderFactory;
}

namespace cloud {

// Known scam sites, from MetaMask's public list. Kept on disk and refreshed
// twice a day. The site being opened is looked up here, on this computer, and
// is never sent anywhere.
class ScamList {
 public:
  static ScamList& Get();

  ScamList(const ScamList&) = delete;
  ScamList& operator=(const ScamList&) = delete;

  // Loads the saved list and keeps it up to date. Only the first call counts.
  void Start(const base::FilePath& dir,
             scoped_refptr<network::SharedURLLoaderFactory> factory);
  // Stops using the network. Called when the profile that started it goes.
  void Stop();

  // True when `host` or a domain above it is on the list.
  bool Contains(std::string_view host) const;
  // The user opened `host` anyway: not blocked again until Cloud restarts.
  void Allow(std::string_view host);
  size_t size() const { return hashes_.size(); }

  // The sorted hashes of the domains in `json`, or nullopt when it is not a
  // list. Pure, for tests.
  static std::optional<std::vector<uint64_t>> Parse(const std::string& json);

 private:
  friend class base::NoDestructor<ScamList>;
  ScamList();
  ~ScamList();

  void OnLoaded(std::optional<std::vector<uint64_t>> hashes);
  void Refresh();
  void OnFetched(base::FilePath temp);

  base::FilePath path_;
  scoped_refptr<network::SharedURLLoaderFactory> factory_;
  std::vector<uint64_t> hashes_;
  std::set<std::string, std::less<>> allowed_;
  base::RepeatingTimer timer_;
  base::WeakPtrFactory<ScamList> weak_factory_{this};
};

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_SCAM_LIST_H_
