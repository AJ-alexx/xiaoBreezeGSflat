import json
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class DisplayWebTest(unittest.TestCase):
    def test_display_payload_authentication_and_utf8_limits(self):
        source = (ROOT / "www/app.js").read_text()
        functions = source[source.index("const DISPLAY_FIELDS"):
                           source.index("function writeField")]
        send = source[source.index("function send(obj)"):
                      source.index("function setConnected")]
        script = r'''
const assert = require("node:assert/strict");
const vm = require("node:vm");
const fields = {
  displayEnabled: { type: 'checkbox', checked: false },
  displayFavorites: {},
  saveDisplayBtn: { addEventListener: (_, callback) => { save = callback; } },
};
for (let i = 1; i <= 6; i++) {
  fields[`displayFavorite${i}`] = { value: `FANET:00000${i}` };
  fields[`displayLabel${i}`] = { value: `Pilot ${i}` };
}
let save;
const messages = [], errors = [];
const context = {
  TextEncoder, $: key => fields[key], connected: true,
  unlocked: () => true, openAuth: () => { throw Error('unexpected auth prompt'); },
  toast: message => errors.push(message),
  state: { config: null }, auth: { token: 'test-session-token' },
  WebSocket: { OPEN: 1 },
  ws: { readyState: 1, send: text => messages.push(JSON.parse(text)) },
};
vm.createContext(context);
vm.runInContext(SOURCE, context);
save();
assert.equal(messages.length, 1);
assert.equal(messages[0].cmd, 'save_display');
assert.equal(messages[0].displayEnabled, false);
assert.equal(messages[0].auth, 'test-session-token');
assert.equal(Object.keys(messages[0]).length, 15);
for (let i = 1; i <= 6; i++) {
  assert.equal(messages[0][`displayFavorite${i}`], `FANET:00000${i}`);
  assert.equal(messages[0][`displayLabel${i}`], `Pilot ${i}`);
}
fields.displayFavorite1.value = 'ä'.repeat(25);
save();
assert.equal(messages.length, 1);
assert.equal(errors.length, 1);
fields.displayFavorite1.value = 'a'.repeat(48);
fields.displayLabel1.value = 'ü'.repeat(17);
save();
assert.equal(messages.length, 1);
assert.equal(errors.length, 2);
fields.displayLabel1.value = 'ü'.repeat(16);
fields.displayEnabled.checked = true;
save();
assert.equal(messages.length, 2);
assert.equal(messages[1].displayEnabled, true);
context.connected = false;
save();
assert.equal(messages.length, 2);
assert.equal(errors.length, 3);
'''
        subprocess.run(["node", "-e",
                        "const SOURCE = " + json.dumps(send + functions) + ";\n" + script],
                       check=True)


if __name__ == "__main__":
    unittest.main()
