// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_chrome_ui.h"

#include <utility>

#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/cloud/cloud_chrome_page_handler.h"
#include "chrome/browser/ui/cloud/cloud_features.h"
#include "chrome/browser/ui/cloud/cloud_newtab_ui.h"
#include "chrome/browser/ui/webui/favicon_source.h"
#include "chrome/browser/ui/webui/webui_embedding_context.h"
#include "chrome/grit/cloud_chrome_resources.h"
#include "chrome/grit/cloud_chrome_resources_map.h"
#include "components/favicon_base/favicon_url_parser.h"
#include "content/public/browser/url_data_source.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_ui.h"
#include "content/public/browser/web_ui_data_source.h"
#include "content/public/common/url_constants.h"
#include "services/network/public/mojom/content_security_policy.mojom.h"
#include "ui/webui/webui_util.h"

CloudChromeUIConfig::CloudChromeUIConfig()
    : DefaultTopChromeWebUIConfig(content::kChromeUIScheme,
                                  cloud::kCloudChromeHost) {}

bool CloudChromeUIConfig::IsWebUIEnabled(
    content::BrowserContext* browser_context) {
  return cloud::IsCloudUIEnabled();
}

CloudChromeUI::CloudChromeUI(content::WebUI* web_ui)
    : TopChromeWebUIController(web_ui) {
  Profile* const profile = Profile::FromWebUI(web_ui);
  content::WebUIDataSource* source =
      content::WebUIDataSource::CreateAndAdd(profile, cloud::kCloudChromeHost);
  webui::SetupWebUIDataSource(source, kCloudChromeResources,
                              IDR_CLOUD_CHROME_CLOUD_CHROME_HTML);
  // The UI builds its static markup from template strings. Page-controlled
  // strings (titles, URLs) only ever go through textContent.
  source->DisableTrustedTypesCSP();
  source->OverrideContentSecurityPolicy(
      network::mojom::CSPDirectiveName::ImgSrc,
      "img-src chrome://favicon2 chrome://cloud-newtab 'self' data:;");

  content::URLDataSource::Add(
      profile, std::make_unique<FaviconSource>(
                   profile, chrome::FaviconUrlFormat::kFavicon2));
  CloudNewTabUI::CreateDataSource(profile);
}

CloudChromeUI::~CloudChromeUI() = default;

void CloudChromeUI::BindInterface(
    mojo::PendingReceiver<cloud::mojom::PageHandlerFactory> receiver) {
  page_factory_receiver_.reset();
  page_factory_receiver_.Bind(std::move(receiver));
}

void CloudChromeUI::OnHostResized() {
  if (page_handler_) {
    page_handler_->ScheduleUpdate();
  }
}

void CloudChromeUI::CreatePageHandler(
    mojo::PendingRemote<cloud::mojom::Page> page,
    mojo::PendingReceiver<cloud::mojom::PageHandler> handler) {
  content::WebContents* const contents = web_ui()->GetWebContents();
  page_handler_ = std::make_unique<CloudChromePageHandler>(
      this, webui::GetBrowserWindowInterface(contents), std::move(page),
      std::move(handler));
}

WEB_UI_CONTROLLER_TYPE_IMPL(CloudChromeUI)
