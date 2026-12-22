// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_STREAMER_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_STREAMER_H_

#include <map>
#include <memory>
#include <set>

#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "base/scoped_observation.h"
#include "chrome/browser/media/webrtc/media_stream_capture_indicator.h"
#include "extensions/browser/extension_host_registry.h"

class Profile;

namespace content {
class WebContents;
}

namespace cloud {

// Streamer mode: hides private keys and recovery phrases on every page and in
// extension popups. On while the user has it on, and by itself while a page
// in Cloud shares the screen, a window or a tab. Another program recording
// the screen cannot be noticed.
class Streamer : public MediaStreamCaptureIndicator::Observer,
                 public extensions::ExtensionHostRegistry::Observer {
 public:
  Streamer(Profile* profile, base::RepeatingClosure on_changed);
  Streamer(const Streamer&) = delete;
  Streamer& operator=(const Streamer&) = delete;
  ~Streamer() override;

  // Pages to cover while streamer mode is on.
  void Add(content::WebContents* contents);
  void Remove(content::WebContents* contents);

  // Re-reads the setting.
  void Update();
  bool active() const { return active_; }

  // MediaStreamCaptureIndicator::Observer:
  void OnIsCapturingTabChanged(content::WebContents* contents,
                               bool capturing) override;
  void OnIsCapturingWindowChanged(content::WebContents* contents,
                                  bool capturing) override;
  void OnIsCapturingDisplayChanged(content::WebContents* contents,
                                   bool capturing) override;

  // extensions::ExtensionHostRegistry::Observer:
  void OnExtensionHostRenderProcessReady(
      content::BrowserContext* context,
      extensions::ExtensionHost* host) override;
  void OnExtensionHostDestroyed(content::BrowserContext* context,
                                extensions::ExtensionHost* host) override;
  void OnExtensionHostRegistryShutdown(
      extensions::ExtensionHostRegistry* registry) override;

 private:
  class Cover;

  void SetSharing(content::WebContents* contents, bool sharing);

  raw_ptr<Profile> profile_;
  base::RepeatingClosure on_changed_;
  bool active_ = false;
  std::set<const content::WebContents*> sharing_;
  std::map<content::WebContents*, std::unique_ptr<Cover>> covers_;
  base::ScopedObservation<MediaStreamCaptureIndicator,
                          MediaStreamCaptureIndicator::Observer>
      capture_{this};
  base::ScopedObservation<extensions::ExtensionHostRegistry,
                          extensions::ExtensionHostRegistry::Observer>
      hosts_{this};
};

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_STREAMER_H_
