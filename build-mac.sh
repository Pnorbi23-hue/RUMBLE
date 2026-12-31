#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
rumble_juce="${JUCE_PATH:-$HOME/Downloads/JUCE}"
export JUCE_PATH="$rumble_juce"
python3 tools/prepare_build.py
"$rumble_juce/Projucer.app/Contents/MacOS/Projucer" --resave RUMBLE.jucer --fix-missing-dependencies
rumble_build_dir="$(mktemp -d /private/tmp/rumble-build.XXXXXX)"
xcodebuild -project Builds/MacOSX/RUMBLE.xcodeproj -configuration Release -target 'RUMBLE - All' -jobs 4 ARCHS=arm64 ONLY_ACTIVE_ARCH=YES MACOSX_DEPLOYMENT_TARGET=12.0 CODE_SIGNING_ALLOWED=NO CONFIGURATION_BUILD_DIR="$rumble_build_dir" build
mkdir -p Binaries reports
printf '%s\n' "$rumble_build_dir" > reports/build-directory.txt
# Sign local native bundles before copying to an external/exFAT source volume.
for rumble_product in RUMBLE.component RUMBLE.vst3 RUMBLE.app; do
    codesign --force --deep --sign - "$rumble_build_dir/$rumble_product"
    codesign --verify --deep --strict "$rumble_build_dir/$rumble_product"
done
export RUMBLE_BUILD_DIRECTORY="$rumble_build_dir"
python3 - <<'COPY_NATIVE'
from pathlib import Path
import os,shutil
from rumble_installation import copy_bundle,remove_tree
source=Path(os.environ['RUMBLE_BUILD_DIRECTORY'])
for name in ['RUMBLE.component','RUMBLE.vst3','RUMBLE.app']:
    target=Path('Binaries')/name
    if target.exists():remove_tree(target)  # exact generated build product, never installed files
    copy_bundle(source/name,target)
shutil.copyfile(source/'libRUMBLE.a',Path('Binaries/libRUMBLE.a'))
COPY_NATIVE
clang++ -std=c++17 -O2 Tests/DSPTests.cpp -o Tests/dsp-tests
Tests/dsp-tests

clang++ -std=c++17 -O2 Tests/V15Tests.cpp -o Tests/v15-tests
Tests/v15-tests

clang++ -std=c++17 -O2 -pthread Tests/ScopeTests.cpp -o Tests/scope-tests
Tests/scope-tests
clang++ -std=c++17 -O2 -fsanitize=address,undefined Tests/SizeTests.cpp -o Tests/size-tests
Tests/size-tests
