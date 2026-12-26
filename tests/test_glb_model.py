import json,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class GlbModelTests(unittest.TestCase):
 def test_glb_parse_transform_render_and_errors(self):
  (ROOT/'.build').mkdir(exist_ok=True)
  with tempfile.TemporaryDirectory(dir=ROOT/'.build') as folder:
   process=subprocess.run([str(ROOT.parent/'SNUWCANVAS.exe'),'--glb-test',folder],timeout=60,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
   report=json.loads((Path(folder)/'glb-result.json').read_text(encoding='utf-8'));self.assertEqual(process.returncode,0,report)
   self.assertTrue(report['ok'],report)
if __name__=='__main__':unittest.main()
