#!/bin/bash
set -euo pipefail
project_dir="$(cd "$(dirname "$0")/.." && pwd)"
engine_root="${UNREAL_ENGINE_ROOT:-/Users/Shared/Epic Games/UE_5.8}"
project="$project_dir/HollowCrown.uproject"
module="$project_dir/Binaries/Mac/libUnrealEditor-HollowCrown.dylib"
editor_modules="$engine_root/Engine/Binaries/Mac/UnrealEditor.modules"
project_modules="$project_dir/Binaries/Mac/UnrealEditor.modules"
# A current native module is enough to play. Rebuild if the engine, project
# descriptor or source changed, even after cleaning Intermediate/Build.
if [[ ! -s "$module" || ! -s "$project_modules" || "$project" -nt "$module" ]] ||
   [[ "$(/usr/bin/plutil -extract BuildId raw "$editor_modules")" != "$(/usr/bin/plutil -extract BuildId raw "$project_modules")" ]] ||
   [[ -n "$(find "$project_dir/Source" -type f \( -name '*.cpp' -o -name '*.h' -o -name '*.cs' \) -newer "$module" -print -quit)" ]]; then
    "$engine_root/Engine/Build/BatchFiles/Mac/Build.sh" HollowCrownEditor Mac Development "$project" -waitmutex -NoHotReloadFromIDE
fi
exec "$engine_root/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$project" /Game/Maps/Crown -game -windowed -ResX=1440 -ResY=900 "$@"
