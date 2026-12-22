// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_net.h"

#include <utility>

#include "base/command_line.h"
#include "base/functional/bind.h"
#include "net/http/http_response_headers.h"
#include "services/network/public/cpp/resource_request.h"
#include "services/network/public/cpp/shared_url_loader_factory.h"
#include "services/network/public/cpp/simple_url_loader.h"
#include "services/network/public/mojom/fetch_api.mojom.h"
#include "services/network/public/mojom/url_response_head.mojom.h"
#include "url/gurl.h"

namespace cloud {

void Fetch(scoped_refptr<network::SharedURLLoaderFactory> factory,
           const GURL& url,
           const net::NetworkTrafficAnnotationTag& annotation,
           size_t max_body,
           FetchCallback callback) {
  auto request = std::make_unique<network::ResourceRequest>();
  request->url = url;
  request->credentials_mode = network::mojom::CredentialsMode::kOmit;
  request->referrer_policy = net::ReferrerPolicy::NO_REFERRER;
  auto loader =
      network::SimpleURLLoader::Create(std::move(request), annotation);
  loader->SetTimeoutDuration(base::Seconds(30));
  network::SimpleURLLoader* const raw = loader.get();
  raw->DownloadToString(
      factory.get(),
      base::BindOnce(
          [](std::unique_ptr<network::SimpleURLLoader> loader,
             FetchCallback callback, std::optional<std::string> body) {
            int status = 0;
            if (loader->ResponseInfo() && loader->ResponseInfo()->headers) {
              status = loader->ResponseInfo()->headers->response_code();
            }
            std::move(callback).Run(status, std::move(body));
          },
          std::move(loader), std::move(callback)),
      max_body);
}

void FetchToFile(scoped_refptr<network::SharedURLLoaderFactory> factory,
                 const GURL& url,
                 const net::NetworkTrafficAnnotationTag& annotation,
                 int64_t max_body,
                 FetchToFileCallback callback) {
  auto request = std::make_unique<network::ResourceRequest>();
  request->url = url;
  request->credentials_mode = network::mojom::CredentialsMode::kOmit;
  request->referrer_policy = net::ReferrerPolicy::NO_REFERRER;
  auto loader =
      network::SimpleURLLoader::Create(std::move(request), annotation);
  loader->SetTimeoutDuration(base::Minutes(3));
  network::SimpleURLLoader* const raw = loader.get();
  raw->DownloadToTempFile(
      factory.get(),
      base::BindOnce(
          [](std::unique_ptr<network::SimpleURLLoader> loader,
             FetchToFileCallback callback, base::FilePath path) {
            std::move(callback).Run(std::move(path));
          },
          std::move(loader), std::move(callback)),
      max_body);
}

GURL UrlOrTestServer(std::string_view name, std::string_view fallback) {
  const GURL url(
      base::CommandLine::ForCurrentProcess()->GetSwitchValueASCII(name));
  if (url.is_valid() && url.SchemeIs("http") &&
      (url.host() == "127.0.0.1" || url.host() == "localhost")) {
    return url;
  }
  return GURL(fallback);
}

}  // namespace cloud
