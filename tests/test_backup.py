import json
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class BackupTest(unittest.TestCase):
    def test_complete_roundtrip_legacy_merge_acknowledgements_and_failures(self):
        source = (ROOT / "www/app.js").read_text()

        def part(start, end):
            return source[source.index(start):source.index(end, source.index(start))]

        functions = part("const SETTINGS_FIELDS", "let ntfyPending")
        functions += part("const DISPLAY_FIELDS", "let displayPending")
        functions += part("function displayPayload(", "function onDisplayConfig")
        functions += part("function ntfyPayload(", "function writeNtfyConfig")
        functions += part("function nameValid(", "function onConfig")
        functions += part("function settingsPayload(", "// One save for")
        functions += part("const BACKUP_FIELDS", "// --------------------------------------------------------------- consoles --")
        script = r'''
const assert = require('node:assert/strict');
const handlers = {}, fields = {};
const $ = id => fields[id] ||= { value:'', textContent:'', disabled:false,
  addEventListener: (event, fn) => { handlers[id+':'+event] = fn; } };
const state = { config:{} };
let connected = true, locked = false, prompts = 0, rejectCommand = '', corruptReadback = false;
let wifiDisconnect = false;
const unlocked = () => !locked, openAuth = () => { ++prompts; };
const toast = () => {};
const confirm = () => true;
const sent = [], savedGroups = [];
let disk = {}, server = {}, activeSaves = 0;
const send = request => {
  sent.push(structuredClone(request));
  assert.equal(activeSaves, 0, 'next command must wait for the previous acknowledgement');
  if (request.cmd !== 'config') ++activeSaves;
  queueMicrotask(() => {
    if (request.cmd === 'config') {
      const response = { ...server, type:'config', requestId:request.requestId };
      if (corruptReadback && savedGroups.length) response.displayClock = !response.displayClock;
      handleBackupResponse(response);
      return;
    }
    if (rejectCommand === request.cmd) {
      --activeSaves;
      handleBackupResponse({type:'save_result',cmd:request.cmd,requestId:request.requestId,
        ok:false,error:'NVS write failed'});
      return;
    }
    for (const [key,value] of Object.entries(request)) {
      if (BACKUP_FIELDS.includes(key)) server[key] = value;
    }
    disk = structuredClone(server); // simulated persistent NVS, not an optimistic UI update
    savedGroups.push(request.cmd);
    --activeSaves;
    // An unrelated/stale acknowledgement must not complete the current step.
    assert.equal(handleBackupResponse({type:'save_result',cmd:request.cmd,
      requestId:request.requestId+100,ok:true}), false);
    handleBackupResponse({type:'save_result',cmd:request.cmd,requestId:request.requestId,ok:true});
    if (request.cmd === 'save_wifi' && wifiDisconnect) connected = false;
  });
};
SOURCE
async function main() {
  const c = Object.fromEntries([...SETTINGS_FIELDS,...UPDATE_FIELDS].map(f => [f,false]));
  Object.assign(c, {deviceName:'AlpenGS',lat:49.123456,lon:11.456789,elevation:534,
    aprsServer:'aprs.glidernet.org',aprsPort:14580,flarmDutyProfile:2,updateBranch:'stable',
    sleepOffTime:'21:30',sleepOnTime:'06:15',sendAPRS:true,sendBreezedude:true,
    receiveFanet:true,receiveFlarm:true,receiveAdsl:true,sendDiagnostics:true,remoteConfig:true,
    sta_ssid:'Testnetz',sta_password:'test-only-password',ap_ssid:'XIAO-Test',ap_password:'example-only',
    keepAP:false,apAutoOff:true,
    ntfyEnabled:true,ntfyServer:'https://ntfy.sh',ntfyTopic:'test-only',
    ntfyToken:'test-only-token'});
  DISPLAY_FIELDS.forEach(f => { c[f] = true; });
  Object.assign(c, {displayBackground:'alternating',forecastView:1,displayClock:true,
    displayTitle:'Mein Display',widgetRadar:12,widgetInterval:120,widgetGrid:true,widgetForecast:false});
  for (let i=1;i<=6;++i) Object.assign(c, {
    [`displayFavorite${i}`]:`FANET:11000${i}`, [`displayLabel${i}`]:`Pilot ${i}`,
    [`displayOgn${i}`]:true,[`displayOgnId${i}`]:`FNT11000${i}`});
  for (let i=1;i<=12;++i) Object.assign(c, {
    [`widgetId${i}`]:String(47000+i),[`widgetStyle${i}`]:i%4,[`widgetUnit${i}`]:i%3,
    [`widgetMinutes${i}`]:360,[`widgetTimezone${i}`]:'Europe/Berlin'});
  // Example club IDs only; no club is built into the firmware.
  Object.assign(c, {dhvClub1:'12852',dhvLabel1:'Mein Verein',dhvClub2:'-77',dhvLabel2:''});
  // Example site IDs only; no selection is built into the firmware.
  Object.assign(c, {sitesEnabled:true,sitesRadius:30,sitesLimitsConfigured:true,
    sitesMinWind:5,sitesMaxWind:25,sitesMaxGust:40,
    sitesChecked:[305419896],sitesFavorites:[19088743,2309737967]});
  server = structuredClone(c);
  state.config = structuredClone(c);
  const backup = backupData(c);
  assert(!('auth' in backup) && !('tracking' in backup) && !('passHash' in backup));
  assert.equal(backup.widgetId12, '47012');
  assert.equal(backup.displayLabel6, 'Pilot 6');
  assert.equal(backup.dhvClub1, '12852');
  assert.equal(backup.dhvClub2, '-77');
  assert.deepEqual(backup.sitesChecked, [305419896]);
  assert.deepEqual(backup.sitesFavorites, [19088743,2309737967]);
  assert(!('dhvClub3' in backup));
  // A station that cannot report its club settings must not export "no clubs".
  const unavailable = structuredClone(c);
  delete unavailable.dhvClub1;
  assert.throws(() => backupData(unavailable), /dhvClub1/);
  // Full roundtrip includes every persistent public configuration field.
  await restoreBackup(JSON.parse(JSON.stringify(backup)));
  assert.deepEqual(savedGroups,['save_settings','save_display','save_dhv','save_sites','save_ntfy','save_wifi']);
  assert($('importStatus').textContent.includes('NVS gespeichert und zurueckgelesen'));
  server = structuredClone(disk); // reboot, then read the configuration again
  for (const key of BACKUP_FIELDS) assert.deepEqual(server[key],c[key],key);
  assert(sent.every(p => JSON.stringify(p).length < 8192));
  // Old/partial backups preserve all absent newer fields and tokens.
  const legacy = {displayEnabled:false,widgetId1:'w47800',displayFavorite1:'fanet:abc123',
    displayLabel1:'Anderer Pilot',widgetPage1:false};
  savedGroups.length=0;
  await restoreBackup(legacy);
  assert.deepEqual(savedGroups,['save_display']);
  assert.equal(server.displayClock,true);
  assert.equal(server.displayBackground,'alternating');
  assert.equal(server.displayOgn6,true);
  assert.equal(server.widgetId12,'47012');
  assert.equal(server.widgetId1,'47800');
  assert.equal(server.displayFavorite1,'FANET:ABC123');
  assert.equal(server.dhvClub1,'12852'); // backups from before DHV-XC keep the clubs
  assert.equal(server.showAdvertising,true); // absent in old backups keeps the choice
  // Backups from before flat.25 stored the advertising choice as 0/1 under
  // WLAN; it now restores as a display checkbox through save_display.
  savedGroups.length=0;
  await restoreBackup({showAdvertising:0});
  assert.deepEqual(savedGroups,['save_display']);
  assert.equal(server.showAdvertising,false);
  await restoreBackup({showAdvertising:1});
  assert.equal(server.showAdvertising,true);
  savedGroups.length=0;
  await restoreBackup({dhvClub2:' 5 ',dhvLabel2:'Zweiter'});
  assert.deepEqual(savedGroups,['save_dhv']);
  assert.deepEqual([server.dhvClub1,server.dhvLabel1,server.dhvClub2,server.dhvLabel2],
    ['12852','Mein Verein','5','Zweiter']);
  // One club alone is a complete configuration; the second can be switched off again.
  await restoreBackup({dhvClub2:'',dhvLabel2:''});
  assert.deepEqual([server.dhvClub1,server.dhvClub2,server.dhvLabel2],['12852','','']);
  // Partial site backups restore through save_sites and keep absent lists.
  savedGroups.length=0;
  await restoreBackup({sitesChecked:[7],sitesRadius:50});
  assert.deepEqual(savedGroups,['save_sites']);
  assert.equal(server.sitesRadius,50);
  assert.deepEqual(server.sitesChecked,[7]);
  assert.deepEqual(server.sitesFavorites,[19088743,2309737967]);
  await restoreBackup({ntfyTopic:'other-test'});
  assert.equal(server.ntfyToken,'test-only-token');
  await restoreBackup({ntfyToken:''});
  assert.equal(server.ntfyToken,'');
  const before = savedGroups.length;
  for (const invalid of [{displayClock:'true'},{displayClock:true,widgetMinutes12:31},
      {unknown:1},{_backupVersion:999,displayClock:true},[],null,{widgetId1:null},
      {flarmDutyProfile:4},{sta_password:'x'.repeat(64)},{dhvClub1:'Gleitschirmclub'},
      {dhvClub1:12852},{dhvClub1:'12852&x=1'},{dhvClub2:'',dhvLabel2:'Name ohne ID'},
      {dhvClub2:'12852'},{dhvClub3:'7'},{dhvLabel1:'x'.repeat(49)}]) {
    await assert.rejects(restoreBackup(invalid));
    assert.equal(savedGroups.length,before,'validate all groups before any write');
  }
  rejectCommand='save_display';
  await assert.rejects(restoreBackup(backup),/NVS write failed/);
  assert.equal(savedGroups.at(-1),'save_settings'); // no ntfy/WLAN after a failure
  rejectCommand='';
  corruptReadback=true;
  await assert.rejects(restoreBackup({displayClock:true}),/Ruecklesen/);
  corruptReadback=false;
  locked=true;
  const requests=sent.length;
  await handlers['exportBtn:click']();
  assert.equal(prompts,1);
  await assert.rejects(restoreBackup(backup),/entsperren/);
  assert.equal(sent.length,requests);
  locked=false;
  connected=false;
  await assert.rejects(restoreBackup(backup),/Verbinden/);
  connected=true;
  wifiDisconnect=true;
  await assert.rejects(restoreBackup({sta_ssid:'Other-test'}),/bestaetigt/);
  assert(!$('importStatus').textContent.includes('Alle enthaltenen Einstellungen'));
}
main().catch(error => { console.error(error); process.exitCode=1; });
'''
        subprocess.run(["node", "-e", script.replace("SOURCE", functions)], check=True)

    def test_nvs_commit_result_and_reload(self):
        source = (ROOT / "components/bdgs/core/bd_state.cpp").read_text()
        save = source[source.index("bool save_preferences()"):source.index("// Any channel")]
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            test = directory / "persist.cpp"
            test.write_text(r'''
#include <cassert>
#include <cstring>
#include <cstddef>
struct Settings {
  bool autoUpdate=false,batteryPowered=false,solarPowered=false,sleepScheduleEnabled=false;
  int userSetting=0;
} settings;
bool failOpen=false,failWrite=false;
int writes=0,removals=0;
struct Preferences {
  Settings disk;
  bool begin(const char*,bool) { return !failOpen; }
  size_t putBytes(const char*,const void* input,size_t size) {
    ++writes;
    if(failWrite) return 0;
    memcpy(&disk,input,size); return size;
  }
  bool isKey(const char*) { return true; }
  void remove(const char*) { ++removals; }
  void end() {}
} preferences;
void settings_lock() {}
void settings_unlock() {}
#define ESP_LOGE(...) ((void)0)
''' + save + r'''
int main() {
  settings.userSetting=123;
  assert(save_preferences());
  settings=Settings();
  memcpy(&settings,&preferences.disk,sizeof(settings)); // reboot reload
  assert(settings.userSetting==123);
  const int count=writes,removed=removals;
  failOpen=true;
  assert(!save_preferences() && writes==count && removals==removed);
  failOpen=false;failWrite=true;
  assert(!save_preferences() && removals==removed);
}''')
            binary = directory / "persist"
            subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            str(test), "-o", str(binary)], check=True)
            subprocess.run([str(binary)], check=True)
