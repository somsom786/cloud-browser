// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_chrome_page_handler.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "base/functional/bind.h"
#include "base/logging.h"
#include "base/strings/strcat.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_split.h"
#include "base/strings/string_util.h"
#include "base/strings/stringprintf.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/autocomplete/autocomplete_classifier_factory.h"
#include "chrome/browser/history/history_service_factory.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/cloud/cloud_ca.h"
#include "chrome/browser/ui/cloud/cloud_coin_check.h"
#include "chrome/browser/ui/cloud/cloud_service.h"
#include "chrome/browser/ui/cloud/cloud_streamer.h"
#include "chrome/browser/ui/cloud/cloud_chrome_ui.h"
#include "chrome/browser/ui/cloud/cloud_geometry.h"
#include "chrome/browser/ui/cloud/cloud_newtab_ui.h"
#include "chrome/browser/ui/cloud/cloud_page_scanner.h"
#include "chrome/browser/ui/cloud/cloud_pane_controller.h"
#include "chrome/browser/ui/cloud/cloud_prefs.h"
#include "chrome/browser/ui/cloud/cloud_radar.h"
#include "chrome/browser/ui/cloud/cloud_terminals.h"
#include "chrome/browser/ui/navigator/browser_navigator.h"
#include "chrome/browser/ui/navigator/browser_navigator_params.h"
#include "chrome/browser/ui/tabs/tab_change_type.h"
#include "chrome/browser/ui/tabs/tab_enums.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/common/webui_url_constants.h"
#include "components/favicon/content/content_favicon_driver.h"
#include "net/base/url_util.h"
#include "content/public/browser/navigation_entry.h"
#include "content/public/browser/web_contents_observer.h"
#include "components/history/core/browser/history_service.h"
#include "components/keyed_service/core/service_access_type.h"
#include "components/omnibox/browser/autocomplete_classifier.h"
#include "components/omnibox/browser/autocomplete_match.h"
#include "components/prefs/pref_service.h"
#include "components/tabs/public/tab_interface.h"
#include "content/public/browser/web_contents.h"
#include "content/public/common/url_constants.h"
#include "third_party/metrics_proto/omnibox_event.pb.h"
#include "third_party/skia/include/core/SkBitmap.h"
#include "ui/base/base_window.h"
#include "ui/base/page_transition_types.h"
#include "ui/base/webui/web_ui_util.h"
#include "ui/base/window_open_disposition.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/gfx/image/image.h"
#include "ui/gfx/image/image_skia.h"
#include "ui/gfx/image/image_skia_rep.h"
#include "url/gurl.h"
#include "url/url_constants.h"

namespace {

struct FavSpec {
  const char* name;
  const char* url;
  const char* icon;
};

constexpr FavSpec kFavs[] = {
    {"X", "https://x.com/home", "x.png"},
    {"Telegram", "https://web.telegram.org/a/", "telegram.png"},
    {"DEX Screener", "https://dexscreener.com/solana", "dexscreener.png"},
    {"pump.fun", "https://pump.fun/board", "pumpfun.png"},
    {"GMGN", "https://gmgn.ai/?chain=sol", "gmgn.png"},
    {"Axiom", "https://axiom.trade/pulse", "axiom.png"},
    {"Jupiter", "https://jup.ag/", "jupiter.png"},
    {"Solscan", "https://solscan.io/", "solscan.png"},
};

// Longer input is dropped rather than classified.
constexpr size_t kMaxTypedLength = 8 * 1024;

// Most visited sites offered for inline completion, like the original app.
constexpr int kMaxHistory = 30;

// Bounds of the text settings.
constexpr size_t kMaxSettingText = 2000;
constexpr size_t kMaxTracked = 50;

// Rows the sidebar shows.
constexpr size_t kMaxRadar = 40;

// "$0.0012", "$48.2K", "$1.3M"; empty when the API gave nothing.
std::string FormatUsd(double v) {
  if (v < 0) {
    return std::string();
  }
  if (v >= 1e9) {
    return base::StringPrintf("$%.1fB", v / 1e9);
  }
  if (v >= 1e6) {
    return base::StringPrintf("$%.1fM", v / 1e6);
  }
  if (v >= 1e3) {
    return base::StringPrintf("$%.1fK", v / 1e3);
  }
  if (v >= 1) {
    return base::StringPrintf("$%.2f", v);
  }
  if (v == 0) {
    return "$0";
  }
  // Three significant digits of a small price: $0.0421, $0.0000456.
  const int decimals = std::clamp(
      static_cast<int>(std::ceil(-std::log10(v))) + 2, 2, 12);
  return base::StringPrintf("$%.*f", decimals, v);
}

const char* ChainLabel(cloud::Net net) {
  switch (net) {
    case cloud::Net::kSolana:
      return "SOL";
    case cloud::Net::kBase:
      return "BASE";
    case cloud::Net::kBsc:
      return "BSC";
  }
  return "";
}

cloud::mojom::CaEntryPtr RadarRow(const cloud::CloudService& service,
                                  const cloud::RadarEntry& e) {
  std::string check;
  std::string level;
  if (const cloud::CoinCheck* found = service.CheckOf(e.token)) {
    level = found->danger ? "bad" : found->warnings.empty() ? "ok" : "warn";
    check = found->warnings.empty() ? "No warnings"
                                    : base::JoinString(found->warnings, " · ");
  }
  return cloud::mojom::CaEntry::New(
      e.token.address, ChainLabel(e.token.net), cloud::SourceLabel(e),
      e.last_seen_ms, e.post_ms, e.token.symbol, e.token.name,
      FormatUsd(e.token.price_usd), FormatUsd(e.token.liquidity_usd),
      e.tracked, service.IsPreloaded(e.token), check, level);
}

std::string ThemeColorOf(content::WebContents* contents) {
  const std::optional<SkColor> color = contents->GetThemeColor();
  if (!color || SkColorGetA(*color) < 0x80) {
    return std::string();
  }
  return base::StringPrintf("#%02X%02X%02X", SkColorGetR(*color),
                            SkColorGetG(*color), SkColorGetB(*color));
}

}  // namespace

// Pushes a new state when the page in a pane changes what its header shows.
// The active tab alone is watched by the handler itself.
class CloudChromePageHandler::PaneWatcher : public content::WebContentsObserver {
 public:
  PaneWatcher(content::WebContents* contents, CloudChromePageHandler* handler)
      : content::WebContentsObserver(contents), handler_(handler) {}

  // content::WebContentsObserver:
  void DidChangeThemeColor() override { handler_->ScheduleUpdate(); }
  void PrimaryPageChanged(content::Page& page) override {
    handler_->ScheduleUpdate();
  }
  void DidStartLoading() override { handler_->ScheduleUpdate(); }
  void DidStopLoading() override { handler_->ScheduleUpdate(); }
  void TitleWasSet(content::NavigationEntry* entry) override {
    handler_->ScheduleUpdate();
  }

 private:
  raw_ptr<CloudChromePageHandler> handler_;
};

CloudChromePageHandler::CloudChromePageHandler(
    CloudChromeUI* webui,
    BrowserWindowInterface* browser,
    mojo::PendingRemote<cloud::mojom::Page> page,
    mojo::PendingReceiver<cloud::mojom::PageHandler> receiver)
    : webui_(webui),
      browser_(browser),
      window_(cloud::CloudWindow::From(browser)),
      page_(std::move(page)),
      receiver_(this, std::move(receiver)) {
  if (window_) {
    window_observation_.Observe(window_.get());
  }
  if (!browser->GetProfile()->IsOffTheRecord()) {
    service_ = cloud::CloudService::Get(browser->GetProfile());
    if (service_) {
      service_observation_.Observe(service_.get());
    }
  }
  if (TabStripModel* model = tab_strip_model()) {
    model->AddObserver(this);
    ObserveActiveTab();
  }
}

CloudChromePageHandler::~CloudChromePageHandler() = default;

TabStripModel* CloudChromePageHandler::tab_strip_model() {
  return browser_ ? browser_->GetTabStripModel() : nullptr;
}

int CloudChromePageHandler::IndexOfTab(int32_t id) {
  TabStripModel* const model = tab_strip_model();
  tabs::TabInterface* const tab = tabs::TabHandle(id).Get();
  if (!model || !tab) {
    return -1;
  }
  const int index = model->GetIndexOfTab(tab);
  return index >= 0 && index < model->count() ? index : -1;
}

void CloudChromePageHandler::ObserveActiveTab() {
  TabStripModel* const model = tab_strip_model();
  Observe(model ? model->GetActiveWebContents() : nullptr);
}

void CloudChromePageHandler::WatchPanes() {
  const int pane_count = window_ ? window_->layout() : 1;
  std::vector<std::unique_ptr<PaneWatcher>> next;
  for (int i = 0; i < pane_count; ++i) {
    content::WebContents* const shown =
        window_ ? window_->panes().PaneContents(i) : nullptr;
    if (!shown) {
      continue;
    }
    auto existing = std::ranges::find(pane_watchers_, shown,
                                      [](const auto& watcher) {
                                        return watcher ? watcher->web_contents()
                                                       : nullptr;
                                      });
    if (existing != pane_watchers_.end()) {
      next.push_back(std::move(*existing));
    } else {
      next.push_back(std::make_unique<PaneWatcher>(shown, this));
    }
  }
  pane_watchers_ = std::move(next);
}

bool CloudChromePageHandler::Activate(int32_t pane) {
  if (!window_ || pane < 0 || pane >= window_->layout()) {
    return false;
  }
  if (pane != window_->active()) {
    window_->panes().ActivatePane(pane);
  }
  return pane == window_->active();
}

void CloudChromePageHandler::ScheduleUpdate() {
  if (!ready_ || update_pending_) {
    return;
  }
  update_pending_ = true;
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(&CloudChromePageHandler::PushState,
                                weak_factory_.GetWeakPtr()));
}

void CloudChromePageHandler::PushState() {
  update_pending_ = false;
  cloud::mojom::StatePtr state = BuildState();
  if (!state || (last_state_ && last_state_.Equals(state))) {
    return;
  }
  last_state_ = state.Clone();
  page_->SetState(std::move(state));
  if (pending_edit_) {
    page_->Edit(*std::exchange(pending_edit_, std::nullopt));
  }
}

cloud::mojom::StatePtr CloudChromePageHandler::BuildState() {
  TabStripModel* const model = tab_strip_model();
  if (!model) {
    return nullptr;
  }

  auto state = cloud::mojom::State::New();
  state->top = cloud::kTopBarHeight;
  state->head = cloud::kPaneHeaderHeight;
  state->sidebar_width = cloud::kSidebarWidth;
  state->padding = cloud::kPadding;
  state->gap = cloud::kGap;
  state->native_tail = window_ ? window_->native_tail_width() : 0;
  state->layout = window_ ? window_->layout() : 1;
  state->active = window_ ? window_->active() : 0;
  state->maximized =
      browser_->GetWindow() && browser_->GetWindow()->IsMaximized();
  PrefService* const prefs = browser_->GetProfile()->GetPrefs();
  state->settings = cloud::mojom::Settings::New(
      /*sidebar=*/window_ ? window_->sidebar() : true,
      prefs->GetBoolean(cloud::prefs::kAutoCopy),
      prefs->GetBoolean(cloud::prefs::kPrewarm),
      prefs->GetBoolean(cloud::prefs::kAutoOpen),
      prefs->GetString(cloud::prefs::kTerminal),
      prefs->GetBoolean(cloud::prefs::kScanGeneric),
      prefs->GetString(cloud::prefs::kAutoSources),
      prefs->GetInteger(cloud::prefs::kCooldown), TrackedText(),
      prefs->GetString(cloud::prefs::kTrackerList),
      prefs->GetBoolean(cloud::prefs::kFirewall),
      prefs->GetBoolean(cloud::prefs::kStreamer),
      prefs->GetBoolean(cloud::prefs::kReadImages),
      prefs->GetBoolean(cloud::prefs::kCoinChecks));
  if (service_) {
    state->blocked = service_->blocked();
    state->streaming = service_->streamer().active();
    for (const cloud::RadarEntry* entry : service_->store().Newest(kMaxRadar)) {
      state->cas.push_back(RadarRow(*service_, *entry));
    }
  }

  base::flat_map<int32_t, CachedIcon> icons;
  for (int i = 0; i < model->count(); ++i) {
    tabs::TabInterface* const tab = model->GetTabAtIndex(i);
    content::WebContents* const contents = tab->GetContents();
    state->tabs.push_back(cloud::mojom::Tab::New(
        tab->GetHandle().raw_value(), contents->GetVisibleURL(),
        base::UTF16ToUTF8(contents->GetTitle()), IconOf(tab, icons),
        contents->IsLoading()));
  }
  icon_cache_ = std::move(icons);

  // One entry per visible pane; an empty pane has no tab.
  const int pane_count = window_ ? window_->layout() : 1;
  for (int i = 0; i < pane_count; ++i) {
    tabs::TabInterface* const tab =
        window_ ? window_->panes().PaneTab(i).Get() : model->GetActiveTab();
    content::WebContents* const shown =
        window_ ? window_->panes().PaneContents(i)
                : (tab ? tab->GetContents() : nullptr);
    if (!tab || !shown) {
      state->panes.push_back(cloud::mojom::Pane::New());
      continue;
    }
    const auto icon = icon_cache_.find(tab->GetHandle().raw_value());
    state->panes.push_back(cloud::mojom::Pane::New(
        tab->GetHandle().raw_value(), shown->GetVisibleURL(),
        base::UTF16ToUTF8(shown->GetTitle()),
        icon != icon_cache_.end() ? icon->second.data_url : std::string(),
        ThemeColorOf(shown), shown->IsLoading()));
  }
  WatchPanes();

  for (const cloud::TerminalSpec& term : cloud::Terminals()) {
    state->terminals.push_back(
        cloud::mojom::Terminal::New(term.key, term.label));
  }
  for (const auto& fav : kFavs) {
    state->favs.push_back(cloud::mojom::Fav::New(
        fav.name, GURL(fav.url),
        base::StrCat({cloud::kCloudNewTabURL, "icons/", fav.icon})));
  }
  state->hist = hist_;
  return state;
}

std::string CloudChromePageHandler::IconOf(
    tabs::TabInterface* tab,
    base::flat_map<int32_t, CachedIcon>& next_cache) {
  auto* const driver =
      favicon::ContentFaviconDriver::FromWebContents(tab->GetContents());
  if (!driver || !driver->FaviconIsValid()) {
    return std::string();
  }
  const gfx::Image image = driver->GetFavicon();
  if (image.IsEmpty()) {
    return std::string();
  }
  // 2x keeps the 16px icon sharp on high-density screens.
  const SkBitmap& bitmap =
      image.AsImageSkia().GetRepresentation(2.0f).GetBitmap();
  if (bitmap.drawsNothing()) {
    return std::string();
  }
  const int32_t id = tab->GetHandle().raw_value();
  CachedIcon& entry = next_cache[id];
  const auto cached = icon_cache_.find(id);
  if (cached != icon_cache_.end() &&
      cached->second.generation_id == bitmap.getGenerationID()) {
    entry = cached->second;
  } else {
    entry.generation_id = bitmap.getGenerationID();
    entry.data_url = webui::GetBitmapDataUrl(bitmap);
  }
  return entry.data_url;
}

void CloudChromePageHandler::Ready() {
  ready_ = true;
  last_state_.reset();
  ScheduleUpdate();
  RefreshHistory();
}

void CloudChromePageHandler::Window(cloud::mojom::WindowAction action) {
  ui::BaseWindow* const window = browser_ ? browser_->GetWindow() : nullptr;
  if (!window) {
    return;
  }
  switch (action) {
    case cloud::mojom::WindowAction::kClose:
      window->Close();
      break;
    case cloud::mojom::WindowAction::kMinimize:
      window->Minimize();
      break;
    case cloud::mojom::WindowAction::kMaximize:
      if (window->IsMaximized()) {
        window->Restore();
      } else {
        window->Maximize();
      }
      break;
  }
}

void CloudChromePageHandler::Nav(cloud::mojom::NavAction action) {
  if (!browser_) {
    return;
  }
  switch (action) {
    case cloud::mojom::NavAction::kBack:
      if (chrome::CanGoBack(browser_)) {
        chrome::GoBack(browser_, WindowOpenDisposition::CURRENT_TAB);
      }
      break;
    case cloud::mojom::NavAction::kForward:
      if (chrome::CanGoForward(browser_)) {
        chrome::GoForward(browser_, WindowOpenDisposition::CURRENT_TAB);
      }
      break;
    case cloud::mojom::NavAction::kReload:
      chrome::Reload(browser_, WindowOpenDisposition::CURRENT_TAB);
      break;
  }
}

void CloudChromePageHandler::NewTab() {
  if (browser_) {
    chrome::NewTab(browser_, NewTabTypes::kNewTabButton);
  }
}

void CloudChromePageHandler::CloseTab(int32_t id) {
  const int index = IndexOfTab(id);
  if (index >= 0) {
    tab_strip_model()->CloseWebContentsAt(
        index, TabCloseTypes::CLOSE_USER_GESTURE |
                   TabCloseTypes::CLOSE_CREATE_HISTORICAL_TAB);
  }
}

void CloudChromePageHandler::ShowTab(int32_t id) {
  if (window_ && IndexOfTab(id) >= 0) {
    window_->panes().ShowTab(tabs::TabHandle(id));
  }
}

void CloudChromePageHandler::MoveTab(int32_t id, int32_t to) {
  const int index = IndexOfTab(id);
  TabStripModel* const model = tab_strip_model();
  if (index >= 0 && to >= 0 && to < model->count()) {
    model->MoveWebContentsAt(index, to, /*select_after_move=*/false);
  }
}

void CloudChromePageHandler::Open(const GURL& url) {
  if (!browser_ || !url.SchemeIsHTTPOrHTTPS()) {
    return;
  }
  // Like the original app: reuse a tab already on that host.
  TabStripModel* const model = tab_strip_model();
  for (int i = model->count() - 1; i >= 0; --i) {
    if (model->GetWebContentsAt(i)->GetVisibleURL().host() == url.host()) {
      model->ActivateTabAt(i);
      return;
    }
  }
  browser_->OpenGURL(url, WindowOpenDisposition::NEW_FOREGROUND_TAB);
}

void CloudChromePageHandler::OpenExtensions() {
  if (!browser_) {
    return;
  }
  // Switch to chrome://extensions if a tab already shows it.
  TabStripModel* const model = tab_strip_model();
  const GURL url(chrome::kChromeUIExtensionsURL);
  for (int i = 0; i < model->count(); ++i) {
    const GURL& visible = model->GetWebContentsAt(i)->GetVisibleURL();
    if (visible.SchemeIs(content::kChromeUIScheme) &&
        visible.host() == chrome::kChromeUIExtensionsHost) {
      model->ActivateTabAt(i);
      return;
    }
  }
  browser_->OpenGURL(url, WindowOpenDisposition::NEW_FOREGROUND_TAB);
}

void CloudChromePageHandler::FocusPane(int32_t pane) {
  if (Activate(pane)) {
    window_->FocusActivePane();
  }
}

void CloudChromePageHandler::SetLayout(int32_t n) {
  if (window_ && n >= 1 && n <= cloud::kMaxPanes) {
    window_->SetLayout(n);
  }
}

void CloudChromePageHandler::ToggleSidebar() {
  if (window_) {
    window_->ToggleSidebar();
  }
}

void CloudChromePageHandler::TabToPane(int32_t id, int32_t pane) {
  if (window_ && IndexOfTab(id) >= 0) {
    window_->panes().TabToPane(tabs::TabHandle(id), pane);
    window_->FocusActivePane();
  }
}

void CloudChromePageHandler::DropTab(int32_t id,
                                     int32_t pane,
                                     cloud::mojom::DropZone zone) {
  if (window_ && IndexOfTab(id) >= 0) {
    window_->panes().DropTab(tabs::TabHandle(id), pane, zone);
    window_->FocusActivePane();
  }
}

void CloudChromePageHandler::SetDropHint(int32_t x,
                                         int32_t y,
                                         int32_t width,
                                         int32_t height) {
  if (!window_) {
    return;
  }
  // Only ever a rectangle inside a sane window; anything else clears it.
  constexpr int kLimit = 16384;
  const bool valid = width > 0 && height > 0 && x >= 0 && y >= 0 &&
                     x < kLimit && y < kLimit && width < kLimit &&
                     height < kLimit;
  window_->SetDropHint(valid ? gfx::Rect(x, y, width, height) : gfx::Rect());
}

void CloudChromePageHandler::Pane(int32_t pane,
                                  cloud::mojom::PaneAction action) {
  if (!window_ || pane < 0 || pane >= window_->layout()) {
    return;
  }
  switch (action) {
    case cloud::mojom::PaneAction::kExpand:
      window_->panes().ExpandPane(pane);
      window_->FocusActivePane();
      break;
    case cloud::mojom::PaneAction::kClose:
      window_->panes().ClosePane(pane);
      break;
    case cloud::mojom::PaneAction::kBack:
      if (Activate(pane)) {
        Nav(cloud::mojom::NavAction::kBack);
      }
      break;
    case cloud::mojom::PaneAction::kForward:
      if (Activate(pane)) {
        Nav(cloud::mojom::NavAction::kForward);
      }
      break;
    case cloud::mojom::PaneAction::kReload:
      if (Activate(pane)) {
        Nav(cloud::mojom::NavAction::kReload);
      }
      break;
  }
}
void CloudChromePageHandler::StartEdit(int32_t pane) {
  RefreshHistory();
}

void CloudChromePageHandler::RefreshHistory() {
  // Implicit access: no history in incognito windows.
  history::HistoryService* const history = HistoryServiceFactory::GetForProfile(
      browser_->GetProfile(), ServiceAccessType::IMPLICIT_ACCESS);
  if (!history) {
    return;
  }
  history_tracker_.TryCancelAll();
  history->QueryMostVisitedURLs(
      kMaxHistory,
      base::BindOnce(&CloudChromePageHandler::OnHistory,
                     weak_factory_.GetWeakPtr()),
      &history_tracker_);
}

void CloudChromePageHandler::OnHistory(history::MostVisitedURLList urls) {
  hist_.clear();
  for (const history::MostVisitedURL& visited : urls) {
    if (visited.url.SchemeIsHTTPOrHTTPS()) {
      hist_.push_back(visited.url.spec());
    }
  }
  ScheduleUpdate();
}

void CloudChromePageHandler::Go(int32_t pane, const std::string& text) {
  if (text.size() > kMaxTypedLength || !Activate(pane)) {
    return;
  }
  const std::u16string typed = AutocompleteMatch::SanitizeString(std::u16string(
      base::TrimWhitespace(base::UTF8ToUTF16(text), base::TRIM_ALL)));
  if (typed.empty()) {
    return;
  }
  GURL url;
  ui::PageTransition transition = ui::PAGE_TRANSITION_TYPED;
  if (const std::optional<cloud::Chain> chain =
          cloud::ClassifyCa(base::UTF16ToUTF8(typed));
      chain && service_) {
    // A contract address: verified with DexScreener, then opened on the
    // chosen terminal in this pane.
    service_->OpenTyped(window_, pane, base::UTF16ToUTF8(typed), *chain);
    return;
  } else {
    AutocompleteMatch match;
    AutocompleteClassifierFactory::GetForProfile(browser_->GetProfile())
        ->Classify(typed, /*in_keyword_mode=*/false,
                   /*allow_exact_keyword_match=*/true,
                   metrics::OmniboxEventProto::OTHER, &match, nullptr);
    url = match.destination_url;
    transition = match.transition;
  }
  // javascript: URLs typed into the omnibox run in the page; the Cloud field
  // does not offer that.
  if (!url.is_valid() || url.SchemeIs(url::kJavaScriptScheme)) {
    return;
  }
  NavigateParams params(browser_, url,
                        ui::PageTransitionFromInt(
                            transition | ui::PAGE_TRANSITION_FROM_ADDRESS_BAR));
  params.disposition = WindowOpenDisposition::CURRENT_TAB;
  Navigate(&params);
  window_->FocusActivePane();
}
void CloudChromePageHandler::OpenCa(const std::string& ca) {
  if (service_ && window_ && ca.size() <= 128) {
    service_->OpenToken(window_, ca);
  }
}

void CloudChromePageHandler::CopyCa(const std::string& ca) {
  if (service_ && window_ && ca.size() <= 128) {
    service_->CopyToken(window_, ca);
  }
}

void CloudChromePageHandler::SetSetting(const std::string& key, bool on) {
  const char* name = nullptr;
  if (key == "autoCopy") {
    name = cloud::prefs::kAutoCopy;
  } else if (key == "prewarm") {
    name = cloud::prefs::kPrewarm;
  } else if (key == "autoOpen") {
    name = cloud::prefs::kAutoOpen;
  } else if (key == "scanGeneric") {
    name = cloud::prefs::kScanGeneric;
  } else if (key == "firewall") {
    name = cloud::prefs::kFirewall;
  } else if (key == "streamer") {
    name = cloud::prefs::kStreamer;
  } else if (key == "readImages") {
    name = cloud::prefs::kReadImages;
  } else if (key == "coinChecks") {
    name = cloud::prefs::kCoinChecks;
  }
  if (!name) {
    return;
  }
  browser_->GetProfile()->GetPrefs()->SetBoolean(name, on);
  if (service_) {
    service_->OnSettingChanged();
  }
  ScheduleUpdate();
}

void CloudChromePageHandler::SetTerminal(const std::string& key) {
  if (cloud::prefs::IsTerminalKey(key)) {
    browser_->GetProfile()->GetPrefs()->SetString(cloud::prefs::kTerminal, key);
    ScheduleUpdate();
  }
}

void CloudChromePageHandler::SetText(const std::string& key,
                                     const std::string& value) {
  if (value.size() > kMaxSettingText) {
    return;
  }
  PrefService* const prefs = browser_->GetProfile()->GetPrefs();
  if (key == "autoSources") {
    // Hosts and accounts only.
    std::string clean;
    for (char c : value) {
      if (base::IsAsciiAlphaNumeric(c) || c == '@' || c == '.' || c == '_' ||
          c == '-' || c == ' ' || c == ',') {
        clean.push_back(c);
      }
    }
    prefs->SetString(cloud::prefs::kAutoSources, clean);
  } else if (key == "tracked") {
    base::ListValue list;
    std::vector<std::string> seen;
    for (const std::string& word : base::SplitString(
             value, " ,;\n\t@", base::TRIM_WHITESPACE,
             base::SPLIT_WANT_NONEMPTY)) {
      const std::string lower = base::ToLowerASCII(word);
      if (cloud::IsXHandle(word) && std::ranges::find(seen, lower) ==
                                        seen.end() &&
          seen.size() < kMaxTracked) {
        seen.push_back(lower);
        list.Append(word);
      }
    }
    prefs->SetList(cloud::prefs::kTrackedAccounts, std::move(list));
    if (service_) {
      service_->OnTrackedChanged();
    }
  } else if (key == "trackerList") {
    // An x.com list, by its link or its number; stored as the canonical link.
    std::string id;
    const std::string trimmed(base::TrimWhitespaceASCII(value, base::TRIM_ALL));
    const GURL url(trimmed);
    std::string candidate = trimmed;
    if (url.is_valid() && url.SchemeIs("https") &&
        (url.host() == "x.com" || url.host() == "twitter.com" ||
         url.host() == "www.x.com")) {
      const std::string path(url.path());
      candidate = path.starts_with("/i/lists/") ? path.substr(9) : "";
    }
    if (!candidate.empty() && candidate.size() <= 25 &&
        std::ranges::all_of(candidate, base::IsAsciiDigit<char>)) {
      id = candidate;
    }
    if (trimmed.empty() || !id.empty()) {
      prefs->SetString(cloud::prefs::kTrackerList,
                       id.empty() ? std::string() : "https://x.com/i/lists/" + id);
    }
  } else if (key == "cooldown") {
    int seconds = 0;
    if (base::StringToInt(value, &seconds)) {
      prefs->SetInteger(cloud::prefs::kCooldown, std::clamp(seconds, 1, 3600));
    }
  } else {
    return;
  }
  ScheduleUpdate();
}

void CloudChromePageHandler::ToastAction(int32_t token) {
  if (service_) {
    service_->RunToastAction(token);
  }
}

void CloudChromePageHandler::PreloadCa(const std::string& ca) {
  if (service_) {
    service_->PreloadToken(ca);
  }
}

void CloudChromePageHandler::ClearRadar() {
  if (service_) {
    service_->ClearRadar();
  }
}

void CloudChromePageHandler::OpenInNextPane(const GURL& url) {
  if (!window_ || !browser_ || !url.SchemeIs("https")) {
    return;
  }
  const int from = window_->active();
  if (window_->layout() < 2) {
    window_->SetLayout(2);
  }
  NavigateParams params(browser_, url, ui::PAGE_TRANSITION_LINK);
  params.disposition = WindowOpenDisposition::NEW_BACKGROUND_TAB;
  Navigate(&params);
  tabs::TabInterface* const tab =
      params.navigated_or_inserted_contents
          ? tabs::TabInterface::GetFromContents(
                params.navigated_or_inserted_contents)
          : nullptr;
  if (tab) {
    window_->panes().TabToPane(tab->GetHandle(),
                               (from + 1) % window_->layout());
    window_->FocusActivePane();
  }
}

void CloudChromePageHandler::OpenTracker() {
  PrefService* const prefs = browser_->GetProfile()->GetPrefs();
  const std::string list = prefs->GetString(cloud::prefs::kTrackerList);
  if (!list.empty()) {
    OpenInNextPane(GURL(list));
    return;
  }
  std::string query;
  for (const base::Value& v :
       prefs->GetList(cloud::prefs::kTrackedAccounts)) {
    if (v.is_string() && cloud::IsXHandle(v.GetString())) {
      query += (query.empty() ? "from:" : " OR from:") + v.GetString();
    }
  }
  if (query.empty()) {
    if (service_) {
      service_->ShowNotice(window_, "Tracker",
                           "Add the accounts to track in the settings first.");
    }
    return;
  }
  OpenInNextPane(GURL("https://x.com/search?f=live&q=" +
                      base::EscapeQueryParamValue(query, /*use_plus=*/false)));
}

std::string CloudChromePageHandler::TrackedText() const {
  std::string out;
  for (const base::Value& v : browser_->GetProfile()->GetPrefs()->GetList(
           cloud::prefs::kTrackedAccounts)) {
    if (v.is_string()) {
      out += (out.empty() ? "" : " ") + v.GetString();
    }
  }
  return out;
}

void CloudChromePageHandler::OnRadarChanged() {
  ScheduleUpdate();
}

void CloudChromePageHandler::OnToast(cloud::CloudWindow* window,
                                     const cloud::ToastInfo& toast) {
  if (!ready_ || (window && window != window_)) {
    return;
  }
  page_->ShowToast(cloud::mojom::Toast::New(toast.kind, toast.title,
                                            toast.text, toast.action,
                                            toast.token));
}

void CloudChromePageHandler::OnTabStripModelChanged(
    TabStripModel* tab_strip_model,
    const TabStripModelChange& change,
    const TabStripSelectionChange& selection) {
  if (selection.active_tab_changed()) {
    ObserveActiveTab();
  }
  ScheduleUpdate();
}

void CloudChromePageHandler::OnTabChangedAt(tabs::TabInterface* tab,
                                            TabChangeType change_type) {
  ScheduleUpdate();
}

void CloudChromePageHandler::DidChangeThemeColor() {
  ScheduleUpdate();
}

void CloudChromePageHandler::PrimaryPageChanged(content::Page& page) {
  ScheduleUpdate();
}

void CloudChromePageHandler::OnCloudWindowChanged() {
  ScheduleUpdate();
}

void CloudChromePageHandler::OnEditRequested(int pane) {
  if (ready_ && last_state_) {
    page_->Edit(pane);
  } else {
    // At startup the request comes before the page has its first state.
    pending_edit_ = pane;
  }
}
