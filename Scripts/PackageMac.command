#!/bin/bash
set -euo pipefail
project_dir="$(cd "$(dirname "$0")/.." && pwd)"
engine_root="${UNREAL_ENGINE_ROOT:-/Users/Shared/Epic Games/UE_5.8}"
"$engine_root/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$project_dir/HollowCrown.uproject" -noP4 -platform=Mac -clientconfig=Development -build -cook -stage -package -pak -compressed -nodebuginfo -utf8output
staged_app="$project_dir/Saved/StagedBuilds/Mac/HollowCrown.app"
codesign --verify --deep --strict "$staged_app"
printf 'Standalone app: %s\n' "$staged_app"
