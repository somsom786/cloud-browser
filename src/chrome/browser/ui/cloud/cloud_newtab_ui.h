// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_NEWTAB_UI_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_NEWTAB_UI_H_

#include "content/public/browser/web_ui_controller.h"
#include "content/public/browser/webui_config.h"

namespace cloud {
inline constexpr char kCloudNewTabHost[] = "cloud-newtab";
inline constexpr char kCloudNewTabURL[] = "chrome://cloud-newtab/";
}  // namespace cloud

class CloudNewTabUI;
class Profile;

class CloudNewTabUIConfig : public content::DefaultWebUIConfig<CloudNewTabUI> {
 public:
  CloudNewTabUIConfig();

  // content::WebUIConfig:
  bool IsWebUIEnabled(content::BrowserContext* browser_context) override;
};

// chrome://cloud-newtab: the Cloud new tab page, a logo, a hint and the
// favourite sites. Static HTML and CSS: it runs no script and shows no page
// data.
class CloudNewTabUI : public content::WebUIController {
 public:
  explicit CloudNewTabUI(content::WebUI* web_ui);
  CloudNewTabUI(const CloudNewTabUI&) = delete;
  CloudNewTabUI& operator=(const CloudNewTabUI&) = delete;
  ~CloudNewTabUI() override;

  // Serves chrome://cloud-newtab for `profile`. The Cloud chrome calls it too,
  // as it shows the favourites' icons before any new tab page is open.
  static void CreateDataSource(Profile* profile);

 private:
  WEB_UI_CONTROLLER_TYPE_DECL();
};

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_NEWTAB_UI_H_
