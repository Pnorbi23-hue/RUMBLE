#!/usr/bin/env python3
"""Temporary fixture bundles only; no actual installed file is changed."""
from pathlib import Path
import contextlib,io,json,plistlib,sys,tempfile,unittest
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parent.parent))
import rumble_installation as core
import uninstall_rumble as uninstall

class InstallationTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory(prefix='rumble-cleanup-test-',dir='/private/tmp');self.root=Path(self.temp.name)
        self.folders=[self.root/n for n in ['UserComponents','UserVST3','SystemComponents','SystemVST3']]
        for p in self.folders:p.mkdir()
        self.patch=patch.object(core,'FOLDERS',self.folders);self.patch.start()
    def tearDown(self):self.patch.stop();self.temp.cleanup()
    def bundle(self,name,fmt='au',ident=core.BUNDLE_ID):
        p=self.folders[0 if fmt=='au' else 1]/name;(p/'Contents/MacOS').mkdir(parents=True);(p/'Contents/MacOS/RUMBLE').write_bytes(b'test binary')
        data={'CFBundleIdentifier':ident,'CFBundleExecutable':'RUMBLE','CFBundleShortVersionString':'1.0.0'}
        if fmt=='au':data['AudioComponents']=[{'manufacturer':'NOLI','subtype':'RmB1','type':'aufx','factoryFunction':'RUMBLEAUFactory'}]
        else:
            (p/'Contents/Resources').mkdir();(p/'Contents/Resources/moduleinfo.json').write_text('{"CID":"'+core.VST_CID+'"}')
        (p/'Contents/Info.plist').write_bytes(plistlib.dumps(data));return p
    def test_current_and_version_suffixed(self):
        a=self.bundle('RUMBLE.component');b=self.bundle('RUMBLE v0.9.1.vst3','vst3');c=self.bundle('RUMBLE.component.backup-older')
        self.assertEqual(set(core.scan()[0]),{a,b,c})
    def test_wrong_identity_preserved(self):
        p=self.bundle('RUMBLE Other.component',ident='com.other.rumble');self.assertFalse(core.identity(p));self.assertIn(str(p),core.scan()[1])
        with self.assertRaises(RuntimeError):uninstall.remove_verified(p,['wrong'])
        self.assertTrue(p.exists())
    def test_no_name_match_required(self):
        p=self.bundle('PreviousInstalledName.component');self.assertIn(p,core.scan()[0])
    def test_missing_is_graceful(self):self.assertEqual(uninstall.remove_verified(self.folders[0]/'missing.component',[]),'missing')
    def test_changed_fingerprint_refused(self):
        p=self.bundle('RUMBLE.component');before=core.fingerprint(p);(p/'Contents/MacOS/RUMBLE').write_bytes(b'changed')
        with self.assertRaises(RuntimeError):uninstall.remove_verified(p,before)
        self.assertTrue(p.exists())
    def test_outside_roots_and_symlinks_refused(self):
        p=self.bundle('RUMBLE.component');external=self.root/'SourceCopy';p.rename(external)
        with self.assertRaises(RuntimeError):uninstall.remove_verified(external,core.fingerprint(external))
        link=self.folders[0]/'RUMBLE.component';link.symlink_to(external,target_is_directory=True)
        self.assertFalse(core.identity(link));self.assertFalse(core.allowed(link));self.assertFalse(core.allowed(self.folders[0]/'..'/'..'/'anything'))
        self.assertTrue(external.exists())
    def test_cancel_never_removes(self):
        p=self.bundle('RUMBLE.component')
        with patch.object(core,'hosts',return_value=[]),patch('builtins.input',return_value='cancel'),contextlib.redirect_stdout(io.StringIO()):result=uninstall.confirm_and_remove()
        self.assertTrue(result['cancelled']);self.assertTrue(p.exists())
    def test_host_running_refuses(self):
        p=self.bundle('RUMBLE.component')
        with patch.object(core,'hosts',return_value=['Live']):
            with self.assertRaises(RuntimeError):uninstall.confirm_and_remove()
        self.assertTrue(p.exists())
    def test_explicit_confirm_removes_only_verified(self):
        good=self.bundle('RUMBLE.component');other=self.bundle('unrelated.component',ident='com.other')
        with patch.object(core,'hosts',return_value=[]),patch.object(uninstall,'ROOT',self.root/'reports-root'),patch('builtins.input',return_value='REMOVE'),contextlib.redirect_stdout(io.StringIO()):
            (self.root/'reports-root').mkdir();result=uninstall.confirm_and_remove()
        self.assertEqual(result['removed'],[str(good)]);self.assertFalse(good.exists());self.assertTrue(other.exists())
    def test_same_bundle_id_wrong_au_codes_preserved(self):
        p=self.bundle('RUMBLE.component');metadata=core.info(p);metadata['AudioComponents'][0]['subtype']='Other'
        (p/'Contents/Info.plist').write_bytes(plistlib.dumps(metadata));self.assertFalse(core.identity(p));self.assertTrue(p.exists())
    def test_same_bundle_id_wrong_vst_class_preserved(self):
        p=self.bundle('RUMBLE.vst3','vst3');(p/'Contents/Resources/moduleinfo.json').write_text('{"CID":"NOT-THIS-PROJECT"}')
        self.assertFalse(core.identity(p));self.assertTrue(p.exists())
    def test_privileged_worker_refuses_user_or_outside_root(self):
        p=self.bundle('RUMBLE.component')
        with self.assertRaises(RuntimeError):uninstall.system_worker(p,core.fingerprint(p))
        self.assertTrue(p.exists())
    def test_empty_inventory_no_confirmation(self):
        with patch.object(core,'hosts',return_value=[]),patch('builtins.input',side_effect=AssertionError('unexpected prompt')),contextlib.redirect_stdout(io.StringIO()):result=uninstall.confirm_and_remove()
        self.assertEqual(result['removed'],[])
if __name__=='__main__':unittest.main(verbosity=2)
