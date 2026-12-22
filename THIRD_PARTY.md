# Third-party code and images

## Chromium

Cloud is built on [Chromium](https://www.chromium.org). The files in `patches` change Chromium's code and stay under its license, and some of Cloud's own files are based on Chromium code.

```
// Copyright 2015 The Chromium Authors
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are
// met:
//
//    * Redistributions of source code must retain the above copyright
// notice, this list of conditions and the following disclaimer.
//    * Redistributions in binary form must reproduce the above
// copyright notice, this list of conditions and the following disclaimer
// in the documentation and/or other materials provided with the
// distribution.
//    * Neither the name of Google LLC nor the names of its
// contributors may be used to endorse or promote products derived from
// this software without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
// "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
// A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
// OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
// LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
// DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
// THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
// (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

## Wonder Icons

The interface icons are from [Wonder Icons](https://github.com/aquila-lab/wonder-icons), under the [MIT license](src/chrome/browser/resources/cloud/chrome/third_party/wonder_icons/LICENSE).

## BIP-39 word list

Streamer mode recognises recovery phrases with the English word list from [BIP-39](https://github.com/bitcoin/bips/blob/master/bip-0039/english.txt), under the MIT license.

## Services

These are contacted while Cloud runs and aren't part of this repo: the [DEX Screener](https://docs.dexscreener.com) and [GoPlus](https://gopluslabs.io) APIs, and MetaMask's [eth-phishing-detect](https://github.com/MetaMask/eth-phishing-detect) list. Chromium downloads its own text reader when you turn on reading addresses in images.

## Site logos

The logos in `src/chrome/browser/resources/cloud/newtab/icons` belong to their owners. They're only there to label links to those sites. Cloud isn't affiliated with any of them.
