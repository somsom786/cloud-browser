// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#ifndef CHROME_BROWSER_UI_CLOUD_CLOUD_IMAGE_READER_H_
#define CHROME_BROWSER_UI_CLOUD_CLOUD_IMAGE_READER_H_

#include <deque>
#include <string>
#include <vector>

#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/scoped_refptr.h"
#include "base/memory/weak_ptr.h"
#include "services/screen_ai/public/mojom/screen_ai_service.mojom-forward.h"
#include "third_party/skia/include/core/SkBitmap.h"

class Profile;

namespace screen_ai {
class OpticalCharacterRecognizer;
}

namespace cloud {

// The contract addresses in a line of recognized text. Characters base58 does
// not have are read as the ones they get mistaken for; an address that comes
// out wrong is dropped later, when DEX Screener does not know it. Pure, for
// tests.
std::vector<std::string> AddressesInText(const std::string& text);

// Reads contract addresses from pictures with Chromium's own text recognition,
// which runs on this computer. Its model is downloaded on first use.
class ImageReader {
 public:
  using Callback = base::OnceCallback<void(std::vector<std::string>)>;

  explicit ImageReader(Profile* profile);
  ImageReader(const ImageReader&) = delete;
  ImageReader& operator=(const ImageReader&) = delete;
  ~ImageReader();

  void Read(const SkBitmap& image, Callback callback);

 private:
  struct Job {
    SkBitmap image;
    Callback callback;
  };

  void OnReady(bool ok);
  void Pump();
  void OnText(Callback callback, screen_ai::mojom::VisualAnnotationPtr result);

  raw_ptr<Profile> profile_;
  scoped_refptr<screen_ai::OpticalCharacterRecognizer> ocr_;
  std::deque<Job> queue_;
  bool busy_ = false;
  base::WeakPtrFactory<ImageReader> weak_factory_{this};
};

}  // namespace cloud

#endif  // CHROME_BROWSER_UI_CLOUD_CLOUD_IMAGE_READER_H_
