#!/usr/bin/env bash
# Sets up direnv for foxy_server on Debian/Ubuntu (WSL). Safe to run again:
# existing files are never overwritten.
#
# Usage: setup-direnv.sh
set -euo pipefail

root="$HOME/projects/foxy_server"
repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
env_file="$HOME/.config/foxy_server/env"
toml="$HOME/.config/direnv/direnv.toml"
bashrc="$HOME/.bashrc"

if ! command -v direnv >/dev/null; then
    echo "Installing direnv (sudo will ask for a password)"
    sudo apt-get update
    sudo apt-get install -y direnv
fi

# 1. Hook: direnv runs when you enter a directory.
touch "$bashrc"
if ! grep -Eq '^[^#]*direnv hook bash' "$bashrc"; then
    echo 'command -v direnv >/dev/null && eval "$(direnv hook bash)"' >> "$bashrc"
    echo "1. hook added to $bashrc"
else
    echo "1. hook already in $bashrc"
fi

# 2. Whitelist: no `direnv allow` for anything under $root.
mkdir -p "${toml%/*}"
if [[ ! -e "$toml" && ! -e "${toml%/*}/config.toml" ]]; then
    printf '[whitelist]\nprefix = ["%s/"]\n' "$root" > "$toml"
    echo "2. whitelist written to $toml"
elif grep -qF "\"$root/\"" "$toml" 2>/dev/null; then
    echo "2. whitelist already has $root/"
else
    echo "2. direnv config exists, not changed; add \"$root/\" to [whitelist] prefix yourself" >&2
fi

# 3. Shared env file, read by the repository's .envrc.
if [[ -e "$env_file" ]]; then
    echo "3. $env_file already exists"
else
    mkdir -p "${env_file%/*}"
    install -m 600 "$repo/example.env" "$env_file"
    echo "3. $env_file created from example.env: put real values in it"
fi

if [[ "$repo/" != "$root/"* ]]; then
    echo "Note: $repo is outside $root/, so run \`direnv allow\` there." >&2
fi
echo "Done. Open a new terminal."
