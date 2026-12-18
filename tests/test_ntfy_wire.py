import json
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DISPLAY = ROOT / "components/bdgs/display"
NTFY_SERVER_MESSAGE_BYTES = 4096  # longer text becomes an attachment at ntfy
HIDDEN = "1 Gelände einer ausgeblendeten Geländeart nicht bewertet."


def strict(pairs):
    keys = [key for key, _ in pairs]
    assert len(keys) == len(set(keys)), keys
    return dict(pairs)


class NtfyWireTest(unittest.TestCase):
    """The request bodies of "Fluggelände heute", read like the ntfy server
    reads them: strict UTF-8, strict JSON, the message size limit. Not covered:
    the ESP HTTP client that sends these bytes, and a real ntfy server."""

    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory() as directory:
            executable = Path(directory) / "wire"
            sources = ["ntfy_service.cpp", "favorite_watch.cpp", "ntfy_model.cpp",
                       "display_model.cpp", "forecast_model.cpp", "widget_model.cpp",
                       "ogn_model.cpp", "sites_model.cpp", "sites_report.cpp"]
            subprocess.run([
                "g++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-I", str(DISPLAY),
                str(ROOT / "tests/ntfy_wire_dump.cpp"), *[str(DISPLAY / s) for s in sources],
                "-o", str(executable)], check=True)
            output = subprocess.run([str(executable)], check=True, capture_output=True,
                                    timeout=120).stdout.decode("ascii")
        cls.scenarios = []
        for line in output.splitlines():
            if line == "S":
                cls.scenarios.append({"B": [], "P": [], "E": []})
                continue
            kind, _, payload = line.partition(" ")
            cls.scenarios[-1][kind].append(bytes.fromhex(payload))

    def received(self, scenario):
        """The message texts as a subscriber gets them, in order."""
        self.assertEqual(scenario["E"], [])
        texts = []
        for body in scenario["P"]:
            document = json.loads(body.decode("utf-8", errors="strict"), object_pairs_hook=strict)
            self.assertEqual(set(document), {"topic", "title", "message", "tags"})
            self.assertEqual(document["topic"], "thema")
            self.assertEqual(document["title"], "Bodenstation: Fluggelände heute")
            self.assertEqual(document["tags"], ["breezegs-reply"])
            message = document["message"]
            self.assertLessEqual(len(message.encode("utf-8")), NTFY_SERVER_MESSAGE_BYTES)
            self.assertNotIn("\ufffd", message)
            # ntfy trims the message; nothing of ours may depend on outer blanks.
            self.assertEqual(message, message.strip())
            texts.append(message)
        return texts

    def test_short_answer_ends_with_the_complete_note(self):
        for index, passing in ((0, "0 von 21"), (1, "1 von 21")):
            scenario = self.scenarios[index]
            blocks = [block.decode("utf-8") for block in scenario["B"]]
            texts = self.received(scenario)
            self.assertEqual(len(texts), 1)
            self.assertEqual(texts[0], "\n\n".join(blocks))
            self.assertIn(passing, texts[0])
            self.assertTrue(texts[0].endswith("Hinweise:\n" + HIDDEN) or
                            texts[0].endswith("\n" + HIDDEN), texts[0][-200:])
        # Escaped characters of a site name arrive as they are stored.
        self.assertIn('Bräuhang "Süd" \\ Gipfel (', self.received(self.scenarios[1])[0] +
                      "".join(self.received(self.scenarios[2])))

    def test_long_answer_with_emoji_arrives_complete_in_numbered_parts(self):
        scenario = self.scenarios[2]
        blocks = [block.decode("utf-8") for block in scenario["B"]]
        texts = self.received(scenario)
        self.assertGreater(len(texts), 2)
        rebuilt = []
        for number, text in enumerate(texts, 1):
            head, _, rest = text.partition("\n")
            self.assertEqual(head, "Teil %d/%d" % (number, len(texts)))
            rebuilt.append(rest)
        # Parts are cut between blocks only here: joined again they are the report.
        self.assertEqual("\n\n".join(rebuilt), "\n\n".join(blocks))
        self.assertTrue(texts[-1].endswith("Hinweise:\n" + HIDDEN))
        for symbol in ("☀️", "🌤️", "⛅", "☁️", "🌫️", "🌧️", "🌨️", "🌦️", "⛈️", "❓"):
            self.assertIn(symbol, "".join(texts))


if __name__ == "__main__":
    unittest.main()
