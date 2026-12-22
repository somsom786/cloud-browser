// Copyright 2026 The Cloud Authors
// This Source Code Form is subject to the terms of the Mozilla Public License,
// v. 2.0. If a copy of the MPL was not distributed with this file, You can
// obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/cloud/cloud_image_reader.h"

#include <algorithm>
#include <utility>

#include "base/functional/bind.h"
#include "base/strings/string_util.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/screen_ai/public/optical_character_recognizer.h"
#include "chrome/browser/ui/cloud/cloud_ca.h"
#include "services/screen_ai/public/mojom/screen_ai_service.mojom.h"

namespace cloud {

namespace {
constexpr size_t kMaxQueue = 12;
constexpr size_t kMaxAddresses = 3;
}  // namespace

std::vector<std::string> AddressesInText(const std::string& text) {
  std::vector<std::string> out;
  std::string run;
  const auto end_run = [&] {
    if (run.size() >= 32 && run.size() <= 44 && !run.starts_with("0x")) {
      for (char& c : run) {
        c = c == 'l' || c == 'I' ? '1' : c == '0' || c == 'O' ? 'o' : c;
      }
    }
    if (ClassifyCa(run) && !std::ranges::contains(out, run)) {
      out.push_back(run);
    }
    run.clear();
  };
  for (char c : text) {
    if (base::IsAsciiAlphaNumeric(c)) {
      run.push_back(c);
    } else {
      end_run();
    }
  }
  end_run();
  return out;
}

ImageReader::ImageReader(Profile* profile) : profile_(profile) {}
ImageReader::~ImageReader() = default;

void ImageReader::Read(const SkBitmap& image, Callback callback) {
  if (image.drawsNothing()) {
    return;
  }
  queue_.push_back({image, std::move(callback)});
  if (queue_.size() > kMaxQueue) {
    queue_.pop_front();
  }
  if (!ocr_) {
    ocr_ = screen_ai::OpticalCharacterRecognizer::CreateWithStatusCallback(
        profile_, screen_ai::mojom::OcrClientType::kTextDetectionApi,
        base::BindOnce(&ImageReader::OnReady, weak_factory_.GetWeakPtr()));
    return;
  }
  Pump();
}

void ImageReader::OnReady(bool ok) {
  if (!ok) {
    // Tried again with the next picture.
    ocr_.reset();
    return;
  }
  Pump();
}

void ImageReader::Pump() {
  if (busy_ || queue_.empty() || !ocr_ || !ocr_->is_ready()) {
    return;
  }
  Job job = std::move(queue_.back());
  queue_.pop_back();
  busy_ = true;
  ocr_->PerformOCR(
      job.image, base::BindOnce(&ImageReader::OnText, weak_factory_.GetWeakPtr(),
                                std::move(job.callback)));
}

void ImageReader::OnText(Callback callback,
                         screen_ai::mojom::VisualAnnotationPtr result) {
  busy_ = false;
  std::vector<std::string> found;
  if (result) {
    std::string previous;
    for (const auto& line : result->lines) {
      // An address can be broken over two lines, or split by the recognizer.
      std::string joined;
      base::RemoveChars(line->text_line, " ", &joined);
      for (const std::string& text :
           {line->text_line, joined, previous + joined}) {
        for (std::string& ca : AddressesInText(text)) {
          if (found.size() < kMaxAddresses &&
              !std::ranges::contains(found, ca)) {
            found.push_back(std::move(ca));
          }
        }
      }
      previous = std::move(joined);
    }
  }
  if (!found.empty()) {
    std::move(callback).Run(std::move(found));
  }
  Pump();
}

}  // namespace cloud
