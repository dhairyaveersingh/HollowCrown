#!/bin/bash
set -euo pipefail
project_dir="$(cd "$(dirname "$0")/.." && pwd)"
engine_root="${UNREAL_ENGINE_ROOT:-/Users/Shared/Epic Games/UE_5.8}"
"$engine_root/Engine/Build/BatchFiles/Mac/Build.sh" HollowCrownEditor Mac Development "$project_dir/HollowCrown.uproject" -waitmutex -NoHotReloadFromIDE
mkdir -p "$project_dir/Saved"
"$engine_root/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$project_dir/HollowCrown.uproject" /Game/Maps/Crown -game -benchmark -seconds=60 -fps=30 -nullrhi -unattended -nosound -CrownSmokeTest -stdout 2>&1 | tee "$project_dir/Saved/GameplayTests.log"
grep -Eq 'CROWN_TEST_RESULT checks=[1-9][0-9]* failures=0' "$project_dir/Saved/GameplayTests.log"
