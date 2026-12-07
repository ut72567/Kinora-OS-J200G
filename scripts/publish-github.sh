#!/usr/bin/env bash
# publish-github.sh — Safely publish Kinora-OS-J200G to GitHub without overwriting
# any existing unrelated repository (e.g., ut72567/Kinora-OS).
# Supports --dry-run and always creates a verifiable git bundle in out/.
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

DRY_RUN=0
REPO_NAME="Kinora-OS-J200G"
for arg in "$@"; do
    case "$arg" in
        --dry-run) DRY_RUN=1 ;;
        -*) echo "Unknown flag: $arg" >&2; exit 1 ;;
        *) REPO_NAME="$arg" ;;
    esac
done

# Hard safety rule: never touch the unrelated Kinora-OS repository
case "$REPO_NAME" in
    Kinora-OS|kinora-os|kinora|Kinora-OS-Whyred*)
        echo "[FATAL] Refusing to publish to protected unrelated repository name: $REPO_NAME" >&2
        exit 1
        ;;
esac

# Always create an offline-verifiable git bundle artifact
mkdir -p "$ROOT_DIR/out"
BUNDLE_PATH="$ROOT_DIR/out/kinora-os-j200g-main.bundle"
git bundle create "$BUNDLE_PATH" main
git bundle verify "$BUNDLE_PATH" >/dev/null
echo "[+] Verified git bundle created at $BUNDLE_PATH ($(stat -c%s "$BUNDLE_PATH") bytes)"

GH_BIN="${GH_BIN:-$(command -v gh || echo /root/.local/bin/gh)}"
if [ ! -x "$GH_BIN" ]; then
    echo "[ERR] GitHub CLI (gh) not found." >&2
    exit 1
fi

if [ "$DRY_RUN" -eq 1 ]; then
    echo "[DRY-RUN] Repository target: <gh-owner>/$REPO_NAME"
    echo "[DRY-RUN] Branch: $(git rev-parse --abbrev-ref HEAD) @ $(git rev-parse --short HEAD)"
    echo "[DRY-RUN] Protected repositories excluded: Kinora-OS, kinora, Kinora-OS-Whyred*"
    exit 0
fi

OWNER="$("$GH_BIN" api user --jq .login)"
FULL_REPO="$OWNER/$REPO_NAME"

if "$GH_BIN" repo view "$FULL_REPO" >/dev/null 2>&1; then
    echo "[*] Repository $FULL_REPO already exists."
    # Check if remote is empty or shares ancestry before pushing (never force-push)
    git remote get-url origin >/dev/null 2>&1 || git remote add origin "https://github.com/$FULL_REPO.git"
    if git ls-remote --exit-code origin refs/heads/main >/dev/null 2>&1; then
        git fetch origin main
        if ! git merge-base --is-ancestor origin/main HEAD; then
            echo "[FATAL] Remote $FULL_REPO already has unrelated commits on main; refusing to overwrite." >&2
            exit 1
        fi
    fi
else
    echo "[*] Creating new repository $FULL_REPO..."
    "$GH_BIN" repo create "$REPO_NAME" --public \
        --description "Independent Linux mobile OS for Samsung Galaxy J2 (SM-J200G / Exynos 3475)" \
        --source=. --remote=origin
fi

git push -u origin main
echo "[+] Pushed main branch to https://github.com/$FULL_REPO"
