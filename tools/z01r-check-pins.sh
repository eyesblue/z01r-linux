#!/bin/sh
# Check the version pins in the Z01R recipes before publishing to @z01r.
#
# An exact pin (name=version or name~version) is only safe when that exact
# package file is published in @z01r. Packages from the rolling Nura/Alpine
# mirrors are removed when they are rebuilt, and an exact pin on one of them
# breaks image builds and `apk upgrade` on phones. Use name>=version for those.
#
# Usage: z01r-check-pins.sh PMAPORTS_DIR [NEW_APK_FILE...]
#   PMAPORTS_DIR  checkout of the z01r/pmaports branch
#   NEW_APK_FILE  package files about to be published (they count as published)
#
# Checked recipes: every APKBUILD with "z01r" in its directory name, plus every
# APKBUILD whose pkgname is published in @z01r.
set -eu

ports=${1:?usage: $0 PMAPORTS_DIR [NEW_APK_FILE...]}
shift
repo=${Z01R_REPO:-https://eyesblue.github.io/z01r-linux/apk}
arch=${Z01R_ARCH:-aarch64}

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

# "name version" of every published package, plus the files about to be published.
if command -v curl >/dev/null; then fetch='curl -fsSL'; else fetch='wget -qO -'; fi
$fetch "$repo/$arch/APKINDEX.tar.gz" | tar -xzO APKINDEX |
    awk '/^P:/{p=substr($0,3)} /^V:/{print p, substr($0,3)}' > "$tmp/published"
test -s "$tmp/published"
for f in "$@"; do
    b=$(basename "$f" .apk)
    v=$(printf '%s\n' "$b" | sed -E 's/^.*-([^-]+-r[0-9]+)$/\1/')
    printf '%s %s\n' "${b%-"$v"}" "$v" >> "$tmp/published"
done
cut -d' ' -f1 "$tmp/published" | sort -u > "$tmp/names"

# Recipes to check.
find "$ports" -name APKBUILD -not -path '*/.git/*' | sort | while read -r f; do
    rel=${f#"$ports"/}
    pkgname=$(sed -n 's/^pkgname=["'\'']\{0,1\}\([^"'\'' ]*\).*/\1/p' "$f" | head -n1)
    case $rel in
        *z01r*) echo "$f" ;;
        *) [ -n "$pkgname" ] && grep -qFx "$pkgname" "$tmp/names" && echo "$f" ;;
    esac
done > "$tmp/recipes" || true
test -s "$tmp/recipes"

# Print "line token" for every entry of the dependency variables
# (depends, makedepends, _pmb_recommends, install_if, ...), in the main
# recipe and in subpackage functions alike.
deps() {
    awk '
    function take(text,   n, i, t) {
        n = split(text, t, /[[:space:]]+/)
        for (i = 1; i <= n; i++) if (t[i] != "") print NR, t[i]
    }
    {
        line = $0
        if (!inside) {
            if (match(line, /(^|[[:space:];])(depends|depends_dev|makedepends|makedepends_host|makedepends_build|checkdepends|_pmb_recommends|install_if|_pmb_select)\+?="/)) {
                line = substr(line, RSTART + RLENGTH)
                inside = 1
            } else next
        }
        if (index(line, "\"")) { take(substr(line, 1, index(line, "\"") - 1)); inside = 0 }
        else take(line)
    }' "$1"
}

bad=0
checked=0
n=0
while read -r f; do
    rel=${f#"$ports"/}
    n=$((n + 1))
    deps "$f" > "$tmp/deps"
    while read -r line pin; do
        case $pin in
            *'$'* | *'>='* | *'<='* | *'>'* | *'<'*) continue ;;
            *=* | *~*) ;;
            *) continue ;;
        esac
        name=${pin%%[=~]*}
        ver=${pin#*[=~]}
        checked=$((checked + 1))
        grep -qFx "$name $ver" "$tmp/published" && continue
        # name~version accepts any matching version; we only require the name.
        if [ "${pin#*~}" != "$pin" ] && grep -q "^$name " "$tmp/published"; then
            continue
        fi
        echo "ERROR: $rel:$line: $pin is pinned exactly, but $name $ver is not published in @z01r."
        echo "       Use $name>=$ver if it comes from the Nura/Alpine mirrors, or publish that package."
        bad=1
    done < "$tmp/deps"
done < "$tmp/recipes"

if [ "$bad" != 0 ]; then
    echo "FAILED: exact pins on packages that @z01r does not publish ($n recipes, $checked exact pins)."
    exit 1
fi
echo "OK: $checked exact pins in $n recipes all point at packages published in @z01r."
