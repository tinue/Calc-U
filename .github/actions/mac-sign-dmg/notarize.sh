#!/bin/bash
# notarize.sh <file>: submits the file to Apple's notary service and waits for
# its verdict (KEY_ID, ISSUER_ID and the key in $RUNNER_TEMP, as the action
# sets them). A try that hangs or fails is repeated (apple_call.sh has the
# limits); once Apple has the file, the next try waits for that submission
# and does not upload it again. A verdict other than Accepted is final.
set -uo pipefail
. "$(dirname "$0")/apple_call.sh"
file=$1
key=(--key "$RUNNER_TEMP/asc_api_key.p8" --key-id "$KEY_ID" --issuer "$ISSUER_ID")
# To a file, not a pipe: a process left over cannot keep the step waiting.
out=$(mktemp)
trap 'rm -f "$out"' EXIT

id=
for ((try = 1; try <= APPLE_TRIES; try++)); do
  status=0
  if [ -z "$id" ]; then
    echo "Submitting $file (try $try of $APPLE_TRIES)"
    limited "$APPLE_LIMIT" xcrun notarytool submit "$file" "${key[@]}" --wait >"$out" 2>&1 || status=$?
    id=$(sed -n 's/^ *id: *//p' "$out" | head -n1)
  else
    echo "Waiting for submission $id (try $try of $APPLE_TRIES)"
    limited "$APPLE_LIMIT" xcrun notarytool wait "$id" "${key[@]}" >"$out" 2>&1 || status=$?
  fi
  cat "$out"
  verdict=$(sed -n 's/^ *status: *//p' "$out" | tail -n1)
  case "$verdict" in
    Accepted) exit 0 ;;
    Invalid|Rejected)
      echo "::error::notarizing $file: $verdict"
      limited 60 xcrun notarytool log "$id" "${key[@]}"
      exit 1 ;;
  esac
  try_failed "$try" "$status" "notarizing $file"
done
echo "::error::notarizing $file failed $APPLE_TRIES times"
exit 1
