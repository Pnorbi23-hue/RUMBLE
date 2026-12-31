#!/usr/bin/env python3
"""Run after build-mac.sh. Optional argument: path to libRUMBLE.a."""
import glob, os, shlex, subprocess, sys
from pathlib import Path
root = Path(__file__).resolve().parent.parent
files = glob.glob(str(root / 'Builds/MacOSX/build/RUMBLE.build/Release/RUMBLE - Shared Code.build/Objects-normal/arm64/*common-args.resp'))
rsp = next(p for p in files if 'c++' in Path(p).read_text().split()[0])
archive = sys.argv[1] if len(sys.argv)>1 else str(root/'Binaries/libRUMBLE.a')
args = ['xcrun','clang++',*shlex.split(Path(rsp).read_text()),'-std=c++17','-O2','-DJUCE_DONT_DECLARE_PROJECTINFO=1',str(root/'Tests/HostTests.cpp'),archive,'-o',str(root/'Tests/host-tests')]
for framework in ['Accelerate','AudioToolbox','Cocoa','CoreAudio','CoreAudioKit','CoreMIDI','DiscRecording','Foundation','IOKit','QuartzCore','Security','WebKit','Metal','MetalKit']:
    args += ['-framework',framework]
subprocess.run(args,cwd=root/'Builds/MacOSX',check=True)
subprocess.run([str(root/'Tests/host-tests'),str(root/'Tests/RUMBLE-preview.png')],check=True)
