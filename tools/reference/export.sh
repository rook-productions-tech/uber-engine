#!/usr/bin/env bash
# Export the frozen Übernome reference (docs/PLAN.md §14.1).
#
#   bash tools/reference/export.sh
#
# Writes reference/ubernome-known-good/ (git-ignored, never edited) from the
# tag known-good-2026-12-15 of the Übernome repository, and reference/SOURCE
# with the tag and commit. It only reads Übernome (git rev-parse and git
# archive). UBERNOME_REPO overrides the repository path. The export is built
# in a fresh folder and swapped in only when complete, so a failed run leaves
# the previous export as it was.
set -euo pipefail

UBERNOME_REPO="${UBERNOME_REPO:-/Users/reuben/repos/personal/ubernome}"
TAG="known-good-2026-12-15"
COMMIT="bad05e19176ba8378967c0222e2be03b71e23691"
PATHS=(public/js/lib public/presets public/fonts test docs Resources/ubernome-polytempo-spec-v1.md)

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
REFERENCE="$ROOT/reference"
TARGET="$REFERENCE/ubernome-known-good"

actual="$(git -C "$UBERNOME_REPO" rev-parse "$TAG^{commit}" 2>/dev/null || true)"
if [[ "$actual" != "$COMMIT" ]]; then
    echo "export.sh: $TAG in $UBERNOME_REPO is '${actual:-missing}', expected $COMMIT; nothing exported" >&2
    exit 1
fi

mkdir -p "$REFERENCE"
staging="$(mktemp -d "$REFERENCE/.export.XXXXXX")"
trap 'rm -rf "$staging"' EXIT
chmod 755 "$staging"

git -C "$UBERNOME_REPO" archive "$TAG" "${PATHS[@]}" | tar -x -C "$staging"

rm -rf "$TARGET.old"
if [[ -e "$TARGET" ]]; then
    mv "$TARGET" "$TARGET.old"
fi
mv "$staging" "$TARGET"
rm -rf "$TARGET.old"
printf 'tag %s\ncommit %s\n' "$TAG" "$COMMIT" > "$REFERENCE/SOURCE"

echo "export.sh: exported $TAG ($COMMIT) to $TARGET"
