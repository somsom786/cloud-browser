// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_streamer.h"

#include <utility>

#include "base/functional/callback_helpers.h"
#include "chrome/browser/media/webrtc/media_capture_devices_dispatcher.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/cloud/cloud_mask_script.h"
#include "chrome/browser/ui/cloud/cloud_prefs.h"
#include "components/prefs/pref_service.h"
#include "content/public/browser/navigation_handle.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_contents_observer.h"
#include "content/public/common/isolated_world_ids.h"
#include "extensions/browser/extension_host.h"

namespace cloud {

namespace {
constexpr int32_t kWorldId = content::ISOLATED_WORLD_ID_CONTENT_END + 9;
}  // namespace

// Runs the script in every frame of a page, as soon as the frame has its
// document.
class Streamer::Cover : public content::WebContentsObserver {
 public:
  Cover(Streamer* streamer, content::WebContents* contents)
      : content::WebContentsObserver(contents), streamer_(streamer) {
    if (streamer_->active()) {
      Apply();
    }
  }

  void Apply() {
    web_contents()->ForEachRenderFrameHost(
        [this](content::RenderFrameHost* frame) { Run(frame); });
  }

  // content::WebContentsObserver:
  void DidFinishNavigation(content::NavigationHandle* handle) override {
    if (streamer_->active() && handle->HasCommitted() &&
        !handle->IsSameDocument()) {
      Run(handle->GetRenderFrameHost());
    }
  }

 private:
  void Run(content::RenderFrameHost* frame) {
    if (frame && frame->IsRenderFrameLive()) {
      frame->ExecuteJavaScriptInIsolatedWorld(
          streamer_->active() ? MaskScript() : UnmaskScript(),
          base::DoNothing(), kWorldId);
    }
  }

  raw_ptr<Streamer> streamer_;
};

Streamer::Streamer(Profile* profile, base::RepeatingClosure on_changed)
    : profile_(profile), on_changed_(std::move(on_changed)) {
  active_ = profile_->GetPrefs()->GetBoolean(prefs::kStreamer);
  capture_.Observe(MediaCaptureDevicesDispatcher::GetInstance()
                       ->GetMediaStreamCaptureIndicator()
                       .get());
  if (auto* registry = extensions::ExtensionHostRegistry::Get(profile)) {
    hosts_.Observe(registry);
  }
}

Streamer::~Streamer() = default;

void Streamer::Add(content::WebContents* contents) {
  if (contents && !covers_.contains(contents)) {
    covers_[contents] = std::make_unique<Cover>(this, contents);
  }
}

void Streamer::Remove(content::WebContents* contents) {
  covers_.erase(contents);
}

void Streamer::Update() {
  const bool active = profile_->GetPrefs()->GetBoolean(prefs::kStreamer) ||
                      !sharing_.empty();
  if (active == active_) {
    return;
  }
  active_ = active;
  for (auto& [contents, cover] : covers_) {
    cover->Apply();
  }
  on_changed_.Run();
}

void Streamer::SetSharing(content::WebContents* contents, bool sharing) {
  if (sharing) {
    sharing_.insert(contents);
  } else {
    sharing_.erase(contents);
  }
  Update();
}

void Streamer::OnIsCapturingTabChanged(content::WebContents* contents,
                                       bool capturing) {
  SetSharing(contents, capturing);
}

void Streamer::OnIsCapturingWindowChanged(content::WebContents* contents,
                                          bool capturing) {
  SetSharing(contents, capturing);
}

void Streamer::OnIsCapturingDisplayChanged(content::WebContents* contents,
                                           bool capturing) {
  SetSharing(contents, capturing);
}

void Streamer::OnExtensionHostRenderProcessReady(
    content::BrowserContext* context,
    extensions::ExtensionHost* host) {
  Add(host->host_contents());
}

void Streamer::OnExtensionHostDestroyed(content::BrowserContext* context,
                                        extensions::ExtensionHost* host) {
  Remove(host->host_contents());
}

void Streamer::OnExtensionHostRegistryShutdown(
    extensions::ExtensionHostRegistry* registry) {
  hosts_.Reset();
}

}  // namespace cloud
