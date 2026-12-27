#!/usr/bin/env bash
# Prove that a finished AppImage holds nothing of the game disc: every file in it is
# one of those listed here, none is an Xbox executable, and (when the rip is given)
# none has the content of a file of the rip.
#
#   tools/portable/check_package.sh APPIMAGE [RIP]
set -euo pipefail
IMG=$(realpath "$1"); RIP=${2:-}
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
chmod +x "$IMG"
(cd "$T" && "$IMG" --appimage-extract > /dev/null)
cd "$T/squashfs-root"
find . ! -type d -printf '%P\n' | sort > "$T/files"

unknown=$(grep -vxE 'AppRun|\.DirIcon|ssx3-recomp\.(desktop|svg)|recomplauncher\.json|usr/bin/(launcher|ssx3_recomp|ssx3_recomp_ntsc|keys\.example\.ini)|usr/lib/libSDL2(_ttf)?-2\.0\.so\.0|usr/hd-textures/([0-9a-f]+-)+[0-9a-f]+\.dds|usr/hd-textures/(ssx3_map|README)\.txt|usr/share/doc/ssx3-recomp/((LICENSE|README)|licenses/[A-Za-z0-9_-]+)\.txt' "$T/files" || true)
[ -z "$unknown" ] || { echo "not on the list of what the package may hold:" >&2; echo "$unknown" >&2; exit 1; }
while read -r f; do
    if [ "$(head -c 4 "$f" | tr -d '\0')" = XBEH ]; then echo "an Xbox executable: $f" >&2; exit 1; fi
done < "$T/files"
n=$(wc -l < "$T/files")
if [ -n "$RIP" ] && [ -f "$RIP/default.xbe" ]; then
    # by size first: only equal sizes are worth hashing
    find -L "$RIP" -type f -size +0 -printf '%s\t%p\n' | sort > "$T/rip"
    find . -type f -size +0 -printf '%s\t%p\n' | sort > "$T/pkg"
    join -t "$(printf '\t')" -j 1 "$T/pkg" "$T/rip" > "$T/pairs"
    while IFS="$(printf '\t')" read -r _ p r; do
        if cmp -s "$p" "$r"; then echo "a file of the disc: $p = $r" >&2; exit 1; fi
    done < "$T/pairs"
    echo "checked: $n files, all on the list, none is one of the $(wc -l < "$T/rip") files of the rip"
else
    echo "checked: $n files, all on the list (no rip given to compare with)"
fi
