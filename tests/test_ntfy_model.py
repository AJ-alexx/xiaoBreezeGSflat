import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class NtfyModelTest(unittest.TestCase):
    def test_commands_lifetime_and_display_switching(self):
        with tempfile.TemporaryDirectory() as directory:
            executable = Path(directory) / "ntfy"
            subprocess.run([
                "g++", "-std=c++11", "-Wall", "-Wextra", "-Werror",
                "-I", str(ROOT / "components/bdgs/display"),
                str(ROOT / "tests/ntfy_model_test.cpp"),
                str(ROOT / "components/bdgs/display/ntfy_model.cpp"),
                "-o", str(executable),
            ], check=True)
            subprocess.run([str(executable)], check=True)


    def build(self, directory, name, sources, standard="c++11"):
        display = ROOT / "components/bdgs/display"
        executable = Path(directory) / name
        subprocess.run([
            "g++", "-std=" + standard, "-Wall", "-Wextra", "-Werror", "-I", str(display),
            str(ROOT / "tests" / (name + ".cpp")), *[str(display / source) for source in sources],
            "-o", str(executable),
        ], check=True)
        subprocess.run([str(executable)], check=True, timeout=120)

    def test_launch_site_report_and_message_parts(self):
        with tempfile.TemporaryDirectory() as directory:
            self.build(directory, "sites_report_test", [
                "sites_report.cpp", "sites_model.cpp", "forecast_model.cpp", "ntfy_model.cpp",
            ], "c++17")

    def test_favorite_identity_watch_and_topic_protection(self):
        with tempfile.TemporaryDirectory() as directory:
            self.build(directory, "favorite_watch_test", [
                "favorite_watch.cpp", "ntfy_model.cpp", "display_model.cpp",
                "forecast_model.cpp", "widget_model.cpp", "ogn_model.cpp", "sites_model.cpp",
                "sites_db.cpp",
            ])

    def test_transport_keeps_loop_guard_and_checks_the_topic_without_token(self):
        source = (ROOT / "components/bdgs/net/bd_ntfy.cpp").read_text()
        # Own answers carry the tag and tagged messages are skipped before parsing.
        self.assertIn('response["tags"].to<JsonArray>().add(REPLY_TAG);', source)
        guard = source.index("if (strcmp(tag | \"\", REPLY_TAG) == 0) return;")
        self.assertLess(guard, source.index("flat::parseNotice("))
        # The protection check drops the token and uses the auth endpoint.
        check = source[source.index("flat::TopicProtection checkProtection"):]
        check = check[:check.index("\n}\n")]
        self.assertIn('"/auth"', check)
        self.assertIn("anonymous.token[0] = '\\0';", check)
        self.assertIn("clientFor(anonymous, url)", check)
        self.assertNotIn("clientFor(settings", check)
        # Favourite texts leave only through the notifier, which needs the check.
        self.assertEqual(source.count("favorites.step("), 1)
        self.assertNotIn("favoriteStatusBlocks", source)
        self.assertNotIn("favoriteText", source)
        # No map or geocoding request: the link is text only.
        self.assertNotIn("openstreetmap", source)
        # The new commands never touch the shown notice.
        event = source[source.index("void event("):source.index("bool poll(")]
        self.assertLess(event.index("commands.push_back"), event.index("++notice.revision;"))
