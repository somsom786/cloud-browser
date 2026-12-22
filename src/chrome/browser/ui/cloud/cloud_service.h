// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_SERVICE_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_SERVICE_H_

#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/observer_list.h"
#include "base/observer_list_types.h"
#include "base/scoped_observation.h"
#include "base/supports_user_data.h"
#include "base/time/time.h"
#include "base/timer/timer.h"
#include "chrome/browser/profiles/profile_observer.h"
#include "chrome/browser/ui/cloud/cloud_dexscreener.h"
#include "chrome/browser/ui/cloud/cloud_page_scanner.h"
#include "chrome/browser/ui/cloud/cloud_radar.h"
#include "components/tabs/public/tab_interface.h"
#include "ui/base/clipboard/clipboard_sequence_number_token.h"

class Profile;

namespace content {
class WebContents;
}

namespace cloud {

class CloudWindow;
class CoinChecker;
class ImageReader;
class Preloader;
class Streamer;
struct CoinCheck;

// A message for the toast area of a window's UI.
struct ToastInfo {
  // "info" or "block".
  std::string kind = "info";
  std::string title;
  std::string text;
  // A button on the toast ("Undo"), or empty; `token` identifies the action.
  std::string action;
  int token = 0;
};

// The Radar of one profile: it verifies the addresses the scanners find,
// keeps the history, and runs the automatic actions (auto-copy, auto-open),
// which are off by default and gated by the safeguards described at
// MaybeAutoCopy() and MaybeAutoOpen().
class CloudService : public base::SupportsUserData::Data,
                     public CloudPageScanner::Sink,
                     public ProfileObserver {
 public:
  class Observer : public base::CheckedObserver {
   public:
    // The Radar's entries changed.
    virtual void OnRadarChanged() {}
    // `window` is the window the message is for; null for any.
    virtual void OnToast(CloudWindow* window, const ToastInfo& toast) {}
  };

  // The service of `profile`'s original profile.
  static CloudService* Get(Profile* profile);

  explicit CloudService(Profile* profile);
  CloudService(const CloudService&) = delete;
  CloudService& operator=(const CloudService&) = delete;
  ~CloudService() override;

  Profile* profile() const { return profile_; }
  const CaStore& store() const { return store_; }
  Streamer& streamer() { return *streamer_; }
  // Scam sites blocked since the browser started.
  int blocked() const { return blocked_; }
  // What the coin check found, or null while there is no answer.
  const CoinCheck* CheckOf(const TokenInfo& token) const;
  // The token's page is loaded in the background.
  bool IsPreloaded(const TokenInfo& token) const;

  void AddObserver(Observer* observer);
  void RemoveObserver(Observer* observer);
  void AddWindow(CloudWindow* window);
  void RemoveWindow(CloudWindow* window);

  // CloudPageScanner::Sink:
  bool ScanGeneric() override;
  bool ReadImages() override;
  void OnImage(content::WebContents* contents,
               const PageInfo& page,
               const Detection& post,
               const SkBitmap& image) override;
  void OnDrain(content::WebContents* contents,
               const PageInfo& page,
               std::vector<Detection> detections) override;

  // Commands of the UI. `address` is a token address of the Radar.
  // Opens the token on the chosen terminal in a pane next to the one the
  // command came from.
  void OpenToken(CloudWindow* window, const std::string& address);
  void CopyToken(CloudWindow* window, const std::string& address);
  // A contract address typed into the address field of `pane`: verified, then
  // opened in that pane.
  void OpenTyped(CloudWindow* window,
                 int pane,
                 const std::string& address,
                 Chain chain);
  void ClearRadar();
  // Loads the page of a Radar token in the background.
  void PreloadToken(const std::string& address);
  // The firewall stopped `url` in `contents`.
  void OnBlocked(content::WebContents* contents,
                 const GURL& url,
                 bool main_frame);
  // Applies a setting that was just changed.
  void OnSettingChanged();
  // A plain message in the toast area of `window`.
  void ShowNotice(CloudWindow* window,
                  const std::string& title,
                  const std::string& text);
  // Runs the action of a toast (its undo).
  void RunToastAction(int token);

  // Re-reads the tracked accounts after the pref changed.
  void OnTrackedChanged();

  // For tests: counts and state.
  int requests_sent() const { return client_.requests_sent(); }

  // ProfileObserver:
  void OnProfileWillBeDestroyed(Profile* profile) override;

 private:
  struct Context;
  struct Undo;

  void OnImageRead(base::WeakPtr<content::WebContents> contents,
                   const PageInfo& page,
                   const Detection& post,
                   std::vector<std::string> addresses);
  GURL UrlOf(const TokenInfo& token) const;
  void Verify(Detection detection, std::shared_ptr<Context> context);
  void OnVerified(Detection detection,
                  std::shared_ptr<Context> context,
                  DexScreenerClient::Result result);
  void Announce(const RadarEntry& entry, std::shared_ptr<Context> context);

  bool SourceAllowed(const RadarEntry& entry) const;
  CloudWindow* WindowFor(const Context& context);
  // Auto-copy: only verified tokens, from an allowed source, after the
  // cooldown, never right after the user copied something, never while a
  // text field or an extension popup has the keyboard; and with an undo.
  void MaybeAutoCopy(const RadarEntry& entry, std::shared_ptr<Context> context);
  void DoCopy(CloudWindow* window,
              const RadarEntry& entry,
              bool automatic,
              std::u16string previous);
  // Auto-open: only verified tokens, from an allowed source, after the
  // cooldown, at most a few per hour, each token once per expiry; the page
  // comes from the terminal's template and the verified token, and the pane
  // that was active stays active.
  void MaybeAutoOpen(const RadarEntry& entry, std::shared_ptr<Context> context);
  // Opens `entry` in a pane of `window`. Returns what undoes it.
  std::optional<int> OpenInPane(CloudWindow* window,
                                const RadarEntry& entry,
                                int source_pane,
                                bool manual);
  void PollClipboard();
  void Toast(CloudWindow* window, ToastInfo toast);
  void NotifyChanged();
  void ScheduleSave();
  bool IsTracked(std::string_view handle) const;
  int NextToken() { return ++last_token_; }

  raw_ptr<Profile> profile_;
  CaStore store_;
  DexScreenerClient client_;
  std::unique_ptr<CoinChecker> checker_;
  std::unique_ptr<Preloader> preloader_;
  std::unique_ptr<Streamer> streamer_;
  std::unique_ptr<ImageReader> image_reader_;
  int blocked_ = 0;
  std::vector<raw_ptr<CloudWindow>> windows_;
  base::ObserverList<Observer> observers_;
  std::vector<std::string> tracked_;

  base::TimeTicks last_auto_copy_;
  base::TimeTicks last_auto_open_;
  base::TimeTicks last_preload_;
  base::TimeTicks last_toast_;
  std::deque<base::TimeTicks> auto_opens_;
  // The clipboard as Cloud last saw it, and when it last changed under
  // something other than Cloud's own write.
  ui::ClipboardSequenceNumberToken clipboard_seen_;
  ui::ClipboardSequenceNumberToken clipboard_own_;
  base::TimeTicks clipboard_changed_;
  base::RepeatingTimer clipboard_timer_;
  base::OneShotTimer save_timer_;
  std::vector<std::unique_ptr<Undo>> undos_;
  int last_token_ = 0;
  bool shut_down_ = false;
  base::ScopedObservation<Profile, ProfileObserver> profile_observation_{this};
  base::WeakPtrFactory<CloudService> weak_factory_{this};
};

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_SERVICE_H_
