// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_preloader.h"

#include <utility>

#include "base/functional/bind.h"
#include "chrome/browser/profiles/profile.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/navigation_handle.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/page_transition_types.h"

namespace cloud {

namespace {
constexpr base::TimeDelta kKeep = base::Minutes(3);
}  // namespace

Preloader::Preloader(Profile* profile, base::RepeatingClosure on_changed)
    : profile_(profile), on_changed_(std::move(on_changed)) {}

Preloader::~Preloader() {
  Observe(nullptr);
}

void Preloader::Load(const GURL& url) {
  if (!url.SchemeIs("https") && !url.SchemeIs("http")) {
    return;
  }
  drop_timer_.Start(FROM_HERE, kKeep,
                    base::BindOnce(&Preloader::Drop, base::Unretained(this)));
  if (contents_ && url == url_ && !failed_) {
    return;
  }
  if (!contents_) {
    content::WebContents::CreateParams params(profile_);
    params.initially_hidden = true;
    contents_ = content::WebContents::Create(params);
    contents_->SetAudioMuted(true);
    Observe(contents_.get());
  }
  url_ = url;
  failed_ = false;
  loaded_ = false;
  content::NavigationController::LoadURLParams params(url);
  params.transition_type = ui::PAGE_TRANSITION_LINK;
  // Only the coin that gets opened belongs in the tab's history.
  params.should_replace_current_entry = true;
  contents_->GetController().LoadURLWithParams(params);
  on_changed_.Run();
}

std::unique_ptr<content::WebContents> Preloader::Take(const GURL& url) {
  if (!contents_ || failed_ || url != url_) {
    return nullptr;
  }
  Observe(nullptr);
  drop_timer_.Stop();
  url_ = GURL();
  loaded_ = false;
  contents_->SetAudioMuted(false);
  return std::move(contents_);
}

bool Preloader::IsReady(const GURL& url) const {
  return contents_ && loaded_ && !failed_ && url == url_;
}

void Preloader::Drop() {
  if (!contents_) {
    return;
  }
  Observe(nullptr);
  drop_timer_.Stop();
  url_ = GURL();
  loaded_ = false;
  contents_.reset();
  on_changed_.Run();
}

void Preloader::DidStopLoading() {
  if (!failed_) {
    loaded_ = true;
    on_changed_.Run();
  }
}

void Preloader::DidFinishNavigation(content::NavigationHandle* handle) {
  if (handle->IsInPrimaryMainFrame() && handle->HasCommitted() &&
      handle->IsErrorPage()) {
    failed_ = true;
  }
}

void Preloader::PrimaryMainFrameRenderProcessGone(
    base::TerminationStatus status) {
  // Not from inside the notification: Drop() deletes the page.
  failed_ = true;
  loaded_ = false;
}

}  // namespace cloud
