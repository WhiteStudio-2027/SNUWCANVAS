"""Exercise the actual staging code with a Windows file lock, without opening the app."""
from pathlib import Path
import os
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]


@unittest.skipUnless(os.name=='nt','Windows sharing violations')
class BuildStagingTests(unittest.TestCase):
    def test_locked_target_is_preserved_and_new_build_is_staged(self):
        with tempfile.TemporaryDirectory(dir=ROOT/'.build') as folder:
            root=Path(folder);client=root/'client';(client/'.build').mkdir(parents=True)
            old=root/'SNUWCANVAS.exe';old.write_bytes(b'old executable fixture')
            new=client/'.build/SNUWCANVAS.next.exe';new.write_bytes(b'new executable fixture')
            quote=lambda p:str(p).replace("'","''")
            script=root/'test.ps1'
            script.write_text("""$ErrorActionPreference='Stop'
$env:PSModulePath=Join-Path $PSHOME 'Modules'
[Console]::OutputEncoding=[Text.UTF8Encoding]::new($false)
$clientRoot='%s'
$repoRoot=Split-Path $clientRoot -Parent
$localKeyPath=Join-Path $clientRoot 'absent.der'
$manifest=@{client_version='v0.3.2'}
. '%s'
$text=Get-Content '%s' -Raw -Encoding UTF8
$stage=$text.Substring($text.IndexOf('$candidate ='))
$lock=[System.IO.File]::Open((Join-Path $repoRoot 'SNUWCANVAS.exe'),'Open','Read','Read')
try { & ([scriptblock]::Create($stage)) } finally { $lock.Dispose() }
""" % (quote(client),quote(ROOT/'tools/local_build_signing.ps1'),quote(ROOT/'tools/build_native.ps1')),encoding='utf-8-sig')
            result=subprocess.run(['powershell.exe','-NoProfile','-ExecutionPolicy','Bypass','-File',str(script)],capture_output=True,text=True,encoding='utf-8',timeout=30)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            self.assertIn('locked',result.stdout)
            self.assertIn('Applied to disk: False',result.stdout)
            self.assertEqual(old.read_bytes(),b'old executable fixture')
            staged=list((root/'.updates/local').glob('*.exe'))
            self.assertEqual(len(staged),1)
            self.assertEqual(staged[0].read_bytes(),b'new executable fixture')
