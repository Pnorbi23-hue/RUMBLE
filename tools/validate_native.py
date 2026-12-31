#!/usr/bin/env python3
"""Record native checks separately from a human Ableton audition."""
from pathlib import Path
import argparse,json,os,plistlib,subprocess,sys
ROOT=Path(__file__).resolve().parent.parent
sys.path.insert(0,str(ROOT));import rumble_installation as core

def run(name,args,checks):
    with (ROOT/'reports'/f'{name}.txt').open('w') as log:
        result=subprocess.run(args,cwd=ROOT,stdout=log,stderr=subprocess.STDOUT)
    checks[name]='passed' if result.returncode==0 else 'failed'
    if result.returncode:raise RuntimeError(name+' failed; see reports/'+name+'.txt')

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--installed',action='store_true');args=ap.parse_args();(ROOT/'reports').mkdir(exist_ok=True)
    checks={};data={'version':core.VERSION,'validationTier':'incomplete','sourceDigest':core.source_digest(),'ableton':'not_tested','checks':checks}
    try:
        run('scope-data',['Tests/scope-tests'],checks)
        run('size-regression',['Tests/size-tests'],checks)
        run('cleanup-tests',[sys.executable,'Tests/InstallationTests.py'],checks)
        run('dsp',['Tests/dsp-tests'],checks);run('v15-requirements',['Tests/v15-tests'],checks)
        run('processor-gui',[sys.executable,'Tests/run-host-tests.py'],checks)
        compile_args=['xcrun','clang++','-std=c++17','-O2','-framework','Cocoa','-framework','AudioToolbox','-framework','CoreFoundation']
        run('compile-au-tests',compile_args+['Tests/AUBundleTests.mm','-o','Tests/au-bundle-tests'],checks)
        run('native-au',['Tests/au-bundle-tests',str(ROOT/'Binaries/RUMBLE.component')],checks)
        for name in ['RUMBLE.component','RUMBLE.vst3','RUMBLE.app']:
            p=ROOT/'Binaries'/name;metadata=plistlib.loads((p/'Contents/Info.plist').read_bytes())
            if metadata.get('CFBundleShortVersionString')!=core.VERSION:raise RuntimeError('Wrong binary version: '+name)
        manifest=(ROOT/'Binaries/RUMBLE.vst3/Contents/Resources/moduleinfo.json').read_text()
        if core.VST_CID not in manifest or 'RUMBLE v'+core.VERSION not in manifest:raise RuntimeError('VST3 identity/name mismatch')
        checks['versioned-metadata']='passed'
        if args.installed:
            found,unknown=core.scan();expected={core.FOLDERS[0]/'RUMBLE.component',core.FOLDERS[1]/'RUMBLE.vst3'}
            if set(found)!=expected or any(core.info(p).get('CFBundleShortVersionString')!=core.VERSION for p in found):raise RuntimeError('Installed duplicates or wrong version')
            au=core.info(core.FOLDERS[0]/'RUMBLE.component')
            if not any(a.get('name')=='NoLimit Plugins: RUMBLE v'+core.VERSION for a in au.get('AudioComponents',[])):raise RuntimeError('Installed AU host-visible name mismatch')
            checks['installed-identity-name-no-duplicates']='passed';data['unidentified']=unknown
            run('auval',['/usr/bin/auval','-v','aufx','RmB1','NOLI'],checks)
            run('compile-installed-tests',compile_args+['Tests/InstalledAudioTests.mm','-o','Tests/installed-audio-tests'],checks)
            run('installed-audio',['Tests/installed-audio-tests'],checks)
        if data['sourceDigest']!=core.source_digest():raise RuntimeError('Build inputs changed during validation')
        data['binarySHA256']=core.binary_hashes();data['validationTier']='native-validated' if args.installed else 'native-build-validated'
    finally:(ROOT/'reports/validation.json').write_text(json.dumps(data,indent=2))
    print(json.dumps(data,indent=2))
if __name__=='__main__':main()
