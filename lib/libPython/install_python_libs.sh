#!/bin/sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
BUILD=${1:-"$ROOT/XBOXbuild/ai/BUILD/cmake/Release"}
DEST=${2:-"$ROOT/../../system/python"}

# Check the complete runtime required by XBPython before replacing any files.
set --
for module in _bz2 _decimal _elementtree _hashlib _queue _socket _sqlite3 _ssl \
              _zoneinfo pyexpat select unicodedata; do
  set -- "$@" "$BUILD/$module.pyd"
done
for file in "$BUILD/python315.dll" "$@"; do
  if [ ! -f "$file" ]; then
    echo "Missing Python build output: $file" >&2
    exit 1
  fi
done

python3 "$ROOT/XBOXbuild/ai/build.py" --stdlib-only "$DEST"
mkdir -p "$DEST/DLLs"
cp -v "$BUILD/python315.dll" "$DEST/"
cp -v "$@" "$DEST/DLLs/"
if [ -d "$BUILD/zoneinfo" ]; then
  cp -R "$BUILD/zoneinfo" "$DEST/"
fi
