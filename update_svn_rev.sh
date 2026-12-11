#!/bin/sh

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

REV_TEMPLATE="${SCRIPT_DIR}/xbmc/svn_rev.tmpl"
REV_FILE="${SCRIPT_DIR}/xbmc/svn_rev.h"

# Local development build version.
APP_VERSION_MAJOR=0
APP_VERSION_MINOR=0
APP_VERSION_PATCH=0
APP_VERSION_CODE="${APP_VERSION_MAJOR}.${APP_VERSION_MINOR}.${APP_VERSION_PATCH}"
APP_CHANNEL="local"
APP_SCMID="unavailable"

if [ ! -f "$REV_TEMPLATE" ]; then
    echo "Revision template not found: $REV_TEMPLATE" >&2
    exit 1
fi

# Generate a locale-independent build timestamp.
APP_BUILD_DATE="$(date '+%Y-%m-%d %H:%M')"

# Generate revision header from template.
sed \
    -e "s/[$]APP_CHANNEL[$]/${APP_CHANNEL}/g" \
    -e "s/[$]APP_VERSION_MAJOR[$]/${APP_VERSION_MAJOR}/g" \
    -e "s/[$]APP_VERSION_MINOR[$]/${APP_VERSION_MINOR}/g" \
    -e "s/[$]APP_VERSION_PATCH[$]/${APP_VERSION_PATCH}/g" \
    -e "s/[$]APP_VERSION_CODE[$]/${APP_VERSION_CODE}/g" \
    -e "s/[$]WCREV[$]/${APP_SCMID}/g" \
    -e "s/[$]WCDATE[$]/${APP_BUILD_DATE}/g" \
    "$REV_TEMPLATE" > "$REV_FILE"

exit 0
