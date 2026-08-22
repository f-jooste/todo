#!/usr/bin/env bash
set -euo pipefail

repoDir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
installDir="$HOME/.local/bin"
dataDir="$HOME/.local/share/todo"

mkdir -p "$installDir" "$dataDir"

clang++ -std=c++17 \
  "$repoDir/src/main.cpp" \
  "$repoDir/src/models/TodoStore.cpp" \
  "$repoDir/src/views/TodoView.cpp" \
  "$repoDir/src/controllers/TodoController.cpp" \
  -I"$repoDir/src" \
  -o "$installDir/todo"

if [ -f "$repoDir/data/todos.json" ] && [ ! -f "$dataDir/todos.json" ]; then
  cp "$repoDir/data/todos.json" "$dataDir/todos.json"
fi

echo "Installed: $installDir/todo"
