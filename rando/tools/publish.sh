#!/bin/sh
# Builds cvx-rando-cli for Linux as one self-contained file (nothing else to install) and puts it,
# with the licence notices, next to recvx: the game then has RANDOM GAME in its title menu.
#
#     rando/tools/publish.sh [folder with recvx]
#
# Needs the .NET 10 SDK. Intermediate files go to ~/.cache, not into the source folder.
set -e
root=$(cd "$(dirname "$0")/.." && pwd)
target=${1:-$HOME/.local/share/recvx-pc/build}
work=${XDG_CACHE_HOME:-$HOME/.cache}/recvx-pc-rando

mkdir -p "$target"
dotnet publish "$root/src/Cvx.Rando.Cli/Cvx.Rando.Cli.csproj" -c Release --self-contained \
    -p:PublishSingleFile=true -p:EnableCompressionInSingleFile=true -p:DebugType=none \
    --artifacts-path "$work" -o "$work/out"

# replaced by a rename: a running copy keeps its own file
cp "$work/out/cvx-rando-cli" "$target/cvx-rando-cli.new"
mv "$target/cvx-rando-cli.new" "$target/cvx-rando-cli"
cat "$root/LICENSE" "$root/THIRD_PARTY_NOTICES.md" > "$target/cvx-rando-notices.txt"
echo "$target/cvx-rando-cli"
