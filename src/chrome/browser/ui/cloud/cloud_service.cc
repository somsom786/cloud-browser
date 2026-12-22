// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_service.h"

#include <algorithm>
#include <utility>

#include "base/command_line.h"
#include "base/task/sequenced_task_runner.h"
#include "base/functional/bind.h"
#include "base/strings/string_split.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "base/time/time.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/cloud/cloud_ca.h"
#include "chrome/browser/ui/cloud/cloud_coin_check.h"
#include "chrome/browser/ui/cloud/cloud_image_reader.h"
#include "chrome/browser/ui/cloud/cloud_preloader.h"
#include "chrome/browser/ui/cloud/cloud_prefs.h"
#include "chrome/browser/ui/cloud/cloud_scam_list.h"
#include "chrome/browser/ui/cloud/cloud_streamer.h"
#include "chrome/browser/ui/cloud/cloud_terminals.h"
#include "chrome/browser/ui/cloud/cloud_window.h"
#include "chrome/browser/ui/navigator/browser_navigator.h"
#include "chrome/browser/ui/navigator/browser_navigator_params.h"
#include "chrome/browser/ui/tabs/tab_enums.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "components/prefs/pref_service.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/render_widget_host_view.h"
#include "content/public/browser/web_contents.h"
#include "third_party/skia/include/core/SkBitmap.h"
#include "content/public/common/isolated_world_ids.h"
#include "ui/base/base_window.h"
#include "ui/base/clipboard/clipboard.h"
#include "ui/base/clipboard/clipboard_buffer.h"
#include "ui/base/clipboard/scoped_clipboard_writer.h"
#include "ui/base/page_transition_types.h"
#include "ui/base/window_open_disposition.h"
#include "url/gurl.h"

namespace cloud {

namespace {

constexpr char kUserDataKey[] = "cloud.service";

// Posts older than this are not even looked up: a page that was just opened
// shows days of old posts.
constexpr double kMaxPostAgeMs = 6 * 3600 * 1000.0;
// An automatic action only reacts to a post this young.
constexpr double kMaxAutoPostAgeMs = 15 * 60 * 1000.0;
// The user copied something this recently: auto-copy stays out of the way.
constexpr base::TimeDelta kManualCopyQuiet = base::Seconds(20);
// A token that was just copied or opened is not copied or opened again.
constexpr int kMaxAutoOpensPerHour = 20;
constexpr size_t kMaxUndos = 8;
// New coins can come faster than their pages load.
constexpr base::TimeDelta kPreloadInterval = base::Seconds(4);
// Coins from the last session that are checked again at startup.
constexpr size_t kChecksAtStart = 12;
constexpr int32_t kGuardWorld = content::ISOLATED_WORLD_ID_CONTENT_END + 8;

double NowMs() {
  return base::Time::Now().InMillisecondsFSinceUnixEpoch();
}

std::string Short(const std::string& ca) {
  return ca.size() > 12 ? ca.substr(0, 4) + "…" + ca.substr(ca.size() - 4) : ca;
}

std::string Label(const TokenInfo& t) {
  return t.symbol.empty() ? Short(t.address) : t.symbol;
}

// The test hook: a local server standing in for DexScreener.
GURL DexScreenerOverride() {
  const base::CommandLine* cl = base::CommandLine::ForCurrentProcess();
  GURL url(cl->GetSwitchValueASCII("cloud-dexscreener-url"));
  if (url.is_valid() && url.SchemeIs("http") &&
      (url.host() == "127.0.0.1" || url.host() == "localhost")) {
    return url;
  }
  return GURL();
}

// Expression for the page with the keyboard focus: 1 when a text field,
// select or editor has it. Anything unclear counts as a field.
constexpr char16_t kFieldFocused[] =
    u"(function(){var a=document.activeElement;"
    u"if(!a||a===document.body||a===document.documentElement)return 0;"
    u"var t=(a.tagName||'').toLowerCase();"
    u"if(t==='input'||t==='textarea'||t==='select'||a.isContentEditable)"
    u"return 1;return 0;})()";

}  // namespace

// What a detection came with: where it was seen.
struct CloudService::Context {
  std::string site;
  std::string host;
  double post_ms = 0;
  std::string author;
  std::string post;
  bool tracked = false;
  // The window and pane the page is in; the window is null for a background
  // source.
  base::WeakPtr<CloudWindow> window;
  int pane = -1;
  int retries = 0;
};

// Something a toast's action undoes.
struct CloudService::Undo {
  int token = 0;
  enum class Kind { kCopy, kOpen, kUnblock } kind = Kind::kCopy;
  base::WeakPtr<CloudWindow> window;
  // kCopy: the clipboard before, and the sequence number after Cloud wrote.
  std::u16string previous_text;
  std::string copied;
  // kOpen:
  tabs::TabHandle created = tabs::TabHandle::Null();
  tabs::TabHandle displaced = tabs::TabHandle::Null();
  tabs::TabHandle navigated = tabs::TabHandle::Null();
  int pane = 0;
  // kUnblock: the page to open after all.
  GURL url;
};

// static
CloudService* CloudService::Get(Profile* profile) {
  if (!profile) {
    return nullptr;
  }
  profile = profile->GetOriginalProfile();
  if (!profile->GetUserData(kUserDataKey)) {
    profile->SetUserData(kUserDataKey, std::make_unique<CloudService>(profile));
  }
  return static_cast<CloudService*>(profile->GetUserData(kUserDataKey));
}

CloudService::CloudService(Profile* profile)
    : profile_(profile),
      store_(profile->GetPrefs()),
      client_(profile->GetURLLoaderFactory(), DexScreenerOverride()) {
  profile_observation_.Observe(profile);
  const auto changed = base::BindRepeating(&CloudService::NotifyChanged,
                                           weak_factory_.GetWeakPtr());
  checker_ =
      std::make_unique<CoinChecker>(profile->GetURLLoaderFactory(), changed);
  preloader_ = std::make_unique<Preloader>(profile, changed);
  streamer_ = std::make_unique<Streamer>(profile, changed);
  image_reader_ = std::make_unique<ImageReader>(profile);
  ScamList::Get().Start(profile->GetPath().DirName(),
                        profile->GetURLLoaderFactory());
  if (profile->GetPrefs()->GetBoolean(prefs::kCoinChecks)) {
    for (const RadarEntry* entry : store_.Newest(kChecksAtStart)) {
      checker_->Check(entry->token);
    }
  }
  OnTrackedChanged();
  clipboard_seen_ =
      ui::Clipboard::GetForCurrentThread()->GetSequenceNumber(
          ui::ClipboardBuffer::kCopyPaste);
  // Notices the user's own copies as they happen, so that auto-copy can stay
  // out of the way for a while after one.
  clipboard_timer_.Start(FROM_HERE, base::Milliseconds(500),
                         base::BindRepeating(&CloudService::PollClipboard,
                                             base::Unretained(this)));
}

CloudService::~CloudService() = default;

void CloudService::OnProfileWillBeDestroyed(Profile* profile) {
  shut_down_ = true;
  // The hidden page and everything that uses the network go before the
  // profile does. Windows are gone by now, so nothing uses streamer mode.
  preloader_->Drop();
  image_reader_.reset();
  checker_.reset();
  streamer_.reset();
  ScamList::Get().Stop();
  clipboard_timer_.Stop();
  save_timer_.Stop();
  store_.Save();
  profile_observation_.Reset();
}

void CloudService::AddObserver(Observer* observer) {
  observers_.AddObserver(observer);
}
void CloudService::RemoveObserver(Observer* observer) {
  observers_.RemoveObserver(observer);
}
void CloudService::AddWindow(CloudWindow* window) {
  windows_.push_back(window);
}
void CloudService::RemoveWindow(CloudWindow* window) {
  std::erase(windows_, window);
}

bool CloudService::ScanGeneric() {
  return profile_->GetPrefs()->GetBoolean(prefs::kScanGeneric);
}

bool CloudService::ReadImages() {
  return profile_->GetPrefs()->GetBoolean(prefs::kReadImages);
}

void CloudService::OnImage(content::WebContents* contents,
                           const PageInfo& page,
                           const Detection& post,
                           const SkBitmap& image) {
  if (!shut_down_) {
    image_reader_->Read(
        image, base::BindOnce(&CloudService::OnImageRead,
                              weak_factory_.GetWeakPtr(),
                              contents->GetWeakPtr(), page, post));
  }
}

void CloudService::OnImageRead(base::WeakPtr<content::WebContents> contents,
                               const PageInfo& page,
                               const Detection& post,
                               std::vector<std::string> addresses) {
  if (!contents) {
    return;
  }
  std::vector<Detection> detections;
  for (std::string& address : addresses) {
    if (const std::optional<Chain> chain = ClassifyCa(address)) {
      Detection detection = post;
      detection.ca = std::move(address);
      detection.chain = *chain;
      detections.push_back(std::move(detection));
    }
  }
  OnDrain(contents.get(), page, std::move(detections));
}

const CoinCheck* CloudService::CheckOf(const TokenInfo& token) const {
  return checker_ && profile_->GetPrefs()->GetBoolean(prefs::kCoinChecks)
             ? checker_->Find(token)
             : nullptr;
}

GURL CloudService::UrlOf(const TokenInfo& token) const {
  return TerminalUrl(profile_->GetPrefs()->GetString(prefs::kTerminal), token);
}

bool CloudService::IsPreloaded(const TokenInfo& token) const {
  return preloader_->IsReady(UrlOf(token));
}

void CloudService::PreloadToken(const std::string& address) {
  const RadarEntry* entry = store_.Find(address);
  if (entry && !shut_down_ &&
      profile_->GetPrefs()->GetBoolean(prefs::kPrewarm)) {
    preloader_->Load(UrlOf(entry->token));
  }
}

void CloudService::OnSettingChanged() {
  if (shut_down_) {
    return;
  }
  if (!profile_->GetPrefs()->GetBoolean(prefs::kPrewarm)) {
    preloader_->Drop();
  }
  if (profile_->GetPrefs()->GetBoolean(prefs::kCoinChecks)) {
    for (const RadarEntry* entry : store_.Newest(kChecksAtStart)) {
      checker_->Check(entry->token);
    }
  }
  streamer_->Update();
  NotifyChanged();
}

void CloudService::OnBlocked(content::WebContents* contents,
                             const GURL& url,
                             bool main_frame) {
  ++blocked_;
  NotifyChanged();
  tabs::TabInterface* const tab =
      tabs::TabInterface::MaybeGetFromContents(contents);
  CloudWindow* const window =
      tab ? CloudWindow::From(tab->GetBrowserWindowInterface()) : nullptr;
  if (!main_frame || !window) {
    return;
  }
  auto undo = std::make_unique<Undo>();
  undo->token = NextToken();
  undo->kind = Undo::Kind::kUnblock;
  undo->window = window->GetWeakPtr();
  undo->navigated = tab->GetHandle();
  undo->url = url;
  Toast(window, {"block", "Scam site blocked", std::string(url.host()),
                 "Open anyway", undo->token});
  undos_.push_back(std::move(undo));
  if (undos_.size() > kMaxUndos) {
    undos_.erase(undos_.begin());
  }
}

void CloudService::OnTrackedChanged() {
  tracked_.clear();
  for (const base::Value& v :
       profile_->GetPrefs()->GetList(prefs::kTrackedAccounts)) {
    if (v.is_string() && IsXHandle(v.GetString())) {
      tracked_.push_back(base::ToLowerASCII(v.GetString()));
    }
  }
}

bool CloudService::IsTracked(std::string_view handle) const {
  return !handle.empty() &&
         std::ranges::find(tracked_, base::ToLowerASCII(handle)) !=
             tracked_.end();
}

void CloudService::NotifyChanged() {
  for (Observer& observer : observers_) {
    observer.OnRadarChanged();
  }
}

void CloudService::ScheduleSave() {
  if (!save_timer_.IsRunning()) {
    save_timer_.Start(FROM_HERE, base::Seconds(3),
                      base::BindOnce(&CaStore::Save,
                                     base::Unretained(&store_)));
  }
}

void CloudService::Toast(CloudWindow* window, ToastInfo toast) {
  for (Observer& observer : observers_) {
    observer.OnToast(window, toast);
  }
}

// --- Detections --------------------------------------------------------

void CloudService::OnDrain(content::WebContents* contents,
                           const PageInfo& page,
                           std::vector<Detection> detections) {
  if (shut_down_) {
    return;
  }
  if (detections.empty()) {
    return;
  }
  CloudWindow* window = nullptr;
  int pane = -1;
  if (tabs::TabInterface* tab =
          tabs::TabInterface::MaybeGetFromContents(contents)) {
    window = CloudWindow::From(tab->GetBrowserWindowInterface());
  }
  if (window) {
    pane = window->panes().PaneOfContents(contents);
  }
  const double now = NowMs();
  for (Detection& d : detections) {
    if (d.ad) {
      continue;
    }
    // An X handle is strict; if the adapter gave anything else, there is no
    // author. A quote or embedded card is not the poster's own text.
    std::string author = d.author;
    if (page.site == "x" && !IsXHandle(author)) {
      author.clear();
    }
    if (d.quoted && page.site == "x") {
      author.clear();
    }
    if (d.post_ms > 0 && now - d.post_ms > kMaxPostAgeMs) {
      continue;
    }
    auto context = std::make_shared<Context>();
    context->site = page.site;
    context->host = page.host;
    context->post_ms = d.post_ms;
    context->author = author;
    context->post = d.post;
    context->tracked =
        page.site == "x" && !d.quoted && IsTracked(author);
    if (window) {
      context->window = window->GetWeakPtr();
    }
    context->pane = pane;
    Verify(std::move(d), std::move(context));
  }
}

void CloudService::Verify(Detection detection,
                          std::shared_ptr<Context> context) {
  const std::string address = detection.ca;
  const Chain chain = detection.chain;
  client_.Verify(address, chain,
                 base::BindOnce(&CloudService::OnVerified,
                                weak_factory_.GetWeakPtr(),
                                std::move(detection), std::move(context)));
}

void CloudService::OnVerified(Detection detection,
                              std::shared_ptr<Context> context,
                              DexScreenerClient::Result result) {
  if (shut_down_) {
    return;
  }
  if (result.status == DexScreenerClient::Status::kUnavailable) {
    // The service did not answer: not verified, so nothing happens, but ask
    // again a little later.
    if (context->retries++ < 2) {
      base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
          FROM_HERE,
          base::BindOnce(&CloudService::Verify, weak_factory_.GetWeakPtr(),
                         std::move(detection), std::move(context)),
          base::Seconds(45));
    }
    return;
  }
  // Failed verification: dropped, silently. Never shown, never acted on.
  if (result.status != DexScreenerClient::Status::kVerified || !result.token) {
    return;
  }
  RadarEntry entry;
  entry.token = *result.token;
  entry.site = context->site;
  entry.host = context->host;
  entry.author = context->author;
  entry.post = context->post;
  entry.post_ms = context->post_ms;
  entry.tracked = context->tracked;
  const CaStore::Upsert upsert = store_.Add(std::move(entry), NowMs());
  ScheduleSave();
  NotifyChanged();
  if (!upsert.is_event) {
    return;
  }
  if (profile_->GetPrefs()->GetBoolean(prefs::kCoinChecks)) {
    checker_->Check(upsert.entry->token);
  }
  // A page that was just opened shows old posts: those fill the Radar but
  // never trigger anything.
  const bool stale = context->post_ms > 0 &&
                     NowMs() - context->post_ms > kMaxAutoPostAgeMs;
  if (stale) {
    return;
  }
  Announce(*upsert.entry, std::move(context));
}

void CloudService::Announce(const RadarEntry& entry,
                            std::shared_ptr<Context> context) {
  if (entry.tracked) {
    CloudWindow* window = WindowFor(*context);
    Toast(window, {"info", "Tracker · @" + entry.author,
                   Label(entry.token) + " · " + Short(entry.token.address)});
  }
  MaybeAutoCopy(entry, context);
  MaybeAutoOpen(entry, context);
  const base::TimeTicks now = base::TimeTicks::Now();
  if (WindowFor(*context) && now - last_preload_ >= kPreloadInterval) {
    last_preload_ = now;
    PreloadToken(entry.token.address);
  }
}

CloudWindow* CloudService::WindowFor(const Context& context) {
  if (context.window) {
    return context.window.get();
  }
  // A background source: the window the user is in.
  for (CloudWindow* window : windows_) {
    if (window->browser()->GetWindow()->IsActive()) {
      return window;
    }
  }
  return windows_.empty() ? nullptr : windows_.back().get();
}

bool CloudService::SourceAllowed(const RadarEntry& entry) const {
  const std::string list =
      profile_->GetPrefs()->GetString(prefs::kAutoSources);
  const std::vector<std::string> allowed = base::SplitString(
      base::ToLowerASCII(list), " ,;\n\t", base::TRIM_WHITESPACE,
      base::SPLIT_WANT_NONEMPTY);
  if (allowed.empty()) {
    return true;
  }
  const std::string site = entry.site == "x" ? "x.com" : entry.site;
  if (std::ranges::find(allowed, site) != allowed.end()) {
    return true;
  }
  return !entry.author.empty() && entry.site == "x" &&
         std::ranges::find(allowed, "@" + base::ToLowerASCII(entry.author)) !=
             allowed.end();
}

// --- Auto-copy -----------------------------------------------------------

void CloudService::PollClipboard() {
  const ui::ClipboardSequenceNumberToken now =
      ui::Clipboard::GetForCurrentThread()->GetSequenceNumber(
          ui::ClipboardBuffer::kCopyPaste);
  if (now != clipboard_seen_) {
    clipboard_seen_ = now;
    // A change that is not Cloud's own write is the user copying (or another
    // program): auto-copy stays out of the way for a while.
    if (now != clipboard_own_) {
      clipboard_changed_ = base::TimeTicks::Now();
    }
  }
}

void CloudService::MaybeAutoCopy(const RadarEntry& entry,
                                 std::shared_ptr<Context> context) {
  PrefService* const prefs = profile_->GetPrefs();
  if (!prefs->GetBoolean(prefs::kAutoCopy) || !SourceAllowed(entry)) {
    return;
  }
  const base::TimeDelta cooldown =
      base::Seconds(std::clamp(prefs->GetInteger(prefs::kCooldown), 1, 3600));
  if (base::TimeTicks::Now() - last_auto_copy_ < cooldown) {
    return;
  }
  PollClipboard();
  if (!clipboard_changed_.is_null() &&
      base::TimeTicks::Now() - clipboard_changed_ < kManualCopyQuiet) {
    return;
  }
  CloudWindow* const window = WindowFor(*context);
  if (!window || !window->browser()->GetWindow()->IsActive()) {
    // Nobody to copy for: Wayland only lets a focused window write anyway.
    return;
  }
  // The page that has the keyboard must be an ordinary page of the window,
  // with no text field, send box or wallet popup focused.
  content::WebContents* const focused =
      window->panes().PaneContents(window->active());
  if (!focused || focused->GetLastCommittedURL().SchemeIs("chrome-extension") ||
      !focused->GetRenderWidgetHostView() ||
      !focused->GetRenderWidgetHostView()->HasFocus()) {
    return;
  }
  content::RenderFrameHost* const focused_frame = focused->GetFocusedFrame();
  if (focused_frame && focused_frame != focused->GetPrimaryMainFrame()) {
    return;  // A subframe has the focus: could be a wallet or a send box.
  }
  const std::string address = entry.token.address;
  base::WeakPtr<CloudWindow> weak_window = window->GetWeakPtr();
  focused->GetPrimaryMainFrame()->ExecuteJavaScriptInIsolatedWorld(
      kFieldFocused,
      base::BindOnce(
          [](base::WeakPtr<CloudService> self,
             base::WeakPtr<CloudWindow> window, std::string address,
             base::Value result) {
            if (!self || !window || !result.is_int() || result.GetInt() != 0) {
              return;
            }
            const RadarEntry* entry = self->store_.Find(address);
            if (!entry) {
              return;
            }
            // Read what is there now, to be able to give it back.
            const RadarEntry copy = *entry;
            ui::Clipboard::GetForCurrentThread()->ReadText(
                ui::ClipboardBuffer::kCopyPaste, std::nullopt,
                base::BindOnce(
                    [](base::WeakPtr<CloudService> self,
                       base::WeakPtr<CloudWindow> window, RadarEntry entry,
                       std::u16string previous) {
                      if (self && window) {
                        self->DoCopy(window.get(), entry, true,
                                     std::move(previous));
                      }
                    },
                    self, window, copy));
          },
          weak_factory_.GetWeakPtr(), std::move(weak_window), address),
      kGuardWorld);
}

void CloudService::DoCopy(CloudWindow* window,
                          const RadarEntry& entry,
                          bool automatic,
                          std::u16string previous) {
  ui::Clipboard* const clipboard = ui::Clipboard::GetForCurrentThread();
  PollClipboard();
  {
    ui::ScopedClipboardWriter writer(ui::ClipboardBuffer::kCopyPaste);
    writer.WriteText(base::UTF8ToUTF16(entry.token.address));
  }
  clipboard_own_ = clipboard->GetSequenceNumber(ui::ClipboardBuffer::kCopyPaste);
  clipboard_seen_ = clipboard_own_;
  ToastInfo toast;
  toast.title = automatic ? "Auto-copied" : "Copied";
  toast.text = Label(entry.token) + " · " + Short(entry.token.address);
  if (automatic) {
    last_auto_copy_ = base::TimeTicks::Now();
    auto undo = std::make_unique<Undo>();
    undo->token = NextToken();
    undo->kind = Undo::Kind::kCopy;
    undo->window = window->GetWeakPtr();
    undo->previous_text = std::move(previous);
    undo->copied = entry.token.address;
    toast.action = "Undo";
    toast.token = undo->token;
    undos_.push_back(std::move(undo));
    if (undos_.size() > kMaxUndos) {
      undos_.erase(undos_.begin());
    }
  }
  Toast(window, std::move(toast));
}

void CloudService::CopyToken(CloudWindow* window, const std::string& address) {
  const RadarEntry* entry = store_.Find(address);
  if (!entry || !window) {
    return;
  }
  // The user asked: no guards, no undo.
  DoCopy(window, *entry, false, std::u16string());
}

// --- Opening -------------------------------------------------------------

std::optional<int> CloudService::OpenInPane(CloudWindow* window,
                                            const RadarEntry& entry,
                                            int source_pane,
                                            bool manual) {
  const std::string terminal =
      profile_->GetPrefs()->GetString(prefs::kTerminal);
  const GURL url = TerminalUrl(terminal, entry.token);
  if (!url.is_valid() || !url.SchemeIs("https")) {
    return std::nullopt;
  }
  CloudPaneController& panes = window->panes();
  const int previous_active = panes.active();
  if (panes.layout() < 2) {
    window->SetLayout(2);
  }
  const int layout = panes.layout();
  const std::string_view host = TerminalOrDefault(terminal).host;
  // The pane that already shows the terminal; else the second pane (the
  // first if that one is the source).
  int target = -1;
  for (int i = 0; i < layout; ++i) {
    content::WebContents* const contents = panes.PaneContents(i);
    if (i != source_pane && contents &&
        contents->GetLastCommittedURL().host() == host) {
      target = i;
      break;
    }
  }
  if (target < 0) {
    target = source_pane == 1 ? (layout > 2 ? 2 : 0) : 1;
  }
  auto undo = std::make_unique<Undo>();
  undo->token = NextToken();
  undo->kind = Undo::Kind::kOpen;
  undo->window = window->GetWeakPtr();
  undo->pane = target;
  content::WebContents* const current = panes.PaneContents(target);
  const bool in_terminal =
      current && current->GetLastCommittedURL().host() == host;
  // An automatic open leaves the terminal's tab where it is, so that it can be
  // undone by going back.
  std::unique_ptr<content::WebContents> ready =
      manual || !in_terminal ? preloader_->Take(url) : nullptr;
  if (in_terminal && !ready) {
    // The terminal is there: go to the token in it.
    if (tabs::TabInterface* tab = tabs::TabInterface::GetFromContents(current)) {
      undo->navigated = tab->GetHandle();
    }
    content::NavigationController::LoadURLParams params(url);
    params.transition_type = ui::PAGE_TRANSITION_LINK;
    current->GetController().LoadURLWithParams(params);
  } else {
    NavigateParams params =
        ready ? NavigateParams(window->browser(), std::move(ready))
              : NavigateParams(window->browser(), url,
                               ui::PAGE_TRANSITION_LINK);
    params.transition = ui::PAGE_TRANSITION_LINK;
    params.disposition = WindowOpenDisposition::NEW_BACKGROUND_TAB;
    Navigate(&params);
    content::WebContents* const created = params.navigated_or_inserted_contents;
    tabs::TabInterface* const tab =
        created ? tabs::TabInterface::GetFromContents(created) : nullptr;
    if (!tab) {
      return std::nullopt;
    }
    undo->created = tab->GetHandle();
    undo->displaced = panes.PaneTab(target);
    if (undo->displaced == undo->created) {
      undo->displaced = tabs::TabHandle::Null();
    }
    const tabs::TabHandle replaced =
        in_terminal ? undo->displaced : tabs::TabHandle::Null();
    panes.TabToPane(undo->created, target);
    if (tabs::TabInterface* old = replaced.Get()) {
      // The loaded page takes the place of the terminal's tab.
      TabStripModel* const model = window->browser()->GetTabStripModel();
      const int index = model->GetIndexOfTab(old);
      if (index >= 0) {
        model->CloseWebContentsAt(index, TabCloseTypes::CLOSE_NONE);
      }
    }
  }
  if (!manual && previous_active != target) {
    // Do not take the user's pane away from them.
    panes.ActivatePane(previous_active);
  } else if (manual) {
    window->FocusActivePane();
  }
  const int token = undo->token;
  undos_.push_back(std::move(undo));
  if (undos_.size() > kMaxUndos) {
    undos_.erase(undos_.begin());
  }
  return token;
}

void CloudService::OpenToken(CloudWindow* window, const std::string& address) {
  const RadarEntry* entry = store_.Find(address);
  if (!entry || !window) {
    return;
  }
  // From the Radar in the sidebar: next to the active pane.
  OpenInPane(window, *entry, window->active(), /*manual=*/true);
}

void CloudService::MaybeAutoOpen(const RadarEntry& entry,
                                 std::shared_ptr<Context> context) {
  PrefService* const prefs = profile_->GetPrefs();
  if (!prefs->GetBoolean(prefs::kAutoOpen) || !SourceAllowed(entry)) {
    return;
  }
  const base::TimeDelta cooldown =
      base::Seconds(std::clamp(prefs->GetInteger(prefs::kCooldown), 1, 3600));
  const base::TimeTicks now = base::TimeTicks::Now();
  if (now - last_auto_open_ < cooldown) {
    return;
  }
  while (!auto_opens_.empty() && now - auto_opens_.front() > base::Hours(1)) {
    auto_opens_.pop_front();
  }
  if (auto_opens_.size() >= kMaxAutoOpensPerHour) {
    return;
  }
  CloudWindow* const window = WindowFor(*context);
  if (!window) {
    return;
  }
  const std::optional<int> token =
      OpenInPane(window, entry, context->pane, /*manual=*/false);
  if (!token) {
    return;
  }
  last_auto_open_ = now;
  auto_opens_.push_back(now);
  Toast(window, {"info", "CA detected → opened",
                 Label(entry.token) + " · " + SourceLabel(entry), "Undo",
                 *token});
}

void CloudService::OpenTyped(CloudWindow* window,
                             int pane,
                             const std::string& address,
                             Chain chain) {
  if (!window) {
    return;
  }
  client_.Verify(
      address, chain,
      base::BindOnce(
          [](base::WeakPtr<CloudService> self, base::WeakPtr<CloudWindow> window,
             int pane, std::string address, DexScreenerClient::Result result) {
            if (!self || !window) {
              return;
            }
            if (result.status == DexScreenerClient::Status::kUnknown) {
              self->Toast(window.get(),
                          {"block", "Not a token",
                           "DEX Screener does not list " + Short(address) +
                               " on Solana, Base or BSC."});
              return;
            }
            content::WebContents* const contents =
                window->panes().PaneContents(pane);
            if (!contents) {
              return;
            }
            if (!result.token) {
              self->Toast(window.get(),
                          {"block", "Could not verify",
                           "DEX Screener did not answer; try again."});
              return;
            }
            const GURL url = TerminalUrl(
                self->profile_->GetPrefs()->GetString(prefs::kTerminal),
                *result.token);
            if (!url.is_valid()) {
              return;
            }
            content::NavigationController::LoadURLParams params(url);
            params.transition_type = ui::PAGE_TRANSITION_TYPED;
            contents->GetController().LoadURLWithParams(params);
            window->FocusActivePane();
          },
          weak_factory_.GetWeakPtr(), window->GetWeakPtr(), pane, address),
      /*retry_unknown=*/false);
}

void CloudService::ShowNotice(CloudWindow* window,
                              const std::string& title,
                              const std::string& text) {
  Toast(window, {"info", title, text});
}

void CloudService::ClearRadar() {
  store_.Clear();
  NotifyChanged();
}

void CloudService::RunToastAction(int token) {
  const auto it = std::ranges::find_if(
      undos_, [token](const std::unique_ptr<Undo>& u) { return u->token == token; });
  if (it == undos_.end()) {
    return;
  }
  std::unique_ptr<Undo> undo = std::move(*it);
  undos_.erase(it);
  CloudWindow* const window = undo->window.get();
  if (!window) {
    return;
  }
  if (undo->kind == Undo::Kind::kUnblock) {
    ScamList::Get().Allow(undo->url.host());
    if (tabs::TabInterface* tab = undo->navigated.Get()) {
      content::NavigationController::LoadURLParams params(undo->url);
      params.transition_type = ui::PAGE_TRANSITION_LINK;
      tab->GetContents()->GetController().LoadURLWithParams(params);
    }
    return;
  }
  if (undo->kind == Undo::Kind::kCopy) {
    ui::Clipboard* const clipboard = ui::Clipboard::GetForCurrentThread();
    // Only if the clipboard still holds what Cloud put there.
    if (clipboard->GetSequenceNumber(ui::ClipboardBuffer::kCopyPaste) !=
        clipboard_own_) {
      Toast(window, {"info", "Not undone",
                     "The clipboard changed since Cloud copied."});
      return;
    }
    if (undo->previous_text.empty()) {
      clipboard->Clear(ui::ClipboardBuffer::kCopyPaste);
    } else {
      ui::ScopedClipboardWriter writer(ui::ClipboardBuffer::kCopyPaste);
      writer.WriteText(undo->previous_text);
    }
    clipboard_own_ =
        clipboard->GetSequenceNumber(ui::ClipboardBuffer::kCopyPaste);
    clipboard_seen_ = clipboard_own_;
    Toast(window, {"info", "Undone", "The clipboard is as it was."});
    return;
  }
  // kOpen
  CloudPaneController& panes = window->panes();
  TabStripModel* const model = window->browser()->GetTabStripModel();
  if (tabs::TabInterface* nav = undo->navigated.Get()) {
    if (nav->GetContents()->GetController().CanGoBack()) {
      nav->GetContents()->GetController().GoBack();
    }
  }
  if (tabs::TabInterface* created = undo->created.Get()) {
    if (undo->displaced.Get()) {
      panes.TabToPane(undo->displaced, undo->pane);
    }
    const int index = model->GetIndexOfTab(created);
    if (index >= 0) {
      model->CloseWebContentsAt(index, TabCloseTypes::CLOSE_NONE);
    }
  }
  Toast(window, {"info", "Undone", "The page was closed."});
}

}  // namespace cloud
