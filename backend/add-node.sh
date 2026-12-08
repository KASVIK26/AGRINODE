#!/usr/bin/env bash
# Registers a node and puts its settings in firmware/agrinode/secrets.h.
#   bash backend/add-node.sh [node-id]
# Keeps an existing DEVICE_KEY; makes a new one otherwise. The key is never printed.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
node="${1:-agrinode-01}"
[[ "$node" =~ ^[a-z0-9-]{3,32}$ ]] || { echo "Node id: 3-32 of a-z, 0-9, -" >&2; exit 2; }
secrets="$here/../firmware/agrinode/secrets.h"
[[ -f "$secrets" ]] || cp "$here/../firmware/agrinode/secrets.example.h" "$secrets"

env_value() {
  sed -n "s/^[[:space:]]*\(export[[:space:]]\+\)\?$1[[:space:]]*=[[:space:]]*//p" "$here/.env" |
    tr -d '\r' | head -n 1 | sed -e 's/[[:space:]]*$//' -e 's/^"\(.*\)"$/\1/' -e "s/^'\(.*\)'$/\1/"
}
defined() { sed -n "s/^#define $1 \"\(.*\)\".*/\1/p" "$secrets" | head -n 1; }
define() {  # define NAME VALUE: replace the line or add it
  if grep -q "^#define $1 " "$secrets"; then
    sed -i "s|^#define $1 .*|#define $1 \"$2\"|" "$secrets"
  else
    printf '#define %s "%s"\n' "$1" "$2" >> "$secrets"
  fi
}

url="$(env_value SUPABASE_PROJECT_URL)"
public_key="$(env_value SUPABASE_PUBLISHABLE_KEY)"
[[ -n "$url" && -n "$public_key" ]] || { echo "Project URL or publishable key missing in backend/.env" >&2; exit 2; }

key="$(defined DEVICE_KEY)"
[[ -n "$key" ]] || key="$(openssl rand -hex 24)"
define NODE_ID "$node"
define SERVER_URL "${url%/}"
define SERVER_KEY "$public_key"
define DEVICE_KEY "$key"

hash="$(printf '%s' "$key" | sha256sum | cut -d' ' -f1)"
bash "$here/db.sh" -q -v node="$node" -v hash="$hash" <<'SQL'
insert into public.nodes (id) values (:'node') on conflict (id) do nothing;
insert into private.device_keys (node_id, key_hash) values (:'node', decode(:'hash', 'hex'))
  on conflict (node_id) do update set key_hash = excluded.key_hash;
SQL
echo "Node $node registered. Settings written to firmware/agrinode/secrets.h"
