"""The setting `arrows`: what the directions move, by the game's ID when it is auto."""
import hashlib
import os
import tempfile
import unittest

from tests.games import built
from tests.n64.test_recomp import RETROCAST, ROM, run


@built(RETROCAST)
@built(ROM, "tests/fetch_test_roms.py --n64")
class TestArrows(unittest.TestCase):
    def test_auto(self):
        with open(ROM, "rb") as f:
            rom = f.read()
        with tempfile.TemporaryDirectory() as d:
            game, state = os.path.join(d, "g.z64"), os.path.join(d, "s.png")

            def pad(game_id, arrows):  # the state holds the pad as the game reads it
                with open(game, "wb") as f:
                    f.write(rom[:0x3b] + game_id + rom[0x3e:])
                r = run(RETROCAST, "--headless", game, "--frames", "3", "--press", "0:80", "--set", "arrows=" + arrows, "--save", state)
                self.assertEqual(r.returncode, 0, r.stderr)
                with open(state, "rb") as f:
                    return hashlib.sha256(f.read()).hexdigest()

            for game_id, same, other in ((b"NK4", "dpad", "stick"), (b"NSM", "stick", "dpad"), (b"\0\0\0", "stick", "dpad")):
                self.assertEqual(pad(game_id, "auto"), pad(game_id, same), game_id)
                self.assertNotEqual(pad(game_id, "auto"), pad(game_id, other), game_id)


if __name__ == "__main__":
    unittest.main()
