import importlib.util
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("check_stack", ROOT / "scripts/check_stack.py")
check_stack = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(check_stack)


class StackEntryTest(unittest.TestCase):
    def test_namespace_task_is_not_confused_with_its_network_lambda(self):
        graph = check_stack.Graph()
        graph.size = {"task-symbol": 496, "lambda-symbol": 32}
        graph.name = {
            "task-symbol": "void {anonymous}::runForecast(void*)",
            "lambda-symbol": (
                "static constexpr void bd_net_run<{anonymous}::runForecast(void*)::<lambda()> >"
                "({anonymous}::runForecast(void*)::<lambda()>&&, uint32_t)"
                "::<lambda(void*)>::_FUN(void*)"
            ),
        }
        self.assertEqual(graph.find("runForecast"), "task-symbol")

    def test_ambiguous_namespace_tasks_are_not_guessed(self):
        graph = check_stack.Graph()
        graph.size = {"first": 32, "second": 64}
        graph.name = {"first": "void first::run(void*)", "second": "void second::run(void*)"}
        self.assertIsNone(graph.find("run"))

    def test_heltec_heap_measurement_is_not_used_for_psram_xiao(self):
        with tempfile.TemporaryDirectory() as directory:
            config = Path(directory) / "sdkconfig"
            config.write_text('CONFIG_IDF_TARGET="esp32s3"\nCONFIG_SPIRAM=y\n')
            result = subprocess.run(
                [sys.executable, str(ROOT / "scripts/check_memory.py"), directory,
                 "--sdkconfig", str(config)], capture_output=True, text=True,
            )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("heap safety is NOT verified", result.stdout)
        self.assertNotIn("check_memory: ok", result.stdout)
