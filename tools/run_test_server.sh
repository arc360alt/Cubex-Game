#!/bin/bash
# Build the dedicated server and start a survival, infinite test server named
# "cubextesting" for trying out multiplayer.
#
#   tools/run_test_server.sh             build (if needed) and run in this terminal
#   tools/run_test_server.sh --fresh     delete the test world first and start a new one
#   tools/run_test_server.sh --accounts  only let in players logged in to an account
#                                        (backend/accounts.db); one account can then
#                                        only be playing on one server at a time
#
# Environment overrides: PORT (default 19132), DIFFICULTY (default normal), JOBS,
# OPS (operators by account UUID, comma-separated; needs --accounts), e.g.
#   OPS=17fbfe7a-3d1f-47be-a219-72af81d8e21c tools/run_test_server.sh --accounts
# The world and config live in tools/testserver/ (ignored by git).

set -euo pipefail

TOOLS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$TOOLS_DIR/.." && pwd)"
SERVER_PROJECT="$ROOT_DIR/handheld/project/dedicated_server"
DATA_DIR="$TOOLS_DIR/testserver"
NAME="cubextesting"
PORT="${PORT:-19132}"
DIFFICULTY="${DIFFICULTY:-normal}"
OPS="${OPS:-}"

ACCOUNTSDB=""
for arg in "$@"; do
  case "$arg" in
    --fresh)
      echo "Deleting the old test world..."
      rm -rf "$DATA_DIR/external/$NAME"
      ;;
    --accounts)
      ACCOUNTSDB="$ROOT_DIR/backend/accounts.db"
      if [ ! -f "$ACCOUNTSDB" ]; then
        echo "No accounts database at $ACCOUNTSDB (start the backend once: backend/start.sh)"
        exit 1
      fi
      ;;
    *)
      echo "Unknown option: $arg"
      exit 1
      ;;
  esac
done

# 1. Build (incremental: only changed files are recompiled)
"$SERVER_PROJECT/build_dedicated_server.sh"
BIN="$SERVER_PROJECT/build/mcpe_server"

# 2. Config, rewritten each run so it always matches this script
mkdir -p "$DATA_DIR/cache" "$DATA_DIR/external"
CONFIG="$DATA_DIR/server.properties"
cat > "$CONFIG" <<CONF
# Written by tools/run_test_server.sh: edit the script, not this file.
runmode=console
port=$PORT
levelname=$NAME
leveldir=$NAME
cachepath=$DATA_DIR/cache
externalpath=$DATA_DIR/external
gamemode=survival
worldtype=infinite
difficulty=$DIFFICULTY
CONF
if [ -n "$ACCOUNTSDB" ]; then
  echo "accountsdb=$ACCOUNTSDB" >> "$CONFIG"
fi
if [ -n "$MOTD" ]; then
  echo "motd=$MOTD" >> "$CONFIG"
fi
if [ -n "$OPS" ]; then
  echo "ops=$OPS" >> "$CONFIG"
  if [ -z "$ACCOUNTSDB" ]; then
    echo "Note: OPS needs --accounts (players only have a UUID when they log in)."
  fi
fi

# 3. Run
echo ""
echo "=== Starting \"$NAME\" (survival, infinite) on port $PORT ==="
echo "World: $DATA_DIR/external/$NAME"
echo "Join from the game's multiplayer screen (same machine: 127.0.0.1). Ctrl+C stops it."
if [ -n "$ACCOUNTSDB" ]; then
  echo "Accounts: on ($ACCOUNTSDB): log in to an account in the game first."
fi
echo ""
cd "$DATA_DIR"
exec "$BIN" --config "$CONFIG"
