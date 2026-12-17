#include "ntfy_model.h"

#include <ctype.h>
#include <limits>
#include <stdio.h>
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
// Command words: lower case including the capital umlaut, "ae" spelling
// accepted, any run of blanks is one blank.
std::string commandWords(const std::string& text) {
  std::string words;
  for (size_t i = 0; i < text.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(text[i]);
    if (c == 0xC3 && i+1 < text.size() &&
        (static_cast<unsigned char>(text[i+1]) == 0x84 ||
         static_cast<unsigned char>(text[i+1]) == 0xA4)) {
      words += "ae";
      ++i;
    } else if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
      if (!words.empty() && words[words.size()-1] != ' ') words += ' ';
    } else words += static_cast<char>(tolower(c));
  }
  return trim(words);
}
size_t utf8Cut(const std::string& text, size_t limit) {
  if (text.size() <= limit) return text.size();
  size_t cut = limit;
  while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) --cut;
  return cut;
}
}

ParsedNotice parseNotice(const std::string& input) {
  ParsedNotice result;
  const std::string text = trim(input);
  const std::string command = lower(text);
  if (command == "stopp") { result.command = NoticeCommand::Stop; return result; }
  if (command == "hilfe") { result.command = NoticeCommand::Help; return result; }
  const std::string words = commandWords(text);
  if (words == "fluggelaende heute") { result.command = NoticeCommand::SitesToday; return result; }
  if (words == "fluggelaende morgen") { result.command = NoticeCommand::SitesTomorrow; return result; }
  if (words == "informiere favoriten") { result.command = NoticeCommand::FavoritesInform; return result; }
  // Ends the favourite watch only; the shown message is "Stopp" alone.
  if (words == "favoriten stopp" || words == "favoriten stop") {
    result.command = NoticeCommand::FavoritesStop;
    return result;
  }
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
  return "Befehle der Bodenstation (Gro\xC3\x9F-/Kleinschreibung egal):\n\n"
      "TEXT AUF DEM DISPLAY\n"
      "2.wechsel.Alles Gute Zum Geburtstag\n"
      "Zeigt den Text 2 Stunden lang, jeweils 15 Sekunden im Wechsel mit der normalen Ansicht.\n"
      "1,5.dauer.Dein Text\n"
      "Zeigt nur diesen Text f\xC3\xBCr 1,5 Stunden.\n"
      "Stopp\n"
      "Beendet die Nachricht auf dem Display und zeigt die normale Ansicht. "
      "Die Favoriten-Beobachtung l\xC3\xA4uft weiter.\n"
      "Dezimalstunden mit Komma schreiben. Neue Textbefehle ersetzen die vorherige Nachricht. "
      "Maximal 1000 UTF-8-Bytes Text. Ein Neustart beendet die Nachricht.\n\n"
      "FLUGGEL\xC3\x84NDE\n"
      "Fluggel\xC3\xA4nde heute\n"
      "Fluggel\xC3\xA4nde morgen\n"
      "Nennt die ausgew\xC3\xA4hlten Gel\xC3\xA4nde mit passenden Stunden (09 bis 20 Uhr) aus der "
      "Ortsprognose des jeweiligen Gel\xC3\xA4ndes: Wetter, Windrichtung, Wind in Startplatzh\xC3\xB6he "
      "und Bodenb\xC3\xB6" "e. Passend hei\xC3\x9Ft: Wind, B\xC3\xB6" "en und Startrichtung liegen in den "
      "eingestellten Grenzen, mit \"Regen ber\xC3\xBC" "cksichtigen\" zus\xC3\xA4tzlich ohne gemeldeten "
      "Regen oder Schnee. St\xC3\xBCndliche Modellwerte, keine Flugfreigabe.\n\n"
      "FAVORITEN\n"
      "Informiere Favoriten\n"
      "Nennt die jetzt per Funk oder OGN empfangenen Favoriten mit Zustand, H\xC3\xB6he, Position, "
      "Kartenlink, Quelle und Stand und schaltet die Beobachtung ein: danach kommt eine Nachricht, "
      "wenn ein Favorit auftaucht oder sein Zustand wechselt. Wer nach weniger als 30 Minuten "
      "mit gleichem Zustand wieder auftaucht, wird nicht erneut gemeldet. "
      "Standorte werden nur gesendet, wenn das ntfy-Thema nicht ohne Anmeldung lesbar ist.\n"
      "Favoriten stopp\n"
      "Schaltet nur die Favoriten-Beobachtung aus. Auch ein Neustart oder das Speichern der "
      "ntfy-Einstellungen beendet sie.\n\n"
      "Hilfe\n"
      "Diese Anleitung.";
}

TopicProtection topicProtection(int anonymousHttpStatus, bool tokenSet) {
  if (anonymousHttpStatus == 200) return TopicProtection::Public;
  if ((anonymousHttpStatus == 401 || anonymousHttpStatus == 403) && tokenSet)
    return TopicProtection::Protected;
  return TopicProtection::Unverified;
}

const char* topicProtectionRefusal(TopicProtection protection) {
  if (protection == TopicProtection::Protected) return "";
  if (protection == TopicProtection::Public)
    return "Favoriten-Standorte werden nicht gesendet: Dieses ntfy-Thema ist ohne Anmeldung "
        "lesbar, jeder mit dem Themennamen k\xC3\xB6nnte mitlesen. Ein Token an der Station "
        "\xC3\xA4ndert daran nichts. Bitte das Thema am ntfy-Server reservieren bzw. das Lesen "
        "nur angemeldeten Nutzern erlauben, einen Token mit Lese- und Schreibrecht an der "
        "Station eintragen und den Befehl erneut senden. Die Beobachtung ist ausgeschaltet.";
  return "Favoriten-Standorte werden nicht gesendet: Die Station konnte nicht nachweisen, dass "
      "dieses ntfy-Thema nur mit Anmeldung lesbar ist (Pr\xC3\xBC" "fung nicht m\xC3\xB6glich, "
      "Server ohne Zugriffspr\xC3\xBC" "fung oder kein Token gespeichert). "
      "Die Beobachtung ist ausgeschaltet.";
}

std::vector<std::string> ntfyParts(const std::vector<std::string>& blocks, size_t limit,
                                   size_t maxParts) {
  std::vector<std::string> parts;
  if (limit < 200 || !maxParts) return parts;
  // Room for the "Teil n/m" line and for the note about omitted blocks.
  const size_t room = limit-48-96 > 0 ? limit-48-96 : 1;
  size_t omitted = 0;
  for (size_t i = 0; i < blocks.size(); ++i) {
    std::string block = blocks[i];
    if (block.empty()) continue;
    for (;;) {
      const bool fits = !parts.empty() && parts.back().size()+2+block.size() <= room;
      if (fits) { parts.back() += "\n\n"+block; break; }
      if (parts.size() >= maxParts) { ++omitted; break; }
      if (block.size() <= room) { parts.push_back(block); break; }
      // A single block longer than one message continues in the next one.
      size_t cut = utf8Cut(block, room);
      const size_t line = block.rfind('\n', cut);
      if (line != std::string::npos && line > 0) cut = line;
      parts.push_back(block.substr(0, cut));
      block.erase(0, cut);
      if (!block.empty() && block[0] == '\n') block.erase(0, 1);
      if (block.empty()) break;
    }
  }
  if (omitted) {
    char note[96];
    snprintf(note, sizeof(note), "\n\nNicht gesendet: %u weitere Abschnitte (Nachrichtenlimit).",
             static_cast<unsigned>(omitted));
    std::string& last = parts.back();
    last += note;
  }
  if (parts.size() > 1) {
    for (size_t i = 0; i < parts.size(); ++i) {
      char head[32];
      snprintf(head, sizeof(head), "Teil %u/%u\n", static_cast<unsigned>(i+1),
               static_cast<unsigned>(parts.size()));
      parts[i] = head+parts[i];
    }
  }
  return parts;
}

}
