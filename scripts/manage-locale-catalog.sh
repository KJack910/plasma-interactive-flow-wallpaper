#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
DOMAIN="plasma_wallpaper_org.xmbflow.interactive"
SOURCE="$ROOT/package/contents/locale/it/LC_MESSAGES/$DOMAIN.mo"
DATA_HOME="${XDG_DATA_HOME:-$HOME/.local/share}"
TARGET="$DATA_HOME/locale/it/LC_MESSAGES/$DOMAIN.mo"

case "$DATA_HOME" in
    /*) ;;
    *)
        printf 'XDG data directory must be absolute: %s\n' "$DATA_HOME" >&2
        exit 1
        ;;
esac

case "${1:-}" in
    install)
        if [[ ! -r "$SOURCE" ]]; then
            printf 'Italian catalog not found: %s\n' "$SOURCE" >&2
            exit 1
        fi
        install -Dm644 "$SOURCE" "$TARGET"
        printf 'Installed Italian catalog: %s\n' "$TARGET"
        ;;
    remove)
        rm -f -- "$TARGET"
        printf 'Removed Italian catalog: %s\n' "$TARGET"
        ;;
    *)
        printf 'Usage: %s {install|remove}\n' "$0" >&2
        exit 2
        ;;
esac
