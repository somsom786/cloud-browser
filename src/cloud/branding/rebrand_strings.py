#!/usr/bin/env python3
"""Renames the product from "Chromium" to "Cloud" in Chromium-branded strings.

grit keys translations by a fingerprint of the English source text, so editing
the .grd alone would orphan every .xtb translation. This script parses each
.grd before and after the rename, maps old message IDs to new ones and
rewrites the matching .xtb entries with the new IDs and renamed text.

Project attributions ("The Chromium Authors", "Chromium open source project"),
ChromiumOS and URLs are left alone. The script is idempotent; after a rebase,
drop the generated strings commit, rerun this script and commit the result.
"""

import glob
import os
import re
import sys

SRC = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
sys.path.insert(0, os.path.join(SRC, 'tools', 'grit'))

from grit import grd_reader  # noqa: E402
from grit.node import message  # noqa: E402

NEW_NAME = 'Cloud'
PATTERN = re.compile(r'(?<![\w./])Chromium'
                     r'(?!\w|\.\w|\s+(?:OS|Authors|open\s+source|[Pp]roject))')

BUNDLES = [
    ('chrome/app/chromium_strings.grd',
     ['chrome/app/settings_chromium_strings.grdp'],
     'chrome/app/resources/chromium_strings_*.xtb'),
    ('components/components_chromium_strings.grd',
     [],
     'components/strings/components_chromium_strings_*.xtb'),
]


DEFINES = {
    '_chromium': True,
    '_google_chrome': False,
    '_is_chrome_for_testing_branded': False,
    'enable_extensions': True,
    'enable_extensions_core': True,
    'enable_pdf': True,
    'toolkit_views': True,
    'use_titlecase': False,
}


def message_ids(grd_path):
  # Preorder() visits every message regardless of <if>; the defines only
  # satisfy grit's parse-time validation.
  root = grd_reader.Parse(grd_path, debug=False, defines=DEFINES,
                          target_platform='linux',
                          skip_validation_checks=True)
  return [node.GetCliques()[0].GetId() for node in root.Preorder()
          if isinstance(node, message.MessageNode)]


# Link text pointing at the Chromium project ("made possible by the Chromium
# open source project"), in .grd (<ph ...>...</ph>) and .xtb (<ph ... />) form.
PROJECT_LINK = re.compile(
    r'(<ph name="BEGIN_LINK_CHROMIUM"\s*(?:/>|>.*?</ph>))Chromium')
SENTINEL = '\0CHROMIUM_PROJECT\0'


def rename(text):
  text = PROJECT_LINK.sub(lambda m: m.group(1) + SENTINEL, text)
  return PATTERN.sub(NEW_NAME, text).replace(SENTINEL, 'Chromium')


def main():
  for grd, parts, xtb_glob in BUNDLES:
    grd_path = os.path.join(SRC, grd)
    before = message_ids(grd_path)
    for path in [grd_path] + [os.path.join(SRC, p) for p in parts]:
      with open(path, encoding='utf-8') as f:
        text = f.read()
      with open(path, 'w', encoding='utf-8') as f:
        f.write(rename(text))
    after = message_ids(grd_path)
    assert len(before) == len(after), grd
    id_map = {old: new for old, new in zip(before, after) if old != new}

    def retranslate(m):
      if m.group(1) not in id_map:
        return m.group(0)
      return '<translation id="%s"%s' % (id_map[m.group(1)],
                                         rename(m.group(2)))

    translation = re.compile(r'<translation id="(\d+)"(.*?</translation>)',
                             re.DOTALL)
    for xtb in sorted(glob.glob(os.path.join(SRC, xtb_glob))):
      with open(xtb, encoding='utf-8') as f:
        text = f.read()
      with open(xtb, 'w', encoding='utf-8') as f:
        f.write(translation.sub(retranslate, text))
    print('%s: %d message IDs remapped' % (grd, len(id_map)))


if __name__ == '__main__':
  main()
