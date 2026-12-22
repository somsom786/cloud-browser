// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_NET_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_NET_H_

#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "base/files/file_path.h"
#include "base/functional/callback_forward.h"
#include "base/memory/scoped_refptr.h"
#include "net/traffic_annotation/network_traffic_annotation.h"

class GURL;

namespace network {
class SharedURLLoaderFactory;
}

namespace cloud {

// The HTTP status (0 when nothing answered) and the body.
using FetchCallback = base::OnceCallback<void(int, std::optional<std::string>)>;

// GETs `url` without cookies or a referrer. `callback` runs once, later.
void Fetch(scoped_refptr<network::SharedURLLoaderFactory> factory,
           const GURL& url,
           const net::NetworkTrafficAnnotationTag& annotation,
           size_t max_body,
           FetchCallback callback);

// Like Fetch(), for what may not fit in memory-bound downloads (5 MB). The path
// is empty when it failed; the caller deletes the file.
using FetchToFileCallback = base::OnceCallback<void(base::FilePath)>;
void FetchToFile(scoped_refptr<network::SharedURLLoaderFactory> factory,
                 const GURL& url,
                 const net::NetworkTrafficAnnotationTag& annotation,
                 int64_t max_body,
                 FetchToFileCallback callback);

// The local server a test passes with --`name`=http://127.0.0.1:..., or
// `fallback`.
GURL UrlOrTestServer(std::string_view name, std::string_view fallback);

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_NET_H_
