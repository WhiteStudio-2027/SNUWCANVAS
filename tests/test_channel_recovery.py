from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class ChannelRecoveryTests(unittest.TestCase):
    def test_delete_restore_restart_permissions_and_account_isolation(self):
        compiler = Path('C:/msys64/ucrt64/bin/g++.exe')
        if not compiler.exists():
            self.skipTest('Windows native compiler required')
        (ROOT / '.build').mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(prefix='channel-recovery-', dir=ROOT / '.build') as name:
            folder = Path(name)
            binary = folder / 'recovery.exe'
            build = subprocess.run([
                str(compiler), '-std=c++20', '-O2', '-static', '-municode',
                '-finput-charset=UTF-8', '-I', 'src/native', 'tests/channel_recovery_native.cpp',
                '-o', str(binary.relative_to(ROOT)), '-lole32', '-luuid', '-lbcrypt',
            ], cwd=ROOT, capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=120)
            self.assertEqual(build.returncode, 0, build.stderr)
            result = subprocess.run([str(binary), str(folder / 'workspace')],
                                    capture_output=True, text=True, errors='replace', timeout=25)
            self.assertEqual(result.returncode, 0, result.stderr)


if __name__ == '__main__':
    unittest.main()
