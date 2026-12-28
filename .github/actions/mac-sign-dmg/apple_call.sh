# Calls that need one of Apple's servers (notary service, timestamps,
# tickets), sourced by the action's steps and notarize.sh. Apple answers
# within a minute or hangs for hours, so a try is short and there are several.
# For the runner's /bin/bash (3.2); macOS has no `timeout` command.

APPLE_TRIES=${APPLE_TRIES:-5}
APPLE_LIMIT=${APPLE_LIMIT:-300}   # seconds a try may take
APPLE_PAUSE=${APPLE_PAUSE:-15}    # seconds between two tries

# process_tree PID: the process and all below it (xcrun runs its tool as a child).
process_tree() {
  local child
  echo "$1"
  for child in $(pgrep -P "$1"); do process_tree "$child"; done
}

# limited SECONDS COMMAND...: the command's own status, or 124 when it was
# still running after SECONDS and was stopped.
limited() {
  local end=$((SECONDS + $1)) pid pids i
  shift
  "$@" &
  pid=$!
  while kill -0 "$pid" 2>/dev/null; do
    if [ "$SECONDS" -ge "$end" ]; then
      pids=$(process_tree "$pid")
      # shellcheck disable=SC2086  # a list of process IDs
      kill -TERM $pids 2>/dev/null
      for i in 1 2 3 4 5; do
        # shellcheck disable=SC2086
        kill -0 $pids 2>/dev/null || break
        sleep 1
      done
      # shellcheck disable=SC2086
      kill -KILL $pids 2>/dev/null
      wait "$pid" 2>/dev/null
      return 124
    fi
    sleep 1
  done
  wait "$pid"
}

# try_failed TRY STATUS WHAT: says why the try failed, and pauses before the next.
try_failed() {
  local why="failed (status $2)"
  [ "$2" -eq 124 ] && why="no answer after $APPLE_LIMIT s, stopped"
  echo "::warning::$3: $why (try $1 of $APPLE_TRIES)"
  if [ "$1" -lt "$APPLE_TRIES" ]; then sleep "$APPLE_PAUSE"; fi
}

# retried COMMAND...: the command until it succeeds, at most APPLE_TRIES times.
retried() {
  local try status
  for ((try = 1; try <= APPLE_TRIES; try++)); do
    status=0
    limited "$APPLE_LIMIT" "$@" || status=$?
    [ "$status" -eq 0 ] && return 0
    try_failed "$try" "$status" "$1 $2"
  done
  echo "::error::$1 $2 failed $APPLE_TRIES times"
  return 1
}
