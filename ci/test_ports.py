import hashlib
from pathlib import Path
import tempfile
import unittest
from ports import choose, stage


class PortTests(unittest.TestCase):
    def test_catalog(self):
        self.assertEqual(choose("https://github.com/ibuhs/Halo4iOS.git"),choose("Halo 4"))
        self.assertEqual(choose("AssassinsCreed3iOS")["files"][0]["path"],"scimitar_final.xex")
        self.assertEqual(choose("Battle4iOS")["disc"],"2")
        self.assertEqual(choose("Battle4iOS")["files"][0]["path"],"Default.xex")
        self.assertEqual(choose("WatchDogsiOS")["files"][0]["path"],"game.xex")
        self.assertRaises(ValueError, choose, "https://github.com/other/Halo4iOS")

    def test_modules(self):
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            game = choose("HaloReachiOS")
            for f in game["files"]:
                asset = folder / Path(f["path"]).name
                asset.write_bytes(b"test")
                f["sha256"] = hashlib.sha256(b"test").hexdigest()
            out = folder / "out"
            stage(game, folder, out)
            self.assertEqual((out / "waves/q10.dll").read_bytes(),b"test")
            asset.write_bytes(b"wrong")
            self.assertRaises(ValueError,stage,game,folder,folder/"bad")
            self.assertFalse((folder/"bad").exists())


if __name__ == "__main__":
    unittest.main()
