#!/bin/sh
OPENSSL="openssl-1.1.1w"
BZIP2="bzip2-1.0.8"
SQLITE="sqlite-amalgamation-3150200"

set -x

if [ "$1" = sqlite ] || [ -z "$1" ]; then
  if [ ! -f "$SQLITE.zip" ]; then
    wget -O "$SQLITE.zip.tmp" "https://www.sqlite.org/2016/$SQLITE.zip" &&
      mv "$SQLITE.zip.tmp" "$SQLITE.zip" || exit 1
  fi
  echo "37e4bffc5568434267617a83671e0b9b39bbcb3732fd75cbcbce250cbd5fd091  $SQLITE.zip" | sha256sum -c - || exit 1
  unzip -jo "$SQLITE.zip" "$SQLITE/sqlite3.c" "$SQLITE/sqlite3.h" -d sqlite &&
    patch -d sqlite -p1 <"$(dirname "$0")/patches/sqlite-3150200.diff" || exit 1
  [ "$1" = sqlite ] && exit 0
fi

if [ "$1" != openssl ]; then
  if [ ! -f "$BZIP2.tar.gz" ]; then
    wget -O "$BZIP2.tar.gz.tmp" "https://sourceware.org/pub/bzip2/$BZIP2.tar.gz" &&
      mv "$BZIP2.tar.gz.tmp" "$BZIP2.tar.gz" || exit 1
  fi
  echo "ab5a03176ee106d3f0fa90e381da478ddae405918153cca248e682cd0c4a2269  $BZIP2.tar.gz" | sha256sum -c - || exit 1
  mkdir -p bzip2 && tar xzf "$BZIP2.tar.gz" --strip-components=1 -C bzip2 || exit 1
  [ "$1" = bzip2 ] && exit 0
fi

if [ ! -f "$OPENSSL.tar.gz" ]; then
  wget -O "$OPENSSL.tar.gz.tmp" "https://github.com/openssl/openssl/releases/download/OpenSSL_1_1_1w/$OPENSSL.tar.gz" &&
    mv "$OPENSSL.tar.gz.tmp" "$OPENSSL.tar.gz" || exit 1
fi
echo "cf3098950cb4d853ad95c0841f1f9c6d3dc102dccfcacd521d93925208b76ac8  $OPENSSL.tar.gz" | sha256sum -c - || exit 1
mkdir -p openssl &&
  tar xzf "$OPENSSL.tar.gz" --strip-components=1 -C openssl &&
  patch -d openssl -p1 <"$(dirname "$0")/patches/$OPENSSL.diff" || exit 1
