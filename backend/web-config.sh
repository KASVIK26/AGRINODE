#!/usr/bin/env bash
# Writes web/config.js from backend/.env (project URL and publishable key only).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
env_value() {
  sed -n "s/^[[:space:]]*\(export[[:space:]]\+\)\?$1[[:space:]]*=[[:space:]]*//p" "$here/.env" |
    tr -d '\r' | head -n 1 | sed -e 's/[[:space:]]*$//' -e 's/^"\(.*\)"$/\1/' -e "s/^'\(.*\)'$/\1/"
}
url="$(env_value SUPABASE_PROJECT_URL)"
key="$(env_value SUPABASE_PUBLISHABLE_KEY)"
# never let a secret key end up in a web page
[[ "$key" == sb_publishable_* ]] || { echo "SUPABASE_PUBLISHABLE_KEY must start with sb_publishable_" >&2; exit 2; }
[[ -n "$url" ]] || { echo "SUPABASE_PROJECT_URL is empty" >&2; exit 2; }
printf '// Written by backend/web-config.sh. Not in Git.\nwindow.AGRINODE_CONFIG = {\n  url: "%s",\n  key: "%s",\n};\n' \
  "${url%/}" "$key" > "$here/../web/config.js"
echo "Wrote web/config.js"
