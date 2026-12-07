#!/usr/bin/env bash
# publish-github.sh — Create (if missing) and push Kinora-OS-J200G on GitHub.
# Run from an environment with outbound access to github.com and authenticated `gh`.
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

GH_BIN="${GH_BIN:-$(command -v gh || echo /root/.local/bin/gh)}"
REPO_NAME="${1:-Kinora-OS-J200G}"

if [ ! -x "$GH_BIN" ]; then
    echo "[ERR] GitHub CLI (gh) not found." >&2
    exit 1
fi

OWNER="$("$GH_BIN" api user --jq .login)"
FULL_REPO="$OWNER/$REPO_NAME"

if "$GH_BIN" repo view "$FULL_REPO" >/dev/null 2>&1; then
    echo "[*] Repository $FULL_REPO already exists; verifying remote..."
    git remote get-url origin >/dev/null 2>&1 || git remote add origin "https://github.com/$FULL_REPO.git"
else
    echo "[*] Creating new repository $FULL_REPO..."
    "$GH_BIN" repo create "$REPO_NAME" --public \
        --description "Independent Linux mobile OS for Samsung Galaxy J2 (SM-J200G / Exynos 3475)" \
        --source=. --remote=origin
fi

git push -u origin main
echo "[+] Pushed main branch to https://github.com/$FULL_REPO"
