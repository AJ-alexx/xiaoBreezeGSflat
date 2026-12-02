#include "ntfy_model.h"

#include <ctype.h>
#include <limits>
#include <string.h>

namespace flat {
namespace {
std::string trim(const std::string& text) {
  const size_t first = text.find_first_not_of(" \t\r\n");
  return first == std::string::npos ? "" :
      text.substr(first, text.find_last_not_of(" \t\r\n")-first+1);
}
std::string lower(std::string text) {
  for (char& c : text) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
  return text;
}
}

ParsedNotice parseNotice(const std::string& input) {
  ParsedNotice result;
  const std::string text = trim(input);
  const std::string command = lower(text);
  if (command == "stopp") { result.command = NoticeCommand::Stop; return result; }
  if (command == "hilfe") { result.command = NoticeCommand::Help; return result; }
  result.error = "Ungueltiger Befehl. Sende Hilfe fuer Beispiele.";
  const size_t first = text.find('.'), second = text.find('.', first == std::string::npos ? 0 : first+1);
  if (first == std::string::npos || second == std::string::npos) return result;
  const std::string hours = trim(text.substr(0, first));
  const std::string mode = lower(trim(text.substr(first+1, second-first-1)));
  if (mode != "wechsel" && mode != "dauer") return result;
  uint64_t whole = 0, fraction = 0, divisor = 1;
  bool decimal = false, digit = false;
  for (const char c : hours) {
    if (c == ',' && !decimal && digit) { decimal = true; digit = false; continue; }
    if (c < '0' || c > '9') return result;
    digit = true;
    uint64_t& value = decimal ? fraction : whole;
    if (value > (std::numeric_limits<uint64_t>::max()-(c-'0'))/10) return result;
    value = value*10+c-'0';
    if (decimal) {
      if (divisor >= 1000000) return result;
      divisor *= 10;
    }
  }
  if (!digit || whole > std::numeric_limits<uint64_t>::max()/3600000) return result;
  const uint64_t extra = fraction*3600000/divisor;
  if (whole*3600000 > std::numeric_limits<uint64_t>::max()-extra) return result;
  result.durationMs = whole*3600000+extra;
  if (result.durationMs < 1000) return result;
  result.text = trim(text.substr(second+1));
  if (result.text.empty() || result.text.size() > NTFY_TEXT_BYTES) {
    result.error = "Text fehlt oder ist zu lang (maximal 1000 UTF-8-Bytes).";
    return result;
  }
  for (const unsigned char c : result.text) {
    if (c < 32 && c != '\n' && c != '\r' && c != '\t') {
      result.error = "Text enthaelt nicht darstellbare Steuerzeichen.";
      return result;
    }
  }
  if (noticeLines(result.text.c_str(), 120).size() > 32) {
    result.error = "Text enthaelt zu viele Zeilen. Bitte kuerzen.";
    return result;
  }
  result.command = NoticeCommand::Message;
  result.alternate = mode == "wechsel";
  result.error.clear();
  return result;
}

bool noticeVisible(const Notice& notice, uint64_t nowMs) {
  if (!notice.durationMs || nowMs < notice.startedMs ||
      nowMs-notice.startedMs >= notice.durationMs) return false;
  return !notice.alternate || ((nowMs-notice.startedMs)/NTFY_ALTERNATE_MS)%2 == 0;
}

std::vector<std::string> noticeLines(const char* text, size_t columns) {
  std::vector<std::string> lines;
  if (!columns) return lines;
  std::string line, word;
  const auto flushWord = [&]() {
    if (word.empty()) return;
    if (!line.empty() && line.size()+1+word.size() > columns) {
      lines.push_back(line); line.clear();
    }
    while (word.size() > columns) {
      if (!line.empty()) { lines.push_back(line); line.clear(); }
      lines.push_back(word.substr(0, columns)); word.erase(0, columns);
    }
    if (!word.empty()) {
      if (!line.empty()) line += ' ';
      line += word;
    }
    word.clear();
  };
  for (const char* p = text; *p; ++p) {
    if (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
      flushWord();
      if (*p == '\n') { lines.push_back(line); line.clear(); }
    } else word += *p;
  }
  flushWord();
  if (!line.empty()) lines.push_back(line);
  return lines;
}

bool validNtfyServer(const char* server) {
  const size_t size = strlen(server);
  if (size < 9 || size > 192 || strncmp(server, "https://", 8) ||
      server[size-1] == '/' || !isalnum(static_cast<unsigned char>(server[8]))) return false;
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(server+8); *p; ++p)
    if (!isalnum(*p) && !strchr(".-_:/" , *p)) return false;
  return !strstr(server+8, "//") && !strstr(server+8, "..");
}

bool validNtfyTopic(const char* topic) {
  const size_t size = strlen(topic);
  if (!size || size > 64) return false;
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(topic); *p; ++p)
    if (!isalnum(*p) && *p != '-' && *p != '_') return false;
  return true;
}

const char* ntfyHelp() {
  return "Befehle:\n2.wechsel.Alles Gute Zum Geburtstag\n"
      "Zeigt den Text 2 Stunden lang, jeweils 15 Sekunden im Wechsel mit der normalen Ansicht.\n"
      "1,5.dauer.Dein Text\nZeigt nur diesen Text fuer 1,5 Stunden.\n"
      "Stopp: Nachricht beenden und normale Ansicht zeigen.\n"
      "Hilfe: diese Anleitung.\nDezimalstunden mit Komma schreiben. "
      "Neue Textbefehle ersetzen die vorherige Nachricht. Maximal 1000 UTF-8-Bytes Text. "
      "Ein Neustart beendet die Nachricht.";
}

}
