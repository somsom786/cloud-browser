// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_CHROME_UI_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_CHROME_UI_H_

#include <memory>
#include <string_view>

#include "chrome/browser/ui/cloud/cloud_chrome.mojom.h"
#include "chrome/browser/ui/webui/top_chrome/top_chrome_web_ui_controller.h"
#include "chrome/browser/ui/webui/top_chrome/top_chrome_webui_config.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "mojo/public/cpp/bindings/pending_remote.h"
#include "mojo/public/cpp/bindings/receiver.h"

class CloudChromePageHandler;
class CloudChromeUI;

namespace cloud {
inline constexpr char kCloudChromeHost[] = "cloud-chrome.top-chrome";
inline constexpr char kCloudChromeURL[] = "chrome://cloud-chrome.top-chrome/";
}  // namespace cloud

class CloudChromeUIConfig : public DefaultTopChromeWebUIConfig<CloudChromeUI> {
 public:
  CloudChromeUIConfig();

  // DefaultTopChromeWebUIConfig:
  bool IsWebUIEnabled(content::BrowserContext* browser_context) override;
};

// chrome://cloud-chrome.top-chrome: the Cloud top bar, tab strip, sidebar and
// pane headers, drawn in one full-window WebUI behind the page views.
class CloudChromeUI : public TopChromeWebUIController,
                      public cloud::mojom::PageHandlerFactory {
 public:
  explicit CloudChromeUI(content::WebUI* web_ui);
  CloudChromeUI(const CloudChromeUI&) = delete;
  CloudChromeUI& operator=(const CloudChromeUI&) = delete;
  ~CloudChromeUI() override;

  static constexpr std::string_view GetWebUIName() { return "CloudChrome"; }

  void BindInterface(
      mojo::PendingReceiver<cloud::mojom::PageHandlerFactory> receiver);

  // Called by the hosting view whenever its size changes.
  void OnHostResized();

 private:
  // cloud::mojom::PageHandlerFactory:
  void CreatePageHandler(
      mojo::PendingRemote<cloud::mojom::Page> page,
      mojo::PendingReceiver<cloud::mojom::PageHandler> handler) override;

  std::unique_ptr<CloudChromePageHandler> page_handler_;
  mojo::Receiver<cloud::mojom::PageHandlerFactory> page_factory_receiver_{this};

  WEB_UI_CONTROLLER_TYPE_DECL();
};

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_CHROME_UI_H_
