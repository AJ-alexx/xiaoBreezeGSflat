#pragma once

#include <stdint.h>
#include <string>
#include <vector>

namespace flat {

constexpr size_t NTFY_TEXT_BYTES = 1000;
constexpr uint64_t NTFY_ALTERNATE_MS = 15000;
// ntfy accepts 4096 bytes per message and turns longer texts into an
// attachment; replies stay below that and are split into numbered parts.
constexpr size_t NTFY_MESSAGE_BYTES = 3600;
constexpr size_t NTFY_REPORT_PARTS = 10;
enum class NoticeCommand {
  Message, Stop, Help, Invalid,
  SitesToday, SitesTomorrow,       // "Fluggelände heute" / "Fluggelände morgen"
  FavoritesInform, FavoritesStop,  // "Informiere Favoriten" / "Favoriten stopp"
};
// Who may read the topic, asked from the ntfy server without credentials.
enum class TopicProtection { Unknown, Protected, Public, Unverified };

struct ParsedNotice {
  NoticeCommand command = NoticeCommand::Invalid;
  uint64_t durationMs = 0;
  bool alternate = false;
  std::string text;
  std::string error;
};

struct Notice {
  char text[NTFY_TEXT_BYTES+1] = {};
  uint64_t startedMs = 0, durationMs = 0;
  uint32_t revision = 0;
  bool alternate = false, visible = false;
};

ParsedNotice parseNotice(const std::string& input);
bool noticeVisible(const Notice& notice, uint64_t nowMs);
std::vector<std::string> noticeLines(const char* text, size_t columns);
bool validNtfyServer(const char* server);
bool validNtfyTopic(const char* topic);
const char* ntfyHelp();
// Result of GET <server>/<topic>/auth sent without credentials: ntfy answers
// 200 when anybody may read the topic and 401/403 when reading needs a
// login. Anything else proves nothing and counts as not verified. A stored
// token is required as well, because only then the station itself reads a
// topic that is closed to anonymous readers.
TopicProtection topicProtection(int anonymousHttpStatus, bool tokenSet);
const char* topicProtectionRefusal(TopicProtection protection);
// Packs text blocks into messages of at most `limit` bytes without cutting a
// block or a UTF-8 character; several messages are numbered "Teil n/m". At
// most `maxParts` messages: what does not fit is counted in a final line
// instead of being dropped silently.
std::vector<std::string> ntfyParts(const std::vector<std::string>& blocks,
                                   size_t limit = NTFY_MESSAGE_BYTES,
                                   size_t maxParts = NTFY_REPORT_PARTS);

}
