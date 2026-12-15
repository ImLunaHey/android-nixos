#!/bin/sh
# Check an actual Nix-generated file and negative cases without a device.
set -eu
test "$#" -eq 2
check=$1
file=$2
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
"$check" "$file"
reject() {
    sed "$1" "$file" > "$d/bad"
    if "$check" "$d/bad" 2>/dev/null; then
        echo "Unexpected layout acceptance for $1" >&2
        exit 1
    fi
}
reject '/^power /d'
reject '/^system /d'
reject '/^0 /d'
reject '/^prompt /d'
reject '/^dots /d'
reject '/^erase /d'
reject 's/^2 /1 /'
reject 's/^1 /power /'
reject 's/^system /erase /'
reject 's/^1 [0-9]*/1 1080/'
reject 's/^1 [0-9]*/1 -1/'
reject 's/^1 [0-9]*/1 99999999999999999999/'
reject '/^1 /p'
reject '1s/1/2/'
reject '/^system /s/|.*/|/'
echo "Layout guard checks passed"
