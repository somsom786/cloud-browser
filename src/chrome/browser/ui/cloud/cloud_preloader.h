// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_PRELOADER_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_PRELOADER_H_

#include <memory>

#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "base/timer/timer.h"
#include "content/public/browser/web_contents_observer.h"
#include "url/gurl.h"

class Profile;

namespace content {
class WebContents;
}

namespace cloud {

// Keeps one hidden page loaded with the coin the user is most likely to open
// next, so that opening it only has to show the page.
class Preloader : public content::WebContentsObserver {
 public:
  Preloader(Profile* profile, base::RepeatingClosure on_changed);
  Preloader(const Preloader&) = delete;
  Preloader& operator=(const Preloader&) = delete;
  ~Preloader() override;

  void Load(const GURL& url);
  // Hands over the page if it was loaded for `url`, else returns null.
  std::unique_ptr<content::WebContents> Take(const GURL& url);
  // True when the page for `url` is loaded and waiting.
  bool IsReady(const GURL& url) const;
  void Drop();

  // content::WebContentsObserver:
  void DidStopLoading() override;
  void DidFinishNavigation(content::NavigationHandle* handle) override;
  void PrimaryMainFrameRenderProcessGone(
      base::TerminationStatus status) override;

 private:

  raw_ptr<Profile> profile_;
  base::RepeatingClosure on_changed_;
  std::unique_ptr<content::WebContents> contents_;
  GURL url_;
  bool failed_ = false;
  bool loaded_ = false;
  // The page is let go after a while, for the memory it takes.
  base::OneShotTimer drop_timer_;
};

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_PRELOADER_H_
