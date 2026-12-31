#!/usr/bin/env python3
"""Stage and validate, then use the reusable confirmed uninstaller before install."""
from pathlib import Path
import json,shutil,subprocess,tempfile
import rumble_installation as core
from uninstall_rumble import plan,confirm_and_remove
ROOT=Path(__file__).resolve().parent

def main():
    import sys
    if '--inspect' in sys.argv:print(json.dumps(plan(),indent=2));return
    if core.hosts():raise RuntimeError('Save and close Ableton/other hosts first. No installation changed.')
    sources=[ROOT/'Binaries/RUMBLE.component',ROOT/'Binaries/RUMBLE.vst3']
    destinations=[core.FOLDERS[0]/'RUMBLE.component',core.FOLDERS[1]/'RUMBLE.vst3']
    for source in sources:
        if not core.identity(source) or core.info(source).get('CFBundleShortVersionString')!=core.VERSION:raise RuntimeError('Source identity/version mismatch: '+str(source))
    before=plan();verified={Path(i['path']) for i in before['targets']}
    for target in destinations:
        if target.exists() and target not in verified:raise RuntimeError('Unidentified target left untouched: '+str(target))
    with tempfile.TemporaryDirectory(prefix='rumble-install-',dir='/private/tmp') as temp:
        for source in sources:
            stage=Path(temp)/source.name;core.copy_bundle(source,stage)
            subprocess.run(['/usr/bin/xattr','-cr',str(stage)],check=True)
            subprocess.run(['/usr/bin/codesign','--force','--deep','--sign','-',str(stage)],check=True)
            subprocess.run(['/usr/bin/codesign','--verify','--deep','--strict',str(stage)],check=True)
        cleanup=confirm_and_remove(before)
        if cleanup.get('cancelled') or cleanup['failed']:raise RuntimeError('Installation stopped; cleanup cancelled or incomplete. See reports/uninstall-latest.json.')
        report={'version':core.VERSION,'displayName':'RUMBLE v'+core.VERSION,'cleanup':cleanup,'installed':[]}
        for source,target in zip(sources,destinations):
            if core.hosts():raise RuntimeError('A host started during installation; quit it before continuing.')
            if target.exists():raise RuntimeError('A target appeared after cleanup; left untouched: '+str(target))
            target.parent.mkdir(parents=True,exist_ok=True);core.copy_bundle(Path(temp)/source.name,target)
            subprocess.run(['/usr/bin/xattr','-cr',str(target)],check=True)
            subprocess.run(['/usr/bin/codesign','--force','--deep','--sign','-',str(target)],check=True)
            subprocess.run(['/usr/bin/codesign','--verify','--deep','--strict',str(target)],check=True)
            if not core.identity(target) or core.info(target).get('CFBundleShortVersionString')!=core.VERSION:raise RuntimeError('Installed verification failed: '+str(target))
            report['installed'].append(str(target))
        (ROOT/'reports').mkdir(exist_ok=True);(ROOT/'reports/install-latest.json').write_text(json.dumps(report,indent=2))
        print(json.dumps(report,indent=2));print('Restart Live and rescan Plug-Ins. No caches were deleted.')
if __name__=='__main__':
    try:main()
    except (OSError,RuntimeError,EOFError,subprocess.CalledProcessError) as error:raise SystemExit(str(error))
