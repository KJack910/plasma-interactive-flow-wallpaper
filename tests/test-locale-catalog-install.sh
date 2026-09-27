#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
DOMAIN="plasma_wallpaper_org.xmbflow.interactive"
SOURCE="$ROOT/package/contents/locale/it/LC_MESSAGES/$DOMAIN.mo"
TMP_ROOT="$(mktemp -d "${TMPDIR:-/tmp}/xmb-locale-test.XXXXXX")"
trap 'rm -rf "$TMP_ROOT"' EXIT

XDG_DATA_HOME="$TMP_ROOT/xdg-data" "$ROOT/scripts/manage-locale-catalog.sh" install
xdg_target="$TMP_ROOT/xdg-data/locale/it/LC_MESSAGES/$DOMAIN.mo"
cmp "$SOURCE" "$xdg_target"
XDG_DATA_HOME="$TMP_ROOT/xdg-data" "$ROOT/scripts/manage-locale-catalog.sh" remove
test ! -e "$xdg_target"

if (cd "$TMP_ROOT" && XDG_DATA_HOME=relative "$ROOT/scripts/manage-locale-catalog.sh" install); then
    printf 'relative XDG_DATA_HOME should be rejected\n' >&2
    exit 1
fi
test ! -e "$TMP_ROOT/relative/locale/it/LC_MESSAGES/$DOMAIN.mo"

env -u XDG_DATA_HOME HOME="$TMP_ROOT/home" "$ROOT/scripts/manage-locale-catalog.sh" install
home_target="$TMP_ROOT/home/.local/share/locale/it/LC_MESSAGES/$DOMAIN.mo"
cmp "$SOURCE" "$home_target"
env -u XDG_DATA_HOME HOME="$TMP_ROOT/home" "$ROOT/scripts/manage-locale-catalog.sh" remove
test ! -e "$home_target"

mock_bin="$TMP_ROOT/mock-bin"
uninstall_home="$TMP_ROOT/uninstall-home"
uninstall_data="$TMP_ROOT/uninstall-data"
plugin_id="org.xmbflow.interactive"
mkdir -p "$mock_bin" "$uninstall_home/.local/share/plasma/wallpapers/$plugin_id"
for command in kpackagetool6 kwriteconfig6 qdbus6 systemctl; do
    printf '#!/usr/bin/env bash\nexit 0\n' > "$mock_bin/$command"
    chmod +x "$mock_bin/$command"
done
XDG_DATA_HOME="$uninstall_data" "$ROOT/scripts/manage-locale-catalog.sh" install
env -u ROOT PATH="$mock_bin:$PATH" HOME="$uninstall_home" XDG_DATA_HOME="$uninstall_data" \
    "$ROOT/scripts/uninstall.sh"
test ! -e "$uninstall_data/locale/it/LC_MESSAGES/$DOMAIN.mo"
test ! -e "$uninstall_home/.local/share/plasma/wallpapers/$plugin_id"

printf 'XDG locale catalog install/remove passed\n'
