import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class DisplayWebTest(unittest.TestCase):
    def test_six_favorites_are_saved_separately_and_utf8_limits_are_enforced(self):
        source = (ROOT / "www/app.js").read_text()
        save_display = source[source.index("function saveDisplay()"):
                              source.index("function saveWiFi()")]
        script = r'''
const assert = require("node:assert/strict");
const vm = require("node:vm");
const fields = { displayEnabled: { checked: false } };
for (let i = 1; i <= 6; i++) {
  fields[`displayFavorite${i}`] = { value: ` FANET:00000${i} ` };
  fields[`displayLabel${i}`] = { value: ` Pilot ${i} ` };
}
const messages = [], errors = [];
const context = {
  TextEncoder,
  getEl: key => fields[key],
  wsSend: data => messages.push(JSON.parse(JSON.stringify(data))),
  showToast: error => errors.push(error),
};
vm.createContext(context);
vm.runInContext(SOURCE, context);
vm.runInContext("saveDisplay()", context);
assert.equal(messages.length, 1);
assert.equal(messages[0].cmd, "save_display");
assert.equal(messages[0].displayEnabled, false);
assert.equal(Object.keys(messages[0]).length, 14);
for (let i = 1; i <= 6; i++) {
  assert.equal(messages[0][`displayFavorite${i}`], `FANET:00000${i}`);
  assert.equal(messages[0][`displayLabel${i}`], `Pilot ${i}`);
}
fields.displayFavorite1.value = "ä".repeat(25);
vm.runInContext("saveDisplay()", context);
assert.equal(messages.length, 1);
assert.equal(errors.length, 1);
fields.displayFavorite1.value = "a".repeat(48);
fields.displayLabel1.value = "ü".repeat(17);
vm.runInContext("saveDisplay()", context);
assert.equal(messages.length, 1);
assert.equal(errors.length, 2);
fields.displayLabel1.value = "ü".repeat(16);
fields.displayEnabled.checked = true;
vm.runInContext("saveDisplay()", context);
assert.equal(messages.length, 2);
assert.equal(messages[1].displayEnabled, true);
'''
        subprocess.run(["node", "-e", "const SOURCE = " + repr(save_display) + ";\n" + script],
                       check=True)


if __name__ == "__main__":
    unittest.main()
