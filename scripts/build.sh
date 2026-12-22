#!/usr/bin/env bash
set -euo pipefail
umask 077
cd "$(dirname "$0")/.."
sha=$(awk '/name: ErgoAstra-Modules/{found=1} found && /revision:/{print $2;exit}' config/west.yml)
[[ $sha =~ ^[a-f0-9]{40}$ ]]
mkdir -p build
exec 9>build/bootstrap.lock
flock 9
modules=build/modules-$sha
if [[ ! -d $modules ]]; then
    tmp=$(mktemp -d build/bootstrap.XXXXXX)
    trap 'rm -rf "$tmp"' EXIT
    git init -q "$tmp"
    git -C "$tmp" fetch -q --depth=1 https://github.com/c1od25/ErgoAstra-Modules.git "$sha"
    git -C "$tmp" checkout -q --detach "$sha"
    mv "$tmp" "$modules"
fi
[[ $(git -C "$modules" rev-parse HEAD) == "$sha" && -z $(git -C "$modules" status --porcelain) ]]
exec python3 -B "$modules/scripts/build.py" ea3 "$@"
