#!/bin/sh
set -eu
: "${WEBHOOK_SECRET:?Set a random webhook secret}"
# Render supplies standard base64. Telegram accepts the URL-safe alphabet without padding.
WEBHOOK_SECRET=$(printf '%s' "$WEBHOOK_SECRET" | tr '+/' '_-' | tr -d '=')
export WEBHOOK_SECRET
case "$WEBHOOK_SECRET" in *[!a-zA-Z0-9_-]*) echo 'Invalid webhook secret alphabet' >&2; exit 1;; esac
[ "${#WEBHOOK_SECRET}" -ge 32 ] && [ "${#WEBHOOK_SECRET}" -le 256 ] || exit 1
exec "$@"
