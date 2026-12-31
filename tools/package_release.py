#!/usr/bin/env python3
"""Package a clean, committed native-validated release; always include uninstall."""
from pathlib import Path
import argparse,io,json,shutil,subprocess,tarfile,zipfile,sys
sys.path.insert(0,str(Path(__file__).resolve().parent.parent))
import rumble_installation as core
ROOT=Path(__file__).resolve().parent.parent

def git(*args):return subprocess.check_output(['git','-C',str(ROOT),*args]).decode().strip()
def main():
    ap=argparse.ArgumentParser();ap.add_argument('--output',type=Path,default=ROOT/'release-dist');args=ap.parse_args()
    if git('status','--porcelain'):raise RuntimeError('Commit/review all source changes before packaging')
    version=(ROOT/'VERSION').read_text().strip();record=json.loads((ROOT/'releases'/f'{version}.json').read_text())
    required=['scope-data','size-regression','cleanup-tests','dsp','v15-requirements','processor-gui','native-au','versioned-metadata','installed-identity-name-no-duplicates','auval','installed-audio']
    if record['version']!=version or any(record['checks'].get(k)!='passed' for k in required):raise RuntimeError('Missing passing native release validation')
    if record.get('sourceDigest')!=core.source_digest() or record.get('binarySHA256')!=core.binary_hashes():raise RuntimeError('Sources or binaries changed after validation')
    output=args.output.resolve();output.mkdir(parents=True,exist_ok=True);stage=output/f'RUMBLE-v{version}';stage.mkdir(exist_ok=False)  # never include stale or unrelated files from an earlier package run
    # git archive includes committed source only, never .git, secrets or local caches.
    payload=subprocess.check_output(['git','-C',str(ROOT),'archive','--format=tar','HEAD'])
    with tarfile.open(fileobj=io.BytesIO(payload)) as tar:
        for member in tar.getmembers():
            if member.isfile():
                p=stage/member.name;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(tar.extractfile(member).read());p.chmod(member.mode)
    build=Path((ROOT/'reports/build-directory.txt').read_text().strip())
    for name in ['RUMBLE.component','RUMBLE.vst3','RUMBLE.app']:
        destination=stage/'Binaries'/name
        if destination.exists():shutil.rmtree(destination)
        shutil.copytree(build/name,destination,copy_function=shutil.copyfile)
        (destination/'Contents/MacOS/RUMBLE').chmod(0o755)
    for name in ['VERSION','Uninstall RUMBLE.command','uninstall_rumble.py','rumble_installation.py']:
        if not (stage/name).exists():raise RuntimeError('Mandatory release file missing: '+name)
    shutil.copyfile(ROOT/'Source/BuildVersion.h',stage/'Source/BuildVersion.h')
    for report in ['install-latest.json','uninstall-latest.json','validation.json','auval.txt','installed-audio.txt']:
        p=stage/'reports'/report;p.parent.mkdir(exist_ok=True);shutil.copyfile(ROOT/'reports'/report,p)
    shutil.copyfile(ROOT/'Tests/RUMBLE-preview.png',stage/'RUMBLE-preview.png')
    (stage/'RELEASE-COMMIT.txt').write_text(git('rev-parse','HEAD')+'\n')
    archive=output/f'RUMBLE-v{version}-AppleSilicon.zip'
    with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        for p in stage.rglob('*'):
            if p.is_file():z.write(p,Path('RUMBLE')/p.relative_to(stage))
    with zipfile.ZipFile(archive) as z:
        if z.testzip():raise RuntimeError('Release ZIP integrity failed')
    print(archive)
if __name__=='__main__':main()
