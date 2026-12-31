#!/usr/bin/env python3
"""Confirmed identity-based AU/VST3 cleanup. Never clears host caches."""
from pathlib import Path
import argparse,datetime,json,os,shutil,subprocess,sys,zipfile
import rumble_installation as core
ROOT=Path(__file__).resolve().parent

def plan():
    found,unknown=core.scan()
    return {'targets':[{'path':str(p),'version':core.info(p).get('CFBundleShortVersionString','unknown'),'fingerprint':list(core.fingerprint(p))} for p in found], 'unidentified':unknown}

def remove_verified(path, expected, roots=None):
    """Small shared removal boundary, tested against wrong IDs and outside paths."""
    path=Path(path)
    if not path.exists():return 'missing'
    if not core.allowed(path,roots) or not core.identity(path):raise RuntimeError('Unverified bundle left untouched: '+str(path))
    if list(core.fingerprint(path))!=list(expected):raise RuntimeError('Bundle changed since confirmation: '+str(path))
    core.remove_tree(path)
    return 'removed'

def system_worker(path,expected):
    # sudo may reach only verified bundles within the two SYSTEM plugin roots.
    return remove_verified(Path(path),expected,core.FOLDERS[2:])

def confirm_and_remove(selected=None):
    selected=plan() if selected is None else selected
    report={'targets':selected['targets'],'unidentified':selected['unidentified'],'removed':[],'missing':[],'failed':[]}
    print('Close Ableton Live and all other plugin hosts before uninstalling RUMBLE.')
    if core.hosts():raise RuntimeError('Hosts are still running; save/quit them and rerun. Nothing removed.')
    print('\nVerified installed bundles to remove:')
    for item in selected['targets']:print('  '+item['path']+'  [v'+item['version']+']')
    for path in selected['unidentified']:print('  LEAVE UNIDENTIFIED: '+path)
    if not selected['targets']:
        print('No confirmed RUMBLE installations found. Nothing to remove.');return report
    if input('\nType REMOVE to remove only the verified bundles above (anything else cancels): ').strip()!='REMOVE':
        print('Cancelled; no installed bundles removed.');report['cancelled']=True;return report
    if core.hosts():raise RuntimeError('A host started while waiting; no bundles removed.')
    reports=ROOT/'reports';reports.mkdir(exist_ok=True)
    archive=reports/('RemovedInstalledBuilds-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S')+'.zip')
    with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
        for index,item in enumerate(selected['targets']):
            path=Path(item['path'])
            if not path.exists():continue
            if not core.allowed(path) or not core.identity(path) or list(core.fingerprint(path))!=item['fingerprint']:
                raise RuntimeError('Target changed or is unverified; cleanup aborted: '+str(path))
            for file in path.rglob('*'):
                if file.is_file():z.write(file,Path(str(index))/path.name/file.relative_to(path))
    report['recoveryArchive']=str(archive)
    for item in selected['targets']:
        path=Path(item['path'])
        try:
            if core.hosts():raise RuntimeError('A host started; remaining installed bundles left untouched.')
            if not path.exists():report['missing'].append(str(path));continue
            if core.writable_bundle(path):result=remove_verified(path,item['fingerprint'])
            elif core.allowed(path,core.FOLDERS[2:]):
                print('Administrator authorization is required only for verified system installation: '+str(path))
                result_code=subprocess.run(['/usr/bin/sudo','--',sys.executable,str(Path(__file__).resolve()),'--system-remove',str(path),'--fingerprint',json.dumps(item['fingerprint'])]).returncode
                if result_code:raise PermissionError('System removal was denied or failed: '+str(path))
                result='removed'
            else:raise PermissionError('User installation is not writable; not escalating: '+str(path))
            report[result].append(str(path));print(result.upper()+': '+str(path))
        except (OSError,RuntimeError) as error:
            report['failed'].append({'path':str(path),'reason':str(error)});print('COULD NOT REMOVE: '+str(path)+' — '+str(error))
    (reports/'uninstall-latest.json').write_text(json.dumps(report,indent=2))
    print('Cleanup complete. Sources, Git history, presets, sessions and caches were not touched.')
    return report

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--inspect',action='store_true');ap.add_argument('--system-remove');ap.add_argument('--fingerprint');args=ap.parse_args()
    if args.system_remove:
        if os.geteuid()!=0:raise PermissionError('System worker requires explicit sudo authorization')
        system_worker(args.system_remove,json.loads(args.fingerprint));return
    if args.inspect:print(json.dumps(plan(),indent=2));return
    report=confirm_and_remove();print(json.dumps(report,indent=2))
    if report.get('failed'):raise SystemExit(1)
if __name__=='__main__':
    try:main()
    except (OSError,RuntimeError,EOFError) as error:raise SystemExit(str(error))
