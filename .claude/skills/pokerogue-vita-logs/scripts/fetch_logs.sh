#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# Lists and downloads PokeRogue Vita device logs from the log server (read access needs no key).
# The server's address is the owner's and stays out of this public repository: it comes from
# PKR_LOG_SERVER (set in the cloud environment's variables, or ask the owner).
# Usage:
#   fetch_logs.sh list [N]            the newest N entries (default 10): id, upload time, kind, KB, build
#   fetch_logs.sh get <dir> logN...   download the named logs into <dir> (as logN.txt)
#   fetch_logs.sh latest <dir> [N]    download the newest N logs (default 3) into <dir>
set -euo pipefail
SERVER=${PKR_LOG_SERVER:-}
if [[ -z $SERVER ]]; then
  echo "PKR_LOG_SERVER isn't set: the log server's address (https://host, no path) is kept out of the" >&2
  echo "repository. Ask the owner for it, or set it in the cloud environment's variables." >&2
  exit 2
fi
SERVER=${SERVER%/}

list_json() { curl -sSf --retry 3 "$SERVER/logs?format=json"; }

get_one() { # dir id
  local dir=$1 id=$2
  [[ $id =~ ^log[0-9]+$ ]] || { echo "not a log id: $id" >&2; return 1; }
  curl -sSf --retry 3 -o "$dir/$id.txt" "$SERVER/logs/$id"
  printf '%s  %s lines  %s\n' "$dir/$id.txt" "$(wc -l < "$dir/$id.txt")" "$(head -1 "$dir/$id.txt" | cut -c1-70)"
}

case "${1:-list}" in
  list)
    n=${2:-10}
    list_json | python3 -I -c '
import json, sys
n = int(sys.argv[1])
for e in json.load(sys.stdin)[:n]:
    t = e["time"].replace("T", " ").rstrip("Z")
    print("%-8s %s  %-9s %5d KB  %s" % (e["id"], t, e["kind"], e["size"] // 1024, e["build"]))
' "$n" ;;
  get)
    dir=${2:?usage: fetch_logs.sh get <dir> logN...}; shift 2
    mkdir -p "$dir"
    for id in "$@"; do get_one "$dir" "$id"; done ;;
  latest)
    dir=${2:?usage: fetch_logs.sh latest <dir> [N]}; n=${3:-3}
    mkdir -p "$dir"
    for id in $(list_json | python3 -I -c 'import json,sys; [print(e["id"]) for e in json.load(sys.stdin)[:int(sys.argv[1])]]' "$n"); do
      get_one "$dir" "$id"
    done ;;
  *) sed -n 2,7p "$0"; exit 2 ;;
esac
