#!/usr/bin/env bash
# Runs psql against the project in backend/.env without putting the password on
# the command line or in error messages.
#   bash backend/db.sh -f backend/schema.sql
#   bash backend/db.sh -c "select count(*) from readings"
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"

value() {  # value NAME: read one variable from .env, quotes and CR removed
  sed -n "s/^[[:space:]]*\(export[[:space:]]\+\)\?$1[[:space:]]*=[[:space:]]*//p" "$here/.env" |
    tr -d '\r' | head -n 1 | sed -e 's/[[:space:]]*$//' -e 's/^"\(.*\)"$/\1/' -e "s/^'\(.*\)'$/\1/"
}

url="$(value DIRECT_CONNECTION_STRING)"
[[ -n "$url" ]] || { echo "DIRECT_CONNECTION_STRING is empty in backend/.env" >&2; exit 2; }

rest="${url#*://}"
login="${rest%@*}"      # up to the last @, so an @ in the password is fine
server="${rest##*@}"
user="${login%%:*}"
password="${login#*:}"
hostport="${server%%/*}"
database="${server#*/}"
database="${database%%\?*}"

case "$password" in
  *YOUR-PASSWORD*) echo "The connection string still has the [YOUR-PASSWORD] placeholder." >&2; exit 3 ;;
esac

export PGHOST="${hostport%:*}" PGPORT="${hostport##*:}" PGUSER="$user"
export PGPASSWORD="$password" PGDATABASE="${database:-postgres}"
export PGSSLMODE=require PGCONNECT_TIMEOUT=15 PGCLIENTENCODING=UTF8

PSQL="$(command -v psql || echo '/c/Program Files/PostgreSQL/18/bin/psql')"
exec "$PSQL" -X -v ON_ERROR_STOP=1 -P pager=off "$@"
