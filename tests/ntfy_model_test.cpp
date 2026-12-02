#include "ntfy_model.h"
#include <cassert>
#include <cstring>

int main() {
  using namespace flat;
  auto parsed = parseNotice("2.wechsel.Alles Gute Zum Geburtstag");
  assert(parsed.command == NoticeCommand::Message && parsed.alternate);
  assert(parsed.durationMs == 7200000 && parsed.text == "Alles Gute Zum Geburtstag");
  parsed = parseNotice(" 1,5.DAUER.Alles Gute. Noch ein Satz! ");
  assert(parsed.command == NoticeCommand::Message && !parsed.alternate);
  assert(parsed.durationMs == 5400000 && parsed.text == "Alles Gute. Noch ein Satz!");
  assert(parseNotice("Stopp").command == NoticeCommand::Stop);
  assert(parseNotice(" HILFE\n").command == NoticeCommand::Help);
  for (const char* invalid : {"0.dauer.Text", "-2.dauer.Text", "1.5.dauer.Text",
       "2.unbekannt.Text", "2.wechsel.", "18446744073709551616.dauer.Text",
       "184467440737095.dauer.Text", "2,.dauer.Text", "1,,5.dauer.Text",
       "1,0000001.dauer.Text", "hello", ".dauer.Text"})
    assert(parseNotice(invalid).command == NoticeCommand::Invalid);
  assert(parseNotice("2.dauer."+std::string(1001, 'a')).command == NoticeCommand::Invalid);
  assert(parseNotice(std::string("2.dauer.A\0B", 11)).command == NoticeCommand::Invalid);
  std::string multiline = "Text";
  for (int line = 1; line < 32; ++line) multiline += "\nText";
  assert(parseNotice("2.dauer."+multiline).command == NoticeCommand::Message);
  assert(parseNotice("2.dauer."+multiline+"\nEine Zeile zu viel").command == NoticeCommand::Invalid);
  Notice notice;
  notice.startedMs = 100000;
  notice.durationMs = 60000;
  notice.alternate = true;
  assert(!noticeVisible(notice, 99999));
  assert(noticeVisible(notice, 100000));
  assert(noticeVisible(notice, 114999));
  assert(!noticeVisible(notice, 115000));
  assert(!noticeVisible(notice, 129999));
  assert(noticeVisible(notice, 130000));
  assert(!noticeVisible(notice, 160000));
  notice.alternate = false;
  assert(noticeVisible(notice, 115000) && noticeVisible(notice, 159999));
  notice.durationMs = 0;
  assert(!noticeVisible(notice, 115000));
  const auto lines = noticeLines("Alles Gute\nzum Geburtstag", 12);
  assert(lines.size() == 3 && lines[0] == "Alles Gute" && lines[2] == "Geburtstag");
  assert(validNtfyServer("https://ntfy.sh"));
  assert(validNtfyServer("https://example.org:8443/ntfy"));
  for (const char* invalid : {"http://ntfy.sh", "https://ntfy.sh/", "https://u:p@ntfy.sh",
       "https://ntfy.sh?token=abc", "https://ntfy.sh/#test", "https://ntfy.sh/../x"})
    assert(!validNtfyServer(invalid));
  assert(validNtfyTopic("Bodenstation_123-test"));
  assert(!validNtfyTopic("") && !validNtfyTopic("thema/weiter") &&
         !validNtfyTopic("thema?since=all") && !validNtfyTopic("thema mit leerzeichen"));
}
