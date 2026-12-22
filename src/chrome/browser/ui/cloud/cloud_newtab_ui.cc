// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_newtab_ui.h"

#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/cloud/cloud_features.h"
#include "chrome/browser/ui/cloud/cloud_hooks.h"
#include "chrome/grit/cloud_newtab_resources.h"
#include "chrome/grit/cloud_newtab_resources_map.h"
#include "content/public/browser/web_ui.h"
#include "content/public/browser/web_ui_data_source.h"
#include "content/public/common/url_constants.h"
#include "services/network/public/mojom/content_security_policy.mojom.h"
#include "ui/webui/webui_util.h"

namespace cloud {

const char* NewTabPageURL() {
  return IsCloudUIEnabled() ? kCloudNewTabURL : nullptr;
}

}  // namespace cloud

CloudNewTabUIConfig::CloudNewTabUIConfig()
    : DefaultWebUIConfig(content::kChromeUIScheme, cloud::kCloudNewTabHost) {}

bool CloudNewTabUIConfig::IsWebUIEnabled(
    content::BrowserContext* browser_context) {
  return cloud::IsCloudUIEnabled();
}

CloudNewTabUI::CloudNewTabUI(content::WebUI* web_ui)
    : content::WebUIController(web_ui) {
  CreateDataSource(Profile::FromWebUI(web_ui));
}

CloudNewTabUI::~CloudNewTabUI() = default;

// static
void CloudNewTabUI::CreateDataSource(Profile* profile) {
  content::WebUIDataSource* const source =
      content::WebUIDataSource::CreateAndAdd(profile, cloud::kCloudNewTabHost);
  webui::SetupWebUIDataSource(source, kCloudNewtabResources,
                              IDR_CLOUD_NEWTAB_CLOUD_NEWTAB_HTML);
  source->OverrideContentSecurityPolicy(
      network::mojom::CSPDirectiveName::ScriptSrc, "script-src 'none';");
}

WEB_UI_CONTROLLER_TYPE_IMPL(CloudNewTabUI)
