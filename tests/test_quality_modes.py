from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]


class QualityModeTests(unittest.TestCase):
    def test_wire_format_model_isolation_and_no_settings_mutation(self):
        compiler=Path('C:/msys64/ucrt64/bin/g++.exe')
        if not compiler.exists():self.skipTest('Native compiler required')
        (ROOT/'.build').mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(prefix='quality-',dir=ROOT/'.build') as name:
            folder=Path(name);binary=folder/'quality.exe'
            result=subprocess.run([str(compiler),'-std=c++20','-O2','-static','-municode','-finput-charset=UTF-8',
                                   '-I','src/native','tests/quality_modes_native.cpp','-o',str(binary),
                                   '-lole32','-luuid','-lbcrypt'],cwd=ROOT,capture_output=True,text=True,errors='replace',timeout=120)
            self.assertEqual(result.returncode,0,result.stderr)
            result=subprocess.run([str(binary),str(folder)],capture_output=True,text=True,errors='replace',timeout=15)
            self.assertEqual(result.returncode,0,result.stderr)
