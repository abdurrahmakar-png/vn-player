#!/bin/sh
# Downloads the public 07th-Mod chapter-1 scripts used by the MangaGamer engine tests into
# third_party/testdata/ (git-ignored: the scripts are MangaGamer's text, not ours to commit).
set -e
cd "$(dirname "$0")/.."
mkdir -p third_party/testdata && cd third_party/testdata
if [ -L onikakushi ] || [ -d onikakushi ]; then echo "ok  onikakushi (already there)"; exit 0; fi
git clone -q --depth 1 https://github.com/07th-Mod/onikakushi onikakushi
echo "ok  onikakushi"
