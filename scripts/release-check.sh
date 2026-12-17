#!/usr/bin/env bash
# Checks the files that would be published (tracked or not ignored by git) for secrets.
#   ./scripts/release-check.sh
# Looks for the values from include/secrets.h (never printed), private keys, tokens and files
# that must stay local. Exit code 1 if anything is found.
set -euo pipefail
cd "$(dirname "$0")/.."

if git rev-parse --is-inside-work-tree >/dev/null 2>&1; then
  FILES=$(git ls-files --cached --others --exclude-standard)
else
  echo "Not a git repository: run 'git init' first so .gitignore is applied."; exit 1
fi

fail=0
report() { echo "  $1"; fail=1; }

echo "Files that would be published: $(echo "$FILES" | wc -l | tr -d ' ')"

# 1. files that must never be published
while IFS= read -r f; do
  case "$f" in
    include/secrets.h|backup/*|*.bin|.claude/*|*.pem|*.key|.env*) report "must stay local: $f" ;;
  esac
done <<< "$FILES"

# 2. the values from include/secrets.h (and a token pasted somewhere by mistake)
if [[ -f include/secrets.h ]]; then
  while IFS= read -r v; do
    [[ ${#v} -ge 4 ]] || continue
    while IFS= read -r f; do
      [[ -f "$f" ]] && grep -qF -- "$v" "$f" && report "contains a value from include/secrets.h: $f"
    done <<< "$FILES"
  done < <(sed -nE 's/^#define (WIFI_SSID|WIFI_PASS|OTA_PASS) "(.*)"/\2/p' include/secrets.h)
fi

# 3. typical secret patterns
PATTERNS='-----BEGIN [A-Z ]*PRIVATE KEY-----|eyJ[A-Za-z0-9_-]{20,}\.[A-Za-z0-9_-]{20,}\.|ghp_[A-Za-z0-9]{30,}|AKIA[0-9A-Z]{16}'
while IFS= read -r f; do
  [[ -f "$f" ]] || continue
  grep -qE -- "$PATTERNS" "$f" && report "looks like a secret (key or token): $f"
done <<< "$FILES"

# 4. personal data: private IP addresses other than the examples in the docs
while IFS= read -r f; do
  [[ -f "$f" ]] || continue
  grep -nE '192\.168\.[0-9]+\.[0-9]+' "$f" | grep -vE '192\.168\.(1\.(10|50)|4\.1|x\.y)\b' | sed "s|^|  check IP address in $f:|" || true
done <<< "$FILES"

if (( fail )); then echo "Problems found."; exit 1; fi
echo "No secrets found."
