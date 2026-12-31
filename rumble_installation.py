#!/usr/bin/env python3
"""Install only the positively identified NoLimit RUMBLE AU/VST3, without sudo."""
from pathlib import Path
import argparse, datetime, json, os, plistlib, re, shutil, subprocess, tempfile, zipfile

BUNDLE_ID='com.nolimitplugins.rumble'
VST_CID='ABCDEF019182FAEB4E4F4C49526D4231'
VERSION=(Path(__file__).resolve().parent/'VERSION').read_text().strip()
ROOT=Path(__file__).resolve().parent
FOLDERS=[Path.home()/'Library/Audio/Plug-Ins/Components',Path.home()/'Library/Audio/Plug-Ins/VST3',Path('/Library/Audio/Plug-Ins/Components'),Path('/Library/Audio/Plug-Ins/VST3')]

def info(path):
    try:return plistlib.loads((path/'Contents/Info.plist').read_bytes())
    except (OSError,ValueError):return {}

def identity(path):
    p=info(path)
    if path.is_symlink() or (path/'Contents').is_symlink() or p.get('CFBundleIdentifier')!=BUNDLE_ID or p.get('CFBundleExecutable')!='RUMBLE':return False
    if 'AudioComponents' in p:
        return any(a.get('manufacturer')=='NOLI' and a.get('subtype')=='RmB1' and a.get('type')=='aufx' and a.get('factoryFunction')=='RUMBLEAUFactory' for a in p['AudioComponents'])
    try:return VST_CID in (path/'Contents/Resources/moduleinfo.json').read_text()
    except OSError:return False

def scan():
    found=[];unknown=[]
    for folder in FOLDERS:
        if not folder.is_dir():continue
        for directory,dirs,_ in os.walk(folder,followlinks=False):
            p=Path(directory)
            if (p/'Contents/Info.plist').is_file():
                if identity(p):found.append(p)
                elif 'rumble' in p.name.lower() or info(p).get('CFBundleIdentifier')==BUNDLE_ID:unknown.append(str(p))
                dirs[:]=[]
    return found,unknown

def copy_bundle(source,target):
    for directory,dirs,files in os.walk(source):
        rel=Path(directory).relative_to(source);out=target/rel;out.mkdir(parents=True,exist_ok=True)
        dirs[:]=[d for d in dirs if not d.startswith('._')]
        for name in files:
            if name.startswith('._') or name=='.DS_Store':continue
            a=Path(directory)/name
            if a.is_symlink():raise RuntimeError('Unexpected source symlink: '+str(a))
            b=out/name;shutil.copyfile(a,b);shutil.copymode(a,b)

def hosts():
    result=subprocess.run(['/bin/ps','-ax','-o','comm='],capture_output=True,text=True)
    if result.returncode:raise RuntimeError('Cannot inspect running hosts; no installed files changed.')
    markers=['Ableton Live','Logic Pro.app/','GarageBand.app/','REAPER.app/','AudioPluginHost.app/','RUMBLE.app/']
    return [line.strip() for line in result.stdout.splitlines() if any(m in line for m in markers) and '/MacOS/' in line]


def allowed(path, roots=None):
    path=Path(path).absolute()
    return path.resolve()!=path.parent.resolve() and path.resolve()==path and any(path!=root.resolve() and root.resolve() in path.parents for root in (FOLDERS if roots is None else roots)) and not path.is_symlink()

def fingerprint(path):
    import hashlib
    metadata=info(path)
    return (metadata.get('CFBundleIdentifier'),metadata.get('CFBundleShortVersionString'),hashlib.sha256((path/'Contents/MacOS/RUMBLE').read_bytes()).hexdigest())

def writable_bundle(path):
    return os.access(path.parent,os.W_OK) and all(os.access(Path(d),os.W_OK) for d,_,_ in os.walk(path))

def source_digest():
    import hashlib
    files=[p for p in (ROOT/'Source').rglob('*') if p.suffix in ['.h','.cpp'] and p.name!='BuildVersion.h']
    files += [ROOT/n for n in ['VERSION','CMakeLists.txt','config/RUMBLE.jucer.in','build-mac.sh','tools/prepare_build.py']]
    digest=hashlib.sha256()
    for p in sorted(files):digest.update(str(p.relative_to(ROOT)).encode());digest.update(p.read_bytes())
    return digest.hexdigest()

def binary_hashes():
    import hashlib
    return {name:hashlib.sha256((ROOT/'Binaries'/name/'Contents/MacOS/RUMBLE').read_bytes()).hexdigest() for name in ['RUMBLE.component','RUMBLE.vst3','RUMBLE.app']}

def remove_tree(path):
    # exFAT may remove a ._ sidecar automatically when its data file is unlinked.
    # Ignore only a disappeared entry, never permissions or other errors.
    def onerror(function,name,error):
        if not isinstance(error[1],FileNotFoundError):raise error[1]
    shutil.rmtree(path,onerror=onerror)
